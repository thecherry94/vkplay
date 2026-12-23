// Test tool: the real-time path tracer, its denoiser and the pass that puts
// the picture together (base/realtime_paths.h, base/denoiser.h), run on the
// CPU: the very same shaders, translated to C++ by slangc, in the same order
// and with images of the same precision. Only following a ray and reading a
// texture are done another way (raytrace.slang), and the G-buffer is made
// with rays instead of the rasterizer (draw_gbuffer.slang).
//   realtime_on_cpu <model.gltf> <x,y,z,yaw,pitch> [option value]...
//     --size WxH            of the picture
//     --fov <degrees>       vertical field of view, 60 by default. With a sixth of the height of the
//                           real picture, 11 makes pixels as fine as there
//     --set name=value      a setting of the model scene, as far as it has to do with this.
//                           Things that move do so by 1/60 s per picture, unless
//                           time=<seconds> or animate=<how fast> says otherwise;
//                           from=<seconds>: the moment of the first picture
//     --environment <file>  light from a photograph (.hdr)
//     --exact 1             keeps the visible surfaces as they are; otherwise as the G-buffer's
//                           8-bit colours and roughness keep them
//     --frames N            pictures to calculate; the last one counts
//     --path <rule>         the camera's movement, as for vkplay
//     --paths N             paths per pixel instead of one, which no GPU has time for: tells how much of what
//                           is wrong with a picture is noise, that better paths could take away, and how
//                           much is left to the filter
//     --truth N             judge the last picture: N more are calculated of
//                           the same view and averaged without a filter
//     --truth-file <f.pfm>  keeps that average for the next time
//     --mirrored-mask <f.png> white where something that moves was seen in a
//                           mirror in any of the pictures; for check_trails
//     --at-most E           fail if the last picture is further than E from it
//     --mean-within S       fail if its mean light is off by more than this share
//     --out <f.pfm|f.png>   writes the last picture
//     --before <f.pfm|f.png>   and the one before it, to see what changes from one to the next
//     --noise N             how much noise is in the last N pictures: everything is calculated a second
//                           time with other random numbers, and only noise can differ. Three numbers in
//                           steps of 255, as in tools/films/films.py: of single pixels, how much a pixel
//                           changes from picture to picture, and the same of 8x8 pixels together (swim).
//                           It misses the noise of fog, steam and the light on raindrops, whose random
//                           numbers depend on the frame alone and are the same in both films
//     --swim-at-most S      fail if that last number is greater
//     --mean <f.pfm>        writes the mean of the noisy pictures, of both films: what is no noise in them
// With --set rt_sum=1 the picture is the mean of all frames, unfiltered and
// without fog; --truth knows no fog either.
// "Error" is the root mean square of stored 8-bit values after exposure
// (base/tests/picture_error.h).
#include "base/camera.h"
#include "base/camera_path.h"
#include "base/fast_paths.h"
#include "base/fog.h"
#include "base/image_io.h"
#include "base/light_list.h"
#include "base/motion.h"
#include "base/night_sky.h"
#include "base/pfm.h"
#include "base/platform.h"
#include "base/realtime_paths.h"
#include "base/tests/denoiser_on_cpu.h"
#include "base/tests/fog_on_cpu.h"
#include "base/tests/picture_error.h"
#include "base/tests/rain_on_cpu.h"
#include "base/tests/rings_on_cpu.h"
#include "base/tests/steam_on_cpu.h"
#include "scenes/model/cpu/cpu_scene.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

#define ENTRY(name) extern "C" void name(CpuGroups* groups, void* entry_parameters, void* globals)
ENTRY(cs_gbuffer);
ENTRY(cs_paths);
ENTRY(cs_mirrors);
ENTRY(cs_first_mirrors);
ENTRY(cs_shrink_mirrors);
ENTRY(cs_compose);
#undef ENTRY

namespace {

// Of the modules every shader here imports.
struct ImportedGlobals {
    void* unused[4];
    const CpuScene* scene;
};
struct Settings {
    RealtimeSettings paths;
    DenoiserSettings denoiser;
    FogSettings fog;
    SteamSettings steam;
    std::vector<Plume> plumes;
    float rain = 0;
    uint32_t rings = 0;         // 1: over the finished picture, 2: a matter of the surfaces, as in the reference
    bool streaks = true;
    bool denoise = true, add_up = false, jitter = false;
    uint32_t paths_per_pixel = 1;
    bool exact = false;         // surfaces as they are, not as the G-buffer's formats keep them
    uint32_t view = 0;
    bool split = false;         // TRIAL
    float split_frames = 4;
    int split_passes = 4;
    float split_bright = 1e9f;
    bool split_together = false, split_trend = false;
};

class Renderer {
public:
    Renderer(Scene& scene, const LightListData& lights, const LightRegionsRef* regions, const EnvironmentData& environment, VkExtent2D extent, const PathLight& light)
        : extent_(extent), light_(light), gbuffer_(extent), denoiser_(extent), objects_(scene), fog_(extent, &cpu_scene_), steam_(&cpu_scene_), rain_(rain_map_build(scene.data), &cpu_scene_)
    {
        scene_ = {
            .vertices = address(scene.vertices.words),
            .indices = address(scene.data.indices),
            .instances = address(scene.instances),
            .materials = address(scene.materials),
            .environment = {address(environment.texels), address(environment.rows), address(environment.columns), environment.size, environment.params},
            .triangles = address(scene.compact.triangles),
            .first_triangles = address(scene.compact.first),
            .lights = {address(lights.lights), address(lights.table), address(lights.first), static_cast<uint32_t>(lights.lights.size()), 0,
                       reinterpret_cast<VkDeviceAddress>(regions), regions ? 1u : 0u},
        };
        const CpuImage half(extent, CpuFormat::Half), full(extent);
        hdr = half;
        diffuse_light = specular_light = lost_diffuse = lost_specular = half;
        for (CpuImage& image : lost_mean_) image = full;
        mirror_place = mirror_normals = mirror_color = mirror_direct = past_mirror_place = past_mirror_normals = mirror_came = half;
        mirror_levels_ = CpuImage({extent.width + (extent.width + 1) / 2, extent.height + 6}, CpuFormat::Half);
        sun_visibility = full;
        sum = full;
    }

    // The camera's next picture, with things where `move` has put them.
    // since_cut: 0 = nothing of the past may be used.
    void draw(const CameraPose& pose, const CameraPose& before, uint32_t since_cut, double clock, const Settings& s)
    {
        const bool after = s.rings == 1 && s.paths.mirrors && !s.add_up && s.view == 0;     // as in ModelScene::rings_after
        const RainData rings = s.rings != 0 ? rain_.data(s.rain, clock, s.paths.mistake) : RainData{};
        scene_.rain = after ? RainData{} : rings;
        last_ = {pose, before, since_cut, rings, after};
        cpu_scene_ = {objects_.nodes.data(), objects_.triangles.data(), objects_.textures.data()};
        if (objects_.moving.version != version_) in_sum_ = 0;
        version_ = objects_.moving.version;
        draw_gbuffer(pose, before, since_cut, s);
        std::swap(mirror_place, past_mirror_place);
        std::swap(mirror_normals, past_mirror_normals);
        trace_all(since_cut, s);
        in_sum_ = s.add_up ? in_sum_ + 1 : 0;
        if (s.split && s.denoise && !s.add_up) {
            for (size_t i = 0; i < diffuse_light.pixels.size(); ++i) {
                diffuse_light.pixels[i] += glm::vec4(glm::vec3(lost_diffuse.pixels[i]), 0);
                specular_light.pixels[i] += glm::vec4(glm::vec3(lost_specular.pixels[i]), 0);
            }
        }
        if (s.denoise && !s.add_up) {
            const CpuDenoiser::Result r = denoiser_.denoise({.gbuffer = &gbuffer_, .diffuse = &diffuse_light, .specular = &specular_light,
                                                             .sun = &sun_visibility,
                                                             .now = {.frame = drawn_++, .view = view_, .jitter = jitter_, .mirrors = s.paths.mirrors,
                                                                     .sun_radius = light_.to_sun.w, .reset = since_cut == 0 && s.paths.mistake != 66},
                                                             .things_move = moves(),
                                                             .mirror_place = s.paths.mirrors ? &mirror_place : nullptr, .mirror_normals = &mirror_normals,
                                                             .past_mirror_place = &past_mirror_place, .past_mirror_normals = &past_mirror_normals,
                                                             .mirror_came = &mirror_came}, s.denoiser);
            if (s.split) {
                for (int k = 0; k < 2; ++k) {
                    const std::vector<glm::vec3> gone = share_taken(since_cut, s.split_frames, s.split_passes, s.split_bright, s.split_together, s.split_trend, k);
                    CpuImage& light = k ? *r.specular : *r.diffuse;
                    for (size_t i = 0; i < gone.size(); ++i) {
                        if (k == 0 || mirror_place.pixels[i].w <= 0) light.pixels[i] = glm::vec4(glm::vec3(light.pixels[i]) * (1.0f - gone[i]), light.pixels[i].a);
                    }
                }
            }
            // View 17 shows a distance, which the filter's picture does not have (as in realtime_compose).
            compose(*r.diffuse, s.view == 17 ? specular_light : *r.specular, *r.sun, *r.history, s);
        } else {
            compose(diffuse_light, specular_light, sun_visibility, diffuse_light, s);
        }
        if (s.add_up || s.view != 0) return;
        const bool foggy = s.fog.density > 0;
        if (foggy) fog_.draw(gbuffer_, hdr, scene_, view_, light_, since_cut, s.fog);
        steam_.draw(gbuffer_, hdr, foggy ? fog_.light() : nullptr, scene_, view_, light_, since_cut, clock, s.plumes, s.steam, s.fog);
        if (after) ring_tiles = cpu_rings_draw(gbuffer_, hdr, mirror_place, view_, view_, rain_.data(s.rain, clock, s.paths.mistake));
        if (s.streaks) rain_.draw(gbuffer_, hdr, scene_, view_, light_, s.fog.lamps, rain_.data(s.rain, clock, s.paths.mistake));
    }

    // The mean of many unfiltered pictures of what draw() has drawn last,
    // light limited by nothing and no mistakes made.
    std::vector<glm::dvec3> truth(Settings s, uint32_t count)
    {
        if (last_.rings_missing && last_.rings.amount > 0) {        // the water was drawn level
            // With the settings of draw(): the same point of every pixel.
            scene_.rain = last_.rings;
            draw_gbuffer(last_.pose, last_.before, last_.since_cut, s);
        }
        s.add_up = true;
        s.view = 0;
        s.paths.most_light = 0;
        s.paths.mistake = 0;
        s.paths.mirrors = false;
        s.paths.features = 0;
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

    CpuDenoiser::Kept kept() { return denoiser_.kept(); }
    const Renderer* perfect = nullptr;      // TRIAL: knows the share
    bool split_talk = false;
    bool split_robust = false;
    int split_follow = -1;                  // TRIAL: this many more passes for the way of a shadow
    glm::vec3 normal_at(size_t i) const
    {
        const glm::vec2 f = glm::vec2(gbuffer_.geometric_normal.pixels[i]);
        glm::vec3 n(f.x, f.y, 1 - std::abs(f.x) - std::abs(f.y));
        const float t = std::max(-n.z, 0.0f);
        n.x += n.x >= 0 ? -t : t, n.y += n.y >= 0 ? -t : t;
        return glm::normalize(n);
    }
    const CpuGBuffer& gbuffer() const { return gbuffer_; }
    glm::vec3 point(int x, int y, float depth) const    // relative to the camera; depth 0: none
    {
        const glm::vec2 at = (glm::vec2(x, y) + 0.5f) * 2.0f / glm::vec2(view_.size) - 1.0f;
        return (glm::vec3(view_.forward) + at.x * glm::vec3(view_.right) + at.y * glm::vec3(view_.down)) * (0.1f / depth);
    }
    CpuImage hdr, diffuse_light, specular_light, sun_visibility, sum, lost_diffuse, lost_specular;
    CpuImage mirror_place, mirror_normals, mirror_color, mirror_direct, past_mirror_place, past_mirror_normals, mirror_came;
    std::atomic<uint32_t> dropped = 0, cut_off = 0;
    std::atomic<uint64_t> rays = 0;     // but for those of the G-buffer
    uint32_t ring_tiles = 0;            // of 8 x 8 pixels in the last picture

private:
    bool moves() const { return !objects_.moving.objects.empty(); }
    WaysRef ways() const
    {
        if (!moves()) return {};
        const uint32_t first = objects_.moving.first_instance;
        return {address(objects_.moving.movement), address(objects_.ways), address(objects_.first_way), first,
                objects_.jobs.empty() ? UINT32_MAX : first + objects_.moving.first_deformed};
    }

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
        data.options.z = s.paths.mistake;
        data.rain = scene_.rain;
        cpu_dispatch(cs_gbuffer, extent_, [&](const auto& go) {
            PathFrame mine = data;
            uint32_t counters[2] = {};
            mine.counters = reinterpret_cast<VkDeviceAddress>(counters);
            const struct {
                const PathFrame* frame;
                const MotionCamera* motion;
                WaysRef ways;
            } push = {&mine, &motion, ways()};
            struct {
                const void* push;
                void* world;
                CpuImage *light, *depth, *base_metal, *normal, *geometric_normal, *rough_occlusion, *motion, *moved;
                CpuGBufferImages unused;
                ImportedGlobals imported;
            } globals = {&push, nullptr, &hdr, &gbuffer_.depth, &gbuffer_.base_metal, &gbuffer_.normal,
                         &gbuffer_.geometric_normal, &gbuffer_.rough_occlusion, &gbuffer_.motion, &gbuffer_.moved,
                         CpuGBufferImages(gbuffer_), {{}, &cpu_scene_}};
            go(&globals);
            cut_off += counters[1];
        });
        hdr.store();
        gbuffer_.motion.store();
        gbuffer_.moved.store();
        if (!s.exact) {
            for (CpuImage* image : {&gbuffer_.base_metal, &gbuffer_.normal, &gbuffer_.geometric_normal, &gbuffer_.rough_occlusion}) image->store();
        }
        emission_ = hdr;
    }

    // The mean light of paths_per_pixel paths; all else is the last one's.
    void trace_all(uint32_t frame, Settings s)
    {
        std::vector<glm::vec4> sums[4];
        for (uint32_t i = 0; i < s.paths_per_pixel; ++i, s.paths.seed += 0x10001) {
            trace(frame, s);
            if (s.paths_per_pixel == 1) return;
            const CpuImage* const images[4] = {&diffuse_light, &specular_light, &lost_diffuse, &lost_specular};
            for (int k = 0; k < 4; ++k) {
                sums[k].resize(images[k]->pixels.size());
                for (size_t j = 0; j < sums[k].size(); ++j) sums[k][j] += images[k]->pixels[j];
            }
        }
        CpuImage* const images[4] = {&diffuse_light, &specular_light, &lost_diffuse, &lost_specular};
        for (int k = 0; k < 4; ++k) {
            for (size_t j = 0; j < sums[k].size(); ++j) {
                images[k]->pixels[j] = glm::vec4(glm::vec3(sums[k][j]) / static_cast<float>(s.paths_per_pixel), images[k]->pixels[j].a);
            }
            images[k]->store();
        }
    }

    void trace(uint32_t frame, const Settings& settings)
    {
        RealtimeSettings s = settings.paths;
        if (scene_.lights.count == 0) s.light_candidates = s.later_candidates = 0;
        s = realtime_settings_checked(s, extent_);
        if (s.light_candidates + s.later_candidates > 0) s.features |= kLampsInShader;
        if (s.mirrors && moves()) s.features |= kMirrorsMove;
        frame_ = {
            .paths = {.view = view_, .light = light_, .options = {s.bounces, s.seed, s.mistake, 0}, .limits = {s.most_light, static_cast<float>(s.features), static_cast<float>(s.mirror_blur), s.mirrors ? 1.0f : 0.0f},
                      .vertices = scene_.vertices, .indices = scene_.indices, .instances = scene_.instances, .materials = scene_.materials,
                      .environment = scene_.environment, .triangles = scene_.triangles, .first_triangles = scene_.first_triangles,
                      .lights = scene_.lights, .rain = scene_.rain},
            .options = {frame, s.sky_ray ? 1u : 0u, s.later_sky_rays ? 1u : 0u, s.later_candidates},
            .ways = ways(),
        };
        frame_.paths.lights.candidates = s.light_candidates;
        for (const CpuEntry entry : {cs_paths, cs_mirrors}) cpu_dispatch(entry, extent_, [&](const auto& go) {
            RealtimeFrame mine = frame_;
            uint32_t counters[2] = {}, my_rays = 0;
            CpuScene my_scene = cpu_scene_;
            my_scene.rays = &my_rays;
            mine.paths.counters = reinterpret_cast<VkDeviceAddress>(counters);
            const struct {
                const RealtimeFrame* frame;
                uint32_t first_row, row_count;
            } push = {&mine, 0, extent_.height};
            struct {
                const void* push;
                void* world;
                CpuImage *diffuse, *specular, *sun, *mirror_place, *mirror_normals, *mirror_color, *mirror_direct, *mirror_came, *lost_diffuse, *lost_specular;
                uint32_t pipeline_features;    // only GPUs look at it
                CpuGBufferImages gbuffer;
                ImportedGlobals imported;
            } globals = {&push, nullptr, &diffuse_light, &specular_light, &sun_visibility, &mirror_place, &mirror_normals, &mirror_color, &mirror_direct, &mirror_came, &lost_diffuse, &lost_specular,
                         0, CpuGBufferImages(gbuffer_), {{}, &my_scene}};
            go(&globals);
            rays += my_rays;
            dropped += counters[0];
            cut_off += counters[1];
        });
        for (CpuImage* image : {&diffuse_light, &specular_light, &mirror_place, &mirror_normals, &mirror_color, &mirror_direct, &mirror_came}) image->store();
    }

    void compose(CpuImage& diffuse, CpuImage& specular, CpuImage& sun, CpuImage& history, const Settings& s)
    {
        frame_.show = {s.view, in_sum_, 0, 0};
        struct {
            const RealtimeFrame* frame;
            uint32_t level;
        } push = {&frame_, 0};
        struct {
            const void* push;
            CpuImage *lit, *diffuse, *specular, *sun, *history, *sum, *mirror_place, *mirror_color, *mirror_direct, *levels, *levels_read;
            void* sampler;
            CpuGBufferImages gbuffer;
            ImportedGlobals imported;
        } globals = {&push, &hdr, &diffuse, &specular, &sun, &history, &sum, &mirror_place, &mirror_color, &mirror_direct, &mirror_levels_, &mirror_levels_, nullptr,
                     CpuGBufferImages(gbuffer_), {{}, &cpu_scene_}};
        for (; push.level < 6; ++push.level) {
            const auto shader = push.level == 0 ? cs_first_mirrors : cs_shrink_mirrors;
            cpu_dispatch(shader, {(extent_.width >> push.level) + 1, (extent_.height >> push.level) + 1}, [&](const auto& go) { go(&globals); });
            mirror_levels_.store();
        }
        cpu_dispatch(cs_compose, extent_, [&](const auto& go) { go(&globals); });
        hdr.store();
    }

    VkExtent2D extent_;
    PathLight light_;
    struct {
        CameraPose pose, before;
        uint32_t since_cut;
        RainData rings;
        bool rings_missing;
    } last_ = {};               // what draw() was asked for
    // TRIAL: what moving things take away, over few frames and a wide area.
    // The share of it, that is: both sums hold the same paths, so that one bright
    // one does not make the difference. bright: how many times brighter than the
    // mean a path may be and still count in full.
    std::vector<glm::vec3> share_taken(uint32_t since_cut, float frames, int passes, float bright, bool together, bool trend, int s)
    {
        // `diffuse_light` and `specular_light` hold what would arrive, by now.
        if (s == 0 && split_talk) {      // on the smooth wall: how good is one frame?
            double n = 0, some = 0, sum = 0, square = 0, lost_sum = 0, lost_square = 0, cross = 0;
            for (int y = 8; y < 40; ++y) {
                for (int x = 28; x < 92; ++x) {
                    const size_t i = size_t(y) * extent_.width + size_t(x);
                    const double a = diffuse_light.pixels[i].g, b = lost_diffuse.pixels[i].g;
                    ++n, some += a > 0, sum += a, square += a * a, lost_sum += b, lost_square += b * b, cross += a * b;
                }
            }
            std::vector<glm::vec3> ways;
            double moved = 0, not_moved = 0;
            for (int y = 8; y < 40; ++y) {
                for (int x = 28; x < 92; ++x) {
                    const size_t i = size_t(y) * extent_.width + size_t(x);
                    const float cx = lost_diffuse.pixels[i].a, cy = lost_specular.pixels[i].a, b = lost_diffuse.pixels[i].g;
                    if (b > 0) ((cx != 0 || cy != 0) ? moved : not_moved) += b;
                    if (b > 0 && (cx != 0 || cy != 0)) ways.push_back({cx, cy, b});
                }
            }
            std::sort(ways.begin(), ways.end(), [](glm::vec3 a, glm::vec3 b) { return a.x < b.x; });
            if (!ways.empty()) {
                std::printf("ways across, per tenth of the rays:");
                for (size_t k = 0; k < 10; ++k) std::printf(" %.1f", ways[(2 * k + 1) * ways.size() / 20].x);
                glm::vec3 mean(0);
                for (const glm::vec3& v : ways) mean += glm::vec3(v.x, v.y, 1) * glm::vec3(v.z);
                std::printf("; mean %.2f %.2f; %.0f %% of the lost light has a way\n", mean.x / mean.z, mean.y / mean.z, 100 * moved / (moved + not_moved));
            }
            const double share = lost_sum / sum, scatter = (lost_square - 2 * share * cross + share * share * square) / (sum * sum);
            std::printf("wall: %.0f %% bring light, spread %.1f times the mean, %.3f taken away, uncertain by %.4f in %.0f pixels: as good as %.0f yes or no\n", 100 * some / n,
                        std::sqrt(square * n / (sum * sum) - 1), share, std::sqrt(scatter), n, share * (1 - share) / scatter);
        }
        CpuImage gone(extent_), all(extent_);
        const CpuDenoiser::Kept k = denoiser_.kept();
        const auto level = [](glm::vec4 c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; };
        for (size_t i = 0; i < gone.pixels.size(); ++i) {
            for (int part = 0; part < 2; ++part) {
                if (!together && part != s) continue;
                const glm::vec4 lost = part ? lost_specular.pixels[i] : lost_diffuse.pixels[i], would = part ? specular_light.pixels[i] : diffuse_light.pixels[i];
                const float usual = part ? k.quick->pixels[i].w : k.spread->pixels[i].w, now = level(would);
                const float w = now > 0 ? std::min(1.0f, bright * std::max(usual, 1e-4f) / now) : 0;
                gone.pixels[i] += w * lost;
                all.pixels[i] += w * would;
            }
        }
        if (perfect && perfect->lost_diffuse.pixels.size() == gone.pixels.size()) {
            for (size_t i = 0; i < gone.pixels.size(); ++i) {
                gone.pixels[i] = s ? perfect->lost_specular.pixels[i] : perfect->lost_diffuse.pixels[i];
                all.pixels[i] = gone.pixels[i] + (s ? perfect->specular_light.pixels[i] : perfect->diffuse_light.pixels[i]);
            }
            CpuImage unused[2] = {gone, gone};
            const std::vector<glm::vec3> a = taken_away(gone, unused, 0, 1, 1, false), b = taken_away(all, unused, 0, 1, 1, false);
            std::vector<glm::vec3> share(a.size());
            for (size_t i = 0; i < a.size(); ++i) share[i] = glm::clamp(a[i] / glm::max(b[i], 1e-6f), 0.0f, 1.0f);
            return share;
        }
        if (split_follow >= 0) {
            // The memory goes with the shadow: each blocked ray knows how far its shadow has come.
            CpuImage way(extent_), unused[2] = {way, way};
            for (size_t i = 0; i < way.pixels.size(); ++i) {
                float w = level(gone.pixels[i]) * (lost_diffuse.pixels[i].a != 0 || lost_specular.pixels[i].a != 0 ? 1.0f : 0.0f);
                if (split_robust) {     // few bright rays and few long ways must not decide for all
                    const float usual = k.spread->pixels[i].w + k.quick->pixels[i].w, way_length = glm::length(glm::vec2(lost_diffuse.pixels[i].a, lost_specular.pixels[i].a));
                    w = std::min(w, usual) / (1 + way_length);
                }
                way.pixels[i] = {w * lost_diffuse.pixels[i].a, w * lost_specular.pixels[i].a, w, 0};
            }
            const int w = int(extent_.width), h = int(extent_.height);
            const std::vector<glm::vec3> a = taken_away(gone, unused, 0, 1, passes, false), b = taken_away(all, unused, 0, 1, passes, false),
                                         m = taken_away(way, unused, 0, 1, passes + split_follow, false);
            CpuImage old[2] = {lost_mean_[4 * s], lost_mean_[4 * s + 2]};
            std::vector<glm::vec3> share(a.size());
            for (size_t i = 0; i < a.size(); ++i) {
                glm::vec4 then[2] = {glm::vec4(a[i], 0), glm::vec4(b[i], 0)};
                if (since_cut > 0 && gbuffer_.depth.pixels[i].r > 0) {
                    const glm::vec2 come = m[i].z > 0 ? glm::vec2(m[i]) / m[i].z : glm::vec2(0);
                    const float x = std::clamp(float(int(i) % w) + come.x, 0.0f, float(w - 1)), y = std::clamp(float(int(i) / w) + come.y, 0.0f, float(h - 1));
                    const int x0 = int(x), y0 = int(y);
                    const glm::vec3 p = point(int(i) % w, int(i) / w, gbuffer_.depth.pixels[i].r), n = normal_at(i);
                    glm::vec4 sum[2] = {};
                    float total = 0;
                    for (int c = 0; c < 4; ++c) {
                        const int px = std::min(x0 + (c & 1), w - 1), py = std::min(y0 + (c >> 1), h - 1);
                        const size_t at = size_t(py) * size_t(w) + size_t(px);
                        if (gbuffer_.depth.pixels[at].r <= 0) continue;
                        if (std::abs(glm::dot(n, point(px, py, gbuffer_.depth.pixels[at].r) - p)) > 0.02f * glm::length(p) || glm::dot(n, normal_at(at)) < 0.9f) continue;
                        const float q = ((c & 1) ? x - float(x0) : 1 - x + float(x0)) * ((c >> 1) ? y - float(y0) : 1 - y + float(y0));
                        for (int k = 0; k < 2; ++k) sum[k] += q * old[k].pixels[at];
                        total += q;
                    }
                    if (total < 0.05f) {        // its place is hidden: what was here
                        for (int k = 0; k < 2; ++k) sum[k] = old[k].pixels[i];
                        total = 1;
                    }
                    const float part = 1 / std::min(float(since_cut) + 1, frames);
                    for (int k = 0; k < 2; ++k) then[k] = glm::mix(sum[k] / total, then[k], part);
                }
                lost_mean_[4 * s].pixels[i] = then[0], lost_mean_[4 * s + 2].pixels[i] = then[1];
                share[i] = glm::clamp(glm::vec3(then[0]) / glm::max(glm::vec3(then[1]), 1e-6f), 0.0f, 1.0f);
            }
            return share;
        }
        const std::vector<glm::vec3> a = taken_away(gone, &lost_mean_[4 * s], since_cut, frames, passes, trend), b = taken_away(all, &lost_mean_[4 * s + 2], since_cut, frames, passes, trend);
        std::vector<glm::vec3> share(a.size());
        for (size_t i = 0; i < a.size(); ++i) share[i] = glm::clamp(a[i] / glm::max(b[i], 1e-6f), 0.0f, 1.0f);
        return share;
    }
    // trend: 0 a plain mean; 1: with a mean of the mean, carried on in a straight line.
    std::vector<glm::vec3> taken_away(const CpuImage& now, CpuImage* means, uint32_t since_cut, float frames, int passes, bool trend)
    {
        CpuImage &mean = means[0], &second = means[1];
        std::vector<glm::vec3> light(now.pixels.size()), points(light.size()), normals(light.size());
        const int w = int(extent_.width), h = int(extent_.height);
        for (size_t i = 0; i < light.size(); ++i) {
            mean.pixels[i] = since_cut == 0 ? now.pixels[i] : glm::mix(mean.pixels[i], now.pixels[i], 1 / std::min(float(since_cut) + 1, frames));
            light[i] = glm::vec3(mean.pixels[i]);
            if (trend) {
                second.pixels[i] = since_cut == 0 ? mean.pixels[i] : glm::mix(second.pixels[i], mean.pixels[i], 1 / std::min(float(since_cut) + 1, frames));
                light[i] = 2.0f * light[i] - glm::vec3(second.pixels[i]);
            }
            const float depth = gbuffer_.depth.pixels[i].r;
            points[i] = depth > 0 ? point(int(i) % w, int(i) / w, depth) : glm::vec3(0);
            const glm::vec2 f = glm::vec2(gbuffer_.geometric_normal.pixels[i]);
            glm::vec3 n(f.x, f.y, 1 - std::abs(f.x) - std::abs(f.y));
            const float t = std::max(-n.z, 0.0f);
            n.x += n.x >= 0 ? -t : t, n.y += n.y >= 0 ? -t : t;
            normals[i] = glm::normalize(n);
        }
        for (int pass = 0; pass < passes; ++pass) {
            std::vector<glm::vec3> next = light;
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    const size_t i = size_t(y) * size_t(w) + size_t(x);
                    if (gbuffer_.depth.pixels[i].r <= 0) continue;
                    glm::vec3 sum(0);
                    float total = 0;
                    for (int k = 0; k < 9; ++k) {
                        const int px = x + (k % 3 - 1) * (1 << pass), py = y + (k / 3 - 1) * (1 << pass);
                        if (px < 0 || py < 0 || px >= w || py >= h) continue;
                        const size_t at = size_t(py) * size_t(w) + size_t(px);
                        if (gbuffer_.depth.pixels[at].r <= 0) continue;
                        const float off = std::abs(glm::dot(normals[i], points[at] - points[i])) / (0.01f * glm::length(points[i]));
                        const float like = std::exp(-off - 20 * (1 - glm::clamp(glm::dot(normals[i], normals[at]), 0.0f, 1.0f))) * float(k == 4 ? 4 : k % 2 ? 2 : 1);
                        sum += like * light[at];
                        total += like;
                    }
                    next[i] = sum / total;
                }
            }
            light = std::move(next);
        }
        return light;
    }
    CpuImage lost_mean_[8];
    CpuImage mirror_levels_;
    CpuGBuffer gbuffer_;
    CpuDenoiser denoiser_;
    uint64_t drawn_ = 0;
    const Scene& objects_;      // shared by renderers, so none of them moves anything
    CpuScene cpu_scene_ = {};   // draw() renews it; the fog keeps its address
    CpuFog fog_;
    CpuSteam steam_;
    CpuRain rain_;
    PathScene scene_;
    CpuImage emission_;
    ViewRays view_;
    glm::vec2 jitter_ = {};
    RealtimeFrame frame_;
    uint32_t in_sum_ = 0;
    uint32_t version_ = 0;      // of the scene, when it was drawn last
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

// What the renderer shows now.
std::vector<glm::dvec3> light_of(const Renderer& renderer, const Settings& settings)
{
    std::vector<glm::dvec3> light;
    for (const glm::vec4& c : settings.add_up ? renderer.sum.pixels : renderer.hdr.pixels) light.push_back(glm::dvec3(c) / static_cast<double>(c.a));
    return light;
}

// Noise of a film, from the same film with other random numbers.
class Noise {
public:
    void add(const Renderer& a, const Renderer& b, VkExtent2D extent, double exposure, bool counts)
    {
        const auto as_stored = [&](const Renderer& r, size_t i, int c) {
            return stored(static_cast<double>(r.hdr.pixels[i][c]) * std::exp2(exposure));
        };
        if (counts) {
            mean.width = extent.width, mean.height = extent.height;
            mean.rgb.resize(size_t{3} * extent.width * extent.height);
            for (size_t i = 0; i < mean.rgb.size(); ++i) {
                mean.rgb[i] += (0.5f * (a.hdr.pixels[i / 3][static_cast<int>(i % 3)] + b.hdr.pixels[i / 3][static_cast<int>(i % 3)]) - mean.rgb[i]) / float(pictures + 1);
            }
        }
        const uint32_t across = extent.width / 8, down = extent.height / 8;
        std::vector<glm::dvec3> now(size_t{extent.width} * extent.height), blocks(size_t{across} * down, glm::dvec3(0));
        for (size_t i = 0; i < now.size(); ++i) {
            for (int c = 0; c < 3; ++c) now[i][c] = as_stored(a, i, c) - as_stored(b, i, c);
            const size_t x = i % extent.width / 8, y = i / extent.width / 8;
            if (x < across && y < down) blocks[y * across + x] += now[i] / 64.0;
        }
        if (counts) {
            // Two films differ by the noise of both: twice the variance.
            pixels += mean_square(now) / 2;
            if (!before_.empty()) {
                flicker += mean_square(difference(now, before_)) / 2;
                swim += mean_square(difference(blocks, blocks_before_)) / 2;
                const std::vector<glm::dvec3> change = difference(blocks, blocks_before_);
                map.resize(change.size());
                for (size_t i = 0; i < change.size(); ++i) map[i] += glm::dot(change[i], change[i]) / 6;
                ++changes;
            }
            ++pictures;
        }
        before_ = std::move(now);
        blocks_before_ = std::move(blocks);
    }
    double pixels = 0, flicker = 0, swim = 0;   // sums of variances
    int pictures = 0, changes = 0;
    FloatImage mean;                            // of all pictures, linear light
    std::vector<double> map;                    // swim of each block

private:
    static double mean_square(const std::vector<glm::dvec3>& v)
    {
        double sum = 0;
        for (const glm::dvec3& x : v) sum += glm::dot(x, x) / 3;
        return sum / static_cast<double>(v.size());
    }
    static std::vector<glm::dvec3> difference(std::vector<glm::dvec3> a, const std::vector<glm::dvec3>& b)
    {
        for (size_t i = 0; i < a.size(); ++i) a[i] -= b[i];
        return a;
    }
    std::vector<glm::dvec3> before_, blocks_before_;
};

// TRIAL: a perfect detector of changes. `still` draws every frame with many
// paths, and always with the same random numbers: what differs from the frame
// before is change, and not noise.
class Changes {
public:
    // How bright the light is around each pixel (3 x 3), diffuse and specular.
    static std::vector<glm::vec2> around(const Renderer& r, VkExtent2D e)
    {
        std::vector<glm::vec2> out(size_t{e.width} * e.height, glm::vec2(0));
        const auto bright = [](glm::vec4 c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; };
        for (int y = 0; y < int(e.height); ++y) {
            for (int x = 0; x < int(e.width); ++x) {
                const float depth = r.gbuffer().depth.pixels[size_t(y) * e.width + size_t(x)].r;
                for (int k = 0; k < 9; ++k) {
                    const int px = x + k % 3 - 1, py = y + k / 3 - 1;
                    if (px < 0 || py < 0 || px >= int(e.width) || py >= int(e.height)) continue;
                    const size_t at = size_t(py) * e.width + size_t(px);
                    if (std::abs(r.gbuffer().depth.pixels[at].r - depth) > 0.05f * depth) continue;
                    out[size_t(y) * e.width + size_t(x)] += glm::vec2(bright(r.diffuse_light.pixels[at]), bright(r.specular_light.pixels[at]));
                }
            }
        }
        return out;
    }
    void see(const Renderer& still, VkExtent2D e)
    {
        before_ = std::move(now_);
        now_ = around(still, e);
    }
    void tell(Renderer& r, int mode) const
    {
        if (mode == 0 || before_.empty()) return;
        const CpuDenoiser::Kept k = r.kept();
        for (size_t i = 0; i < now_.size(); ++i) {
            for (int s = 0; s < 2; ++s) {
                const float a = before_[i][s], b = now_[i][s];
                if (a == b) continue;
                CpuImage& light = s ? *k.specular : *k.diffuse;
                glm::vec4& c = light.pixels[i];
                const float change = std::abs(b - a) / std::max(std::max(a, b), 1e-6f);
                if (mode == 1) c.a = std::min(c.a, 1 / change - 1);
                if (mode == 2) c.a = std::min(c.a, 0.06f / change);
                if (mode == 3 && a > 0) {
                    const float ratio = std::min(b / a, 8.0f);
                    c = glm::vec4(glm::vec3(c) * ratio, c.a);
                    k.spread->pixels[i][s] *= ratio * ratio;
                    k.quick->pixels[i][s] *= ratio;
                    (s ? k.quick : k.spread)->pixels[i].w *= ratio;
                }
            }
        }
    }

    // Without any more rays: the fast mean against the slow one, over a wide
    // area. `from`, `to`: how many standard errors apart they must be for the past to
    // be brought to the level of the fast one, a little and wholly.
    static void compare_means(Renderer& r, VkExtent2D e, int tile, int passes, float from, float to)
    {
        struct Tile {
            glm::dvec4 light = glm::dvec4(0);       // diffuse slow and fast, specular slow and fast
            glm::dvec2 variance = glm::dvec2(0);    // of these means' difference
            glm::vec3 point = glm::vec3(0), normal = glm::vec3(0);
            bool any = false;
        };
        const CpuDenoiser::Kept k = r.kept();
        const CpuGBuffer& g = r.gbuffer();
        const int across = (int(e.width) + tile - 1) / tile, down = (int(e.height) + tile - 1) / tile;
        const auto normal_of = [&](size_t at) {
            const glm::vec2 f = glm::vec2(g.geometric_normal.pixels[at]);
            glm::vec3 n(f.x, f.y, 1 - std::abs(f.x) - std::abs(f.y));
            const float t = std::max(-n.z, 0.0f);
            n.x += n.x >= 0 ? -t : t, n.y += n.y >= 0 ? -t : t;
            return glm::normalize(n);
        };
        const auto alike = [](glm::vec3 p, glm::vec3 n, const Tile& o) {
            const float off = std::abs(glm::dot(n, o.point - p)) / (0.01f * glm::length(p));
            return double(std::exp(-off - 20 * (1 - glm::clamp(glm::dot(n, o.normal), 0.0f, 1.0f))));
        };
        std::vector<Tile> tiles(size_t(across) * size_t(down));
        for (int ty = 0; ty < down; ++ty) {
            for (int tx = 0; tx < across; ++tx) {
                Tile& t = tiles[size_t(ty) * size_t(across) + size_t(tx)];
                double total = 0;
                for (int j = 0; j <= tile * tile; ++j) {        // the middle first: it says what counts
                    const int c = j == 0 ? tile * tile / 2 : j - 1;
                    const int x = tx * tile + c % tile, y = ty * tile + c / tile;
                    if (x >= int(e.width) || y >= int(e.height)) continue;
                    const size_t at = size_t(y) * e.width + size_t(x);
                    const float depth = g.depth.pixels[at].r;
                    if (depth <= 0 || r.mirror_place.pixels[at].w > 0) continue;
                    if (!t.any) {
                        t.point = r.point(x, y, depth), t.normal = normal_of(at), t.any = true;
                        if (j == 0) continue;
                    }
                    const double w = std::min(alike(r.point(x, y, depth), normal_of(at), t), 1.0);
                    const glm::vec4 spread = k.spread->pixels[at], quick = k.quick->pixels[at];
                    t.light += w * glm::dvec4(spread.w, quick.x, quick.w, quick.y);
                    t.variance += w * w * glm::dvec2(spread.x, spread.y) * (1 / 11.0 + 1 / 63.0);
                    total += w;
                }
                if (total > 0) t.light /= total, t.variance /= total * total;
                else t.any = false;
            }
        }
        for (int pass = 0; pass < passes; ++pass) {
            std::vector<Tile> next = tiles;
            for (int y = 0; y < down; ++y) {
                for (int x = 0; x < across; ++x) {
                    const Tile& c = tiles[size_t(y) * size_t(across) + size_t(x)];
                    if (!c.any) continue;
                    glm::dvec4 sum(0);
                    glm::dvec2 variance(0);
                    double total = 0;
                    for (int j = 0; j < 9; ++j) {
                        const int px = x + ((j % 3) - 1) * (1 << pass), py = y + (j / 3 - 1) * (1 << pass);
                        if (px < 0 || py < 0 || px >= across || py >= down) continue;
                        const Tile& o = tiles[size_t(py) * size_t(across) + size_t(px)];
                        if (!o.any) continue;
                        const double w = alike(c.point, c.normal, o) * (j == 4 ? 4 : j % 2 ? 2 : 1);
                        sum += w * o.light;
                        variance += w * w * o.variance;
                        total += w;
                    }
                    Tile& n = next[size_t(y) * size_t(across) + size_t(x)];
                    n.light = sum / total, n.variance = variance / (total * total);
                }
            }
            tiles = std::move(next);
        }
        for (int y = 0; y < int(e.height); ++y) {
            for (int x = 0; x < int(e.width); ++x) {
                const size_t i = size_t(y) * e.width + size_t(x);
                const float depth = g.depth.pixels[i].r;
                if (depth <= 0 || r.mirror_place.pixels[i].w > 0) continue;
                const glm::vec3 p = r.point(x, y, depth), n = normal_of(i);
                const float fx = (float(x) + 0.5f) / float(tile) - 0.5f, fy = (float(y) + 0.5f) / float(tile) - 0.5f;
                const int x0 = int(std::floor(fx)), y0 = int(std::floor(fy));
                glm::dvec4 light(0);
                glm::dvec2 variance(0);
                double total = 0;
                for (int c = 0; c < 4; ++c) {
                    const int tx = x0 + (c & 1), ty = y0 + (c >> 1);
                    if (tx < 0 || ty < 0 || tx >= across || ty >= down) continue;
                    const Tile& o = tiles[size_t(ty) * size_t(across) + size_t(tx)];
                    if (!o.any) continue;
                    const double w = double(((c & 1) ? fx - float(x0) : 1 - fx + float(x0)) * ((c >> 1) ? fy - float(y0) : 1 - fy + float(y0))) * alike(p, n, o);
                    light += w * o.light, variance += w * o.variance, total += w;
                }
                if (!(total > 1e-9)) continue;
                light /= total, variance /= total;
                for (int s = 0; s < 2; ++s) {
                    const double slow = light[2 * s], fast = light[2 * s + 1], apart = std::abs(fast - slow) / std::sqrt(variance[s] + 1e-12);
                    if (!(slow > 0)) continue;
                    const double part = glm::clamp((apart - from) / std::max(to - from, 1e-6f), 0.0, 1.0);
                    const float ratio = float(1 + part * (std::clamp(fast / slow, 0.1, 10.0) - 1));
                    CpuImage& c = s ? *k.specular : *k.diffuse;
                    if (c.pixels[i].a <= 6) continue;
                    c.pixels[i] = glm::vec4(glm::vec3(c.pixels[i]) * ratio, c.pixels[i].a);
                    (s ? k.quick : k.spread)->pixels[i].w *= ratio;
                }
            }
        }
    }

    // The real thing: `replay` has traced, in this frame's scene, the paths of
    // the frame before; r still holds what they brought then. One pixel of
    // each tile is asked, tiles are averaged with like ones, several times
    // with growing distance, and the past is brought to the new level.
    static void carry(Renderer& r, const Renderer& replay, VkExtent2D e, uint32_t frame, int tile, int passes, float most)
    {
        struct Tile {
            glm::dvec4 light = glm::dvec4(0);       // diffuse then and now, specular then and now
            glm::vec3 point = glm::vec3(0), normal = glm::vec3(0);
            bool any = false;
        };
        const int across = (int(e.width) + tile - 1) / tile, down = (int(e.height) + tile - 1) / tile;
        std::vector<Tile> tiles(size_t(across) * size_t(down));
        const auto bright = [](glm::vec4 c) { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b; };
        const int turn = int(frame * 5 % uint32_t(tile * tile));
        const auto normal_of = [&](size_t at) {
            const glm::vec2 f = glm::vec2(replay.gbuffer().geometric_normal.pixels[at]);
            glm::vec3 n(f.x, f.y, 1 - std::abs(f.x) - std::abs(f.y));
            const float t = std::max(-n.z, 0.0f);
            n.x += n.x >= 0 ? -t : t, n.y += n.y >= 0 ? -t : t;
            return glm::normalize(n);
        };
        for (int ty = 0; ty < down; ++ty) {
            for (int tx = 0; tx < across; ++tx) {
                const int x = std::min(tx * tile + turn % tile, int(e.width) - 1), y = std::min(ty * tile + turn / tile, int(e.height) - 1);
                const size_t at = size_t(y) * e.width + size_t(x);
                const float depth = replay.gbuffer().depth.pixels[at].r;
                if (depth <= 0 || replay.mirror_place.pixels[at].w > 0 || r.gbuffer().depth.pixels[at].r != depth) continue;
                Tile& t = tiles[size_t(ty) * size_t(across) + size_t(tx)];
                t.light = {bright(r.diffuse_light.pixels[at]), bright(replay.diffuse_light.pixels[at]), bright(r.specular_light.pixels[at]), bright(replay.specular_light.pixels[at])};
                t.point = replay.point(x, y, depth);
                t.normal = normal_of(at);
                t.any = true;
            }
        }
        for (int pass = 0; pass < passes; ++pass) {
            std::vector<Tile> next = tiles;
            for (int y = 0; y < down; ++y) {
                for (int x = 0; x < across; ++x) {
                    const Tile& c = tiles[size_t(y) * size_t(across) + size_t(x)];
                    if (!c.any) continue;
                    glm::dvec4 sum(0);
                    double total = 0;
                    for (int k = 0; k < 9; ++k) {
                        const int px = x + ((k % 3) - 1) * (1 << pass), py = y + (k / 3 - 1) * (1 << pass);
                        if (px < 0 || py < 0 || px >= across || py >= down) continue;
                        const Tile& o = tiles[size_t(py) * size_t(across) + size_t(px)];
                        if (!o.any) continue;
                        const float off = std::abs(glm::dot(c.normal, o.point - c.point)) / (0.01f * glm::length(c.point));
                        const double w = std::exp(-off - 20 * (1 - glm::clamp(glm::dot(c.normal, o.normal), 0.0f, 1.0f))) * (k == 4 ? 4 : k % 2 ? 2 : 1);
                        sum += w * o.light;
                        total += w;
                    }
                    next[size_t(y) * size_t(across) + size_t(x)].light = sum / total;
                }
            }
            tiles = std::move(next);
        }
        const CpuDenoiser::Kept k = r.kept();
        for (int y = 0; y < int(e.height); ++y) {
            for (int x = 0; x < int(e.width); ++x) {
                const size_t i = size_t(y) * e.width + size_t(x);
                const float depth = replay.gbuffer().depth.pixels[i].r;
                if (depth <= 0 || replay.mirror_place.pixels[i].w > 0) continue;
                const glm::vec3 p = replay.point(x, y, depth), n = normal_of(i);
                // Between the four tiles around, those that show the same.
                const float fx = (float(x) + 0.5f) / float(tile) - 0.5f, fy = (float(y) + 0.5f) / float(tile) - 0.5f;
                const int x0 = int(std::floor(fx)), y0 = int(std::floor(fy));
                glm::dvec4 light(0);
                for (int c = 0; c < 4; ++c) {
                    const int tx = x0 + (c & 1), ty = y0 + (c >> 1);
                    if (tx < 0 || ty < 0 || tx >= across || ty >= down) continue;
                    const Tile& o = tiles[size_t(ty) * size_t(across) + size_t(tx)];
                    if (!o.any) continue;
                    const float off = std::abs(glm::dot(n, o.point - p)) / (0.01f * glm::length(p));
                    light += double(((c & 1) ? fx - float(x0) : 1 - fx + float(x0)) * ((c >> 1) ? fy - float(y0) : 1 - fy + float(y0)) * std::exp(-off - 20 * (1 - glm::clamp(glm::dot(n, o.normal), 0.0f, 1.0f)))) * o.light;
                }
                for (int s = 0; s < 2; ++s) {
                    const double a = light[2 * s], b = light[2 * s + 1];
                    if (!(a > 0) || a == b) continue;
                    const float ratio = float(std::clamp(b / a, 1 / double(most), double(most)));
                    CpuImage& c = s ? *k.specular : *k.diffuse;
                    c.pixels[i] = glm::vec4(glm::vec3(c.pixels[i]) * ratio, c.pixels[i].a);
                    k.spread->pixels[i][s] *= ratio * ratio;
                    k.quick->pixels[i][s] *= ratio;
                    (s ? k.quick : k.spread)->pixels[i].w *= ratio;
                }
            }
        }
    }

private:
    std::vector<glm::vec2> before_, now_;
};

// How much of a change of light is missing in a picture? Where nothing has
// moved but the light has changed by more than 5 % in 15 frames.
struct Late {
    std::vector<glm::dvec3> then;       // the light 15 frames ago
    std::vector<glm::vec4> depth;

    static std::vector<double> smooth(const std::vector<glm::dvec3>& v, VkExtent2D e)
    {
        std::vector<double> out(v.size(), 0);
        for (int y = 2; y + 2 < int(e.height); ++y) {
            for (int x = 2; x + 2 < int(e.width); ++x) {
                for (int k = 0; k < 25; ++k) {
                    out[size_t(y) * e.width + size_t(x)] += glm::dot(v[size_t(y + k / 5 - 2) * e.width + size_t(x + k % 5 - 2)], glm::dvec3(0.2126, 0.7152, 0.0722)) / 25;
                }
            }
        }
        return out;
    }
    void judge(const std::vector<glm::dvec3>& shown, const std::vector<glm::dvec3>& now, const Renderer& still, VkExtent2D e) const
    {
        const std::vector<double> a = smooth(then, e), b = smooth(now, e);
        for (const int kind : {1, -1}) {
            double was = 0, is = 0, seen = 0;
            int count = 0;
            for (size_t i = 0; i < a.size(); ++i) {
                bool moved = still.mirror_place.pixels[i].w > 0;
                for (int k = 0; k < 25; ++k) {
                    const size_t at = i + size_t(k % 5) + size_t(k / 5) * e.width;
                    if (at < 2 + 2 * size_t{e.width} || at - 2 - 2 * size_t{e.width} >= a.size()) continue;
                    const size_t p = at - 2 - 2 * size_t{e.width};
                    moved = moved || depth[p].r != still.gbuffer().depth.pixels[p].r;
                }
                if (moved || b[i] <= 0 || (b[i] - a[i]) * kind <= 0.05 * std::max(a[i], b[i])) continue;
                ++count;
                was += a[i], is += b[i];
                seen += glm::dot(shown[i], glm::dvec3(0.2126, 0.7152, 0.0722));
            }
            std::printf("light %s: %d pixels, changed by %+.1f %% in 15 frames, %+.1f %% off, %.0f %% of the change is missing\n", kind > 0 ? "comes" : "goes ", count,
                        100 * (is / was - 1), 100 * (seen / is - 1), 100 * (is - seen) / (is - was));
        }
    }
};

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
        {"sky", 1.0f}, {"night", 0.0f}, {"clouds", 0.0f}, {"city", 1.0f}, {"city_azimuth", 180.0f}, {"stars", 0.0f}, {"moon", 0.0f},
        {"sun_size", 0.0f}, {"sun_strength", 3.0f}, {"sun_azimuth", 47.49f}, {"sun_elevation", 36.39f}, {"exposure", 0.0f},
        {"seed", 0.0f}, {"break", 0.0f}, {"view", 0.0f}, {"jitter", 0.0f}, {"rt_sum", 0.0f}, {"denoise", 1.0f},
        {"lag", 0.0f}, {"lag_mode", 0.0f}, {"lag_tile", 3.0f}, {"lag_passes", 3.0f}, {"lag_most", 2.0f}, {"lag_frames", 4.0f}, {"lag_bright", 1000000.0f}, {"lag_together", 0.0f}, {"lag_trend", 0.0f}, {"lag_perfect", 0.0f}, {"lag_map", 0.0f}, {"lag_follow", -1.0f}, {"lag_robust", 0.0f}, {"lag_from", 1.0f}, {"lag_to", 3.0f}, {"time", -1.0f}, {"animate", 1.0f}, {"from", 0.0f}, {"animation", -1.0f}};
    const RealtimeSettings p;
    const DenoiserSettings d;
    const FogSettings no_fog;
    const auto as_float = [](uint32_t x) { return static_cast<float>(x); };
    set.insert({{"rt_bounces", as_float(p.bounces)}, {"rt_sky_ray", p.sky_ray ? 1.0f : 0.0f}, {"rt_later_sky", p.later_sky_rays ? 1.0f : 0.0f},
                {"rt_clamp", p.most_light}, {"rt_mirrors", p.mirrors ? 1.0f : 0.0f}, {"rt_mirror_blur", as_float(p.mirror_blur)},
                {"lights", 1.0f}, {"light_regions", 1.0f}, {"rt_light_candidates", as_float(p.light_candidates)}, {"rt_later_candidates", as_float(p.later_candidates)},
                {"denoise_steps", as_float(d.stages)}, {"denoise_frames", as_float(d.most_frames)}, {"denoise_passes", as_float(d.passes)},
                {"denoise_difference", d.difference}, {"denoise_old_light", d.old_light},
                {"steam", 0.0f}, {"rain", 0.0f}, {"rings", 1.0f}, {"streaks", 1.0f}, {"fog", no_fog.density}, {"fog_height", no_fog.height}, {"fog_forward", no_fog.forward},
                {"fog_frames", as_float(no_fog.frames)}, {"fog_passes", as_float(no_fog.passes)}, {"fog_lamps", as_float(no_fog.lamps)}});
    FastChoice fast;
    CameraPose start;
    if (argc < 3 || argc % 2 == 0 || !parse_camera_pose(argv[2], start)) return usage("no model or camera");
    VkExtent2D extent = {160, 90};
    CameraPath path;
    uint32_t frames = 1, truth_count = 0, paths_per_pixel = 1, noisy = 0;
    double at_most = 0, mean_within = 0, swim_at_most = 0;
    bool exact = false;
    std::string truth_file, out, out_before, environment_file, mask_file, mean_file;
    for (int i = 3; i < argc; i += 2) {
        const std::string option = argv[i], value = argv[i + 1];
        char name[32] = {}, end = 0;
        float number = 0;
        if (option == "--size") {
            if (std::sscanf(value.c_str(), "%ux%u%c", &extent.width, &extent.height, &end) != 2 || extent.width - 1 > 4095 || extent.height - 1 > 4095) return usage("bad size");
        } else if (option == "--set") {
            if (std::sscanf(value.c_str(), "%31[a-z_]=%f%c", name, &number, &end) != 2 || !(std::abs(number) <= 1e6f)) return usage("bad setting");
            if (fast_set(fast, name, number)) continue;
            if (!set.contains(name)) return usage("bad setting");
            set[name] = number;
        } else if (option == "--path") {
            if (!parse_camera_path(value, path)) return usage("bad path");
        } else if (option == "--frames") frames = static_cast<uint32_t>(std::clamp(std::atoi(value.c_str()), 1, 100000));
        else if (option == "--paths") paths_per_pixel = static_cast<uint32_t>(std::clamp(std::atoi(value.c_str()), 1, 100000));
        else if (option == "--truth") truth_count = static_cast<uint32_t>(std::clamp(std::atoi(value.c_str()), 1, 100000));
        else if (option == "--noise") noisy = static_cast<uint32_t>(std::clamp(std::atoi(value.c_str()), 1, 100000));
        else if (option == "--truth-file") truth_file = value;
        else if (option == "--mean") mean_file = value;
        else if (option == "--swim-at-most") swim_at_most = std::atof(value.c_str());
        else if (option == "--mirrored-mask") mask_file = value;
        else if (option == "--at-most") at_most = std::atof(value.c_str());
        else if (option == "--mean-within") mean_within = std::atof(value.c_str());
        else if (option == "--out") out = value;
        else if (option == "--before") out_before = value;
        else if (option == "--fov") start.fov_y = static_cast<float>(std::clamp(std::atof(value.c_str()), 1.0, 120.0));
        else if (option == "--environment") environment_file = value;
        else if (option == "--exact") exact = value == "1";
        else return usage("unknown option");
    }
    static Scene scene;
    EnvironmentData environment;
    const bool night = set["night"] != 0 && environment_file.empty();
    const auto surroundings = [&](EnvironmentData& out) {
        if (!environment_file.empty()) return environment_read(environment_file, out);
        if (!night) return environment_build_sky(out);
        return environment_build_night({.clouds = set["clouds"], .city = set["city"], .city_azimuth = set["city_azimuth"], .stars = set["stars"]}, out);
    };
    if (!load(argv[1], scene, set["animation"]) || !surroundings(environment)) return 1;

    const auto count = [&](const char* name) { return static_cast<uint32_t>(std::max(set[name], 0.0f)); };
    const float azimuth = glm::radians(set["sun_azimuth"]), elevation = glm::radians(set["sun_elevation"]);
    const PathLight light = {.to_sun = {std::sin(azimuth) * std::cos(elevation), std::sin(elevation), std::cos(azimuth) * std::cos(elevation),
                                        std::tan(glm::radians(set["sun_size"]) * 0.5f)},
                             .sun_light = glm::vec4(night ? moon_light(set["moon"]) : glm::vec3(1.0f, 0.96f, 0.90f) * set["sun_strength"], set["sky"])};
    const Settings settings = {
        .paths = {.bounces = count("rt_bounces"), .sky_ray = set["rt_sky_ray"] != 0, .mirrors = set["rt_mirrors"] != 0 && set["rt_sum"] == 0, .mirror_blur = count("rt_mirror_blur"),
                  .later_sky_rays = set["rt_later_sky"] != 0, .light_candidates = set["lights"] != 0 ? count("rt_light_candidates") : 0,
                  .later_candidates = set["lights"] != 0 ? count("rt_later_candidates") : 0, .most_light = set["rt_clamp"], .seed = count("seed"), .mistake = count("break"),
                  .features = fast_possible(fast_features(fast, set["rt_sum"] == 0, kFastRealtime), true, false,
                                            !scene.moving.objects.empty() && count("break") != kBreakNotPlaced,
                                            !scene.jobs.empty() && count("break") != kBreakUnbent)},
        .denoiser = {.stages = count("denoise_steps"), .most_frames = count("denoise_frames"), .passes = count("denoise_passes"),
                     .difference = set["denoise_difference"], .old_light = set["denoise_old_light"], .mistake = count("break")},
        .fog = {.density = set["fog"], .height = set["fog_height"], .forward = set["fog_forward"], .lamps = set["lights"] != 0 ? count("fog_lamps") : 0, .frames = count("fog_frames"),
                .passes = count("fog_passes"), .mistake = count("break")},
        .steam = {.amount = set["steam"]},
        .plumes = plumes_of_model(argv[1]),
        .rain = set["rain"],
        .rings = count("rings"),
        .streaks = set["streaks"] != 0,
        .denoise = set["denoise"] != 0,
        .add_up = set["rt_sum"] != 0,
        .jitter = set["jitter"] != 0,
        .paths_per_pixel = paths_per_pixel,
        .exact = exact,
        .view = count("view"),
        .split = set["lag_mode"] == 6,
        .split_frames = set["lag_frames"],
        .split_passes = static_cast<int>(count("lag_passes")),
        .split_bright = set["lag_bright"],
        .split_together = set["lag_together"] != 0,
        .split_trend = set["lag_trend"] != 0,
    };

    const LightListData& lights = scene.lights;
    const LightRegionsData region_data = light_regions_build(lights, scene.data);
    if (const std::string problem = light_regions_problem(lights, region_data); !problem.empty()) {
        std::printf("the regions of the lights are wrong: %s\n", problem.c_str());
        return 1;
    }
    const LightRegionsRef regions = light_regions_ref(region_data, address(region_data.groups), address(region_data.group_of), address(region_data.members),
                                                      address(region_data.slots));
    static Renderer renderer(scene, lights, set["light_regions"] != 0 ? &regions : nullptr, environment, extent, light);
    std::unique_ptr<Renderer> other;
    Settings other_settings = settings;
    other_settings.paths.seed += 1337;
    renderer.split_follow = static_cast<int>(set["lag_follow"]);
    renderer.split_robust = set["lag_robust"] != 0;
    if (noisy > 0) other = std::make_unique<Renderer>(scene, lights, set["light_regions"] != 0 ? &regions : nullptr, environment, extent, light);
    if (other) other->split_follow = renderer.split_follow, other->split_robust = renderer.split_robust;
    Noise noise;
    std::unique_ptr<Renderer> still;
    Settings still_settings = settings;
    still_settings.denoise = still_settings.split = false;
    still_settings.paths.mistake = 61;      // the same random numbers in every frame
    still_settings.paths_per_pixel = count("lag");
    if (count("lag") > 0) still = std::make_unique<Renderer>(scene, lights, set["light_regions"] != 0 ? &regions : nullptr, environment, extent, light);
    Changes changes;
    Late late;
    std::unique_ptr<Renderer> replay = std::make_unique<Renderer>(scene, lights, set["light_regions"] != 0 ? &regions : nullptr, environment, extent, light);
    const int lag_mode = static_cast<int>(count("lag_mode"));
    std::vector<uint8_t> mask;      // where something that moves was seen in a mirror
    CameraPose before = start;
    uint32_t since_cut = 0;
    for (uint32_t frame = 0; frame < frames; ++frame) {
        CameraPose pose = camera_path_pose(path, start, frame);
        pose.fov_y = start.fov_y;
        if (frame > 0 && camera_path_cuts(path, frame)) {
            since_cut = 0;
            before = pose;
        }
        // Once for both renderers: a second time, nothing would have moved.
        const double clock = set["time"] >= 0 ? set["time"] : set["from"] + frame / 60.0 * std::max(set["animate"], 0.0f);
        move(scene, clock, since_cut == 0, count("break"));
        if (lag_mode == 5 && since_cut > 0) {
            for (Renderer* r : {&renderer, other.get()}) {
                if (r) Changes::compare_means(*r, extent, static_cast<int>(count("lag_tile")), static_cast<int>(count("lag_passes")), set["lag_from"], set["lag_to"]);
            }
        }
        if (lag_mode == 4 && since_cut > 0) {
            for (Renderer* r : {&renderer, other.get()}) {
                if (!r) continue;
                Settings again = r == &renderer ? settings : other_settings;
                again.denoise = false;
                replay->draw(pose, before, since_cut - 1, clock, again);
                Changes::carry(*r, *replay, extent, frame, static_cast<int>(count("lag_tile")), static_cast<int>(count("lag_passes")), set["lag_most"]);
            }
        }
        if (still && ((lag_mode > 0 && lag_mode < 4) || frame + 1 == frames || frame + 16 == frames)) {
            still->draw(pose, before, since_cut, clock, still_settings);
            changes.see(*still, extent);
            if (lag_mode < 4) changes.tell(renderer, lag_mode);
            if (other && lag_mode < 4) changes.tell(*other, lag_mode);
            if (set["lag_perfect"] != 0 && frame + 1 == frames) renderer.perfect = still.get();
            if (frame + 16 == frames) late = {light_of(*still, still_settings), still->gbuffer().depth.pixels};
        }
        if (other) other->draw(pose, before, since_cut, clock, other_settings);
        if (frame > 0 && frame + 1 == frames && !out_before.empty() && !write(out_before, light_of(renderer, settings), extent, set["exposure"])) return 1;
        renderer.split_talk = set["lag_map"] == 2 && frame + 4 >= frames;
        renderer.draw(pose, before, since_cut++, clock, settings);
        mask.resize(size_t{extent.width} * extent.height);
        for (size_t i = 0; i < mask.size(); ++i) {
            const float way = renderer.mirror_place.pixels[i].a;    // 0: no mirror, 50000 or more: it shows the sky
            mask[i] = mask[i] || (way > 0 && way < 50000 && glm::vec3(renderer.mirror_came.pixels[i]) != glm::vec3(0));
        }
        if (other) noise.add(renderer, *other, extent, set["exposure"], frame + noisy >= frames);
        before = pose;
    }
    const std::vector<glm::dvec3> picture = light_of(renderer, settings);
    if (still && !late.then.empty()) late.judge(picture, light_of(*still, still_settings), *still, extent);
    const glm::dvec3 mean = mean_of(picture);
    std::printf("real-time paths on the CPU: %u frames, %u paths dropped, %u rays cut off, %u accesses outside a picture, mean light %.5f %.5f %.5f\n", frames,
                renderer.dropped.load(), renderer.cut_off.load(), CpuImage::faults.load(), mean.r, mean.g, mean.b);
    std::printf("%.3f rays per pixel and frame, %zu lights\n", static_cast<double>(renderer.rays) / (static_cast<double>(extent.width) * extent.height * frames),
                lights.lights.size());
    if (!mean_file.empty() && !write_pfm(mean_file, noise.mean)) return 1;
    if (set["lag_map"] != 0) {
        for (size_t i = 0; i < noise.map.size(); ++i) std::printf("%s%.2f%s", i % (extent.width / 8) ? " " : "map ", std::sqrt(noise.map[i] / noise.changes), (i + 1) % (extent.width / 8) ? "" : "\n");
    }
    if (renderer.ring_tiles > 0) {
        std::printf("rings touch %u of %u tiles of 8x8 pixels\n", renderer.ring_tiles, (extent.width + 7) / 8 * ((extent.height + 7) / 8));
    }
    if (noise.changes > 0) {
        std::printf("noise: pixels %.3f, flicker %.3f, swim %.3f\n", std::sqrt(noise.pixels / noise.pictures), std::sqrt(noise.flicker / noise.changes),
                    std::sqrt(noise.swim / noise.changes));
    }
    if (renderer.dropped + CpuImage::faults > 0) return 1;
    if (swim_at_most > 0) {
        const bool calm = noise.changes > 0 && std::sqrt(noise.swim / noise.changes) <= swim_at_most;
        std::printf("picture %s\n", calm ? "calm" : "RESTLESS");
        if (!calm) return 1;
    }
    if (!out.empty() && !write(out, picture, extent, set["exposure"])) return 1;
    if (!mask_file.empty()) {
        std::vector<uint8_t> rgba;
        for (const uint8_t m : mask) rgba.insert(rgba.end(), {static_cast<uint8_t>(m * 255), static_cast<uint8_t>(m * 255), static_cast<uint8_t>(m * 255), 255});
        if (!write_png(mask_file, extent.width, extent.height, rgba.data())) return 1;
    }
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
