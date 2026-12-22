// Test tool: the real-time path tracer, its denoiser and the pass that puts
// the picture together (base/realtime_paths.h, base/denoiser.h), run on the
// CPU: the very same shaders, translated to C++ by slangc, in the same order
// and with images of the same precision. Only following a ray and reading a
// texture are done another way (raytrace.slang), and the G-buffer is made
// with rays instead of the rasterizer (draw_gbuffer.slang).
//   realtime_on_cpu <model.gltf> <x,y,z,yaw,pitch> [option value]...
//     --size WxH            of the picture
//     --set name=value      a setting of the model scene, as far as it has to do with this
//     --environment <file>  light from a photograph (.hdr)
//     --frames N            pictures to calculate; the last one counts
//     --path <rule>         the camera's movement, as for vkplay
//     --truth N             judge the last picture: N more are calculated of
//                           the same view and averaged without a filter
//     --truth-file <f.pfm>  keeps that average for the next time
//     --at-most E           fail if the last picture is further than E from it
//     --mean-within S       fail if its mean light is off by more than this share
//     --out <f.pfm|f.png>   writes the last picture
// With --set rt_sum=1 the picture is the mean of all frames, unfiltered.
// "Error" is the root mean square of stored 8-bit values after exposure
// (base/tests/picture_error.h).
#include "base/camera.h"
#include "base/camera_path.h"
#include "base/denoiser.h"
#include "base/image_io.h"
#include "base/motion.h"
#include "base/pfm.h"
#include "base/platform.h"
#include "base/realtime_paths.h"
#include "base/tests/picture_error.h"
#include "scenes/model/cpu/cpu_scene.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <thread>
#include <vector>

#define ENTRY(name) extern "C" void name(CpuGroups* groups, void* entry_parameters, void* globals)
ENTRY(cs_gbuffer);
ENTRY(cs_paths);
ENTRY(cs_compose);
ENTRY(cs_accumulate);
ENTRY(cs_repair);
ENTRY(cs_filter);
ENTRY(cs_sun);
#undef ENTRY
using Entry = void (*)(CpuGroups*, void*, void*);

namespace {

// Of the modules every shader here imports.
struct ImportedGlobals {
    void* unused[4];
    const CpuScene* scene;
};
struct GBufferImages {
    CpuImage *depth, *base_metal, *normal, *geometric_normal, *rough_occlusion;
};

// A picture's worth of 8x8 groups, rows of them to whichever thread is free.
void run(Entry entry, VkExtent2D extent, const std::function<void(const std::function<void(void*)>&)>& with_globals)
{
    std::atomic<uint32_t> next = 0;
    const auto work = [&] {
        with_globals([&](void* globals) {
            for (uint32_t row = next++; row * 8 < extent.height; row = next++) {
                CpuGroups groups = {{0, row, 0}, {(extent.width + 7) / 8, row + 1, 1}};
                entry(&groups, nullptr, globals);
            }
        });
    };
    std::vector<std::thread> threads;
    for (uint32_t i = 0; i < std::clamp(std::thread::hardware_concurrency(), 1u, 8u); ++i) threads.emplace_back(work);
    for (std::thread& t : threads) t.join();
}

struct Settings {
    RealtimeSettings paths;
    DenoiserSettings denoiser;
    bool denoise = true, add_up = false, jitter = false;
    uint32_t view = 0;
};

class Renderer {
public:
    Renderer(const Scene& scene, const EnvironmentData& environment, VkExtent2D extent, const PathLight& light)
        : extent_(extent), light_(light), cpu_scene_{scene.nodes.data(), scene.triangles.data(), scene.textures.data()}
    {
        scene_ = {
            .vertices = address(scene.data.vertices),
            .indices = address(scene.data.indices),
            .instances = address(scene.instances),
            .materials = address(scene.materials),
            .environment = {address(environment.texels), address(environment.rows), address(environment.columns), environment.size, environment.params},
        };
        const CpuImage half(extent, true), full(extent);
        hdr = half;
        diffuse_light = specular_light = half;
        sun_visibility = full;
        depth_ = base_metal_ = normal_ = geometric_normal_ = rough_occlusion_ = full;
        motion_ = half;
        sum = full;
        for (Memory& m : memory_) m.guide = m.diffuse = m.specular = m.spread = m.quick = rubbish(half);
        for (int i = 0; i < 2; ++i) diffuse_[i] = specular_[i] = rubbish(half);
        sun_out_ = full;
    }

    // The camera's next picture. since_cut: 0 = nothing of the past may be used.
    void draw(const CameraPose& pose, const CameraPose& before, uint32_t since_cut, const Settings& s)
    {
        draw_gbuffer(pose, before, since_cut, s);
        trace(since_cut, s);
        in_sum_ = s.add_up ? in_sum_ + 1 : 0;
        if (s.denoise && !s.add_up) {
            denoise(since_cut == 0 && s.paths.mistake != 66, s.denoiser);
            compose(diffuse_[newest_], specular_[newest_], light_.to_sun.w > 0 ? sun_out_ : sun_visibility, memory_[past_].diffuse, s);
        } else {
            compose(diffuse_light, specular_light, sun_visibility, diffuse_light, s);
        }
    }

    // The mean of many unfiltered pictures of what draw() has drawn last,
    // light limited by nothing and no mistakes made.
    std::vector<glm::dvec3> truth(Settings s, uint32_t count)
    {
        s.add_up = true;
        s.view = 0;
        s.paths.most_light = 0;
        s.paths.mistake = 0;
        s.paths.noise = NoisePattern::Independent;
        s.paths.seed = 77;
        const CpuImage emission = emission_;
        in_sum_ = 0;
        for (uint32_t i = 0; i < count; ++i) {
            hdr = emission;
            trace(i, s);
            ++in_sum_;
            compose(diffuse_light, specular_light, sun_visibility, diffuse_light, s);
        }
        std::vector<glm::dvec3> out;
        for (const glm::vec4& p : sum.pixels) out.push_back(glm::dvec3(p) / static_cast<double>(p.a));
        return out;
    }

    CpuImage hdr, diffuse_light, specular_light, sun_visibility, sum;
    uint32_t dropped = 0;

private:
    struct Memory {
        CpuImage guide, diffuse, specular, spread, quick;
    };
    static CpuImage rubbish(CpuImage image)      // must never be used
    {
        for (glm::vec4& p : image.pixels) p = glm::vec4(777);
        return image;
    }
    GBufferImages gbuffer() { return {&depth_, &base_metal_, &normal_, &geometric_normal_, &rough_occlusion_}; }

    void draw_gbuffer(const CameraPose& pose, const CameraPose& before, uint32_t frame, const Settings& s)
    {
        const float aspect = static_cast<float>(extent_.width) / static_cast<float>(extent_.height);
        const CameraState now = {camera_view(pose), camera_projection(pose.fov_y, aspect), pose.position};
        const CameraState then = {camera_view(before), camera_projection(before.fov_y, aspect), before.position};
        jitter_ = {};
        if (s.add_up) jitter_ = {halton(frame + 1, 2) - 0.5f, halton(frame + 1, 3) - 0.5f};
        else if (s.jitter) jitter_ = jitter_at(frame, 1.0f);
        view_ = view_rays(now.view, jittered_projection(now.proj, jitter_, extent_), now.position, extent_);
        const MotionCamera motion = motion_camera(now, then, extent_);
        PathFrame data = {.view = view_};
        data.vertices = scene_.vertices;
        data.indices = scene_.indices;
        data.instances = scene_.instances;
        data.materials = scene_.materials;
        const struct {
            const PathFrame* frame;
            const MotionCamera* motion;
        } push = {&data, &motion};
        run(cs_gbuffer, extent_, [&](const auto& go) {
            struct {
                const void* push;
                void* world;
                CpuImage *light, *depth, *base_metal, *normal, *geometric_normal, *rough_occlusion, *motion;
                GBufferImages unused;
                ImportedGlobals imported;
            } globals = {&push, nullptr, &hdr, &depth_, &base_metal_, &normal_, &geometric_normal_, &rough_occlusion_, &motion_,
                         gbuffer(), {{}, &cpu_scene_}};
            go(&globals);
        });
        hdr.store();
        motion_.store();
        emission_ = hdr;
    }

    void trace(uint32_t frame, const Settings& settings)
    {
        const RealtimeSettings s = realtime_settings_checked(settings.paths, extent_);
        frame_ = {
            .paths = {.view = view_, .light = light_, .options = {s.bounces, s.seed, s.mistake, 0}, .limits = {s.most_light, 0, 0, 0},
                      .vertices = scene_.vertices, .indices = scene_.indices, .instances = scene_.instances, .materials = scene_.materials,
                      .environment = scene_.environment},
            .options = {frame, static_cast<uint32_t>(s.noise), s.sky_ray ? 1u : 0u, s.light_rays},
        };
        std::atomic<uint32_t> dropped_now = 0;
        run(cs_paths, extent_, [&](const auto& go) {
            RealtimeFrame mine = frame_;
            uint32_t counters[2] = {};
            mine.paths.counters = reinterpret_cast<VkDeviceAddress>(counters);
            const struct {
                const RealtimeFrame* frame;
                uint32_t first_row, row_count;
            } push = {&mine, 0, extent_.height};
            struct {
                const void* push;
                void* world;
                CpuImage *diffuse, *specular, *sun;
                GBufferImages gbuffer;
                ImportedGlobals imported;
            } globals = {&push, nullptr, &diffuse_light, &specular_light, &sun_visibility, gbuffer(), {{}, &cpu_scene_}};
            go(&globals);
            dropped_now += counters[0];
        });
        dropped += dropped_now;
        diffuse_light.store();
        specular_light.store();
    }

    // As denoise() in base/denoiser.cpp.
    void denoise(bool reset, const DenoiserSettings& settings)
    {
        const DenoiserSettings s = denoiser_settings_checked(settings);
        Memory &past = memory_[past_], &now = memory_[1 - past_];
        const DenoiseFrame data = {
            .view = view_,
            .previous = fresh_ ? view_ : previous_view_,
            .moved = fresh_ ? glm::vec4(0) : glm::vec4(glm::vec3(view_.camera) - glm::vec3(previous_view_.camera), 0.0f),
            .jitter = {jitter_, previous_jitter_},
            .options = {!fresh_ && !reset ? 1u : 0u, s.most_frames, s.mistake, s.stages},
            .strength = {s.difference, s.old_light, light_.to_sun.w > 0 ? 1.0f : 0.0f, 0.0f},
        };
        const auto pass = [&](Entry entry, int32_t spacing, CpuImage& in_diffuse, CpuImage& in_specular, CpuImage& out_diffuse, CpuImage& out_specular) {
            const struct {
                const DenoiseFrame* frame;
                int32_t spacing;
                uint32_t unused;
            } push = {&data, spacing, 0};
            struct {
                const void* push;
                CpuImage *plane, *motion, *noisy[3], *in[5], *past[5], *out[5], *keep[2], *out_sun;
                GBufferImages gbuffer;
            } globals = {&push, &geometric_normal_, &motion_, {&diffuse_light, &specular_light, &sun_visibility},
                         {&now.guide, &in_diffuse, &in_specular, &now.spread, &now.quick},
                         {&past.guide, &past.diffuse, &past.specular, &past.spread, &past.quick},
                         {&now.guide, &out_diffuse, &out_specular, &now.spread, &now.quick}, {&now.diffuse, &now.specular}, &sun_out_, gbuffer()};
            run(entry, extent_, [&](const auto& go) { go(&globals); });
            for (CpuImage* image : {&now.guide, &out_diffuse, &out_specular, &now.spread, &now.quick, &now.diffuse, &now.specular}) image->store();
        };
        pass(cs_accumulate, 0, diffuse_[0], specular_[0], diffuse_[0], specular_[0]);
        pass(cs_repair, 0, diffuse_[0], specular_[0], diffuse_[1], specular_[1]);
        newest_ = 1;
        for (uint32_t i = 0; (s.stages & kFilterNeighbours) && i < s.passes; ++i, newest_ = 1 - newest_) {
            pass(cs_filter, 1 << i, diffuse_[newest_], specular_[newest_], diffuse_[1 - newest_], specular_[1 - newest_]);
        }
        if (light_.to_sun.w > 0) pass(cs_sun, 0, diffuse_[0], specular_[0], diffuse_[0], specular_[0]);
        past_ = 1 - past_;
        fresh_ = false;
        previous_view_ = view_;
        previous_jitter_ = jitter_;
    }

    void compose(CpuImage& diffuse, CpuImage& specular, CpuImage& sun, CpuImage& history, const Settings& s)
    {
        frame_.show = {s.view, in_sum_, 0, 0};
        const RealtimeFrame* push = &frame_;
        struct {
            const void* push;
            CpuImage *lit, *diffuse, *specular, *sun, *history, *sum;
            GBufferImages gbuffer;
            ImportedGlobals imported;
        } globals = {&push, &hdr, &diffuse, &specular, &sun, &history, &sum, gbuffer(), {{}, &cpu_scene_}};
        run(cs_compose, extent_, [&](const auto& go) { go(&globals); });
        hdr.store();
    }

    VkExtent2D extent_;
    PathLight light_;
    CpuScene cpu_scene_;
    PathScene scene_;
    CpuImage depth_, base_metal_, normal_, geometric_normal_, rough_occlusion_, motion_, emission_;
    ViewRays view_, previous_view_;
    glm::vec2 jitter_ = {}, previous_jitter_ = {};
    RealtimeFrame frame_;
    uint32_t in_sum_ = 0;
    Memory memory_[2];
    CpuImage diffuse_[2], specular_[2], sun_out_;
    uint32_t past_ = 0, newest_ = 0;
    bool fresh_ = true;
};

Picture exposed(const std::vector<glm::dvec3>& light, VkExtent2D extent, double exposure)
{
    Picture p = {extent.width, extent.height, light};
    for (glm::dvec3& c : p.pixels) c *= std::exp2(exposure);
    return p;
}

glm::dvec3 mean_of(const std::vector<glm::dvec3>& light)
{
    glm::dvec3 sum(0);
    for (const glm::dvec3& c : light) sum += c;
    return sum / static_cast<double>(light.size());
}

bool write(const std::string& file, const std::vector<glm::dvec3>& light, VkExtent2D extent, double exposure)
{
    if (file.ends_with(".pfm")) {
        FloatImage image = {extent.width, extent.height, {}};
        for (const glm::dvec3& c : light) image.rgb.insert(image.rgb.end(), {static_cast<float>(c.r), static_cast<float>(c.g), static_cast<float>(c.b)});
        return write_pfm(file, image);
    }
    std::vector<uint8_t> rgba;
    for (const glm::dvec3& c : light) {
        for (int i = 0; i < 3; ++i) rgba.push_back(static_cast<uint8_t>(stored(c[i] * std::exp2(exposure)) + 0.5));
        rgba.push_back(255);
    }
    return write_png(file, extent.width, extent.height, rgba.data());
}

int usage(const char* why)
{
    std::printf("%s\nusage: realtime_on_cpu <model.gltf> <x,y,z,yaw,pitch> [option value]... (see the top of realtime_on_cpu.cpp)\n", why);
    return 2;
}

}   // namespace

int main(int argc, char** argv)
{
    // The model scene's defaults.
    std::map<std::string, float> set = {
        {"sky", 1.0f}, {"sun_size", 0.0f}, {"sun_strength", 3.0f}, {"sun_azimuth", 47.49f}, {"sun_elevation", 36.39f}, {"exposure", 0.0f},
        {"seed", 0.0f}, {"break", 0.0f}, {"view", 0.0f}, {"jitter", 0.0f}, {"rt_sum", 0.0f}, {"denoise", 1.0f}};
    const RealtimeSettings p;
    const DenoiserSettings d;
    const auto as_float = [](uint32_t x) { return static_cast<float>(x); };
    set.insert({{"rt_bounces", as_float(p.bounces)}, {"rt_noise", static_cast<float>(p.noise)}, {"rt_sky_ray", p.sky_ray ? 1.0f : 0.0f}, {"rt_light_rays", as_float(p.light_rays)},
                {"rt_clamp", p.most_light}, {"denoise_steps", as_float(d.stages)}, {"denoise_frames", as_float(d.most_frames)}, {"denoise_passes", as_float(d.passes)},
                {"denoise_difference", d.difference}, {"denoise_old_light", d.old_light}});
    CameraPose start;
    if (argc < 3 || argc % 2 == 0 || !parse_camera_pose(argv[2], start)) return usage("no model or camera");
    VkExtent2D extent = {160, 90};
    CameraPath path;
    uint32_t frames = 1, truth_count = 0;
    double at_most = 0, mean_within = 0;
    std::string truth_file, out, environment_file;
    for (int i = 3; i < argc; i += 2) {
        const std::string option = argv[i], value = argv[i + 1];
        char name[32] = {}, end = 0;
        float number = 0;
        if (option == "--size") {
            if (std::sscanf(value.c_str(), "%ux%u%c", &extent.width, &extent.height, &end) != 2 || extent.width - 1 > 4095 || extent.height - 1 > 4095) return usage("bad size");
        } else if (option == "--set") {
            if (std::sscanf(value.c_str(), "%31[a-z_]=%f%c", name, &number, &end) != 2 || !set.contains(name) || !(std::abs(number) <= 1e6f)) return usage("bad setting");
            set[name] = number;
        } else if (option == "--path") {
            if (!parse_camera_path(value, path)) return usage("bad path");
        } else if (option == "--frames") frames = static_cast<uint32_t>(std::clamp(std::atoi(value.c_str()), 1, 100000));
        else if (option == "--truth") truth_count = static_cast<uint32_t>(std::clamp(std::atoi(value.c_str()), 1, 100000));
        else if (option == "--truth-file") truth_file = value;
        else if (option == "--at-most") at_most = std::atof(value.c_str());
        else if (option == "--mean-within") mean_within = std::atof(value.c_str());
        else if (option == "--out") out = value;
        else if (option == "--environment") environment_file = value;
        else return usage("unknown option");
    }
    static Scene scene;
    EnvironmentData environment;
    if (!load(argv[1], scene) || !(environment_file.empty() ? environment_build_sky(environment) : environment_read(environment_file, environment))) return 1;

    const auto count = [&](const char* name) { return static_cast<uint32_t>(std::max(set[name], 0.0f)); };
    const float azimuth = glm::radians(set["sun_azimuth"]), elevation = glm::radians(set["sun_elevation"]);
    const PathLight light = {.to_sun = {std::sin(azimuth) * std::cos(elevation), std::sin(elevation), std::cos(azimuth) * std::cos(elevation),
                                        std::tan(glm::radians(set["sun_size"]) * 0.5f)},
                             .sun_light = glm::vec4(glm::vec3(1.0f, 0.96f, 0.90f) * set["sun_strength"], set["sky"])};
    const Settings settings = {
        .paths = {.bounces = count("rt_bounces"), .noise = static_cast<NoisePattern>(count("rt_noise")), .sky_ray = set["rt_sky_ray"] != 0,
                  .light_rays = count("rt_light_rays"), .most_light = set["rt_clamp"], .seed = count("seed"), .mistake = count("break")},
        .denoiser = {.stages = count("denoise_steps"), .most_frames = count("denoise_frames"), .passes = count("denoise_passes"),
                     .difference = set["denoise_difference"], .old_light = set["denoise_old_light"], .mistake = count("break")},
        .denoise = set["denoise"] != 0,
        .add_up = set["rt_sum"] != 0,
        .jitter = set["jitter"] != 0,
        .view = count("view"),
    };

    static Renderer renderer(scene, environment, extent, light);
    CameraPose before = start;
    uint32_t since_cut = 0;
    for (uint32_t frame = 0; frame < frames; ++frame) {
        const CameraPose pose = camera_path_pose(path, start, frame);
        if (frame > 0 && camera_path_cuts(path, frame)) {
            since_cut = 0;
            before = pose;
        }
        renderer.draw(pose, before, since_cut++, settings);
        before = pose;
    }
    std::vector<glm::dvec3> picture;
    for (const glm::vec4& c : settings.add_up ? renderer.sum.pixels : renderer.hdr.pixels) picture.push_back(glm::dvec3(c) / static_cast<double>(c.a));
    const glm::dvec3 mean = mean_of(picture);
    std::printf("real-time paths on the CPU: %u frames, %u paths dropped, %u accesses outside a picture, mean light %.5f %.5f %.5f\n", frames,
                renderer.dropped, CpuImage::faults.load(), mean.r, mean.g, mean.b);
    if (renderer.dropped + CpuImage::faults > 0) return 1;
    if (!out.empty() && !write(out, picture, extent, set["exposure"])) return 1;
    if (truth_count == 0) return 0;

    std::vector<glm::dvec3> truth;
    if (FloatImage kept; !truth_file.empty() && std::filesystem::exists(truth_file)) {
        if (!read_pfm(truth_file, kept) || kept.width != extent.width || kept.height != extent.height) return 1;
        for (size_t i = 0; i < kept.rgb.size(); i += 3) truth.emplace_back(kept.rgb[i], kept.rgb[i + 1], kept.rgb[i + 2]);
    } else {
        truth = renderer.truth(settings, truth_count);
        if (!truth_file.empty() && !write(truth_file, truth, extent, 0)) return 1;
    }
    const glm::dvec3 true_mean = mean_of(truth);
    const PictureError error = picture_error(exposed(picture, extent, set["exposure"]), exposed(truth, extent, set["exposure"]), 16);
    const double off = (mean.r + mean.g + mean.b) / (true_mean.r + true_mean.g + true_mean.b) - 1;
    std::printf("error %.3f, worst tile %.3f, mean light off by %+.2f %%\n", error.rms, error.worst_tile, off * 100);
    const bool ok = (at_most == 0 || error.rms <= at_most) && (mean_within == 0 || std::abs(off) <= mean_within);
    std::printf("picture %s\n", ok ? "ok" : "WRONG");
    return ok ? 0 : 1;
}
