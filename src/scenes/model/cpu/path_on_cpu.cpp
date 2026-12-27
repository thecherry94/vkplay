// Test tool: the path tracer's own shaders (shaders/pathtrace.slang, and
// shaders/pathfast.slang with --set fast=1 or one of its parts), translated to
// C++ by slangc and run on the CPU. Only following a ray and reading a texture
// are done another way (cpu/raytrace.slang).
//   path_on_cpu <model.gltf> <x,y,z,yaw,pitch> <out.png> [--size WxH] [--lamps <file>] [--set name=value]...
// With <out.pfm> it writes the light itself, for `reference compare`. Several cameras with a / between them share the time that loading
// takes; then only their mean light is told, and no picture written.
// Takes the model scene's settings that concern the path tracer and writes
// what --set renderer=1 --set tonemapper=2 --screenshot does. Needs no GPU:
// for finding mistakes in the shader before a GPU runs it, and afterwards for
// telling mistakes of the shader from those of its surroundings. Only here are
// `centred` (PathSettings) and `fov` settings.
// Also says how noisy one sample is, and how many rays and how much time it
// took: a variant is only better if its cost times its noise is smaller.
#include "base/ages.h"
#include "base/camera.h"
#include "base/fast_paths.h"
#include "base/file_lamps.h"
#include "base/image_io.h"
#include "base/lamp_script.h"
#include "base/light_list.h"
#include "base/pathtracer.h"
#include "base/platform.h"
#include "base/rain.h"
#include "base/water.h"
#include "base/pfm.h"
#include "base/tests/free_lamps_on_cpu.h"
#include "scenes/model/cpu/cpu_scene.h"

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
    std::printf("usage: path_on_cpu <model.gltf> <x,y,z,yaw,pitch> <out.png|.pfm> [--size WxH] [--set name=value]...\n");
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
        {"lights", 1.0f},        {"light_regions", 0.0f}, {"rain", 0.0f}, {"rings", 1.0f}, {"wet", -1.0f}, {"age", 1.0f}, {"light_candidates", 8.0f}, {"time", 0.0f}, {"animation", -1.0f}, {"fov", 0.0f}, {"sun_by_chance", 0.0f}, {"file_lamps", 1.0f}, {"waves", 1.0f}};
    FastChoice fast;
    LampScript lamp_script;
    std::vector<CameraPose> poses;
    if (argc < 4) return usage();
    for (std::string_view rest = argv[2]; !rest.empty();) {
        const size_t end = std::min(rest.find('/'), rest.size());
        if (!parse_camera_pose(rest.substr(0, end), poses.emplace_back())) return usage();
        rest.remove_prefix(std::min(end + 1, rest.size()));
    }
    if (poses.empty()) return usage();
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
        } else if (option == "--lamps") {
            if (!read_lamp_script(argv[i + 1], lamp_script)) return 1;
        } else if (option != "--set" || std::sscanf(argv[i + 1], "%31[a-z_]=%f%c", name, &value, &end) != 2 ||
                   !(value >= -1e6f && value <= 1e6f)) {
            return usage();
        } else if (!fast_set(fast, name, value)) {
            if (!set.contains(name)) return usage();
            set[name] = value;
        }
    }
    static Scene scene;
    if (!load(argv[1], scene, set["animation"], {}, static_cast<uint32_t>(std::max(set["break"], 0.0f)))) return 1;
    move(scene, set["time"], true, static_cast<uint32_t>(set["break"]));

    const auto count = [&](const char* name) { return static_cast<uint32_t>(std::max(set[name], 0.0f)); };
    const auto look = [&](CameraPose pose) {
        if (set["fov"] > 0) pose.fov_y = std::min(set["fov"], 120.0f);          // degrees; only here
        const glm::mat4 view = camera_view(pose);
        const glm::mat4 proj = camera_projection(pose.fov_y, static_cast<float>(extent.width) / static_cast<float>(extent.height));
        const float azimuth = glm::radians(set["sun_azimuth"]), elevation = glm::radians(set["sun_elevation"]);
        const LightListData& lights = scene.lights;
        const LightRegionsData region_data = light_regions_build(lights, scene.data);
        if (const std::string wrong = light_regions_problem(lights, region_data); !wrong.empty()) {
            std::printf("the regions of the lights are wrong: %s\n", wrong.c_str());
            return 1;
        }
        const LightRegionsRef regions = light_regions_ref(region_data, address(region_data.groups), address(region_data.group_of), address(region_data.members),
                                                          address(region_data.slots), address(region_data.arrives));
        const PathSettings checked = path_settings_checked(
            {.light_candidates = set["lights"] != 0 && !lights.lights.empty() ? std::max(count("light_candidates"), 1u) : 0, .furnace = set["furnace"] != 0});
        const float wet = set["wet"] >= 0 ? set["wet"] : set["rain"] > 0 ? 1.0f : 0.0f;
        const AgesFound ages = ages_find(scene.data, count("break"));
        const AgeData age = ages_on_cpu(ages, std::clamp(set["age"], 0.0f, 1.0f), count("break"));
        const uint32_t features = fast_possible(fast_features(fast, false), true, false,
                                                scene.compact.placed && set["break"] != kBreakNotPlaced,
                                                scene.compact.bent) |
                                  (checked.light_candidates > 0 ? kLampsInShader : 0) | (wet > 0 ? kWetInShader : 0) | (ages_show(age) ? kAgedInShader : 0) | (model_has_panes(scene.data) ? kPanesInShader : 0) | (model_leaves(scene.data) != kNoLeaves ? kLeavesInShader : 0) |
                                  (model_has_clear(scene.data) ? kClearInShader : 0) | (!lamp_script.lamps.empty() || (!scene.data.lamps.empty() && set["file_lamps"] != 0) ? kFreeInShader : 0);
        FreeLamps free_lamps;
        CpuFreeLamps card;
        FileLamps file_lamps = {scene.data.lamps, {}};
        file_lamps_play(file_lamps, scene.moving.nodes, set["file_lamps"] != 0, free_lamps);
        lamp_script_play(lamp_script, set["time"], view, free_lamps);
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
                       checked.light_candidates, set["light_regions"] != 0 && !lights.lights.empty() ? reinterpret_cast<VkDeviceAddress>(&regions) : 0,
                       set["light_regions"] != 0 && !lights.lights.empty() ? 1u : 0u, 0, card.draw(free_lamps.lamps, pose.position, count("break"))},
        };
        frame.lights.free.bodies = lights.bodies;
        const RainMap rain_map = rain_map_build(scene.data, count("break"));
        frame.rain = rain_data(rain_map, address(rain_map.squares), set["rings"] != 0 ? set["rain"] : 0.0f, set["time"], count("break"), wet);
        frame.age = age;
        // Without the pattern that waves make of the sun: that one is drawn by a graphics card.
        frame.behind_glass = set["sun_by_chance"] != 0 ? 1 : 0;
        WaterData water;
        if (const std::optional<Pool> pool = pool_of_model(path_from_text(argv[1]))) {
            if (const MaterialData* filled = water_in_pool(scene.data, *pool)) {
                water = water_at(*pool, *filled, set["time"], set["waves"] != 0);
                frame.water = reinterpret_cast<VkDeviceAddress>(&water);
                frame.behind_glass |= 2;
            }
        }
        const CpuScene cpu_scene = {scene.nodes.data(), scene.triangles.data(), scene.textures.data(), nullptr};
        CpuImage sum(extent);

        // Rows of 8 pixels to whichever thread is free.
        const uint32_t samples = std::max(count("samples"), 1u);
        std::atomic<uint32_t> next = 0, dropped = 0, gave_up = 0;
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
            gave_up += counters[1];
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
        std::printf("path tracer on the CPU: %u samples per pixel, %u paths dropped, %u rays cut off, mean light %.5f %.5f %.5f\n", samples,
                    dropped.load(), gave_up.load(), total.x, total.y, total.z);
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
        if (poses.size() > 1) return 0;
        const bool written = std::string_view(argv[3]).ends_with(".pfm") ? write_pfm(argv[3], light)
                                                                         : write_png(argv[3], extent.width, extent.height, rgba.data());
        if (!written) return 1;
        std::printf("wrote %s\n", argv[3]);
        return 0;
    };
    for (const CameraPose& pose : poses) if (const int wrong = look(pose); wrong != 0) return wrong;
    return 0;
}
