// Test tool: the path tracer's own shaders (shaders/pathtrace.slang, and
// shaders/pathfast.slang with --set fast=1 or one of its parts), translated to
// C++ by slangc and run on the CPU. Only following a ray and reading a texture
// are done another way (cpu/raytrace.slang).
//   path_on_cpu <model.gltf> <x,y,z,yaw,pitch> <out.png> [--size WxH] [--set name=value]...
// With <out.pfm> it writes the light itself, for `reference compare`.
// Takes the model scene's settings that concern the path tracer and writes
// what --set renderer=1 --set tonemapper=2 --screenshot does. Needs no GPU:
// for finding mistakes in the shader before a GPU runs it, and afterwards for
// telling mistakes of the shader from those of its surroundings. Only here is
// `centred` (PathSettings) a setting.
// Also says how noisy one sample is, and how many rays and how much time it
// took: a variant is only better if its cost times its noise is smaller.
#include "base/camera.h"
#include "base/compact_triangles.h"
#include "base/fast_paths.h"
#include "base/image_io.h"
#include "base/light_list.h"
#include "base/model.h"
#include "base/pathtracer.h"
#include "base/pfm.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

// What slangc generates for an entry point, see base/tests/probe.h.
struct CpuGroups {
    uint32_t first[3], end[3];
};
extern "C" void cs_trace(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_fast(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

// Must match cpu/raytrace.slang.
struct CpuTriangle {
    glm::vec4 corner, edge1, edge2;
    glm::uvec4 ids;
};
struct CpuNode {
    glm::vec4 lo, hi;
    glm::uvec4 content;
};
struct CpuTexture {
    const glm::vec4* texels;
    glm::uvec4 size;
};
struct CpuScene {
    const CpuNode* nodes;
    const CpuTriangle* triangles;
    const CpuTexture* textures;
    uint32_t* rays;
};

// Must match Push in pathtrace.slang.
struct Push {
    const PathFrame* frame;
    uint32_t first_row, row_count, sample;
};

// The interface generated code reaches images through (IRWTexture in
// slangc's C++ prelude): of its functions, in this order, only the last is
// called.
struct CpuImage {
    virtual void get_dimensions() {}
    virtual void load() {}
    virtual void sample() {}
    virtual void sample_level() {}
    virtual void* ref_at(const uint32_t* at) { return &pixels[static_cast<size_t>(at[1]) * width + at[0]]; }
    virtual ~CpuImage() = default;
    uint32_t width = 0;
    std::vector<glm::vec4> pixels;
};

// Everything a shader declares outside its functions, in its order; first of
// pathtrace.slang, then of pathfast.slang.
struct Globals {
    const Push* push;
    void* world;
    CpuImage* sum;
    CpuImage* hdr;
    void* gbuffer_images[5];
    const CpuScene* scene;
};
struct FastGlobals {
    uint32_t pipeline_features;        // only GPUs look at it
    const Push* push;
    void* world;
    CpuImage* sum;
    CpuImage* hdr;
    const CpuScene* scene;
    void* gbuffer_images[5];
};

struct Scene {
    ModelData data;
    PackedVertices vertices;
    std::vector<GpuMaterial> materials;
    std::vector<GpuInstance> instances;
    std::vector<CpuTriangle> triangles;
    std::vector<CpuNode> nodes;
    std::vector<std::vector<glm::vec4>> texels;
    std::vector<CpuTexture> textures;
    CompactTriangles compact;
};

// A tree of boxes: triangles sorted along the longest side, halved.
uint32_t build(Scene& scene, uint32_t first, uint32_t count)
{
    glm::vec3 lo(1e30f), hi(-1e30f);
    const auto corner = [](const CpuTriangle& t, int i) {
        return glm::vec3(t.corner) + (i == 1 ? glm::vec3(t.edge1) : i == 2 ? glm::vec3(t.edge2) : glm::vec3(0));
    };
    for (uint32_t i = first; i < first + count; ++i) {
        for (int c = 0; c < 3; ++c) {
            lo = glm::min(lo, corner(scene.triangles[i], c));
            hi = glm::max(hi, corner(scene.triangles[i], c));
        }
    }
    const glm::vec3 size = hi - lo;
    const float margin = 1e-5f * std::max({std::abs(lo.x), std::abs(lo.y), std::abs(lo.z), std::abs(hi.x), std::abs(hi.y), std::abs(hi.z), 1.0f});
    const uint32_t number = static_cast<uint32_t>(scene.nodes.size());
    scene.nodes.push_back({glm::vec4(lo - margin, 0), glm::vec4(hi + margin, 0), {first, count, 0, 0}});
    if (count <= 4) return number;
    const int axis = size.x > size.y ? (size.x > size.z ? 0 : 2) : (size.y > size.z ? 1 : 2);
    const auto begin = scene.triangles.begin() + first;
    std::nth_element(begin, begin + count / 2, begin + count, [&](const CpuTriangle& a, const CpuTriangle& b) {
        return 3 * a.corner[axis] + a.edge1[axis] + a.edge2[axis] < 3 * b.corner[axis] + b.edge1[axis] + b.edge2[axis];
    });
    const uint32_t left = build(scene, first, count / 2), right = build(scene, first + count / 2, count - count / 2);
    scene.nodes[number].content = {left, 0, right, 0};
    return number;
}

float linear(uint8_t stored, bool srgb)
{
    const float s = static_cast<float>(stored) / 255.0f;
    if (!srgb) return s;
    return s <= 0.04045f ? s / 12.92f : std::pow((s + 0.055f) / 1.055f, 2.4f);
}

// Each mip level behind the one before, every texel the mean of four.
void add_mip_levels(std::vector<glm::vec4>& texels, uint32_t width, uint32_t height)
{
    size_t from = 0;
    while (width > 1 || height > 1) {
        const uint32_t w = std::max(width / 2, 1u), h = std::max(height / 2, 1u);
        const size_t to = texels.size();
        for (uint32_t y = 0; y < h; ++y) {
            for (uint32_t x = 0; x < w; ++x) {
                const auto at = [&](uint32_t i, uint32_t k) {
                    return texels[from + size_t{std::min(2 * y + k, height - 1)} * width + std::min(2 * x + i, width - 1)];
                };
                texels.push_back((at(0, 0) + at(1, 0) + at(0, 1) + at(1, 1)) * 0.25f);
            }
        }
        from = to;
        width = w;
        height = h;
    }
}

bool load(const char* file, Scene& scene)
{
    if (!model_load(file, scene.data)) return false;
    const ModelData& data = scene.data;
    std::vector<uint32_t> numbers;
    scene.texels.push_back({glm::vec4(1)});
    std::vector<glm::uvec4> sizes = {{1, 1, 1, 0}};
    for (const TextureData& t : data.textures) {
        std::vector<glm::vec4> texels(static_cast<size_t>(t.width) * t.height);
        for (size_t i = 0; i < texels.size(); ++i) {
            const uint8_t* p = &t.rgba[4 * i];
            texels[i] = {linear(p[0], t.srgb), linear(p[1], t.srgb), linear(p[2], t.srgb), linear(p[3], false)};
        }
        const auto mode = [](SamplerDesc::Wrap wrap) { return static_cast<uint32_t>(wrap); };
        numbers.push_back(static_cast<uint32_t>(sizes.size()));
        sizes.push_back({t.width, t.height, t.sampler.nearest ? 1 : 0, mode(t.sampler.u) + 4 * mode(t.sampler.v)});
        add_mip_levels(texels, t.width, t.height);
        scene.texels.push_back(std::move(texels));
    }
    for (size_t i = 0; i < sizes.size(); ++i) scene.textures.push_back({scene.texels[i].data(), sizes[i]});

    if (!vertices_pack(data, scene.vertices)) return false;
    scene.materials = gpu_materials(data, numbers);
    for (const Instance& instance : data.instances) {
        const Primitive& p = data.primitives[instance.primitive];
        const uint32_t number = static_cast<uint32_t>(scene.instances.size());
        scene.instances.push_back(gpu_instance(data, scene.vertices, instance));
        for (uint32_t i = 0; i < p.index_count / 3; ++i) {
            glm::vec3 c[3];
            for (uint32_t k = 0; k < 3; ++k) {
                c[k] = instance.world * glm::vec4(data.vertices[p.first_vertex + data.indices[p.first_index + 3 * i + k]].position, 1.0f);
            }
            scene.triangles.push_back({glm::vec4(c[0], 0), glm::vec4(c[1] - c[0], 0), glm::vec4(c[2] - c[0], 0),
                                       {number, i, scene.instances.back().material_flags >> 24, 0}});
        }
    }
    const std::string problem = scene_data_problem(data, scene.vertices, scene.materials, scene.instances,
                                                   static_cast<uint32_t>(sizes.size()));
    if (!problem.empty()) std::printf("%s\n", problem.c_str());
    if (scene.triangles.empty() || !problem.empty() || !compact_triangles(data, scene.compact)) return false;
    build(scene, 0, static_cast<uint32_t>(scene.triangles.size()));
    return true;
}

template <typename T>
VkDeviceAddress address(const std::vector<T>& items)
{
    return reinterpret_cast<VkDeviceAddress>(items.data());
}

int usage()
{
    std::printf("usage: path_on_cpu <model.gltf> <x,y,z,yaw,pitch> <out.png or .pfm> [--size WxH] [--set name=value]...\n");
    return 2;
}

}   // namespace

int main(int argc, char** argv)
{
    // The model scene's defaults.
    std::map<std::string, float> set = {
        {"bounces", 8.0f},       {"samples", 64.0f},      {"seed", 0.0f},     {"clamp", 0.0f},       {"break", 0.0f},
        {"furnace", 0.0f},       {"sky", 1.0f},           {"sun_size", 0.0f}, {"sun_strength", 3.0f}, {"sun_azimuth", 47.49f},
        {"sun_elevation", 36.39f}, {"exposure", 0.0f},       {"centred", 0.0f},
        {"lights", 1.0f},        {"light_candidates", 8.0f}};
    FastChoice fast;
    CameraPose pose;
    if (argc < 4 || !parse_camera_pose(argv[2], pose)) return usage();
    VkExtent2D extent = {320, 180};
    for (int i = 4; i < argc; i += 2) {
        const std::string option = argv[i];
        char name[32] = {}, end = 0;
        float value = 0;
        if (i + 1 == argc) return usage();
        if (option == "--size") {
            if (std::sscanf(argv[i + 1], "%ux%u%c", &extent.width, &extent.height, &end) != 2 || extent.width - 1 > 8191 ||
                extent.height - 1 > 8191) {
                return usage();
            }
        } else if (option != "--set" || std::sscanf(argv[i + 1], "%31[a-z_]=%f%c", name, &value, &end) != 2 ||
                   !(value >= -1e6f && value <= 1e6f)) {
            return usage();
        } else if (!fast_set(fast, name, value)) {
            if (!set.contains(name)) return usage();
            set[name] = value;
        }
    }
    static Scene scene;
    if (!load(argv[1], scene)) return 1;

    const auto count = [&](const char* name) { return static_cast<uint32_t>(std::max(set[name], 0.0f)); };
    const glm::mat4 view = camera_view(pose);
    const glm::mat4 proj = camera_projection(pose.fov_y, static_cast<float>(extent.width) / static_cast<float>(extent.height));
    const float azimuth = glm::radians(set["sun_azimuth"]), elevation = glm::radians(set["sun_elevation"]);
    const LightListData lights = light_list_build(scene.data);
    const std::string problem = light_list_problem(scene.data, lights);
    if (!problem.empty()) {
        std::printf("the list of lights is wrong: %s\n", problem.c_str());
        return 1;
    }
    const PathSettings checked = path_settings_checked(
        {.light_candidates = set["lights"] != 0 && !lights.lights.empty() ? std::max(count("light_candidates"), 1u) : 0, .furnace = set["furnace"] != 0});
    const uint32_t features = fast_possible(fast_features(fast, false), true, false) | (checked.light_candidates > 0 ? kLampsInShader : 0);
    PathFrame frame = {
        .view = view_rays(view, proj, pose.position, extent),
        .light = {.to_sun = {std::sin(azimuth) * std::cos(elevation), std::sin(elevation), std::cos(azimuth) * std::cos(elevation),
                             std::tan(glm::radians(set["sun_size"]) * 0.5f)},
                  .sun_light = glm::vec4(glm::vec3(1.0f, 0.96f, 0.90f) * set["sun_strength"], set["sky"])},
        .options = {count("bounces"), count("seed"), count("break"), count("furnace")},
        .limits = {set["clamp"], static_cast<float>(features), set["centred"], 0},
        .vertices = address(scene.vertices.words),
        .indices = address(scene.data.indices),
        .instances = address(scene.instances),
        .materials = address(scene.materials),
        .triangles = address(scene.compact.triangles),
        .first_triangles = address(scene.compact.first),
        .lights = {address(lights.lights), address(lights.table), address(lights.first), static_cast<uint32_t>(lights.lights.size()),
                   checked.light_candidates},
    };
    const CpuScene cpu_scene = {scene.nodes.data(), scene.triangles.data(), scene.textures.data(), nullptr};
    CpuImage sum;
    sum.width = extent.width;
    sum.pixels.resize(static_cast<size_t>(extent.width) * extent.height);

    // Rows of 8 pixels to whichever thread is free.
    const uint32_t samples = std::max(count("samples"), 1u);
    std::atomic<uint32_t> next = 0, dropped = 0;
    std::atomic<uint64_t> rays = 0;
    std::vector<glm::dvec2> spread(sum.pixels.size());       // sum of each sample's luminance, and of its square
    const auto luminance = [](const glm::vec4& p) { return static_cast<double>(glm::dot(glm::vec3(p), glm::vec3(0.2126f, 0.7152f, 0.0722f))); };
    const auto work = [&] {
        PathFrame mine = frame;
        uint32_t counters[2] = {}, my_rays = 0;
        CpuScene my_scene = cpu_scene;
        my_scene.rays = &my_rays;
        mine.counters = reinterpret_cast<VkDeviceAddress>(counters);
        for (uint32_t row = next++; row * 8 < extent.height; row = next++) {
            for (uint32_t sample = 0; sample < samples; ++sample) {
                const Push push = {&mine, row * 8, std::min(8u, extent.height - row * 8), sample};
                Globals globals = {&push, nullptr, &sum, nullptr, {}, &my_scene};
                FastGlobals fast_globals = {0, &push, nullptr, &sum, nullptr, &my_scene, {}};
                CpuGroups groups = {{0, 0, 0}, {(extent.width + 7) / 8, 1, 1}};
                if ((features & kFastInShader) == 0) cs_trace(&groups, nullptr, &globals);
                else cs_fast(&groups, nullptr, &fast_globals);
                rays += std::exchange(my_rays, 0u);
                for (size_t i = size_t{row} * 8 * extent.width; i < size_t{push.first_row + push.row_count} * extent.width; ++i) {
                    const double total = luminance(sum.pixels[i]), one = total - spread[i].x;
                    spread[i] = {total, spread[i].y + one * one};
                }
            }
        }
        dropped += counters[0];
    };
    const auto start = std::chrono::steady_clock::now();
    std::vector<std::thread> threads;
    for (uint32_t i = 0; i < std::clamp(std::thread::hardware_concurrency(), 1u, 6u); ++i) threads.emplace_back(work);
    for (std::thread& t : threads) t.join();
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    const double paths = static_cast<double>(sum.pixels.size()) * samples;

    std::vector<uint8_t> rgba;
    FloatImage light = {.width = extent.width, .height = extent.height};
    glm::dvec3 total(0);
    for (const glm::vec4& p : sum.pixels) {
        const glm::vec3 mean = p.a > 0 ? glm::vec3(p) / p.a : glm::vec3(0);
        total += glm::dvec3(mean);
        for (int c = 0; c < 3; ++c) {
            light.rgb.push_back(mean[c]);
            const float x = std::clamp(mean[c] * std::exp2(set["exposure"]), 0.0f, 1.0f);
            const float s = x <= 0.0031308f ? x * 12.92f : 1.055f * std::pow(x, 1 / 2.4f) - 0.055f;
            rgba.push_back(static_cast<uint8_t>(s * 255.0f + 0.5f));
        }
        rgba.push_back(255);
    }
    total /= static_cast<double>(sum.pixels.size());
    std::printf("path tracer on the CPU: %u samples per pixel, %u paths dropped, mean light %.5f %.5f %.5f\n", samples,
                dropped.load(), total.x, total.y, total.z);
    // Each pixel's variance relative to its brightness, so that dark places
    // count too; the brightest hundredth is left out, it is chance.
    std::vector<double> noise;
    for (const glm::dvec2& s : spread) {
        const double mean = s.x / samples;
        if (samples > 1) noise.push_back((s.y / samples - mean * mean) * samples / (samples - 1.0) / (mean * mean + 1e-6));
    }
    std::sort(noise.begin(), noise.end());
    double noisy = 0;
    const size_t counted = noise.size() - noise.size() / 100;
    for (size_t i = 0; i < counted; ++i) noisy += noise[i];
    if (counted > 0) std::printf("fast paths %s: relative variance of one sample %.4f\n", fast_text(features).c_str(), noisy / static_cast<double>(counted));
    std::printf("%.3f rays and %.3f microseconds per path; %zu lights, %u candidates\n", static_cast<double>(rays) / paths,
                seconds * 1e6 / paths, lights.lights.size(), checked.light_candidates);
    const bool written = std::string_view(argv[3]).ends_with(".pfm") ? write_pfm(argv[3], light)
                                                                     : write_png(argv[3], extent.width, extent.height, rgba.data());
    if (!written) return 1;
    std::printf("wrote %s\n", argv[3]);
    return 0;
}
