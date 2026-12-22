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
// Also says how noisy one sample is: a faster variant is only better if its
// time times this number is smaller.
#include "base/camera.h"
#include "base/fast_paths.h"
#include "base/image_io.h"
#include "base/pathtracer.h"
#include "base/pfm.h"
#include "scenes/model/cpu/cpu_scene.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

extern "C" void cs_trace(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_fast(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

// Must match Push in pathtrace.slang.
struct Push {
    const PathFrame* frame;
    uint32_t first_row, row_count, sample;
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

int usage()
{
    std::printf("usage: path_on_cpu <model.gltf> <x,y,z,yaw,pitch> <out.png> [--size WxH] [--set name=value]...\n");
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
        {"time", 0.0f}};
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
    move(scene, set["time"], true);

    const auto count = [&](const char* name) { return static_cast<uint32_t>(std::max(set[name], 0.0f)); };
    const glm::mat4 view = camera_view(pose);
    const glm::mat4 proj = camera_projection(pose.fov_y, static_cast<float>(extent.width) / static_cast<float>(extent.height));
    const float azimuth = glm::radians(set["sun_azimuth"]), elevation = glm::radians(set["sun_elevation"]);
    const uint32_t features = fast_possible(fast_features(fast, false), true, false,
                                            !scene.moving.objects.empty() && set["break"] != kBreakNotPlaced);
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
    };
    const CpuScene cpu_scene = {scene.nodes.data(), scene.triangles.data(), scene.textures.data()};
    CpuImage sum(extent);

    // Rows of 8 pixels to whichever thread is free.
    const uint32_t samples = std::max(count("samples"), 1u);
    std::atomic<uint32_t> next = 0, dropped = 0;
    std::vector<glm::dvec2> spread(sum.pixels.size());       // sum of each sample's luminance, and of its square
    const auto luminance = [](const glm::vec4& p) { return static_cast<double>(glm::dot(glm::vec3(p), glm::vec3(0.2126f, 0.7152f, 0.0722f))); };
    const auto work = [&] {
        PathFrame mine = frame;
        uint32_t counters[2] = {};
        mine.counters = reinterpret_cast<VkDeviceAddress>(counters);
        for (uint32_t row = next++; row * 8 < extent.height; row = next++) {
            for (uint32_t sample = 0; sample < samples; ++sample) {
                const Push push = {&mine, row * 8, std::min(8u, extent.height - row * 8), sample};
                Globals globals = {&push, nullptr, &sum, nullptr, {}, &cpu_scene};
                FastGlobals fast_globals = {0, &push, nullptr, &sum, nullptr, &cpu_scene, {}};
                CpuGroups groups = {{0, 0, 0}, {(extent.width + 7) / 8, 1, 1}};
                if ((features & kFastInShader) == 0) cs_trace(&groups, nullptr, &globals);
                else cs_fast(&groups, nullptr, &fast_globals);
                for (size_t i = size_t{row} * 8 * extent.width; i < size_t{push.first_row + push.row_count} * extent.width; ++i) {
                    const double total = luminance(sum.pixels[i]), one = total - spread[i].x;
                    spread[i] = {total, spread[i].y + one * one};
                }
            }
        }
        dropped += counters[0];
    };
    std::vector<std::thread> threads;
    for (uint32_t i = 0; i < std::clamp(std::thread::hardware_concurrency(), 1u, 6u); ++i) threads.emplace_back(work);
    for (std::thread& t : threads) t.join();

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
    const bool written = std::string_view(argv[3]).ends_with(".pfm") ? write_pfm(argv[3], light)
                                                                     : write_png(argv[3], extent.width, extent.height, rgba.data());
    if (!written) return 1;
    std::printf("wrote %s\n", argv[3]);
    return 0;
}
