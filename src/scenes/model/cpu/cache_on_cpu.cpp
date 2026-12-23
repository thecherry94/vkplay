// Test tool: the radiance cache at work without a GPU. Runs the shaders of a
// frame (shaders/cachefill.slang, then shaders/pathfast.slang) translated to
// C++, on many threads at once, and compares the light with that of paths
// that go to their end.
//   cache_on_cpu <model.gltf> <x,y,z,yaw,pitch> [option value]...
//     --size 160x96        of the picture
//     --set name=value     as for vkplay: bounces, sky, sun_*, lights, wet, time, fast_*, break, cache_*
//     --reference 1024     samples per pixel of paths that go to their end. Not needed
//                          with --set furnace=1: there every pixel should be as bright as the sky
//     --runs 8 --warm 24 --frames 8     so many times from an empty cache: frames
//                          that only fill it, then frames that are compared
//     --jump 0             degrees by which the sun jumps before the frames that are compared
//     --drift 0            degrees by which it moves on in every frame; only the last is compared
//     --darken 1           all surfaces reflect this times their colour
//     --out <prefix>       write <prefix>_reference.png, _cache.png, _cells.png, _light.png
// Judged only if asked, in per cent:
//     --most-all, --most-tile     difference of the whole picture, of the worst tile of 32x32 pixels
//     --most-leak          light in tiles that should have none, of the picture's mean
// Prints "cache ok" or "cache WRONG". Exit codes: 0 ok, 1 wrong, 2 bad command line.
#include "base/camera.h"
#include "base/fast_paths.h"
#include "base/image_io.h"
#include "base/light_list.h"
#include "base/pathtracer.h"
#include "base/radiance_cache.h"
#include "base/rain.h"
#include "scenes/model/cpu/cpu_scene.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

extern "C" void cs_fast(CpuGroups*, void*, void*);
extern "C" void cs_fill(CpuGroups*, void*, void*);
extern "C" void cs_resolve(CpuGroups*, void*, void*);
extern "C" void cs_show_cells(CpuGroups*, void*, void*);

namespace {

// Must match Push in pathtrace.slang.
struct Push {
    const PathFrame* frame;
    uint32_t first_row, row_count, sample;
};
// Everything pathfast.slang and cachefill.slang declare outside their
// functions, in the order slangc puts it.
struct Globals {
    uint32_t pipeline_features;
    const Push* push;
    void* world;
    CpuImage* sum;
    CpuImage* hdr;
    const CpuScene* scene;
    void* gbuffer_images[5];
};

struct Counters {
    uint32_t dropped = 0, gave_up = 0;
};

double luminance(glm::dvec3 c) { return glm::dot(c, glm::dvec3(0.2126, 0.7152, 0.0722)); }

// What many samples of one picture add up to, per pixel.
struct Light {
    std::vector<glm::dvec3> sum;
    std::vector<double> squares;            // of the luminance
    uint32_t samples = 0;
    uint64_t rays = 0, paths = 0;
    double seconds = 0;
    void known(size_t pixels, glm::dvec3 light)     // without any chance in it
    {
        sum.assign(pixels, light);
        squares.assign(pixels, luminance(light) * luminance(light));
        samples = 1;
    }
    void add(const Light& more)
    {
        sum.resize(more.sum.size());
        squares.resize(more.sum.size());
        for (size_t i = 0; i < more.sum.size(); ++i) {
            sum[i] += more.sum[i];
            squares[i] += more.squares[i];
        }
        samples += more.samples;
        rays += more.rays;
        paths += more.paths;
        seconds += more.seconds;
    }
    std::vector<glm::dvec3> means() const
    {
        std::vector<glm::dvec3> all;
        for (size_t i = 0; i < sum.size(); ++i) all.push_back(mean(i));
        return all;
    }
    glm::dvec3 mean(size_t i) const { return sum[i] / static_cast<double>(std::max(samples, 1u)); }
};

// What stays wrong in a picture however many samples it gets, as a share of
// each place's brightness: the root of the mean square over blocks of 4x4 pixels.
// Two pictures with the cache and two without, all independent, give two
// differences for each block. Chance is in both but not the same, so that the
// mean of their product is the square of what they have in common.
struct Lasting {
    double share = 0, low = 0, high = 0;    // and one standard error to each side
};
Lasting lasting_error(VkExtent2D extent, const std::vector<glm::dvec3> (&right)[2], const std::vector<glm::dvec3> (&cached)[2])
{
    constexpr uint32_t kBlock = 4;
    double all = 0;
    for (size_t i = 0; i < right[0].size(); ++i) all += luminance(right[0][i] + right[1][i]) / 2;
    all /= static_cast<double>(right[0].size());
    double sum = 0, squares = 0, n = 0;
    for (uint32_t y = 0; y + kBlock <= extent.height; y += kBlock) {
        for (uint32_t x = 0; x + kBlock <= extent.width; x += kBlock) {
            double difference[2] = {}, light = 0;
            for (uint32_t k = 0; k < kBlock * kBlock; ++k) {
                const size_t i = size_t{y + k / kBlock} * extent.width + x + k % kBlock;
                for (int half = 0; half < 2; ++half) {
                    difference[half] += luminance(cached[half][i] - right[half][i]) / (kBlock * kBlock);
                    light += luminance(right[half][i]) / (2 * kBlock * kBlock);
                }
            }
            if (light < 0.01 * all) continue;       // black: no share of it means anything
            const double product = difference[0] * difference[1] / (light * light);
            sum += product;
            squares += product * product;
            ++n;
        }
    }
    if (n < 2) return {};
    const double mean = sum / n, error = std::sqrt(std::max(squares / n - mean * mean, 0.0) / (n - 1));
    const auto root = [](double x) { return std::sqrt(std::max(x, 0.0)); };
    return {root(mean), root(mean - error), root(mean + error)};
}

struct Tool {
    Scene scene;
    CpuScene cpu;
    VkExtent2D extent = {160, 96};
    PathFrame frame;
    CacheSettings cache;
    std::vector<uint32_t> keys, sums;
    std::vector<glm::vec4> light;
    uint32_t counters[2] = {};              // filled, refused
    uint32_t mistake = 0;
    uint64_t fill_rays = 0, refused = 0;
    uint32_t filled = 0;
    uint32_t fullest = 0;                   // samples in one cell and frame, the most so far

    uint64_t dispatch(CpuEntry entry, VkExtent2D threads, const PathFrame& f, uint32_t sample, CpuImage* sum, CpuImage* hdr)
    {
        std::atomic<uint64_t> rays = 0;
        cpu_dispatch(entry, threads, [&](const std::function<void(void*)>& run) {
            Counters mine;
            uint32_t followed = 0;
            PathFrame own = f;
            own.counters = reinterpret_cast<VkDeviceAddress>(&mine);
            CpuScene own_scene = cpu;
            own_scene.rays = &followed;
            const Push push = {&own, 0, threads.height, sample};
            Globals globals = {0, &push, nullptr, sum, hdr, &own_scene, {}};
            run(&globals);
            rays += followed;
        });
        return rays;
    }

    void empty_cache()
    {
        keys.assign(cache.cells, 0);
        sums.assign(size_t{cache.cells} * 4, 0);
        light.assign(cache.cells, glm::vec4(0));
    }

    // Fill and resolve, as radiance_cache_update does it.
    void update(PathFrame& f, CacheFrame& table, float kept, uint32_t number)
    {
        table = cache_frame(cache, glm::vec3(f.view.camera), kept, mistake, number);
        table.keys = address(keys);
        table.sums = address(sums);
        table.light = address(light);
        counters[0] = counters[1] = 0;
        table.counters = reinterpret_cast<VkDeviceAddress>(counters);
        f.cache = reinterpret_cast<VkDeviceAddress>(&table);
        fill_rays += dispatch(cs_fill, cache_fill_extent(extent, cache), f, 0, nullptr, nullptr);
        // Above CACHE_MOST_SAMPLES only the first ones count, and who is first
        // is no fair choice. Far below it nobody wins a race.
        for (size_t place = 0; place < cache.cells; ++place) fullest = std::max(fullest, sums[4 * place + 3]);
        // One long row of groups, cut into pieces.
        const uint32_t groups = cache.cells / kCacheBucket / 64;
        std::atomic<uint32_t> next = 0;
        std::vector<std::thread> threads;
        for (int i = 0; i < 8; ++i) {
            threads.emplace_back([&] {
                const Push push = {&f, 0, 0, 0};
                Globals globals = {0, &push, nullptr, nullptr, nullptr, &cpu, {}};
                for (uint32_t g = next++; g * 16 < groups; g = next++) {
                    CpuGroups range = {{g * 16, 0, 0}, {std::min(g * 16 + 16, groups), 1, 1}};
                    cs_resolve(&range, nullptr, &globals);
                }
            });
        }
        for (std::thread& t : threads) t.join();
        filled = counters[0];
        refused += counters[1];
    }

    // One sample per pixel more.
    void trace(const PathFrame& f, uint32_t number, Light& to)
    {
        CpuImage sum(extent);
        const auto start = std::chrono::steady_clock::now();
        PathFrame one = f;
        one.options.y = f.options.y + number;      // another seed instead of a sum
        to.rays += dispatch(cs_fast, extent, one, 0, &sum, nullptr);
        to.seconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        to.paths += sum.pixels.size();
        to.sum.resize(sum.pixels.size());
        to.squares.resize(sum.pixels.size());
        for (size_t i = 0; i < sum.pixels.size(); ++i) {
            const glm::dvec3 l = glm::dvec3(sum.pixels[i]);
            to.sum[i] += l;
            to.squares[i] += luminance(l) * luminance(l);
        }
        ++to.samples;
    }
};

// As path_on_cpu says it: each pixel's variance relative to its brightness,
// without the brightest hundredth.
double noise_of(const Light& l)
{
    std::vector<double> noise;
    for (size_t i = 0; i < l.sum.size(); ++i) {
        const double n = l.samples, mean = luminance(l.sum[i]) / n;
        noise.push_back((l.squares[i] / n - mean * mean) * n / std::max(n - 1, 1.0) / (mean * mean + 1e-6));
    }
    std::sort(noise.begin(), noise.end());
    double all = 0;
    const size_t counted = noise.size() - noise.size() / 100;
    for (size_t i = 0; i < counted; ++i) all += noise[i];
    return all / static_cast<double>(std::max<size_t>(counted, 1));
}

bool write(const std::string& file, VkExtent2D extent, float exposure, const std::function<glm::vec3(size_t)>& light)
{
    std::vector<uint8_t> rgba;
    for (size_t i = 0; i < size_t{extent.width} * extent.height; ++i) {
        const glm::vec3 l = light(i);
        for (int c = 0; c < 3; ++c) {
            const float x = std::clamp(l[c] * std::exp2(exposure), 0.0f, 1.0f);
            rgba.push_back(static_cast<uint8_t>((x <= 0.0031308f ? x * 12.92f : 1.055f * std::pow(x, 1 / 2.4f) - 0.055f) * 255.0f + 0.5f));
        }
        rgba.push_back(255);
    }
    return write_png(file.c_str(), extent.width, extent.height, rgba.data());
}

int usage()
{
    std::printf("usage: cache_on_cpu <model.gltf> <x,y,z,yaw,pitch> [--size WxH] [--set name=value] [--reference n] [--runs n]\n"
                "       [--warm n] [--frames n] [--jump degrees] [--drift degrees] [--out prefix] [--most-all %%] [--most-tile %%] [--most-leak %%]\n");
    return 2;
}

}   // namespace

int main(int argc, char** argv)
{
    // The model scene's defaults.
    std::map<std::string, float> set = {{"bounces", 8.0f}, {"seed", 0.0f}, {"break", 0.0f}, {"furnace", 0.0f}, {"sky", 1.0f}, {"sun_size", 0.0f},
        {"sun_strength", 3.0f}, {"sun_azimuth", 47.49f}, {"sun_elevation", 36.39f}, {"exposure", 0.0f}, {"clamp", 0.0f},
        {"lights", 1.0f}, {"light_candidates", 8.0f}, {"wet", 0.0f}, {"time", 0.0f}};
    std::map<std::string, double> option = {{"--reference", 1024}, {"--runs", 8}, {"--warm", 24}, {"--frames", 8}, {"--jump", 0}, {"--drift", 0}, {"--darken", 1},
        {"--most-all", 1e9}, {"--most-tile", 1e9}, {"--most-leak", 1e9}};
    static Tool tool;
    FastChoice fast = {.all = true};
    CameraPose pose;
    std::string out;
    if (argc < 3 || argc % 2 == 0 || !parse_camera_pose(argv[2], pose)) return usage();
    for (int i = 3; i < argc; i += 2) {
        const std::string name = argv[i];
        char setting[32] = {}, end = 0;
        float value = 0;
        double number = 0;
        if (name == "--out") {
            out = argv[i + 1];
        } else if (name == "--size") {
            if (std::sscanf(argv[i + 1], "%ux%u%c", &tool.extent.width, &tool.extent.height, &end) != 2 || tool.extent.width - 1 > 4095 ||
                tool.extent.height - 1 > 4095) {
                return usage();
            }
        } else if (option.contains(name)) {
            if (std::sscanf(argv[i + 1], "%lf%c", &number, &end) != 1 || !(number >= -1e6 && number <= 1e6)) return usage();
            option[name] = number;
        } else if (name != "--set" || std::sscanf(argv[i + 1], "%31[a-z_]=%f%c", setting, &value, &end) != 2 || !(value >= -1e7f && value <= 1e7f)) {
            return usage();
        } else if (!fast_set(fast, setting, value) && !cache_set(tool.cache, setting, value)) {
            if (!set.contains(setting)) return usage();
            set[setting] = value;
        }
    }
    if (!load(argv[1], tool.scene)) return 1;
    for (GpuMaterial& m : tool.scene.materials) {
        for (float& c : m.base_color) c *= static_cast<float>(option["--darken"]);
    }
    const auto count = [&](const char* name) { return static_cast<uint32_t>(std::max(set[name], 0.0f)); };
    const auto whole = [&](const char* name) { return static_cast<uint32_t>(std::clamp(option[name], 1.0, 1e6)); };
    const Scene& scene = tool.scene;
    tool.cpu = {scene.nodes.data(), scene.triangles.data(), scene.textures.data()};
    move(tool.scene, set["time"], true);
    tool.mistake = count("break");

    const auto light_at = [&](float azimuth_degrees) {
        const float azimuth = glm::radians(azimuth_degrees), elevation = glm::radians(set["sun_elevation"]);
        return PathLight{.to_sun = {std::sin(azimuth) * std::cos(elevation), std::sin(elevation), std::cos(azimuth) * std::cos(elevation),
                                    std::tan(glm::radians(set["sun_size"]) * 0.5f)},
                         .sun_light = glm::vec4(glm::vec3(1.0f, 0.96f, 0.90f) * set["sun_strength"], set["sky"])};
    };
    const glm::mat4 view = camera_view(pose);
    const glm::mat4 proj = camera_projection(pose.fov_y, static_cast<float>(tool.extent.width) / static_cast<float>(tool.extent.height));
    const LightListData& lights = scene.lights;
    const PathSettings checked = path_settings_checked(
        {.light_candidates = set["lights"] != 0 && !lights.lights.empty() ? std::max(count("light_candidates"), 1u) : 0, .furnace = set["furnace"] != 0});
    const uint32_t features = fast_possible(fast_features(fast, true), true, false, !scene.moving.objects.empty(), !scene.jobs.empty()) |
                              (checked.light_candidates > 0 ? kLampsInShader : 0) | (set["wet"] > 0 ? kWetInShader : 0);
    PathFrame frame = {
        .view = view_rays(view, proj, pose.position, tool.extent),
        .light = light_at(set["sun_azimuth"]),
        .options = {count("bounces"), count("seed") * 1000003u, tool.mistake, count("furnace")},
        .limits = {set["clamp"], static_cast<float>(features), 0, 0},
        .vertices = address(scene.vertices.words),
        .indices = address(scene.data.indices),
        .instances = address(scene.instances),
        .materials = address(scene.materials),
        .triangles = address(scene.compact.triangles),
        .first_triangles = address(scene.compact.first),
        .lights = {address(lights.lights), address(lights.table), address(lights.first), static_cast<uint32_t>(lights.lights.size()), checked.light_candidates, 0, 0},
    };
    const RainMap rain_map = rain_map_build(scene.data);
    frame.rain = rain_data(rain_map, address(rain_map.squares), 0, set["time"], tool.mistake, set["wet"]);

    // In two halves, see lasting_error.
    Light right_half[2];
    if (frame.options.w != 0) {
        for (Light& half : right_half) half.known(size_t{tool.extent.width} * tool.extent.height, glm::dvec3(set["sky"]));
    } else {
        for (uint32_t i = 0; i < std::max(whole("--reference"), 2u); ++i) tool.trace(frame, i, right_half[i % 2]);
    }
    Light right = right_half[0];
    right.add(right_half[1]);

    // Each run begins with an empty cache and other random numbers: only
    // whole runs are independent of each other.
    const uint32_t runs = whole("--runs"), warm = static_cast<uint32_t>(std::max(option["--warm"], 0.0));
    const bool drifts = option["--drift"] != 0;
    const uint32_t compared = drifts ? 1 : whole("--frames");
    Light cached_half[2];
    std::vector<std::vector<glm::dvec3>> of_run;
    CacheFrame table;
    PathFrame f = frame;
    double most_filled = 0;
    for (uint32_t run = 0; run < runs; ++run) {
        Light mine;
        tool.empty_cache();
        PathLight before = frame.light;
        for (uint32_t i = 0; i < warm + compared; ++i) {
            float azimuth = set["sun_azimuth"];
            if (drifts) azimuth -= static_cast<float>(option["--drift"]) * static_cast<float>(warm + compared - 1 - i);
            else if (i < warm) azimuth -= static_cast<float>(option["--jump"]);
            f = frame;
            f.light = light_at(azimuth);
            f.limits.y = static_cast<float>(features | kReadCache);
            f.options.y = frame.options.y + 500000u + run * 10007u;
            tool.update(f, table, i == 0 ? 0.0f : cache_kept(before, f.light, tool.cache.frames), run * 10007u + i);
            before = f.light;
            most_filled = std::max(most_filled, static_cast<double>(tool.filled));
            if (i >= warm) tool.trace(f, i, mine);
        }
        of_run.push_back(mine.means());
        cached_half[run % 2].add(mine);
    }

    Light cached = cached_half[0];
    if (runs > 1) cached.add(cached_half[1]);

    const double pixels = static_cast<double>(right.sum.size()), updates = static_cast<double>(runs) * (warm + compared);
    if (right.paths > 0) std::printf("to the end: %u samples, %.3f rays per path, relative variance of one sample %.4f, %.0f ns per path\n", right.samples,
                static_cast<double>(right.rays) / static_cast<double>(right.paths), noise_of(right), right.seconds * 1e9 / static_cast<double>(right.paths));
    std::printf("with cache: %u samples, %.3f rays per path and %.3f for filling, relative variance %.4f, %.0f ns per path\n", cached.samples,
                static_cast<double>(cached.rays) / static_cast<double>(cached.paths), static_cast<double>(tool.fill_rays) / updates / pixels, noise_of(cached),
                cached.seconds * 1e9 / static_cast<double>(cached.paths));
    std::printf("cells: %.0f of %u in use at most, %llu samples refused, at most %u in one cell and frame\n", most_filled, tool.cache.cells,
        static_cast<unsigned long long>(tool.refused), tool.fullest);

    // Per tile: difference, and how sure it is. The runs' scatter tells that.
    constexpr uint32_t kTile = 32;
    double all_right = 0;
    for (size_t i = 0; i < right.sum.size(); ++i) all_right += luminance(right.mean(i));
    all_right /= pixels;
    struct Tile {
        uint32_t x = 0, y = 0;
        double right = 0, difference = 0, error = 0;
    };
    const auto tile_of = [&](uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1) {
        Tile t = {x0, y0};
        std::vector<double> by_run(runs);
        double variance = 0, n = 0;
        for (uint32_t y = y0; y < y1; ++y) {
            for (uint32_t x = x0; x < x1; ++x) {
                const size_t i = size_t{y} * tool.extent.width + x;
                const double m = luminance(right.mean(i)), s = right.samples;
                t.right += m;
                variance += std::max(right.squares[i] / s - m * m, 0.0) / s;
                for (uint32_t r = 0; r < runs; ++r) by_run[r] += luminance(of_run[r][i]);
                ++n;
            }
        }
        t.right /= n;
        double mean = 0, scatter = 0;
        for (double& b : by_run) mean += (b /= n) / runs;
        for (const double b : by_run) scatter += (b - mean) * (b - mean);
        t.difference = mean - t.right;
        t.error = std::sqrt(variance / (n * n) + scatter / std::max(runs - 1.0, 1.0) / runs);
        return t;
    };
    const Tile all = tile_of(0, 0, tool.extent.width, tool.extent.height);
    std::vector<Tile> tiles;
    for (uint32_t y = 0; y + kTile <= tool.extent.height; y += kTile) {
        for (uint32_t x = 0; x + kTile <= tool.extent.width; x += kTile) tiles.push_back(tile_of(x, y, x + kTile, y + kTile));
    }
    double leak = 0, squares = 0, lit = 0;
    Tile worst;
    double worst_share = 0;
    for (const Tile& t : tiles) {
        if (t.right < 0.01 * all_right) {
            leak = std::max(leak, 100 * (t.difference + t.right) / all_right);
            continue;
        }
        const double share = 100 * t.difference / t.right;
        squares += share * share;
        ++lit;
        if (std::abs(share) > std::abs(worst_share)) {
            worst_share = share;
            worst = t;
        }
    }
    const double all_share = 100 * all.difference / all.right;
    std::printf("light %.5f, with cache %+.2f %% (+- %.2f)\n", all.right, all_share, 100 * all.error / all.right);
    if (lit > 0) {
        std::printf("tiles: %.2f %% root mean square, worst %+.2f %% (+- %.2f) at %u, %u\n", std::sqrt(squares / lit), worst_share, 100 * worst.error / worst.right,
                    worst.x, worst.y);
    }
    if (runs > 1) {
        const Lasting lasting = lasting_error(tool.extent, {right_half[0].means(), right_half[1].means()}, {cached_half[0].means(), cached_half[1].means()});
        std::printf("blocks of 4x4 pixels: %.2f %% stays wrong (%.2f to %.2f)\n", 100 * lasting.share, 100 * lasting.low, 100 * lasting.high);
    }
    std::printf("dark tiles: %.0f, at most %.3f %% of the picture's mean light\n", static_cast<double>(tiles.size()) - lit, leak);

    if (!out.empty()) {
        CpuImage cells(tool.extent), stored(tool.extent);
        tool.dispatch(cs_show_cells, tool.extent, f, 1, nullptr, &cells);
        tool.dispatch(cs_show_cells, tool.extent, f, 2, nullptr, &stored);
        const float exposure = set["exposure"];
        const bool written = write(out + "_reference.png", tool.extent, exposure, [&](size_t i) { return glm::vec3(right.mean(i)); }) &&
                             write(out + "_cache.png", tool.extent, exposure, [&](size_t i) { return glm::vec3(cached.mean(i)); }) &&
                             write(out + "_cells.png", tool.extent, 0, [&](size_t i) { return glm::vec3(cells.pixels[i]); }) &&
                             write(out + "_light.png", tool.extent, exposure, [&](size_t i) { return glm::vec3(stored.pixels[i]); });
        if (!written) return 1;
    }
    const bool ok = std::abs(all_share) <= option["--most-all"] && std::abs(worst_share) <= option["--most-tile"] && leak <= option["--most-leak"] &&
                    CpuImage::faults == 0;
    std::printf("cache %s\n", ok ? "ok" : "WRONG");
    return ok ? 0 : 1;
}
