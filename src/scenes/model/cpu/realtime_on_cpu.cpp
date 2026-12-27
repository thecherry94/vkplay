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
//     --lamps <file>        lamps that travel, change, appear and vanish (base/lamp_script.h)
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
//     --late N              how much is missing in the last picture of a change of light over 15 frames? Against
//                           N paths per pixel with the same random numbers then and now. The camera has to stand still
//     --late-at-most P      fail if it is more than P per cent of all changes together
//     --film <folder>       writes those N pictures of both films, and what is needed to follow a wall through
//                           them. tools/films/noise.py then tells how much of the noise an eye sees, and where
// With --set rt_sum=1 the picture is the mean of all frames, unfiltered and
// without fog; --truth knows no fog either.
// "Error" is the root mean square of stored 8-bit values after exposure
// (base/tests/picture_error.h).
#include "base/ages.h"
#include "base/camera.h"
#include "base/camera_path.h"
#include "base/fast_paths.h"
#include "base/file_lamps.h"
#include "base/fog.h"
#include "base/image_io.h"
#include "base/lamp_script.h"
#include "base/light_list.h"
#include "base/motion.h"
#include "base/night_sky.h"
#include "base/pfm.h"
#include "base/platform.h"
#include "base/realtime_paths.h"
#include "base/tests/denoiser_on_cpu.h"
#include "base/tests/fog_on_cpu.h"
#include "base/tests/free_lamps_on_cpu.h"
#include "base/tests/moving_shadows_on_cpu.h"
#include "base/tests/picture_error.h"
#include "base/tests/pane_drops_on_cpu.h"
#include "base/tests/particles_on_cpu.h"
#include "base/tests/rain_on_cpu.h"
#include "base/tests/rings_on_cpu.h"
#include "base/tests/steam_on_cpu.h"
#include "base/water.h"
#include "base/wind.h"
#include "scenes/model/cpu/cpu_scene.h"
#include "scenes/model/cpu/late_light.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#define ENTRY(name) extern "C" void name(CpuGroups* groups, void* entry_parameters, void* globals)
ENTRY(cs_gbuffer);
ENTRY(cs_find_panes);
ENTRY(cs_panes);
ENTRY(cs_paths);
ENTRY(cs_mirrors);
ENTRY(cs_clear);
ENTRY(cs_free_light);
ENTRY(cs_first_mirrors);
ENTRY(cs_shrink_mirrors);
ENTRY(cs_compose);
ENTRY(cs_lay_over);
#undef ENTRY

namespace {

// Deliberate mistakes (--set break=N) of --film.
constexpr uint32_t kFilmOfTheStart = 292,       // distances of the first picture, not of the one in the middle
                   kFilmStraightAhead = 293,    // distances along the viewing direction, not from the camera
                   kFilmStandsStill = 294;      // nobody notes that the camera moves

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
    bool burns = false;
    ParticleLines particles;
    ParticleSettings fire;
    bool fire_coarse = false;   // see CpuParticles
    float rain = 0, wet = 0, age = 0;
    float seldom_lamps = 1;     // rt_seldom_lamps
    uint32_t rings = 0;         // 1: over the finished picture, 2: a matter of the surfaces, as in the reference
    bool streaks = true, splashes = true, drips = true, pane_drops = true;
    bool denoise = true, add_up = false, jitter = false;
    uint32_t paths_per_pixel = 1;
    bool exact = false;         // surfaces as they are, not as the G-buffer's formats keep them
    uint32_t view = 0;
    MovingShadowSettings shadows;
};

class Renderer {
public:
    Renderer(Scene& scene, const LightListData& lights, const LightRegionsRef* regions, const EnvironmentData& environment, VkExtent2D extent, const PathLight& light, uint32_t mistake)
        : extent_(extent), light_(light), gbuffer_(extent), denoiser_(extent), shadows_(extent), objects_(scene), fog_(extent, &cpu_scene_), steam_(&cpu_scene_), particles_(&cpu_scene_), rain_(rain_map_build(scene.data, mistake), &cpu_scene_), ages_(ages_find(scene.data, mistake))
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
        diffuse_light = specular_light = lost_light = whole_light = shadow_way = half;
        mirror_place = mirror_normals = mirror_color = mirror_direct = past_mirror_place = past_mirror_normals = mirror_came = half;
        pane = free_light = free_over = free_blocked = free_calm = half;
        panes_ = model_has_panes(scene.data);
        scene_.clear = model_has_clear(scene.data);
        scene_.leaves = model_leaves(scene.data);
        pane_shapes_ = pane_shapes(scene.data);
        rained_panes_ = rained_panes(pane_shapes_, objects_.moving.instances, rain_.map(), mistake);
        drips_ = drips_find(scene.data, rain_.map(), mistake);
        mirror_levels_ = CpuImage({extent.width + (extent.width + 1) / 2, extent.height + 6}, CpuFormat::Half);
        sun_visibility = full;
        sum = full;
    }

    // The pool of this model, if it has one.
    void fill(const std::filesystem::path& model)
    {
        const std::optional<Pool> pool = pool_of_model(model);
        const MaterialData* filled = pool ? water_in_pool(objects_.data, *pool) : nullptr;
        if (!filled) return;
        pool_ = pool;
        filled_ = *filled;
    }

    // Lamps that come and go, from the next picture on.
    void lamps(const FreeLamps& lamps) { free_lamps_ = lamps.lamps; }

    // The camera's next picture, with things where `move` has put them.
    // since_cut: 0 = nothing of the past may be used.
    void draw(const CameraPose& pose, const CameraPose& before, uint32_t since_cut, double clock, const Settings& s)
    {
        const bool after = s.rings == 1 && s.paths.mirrors && !s.add_up && s.view == 0;     // as in ModelScene::rings_after
        const RainData rings = rain_.data(s.rings != 0 ? s.rain : 0, clock, s.paths.mistake, s.wet);
        scene_.rain = after ? rain_.data(0, clock, s.paths.mistake, s.wet) : rings;
        scene_.age = ages_on_cpu(ages_, s.age, s.paths.mistake);
        last_ = {pose, before, since_cut, rings, after};
        cpu_scene_ = {objects_.nodes.data(), objects_.triangles.data(), objects_.textures.data(), nullptr, objects_.moving.first_traveller};
        scene_.lights.free = free_.draw(free_lamps_, pose.position, s.paths.mistake);
        scene_.lights.free.bodies = objects_.lights.bodies;
        scene_.lights.free.apart = scene_.lights.free.count > 0 && s.paths.free_apart && !s.add_up ? 1 : 0;
        if (objects_.moving.version != version_) in_sum_ = 0;
        version_ = objects_.moving.version;
        scene_.pane_sheets = pane_sheets(pane_shapes_, objects_.moving.instances, pose.position, s.paths.mistake);
        if (pool_) {            // without the pattern that waves make of the sun: that one is drawn by a graphics card
            water_ = water_at(*pool_, filled_, clock, true);
            scene_.water = reinterpret_cast<VkDeviceAddress>(&water_);
        }
        draw_gbuffer(pose, before, since_cut, s);
        ++drawn_;
        std::swap(mirror_place, past_mirror_place);
        std::swap(mirror_normals, past_mirror_normals);
        trace_all(since_cut, s);
        in_sum_ = s.add_up ? in_sum_ + 1 : 0;
        CpuDenoiser::Result r = {&diffuse_light, &specular_light, &sun_visibility, &diffuse_light};
        if (s.denoise && !s.add_up) {
            r = denoiser_.denoise({.gbuffer = &gbuffer_, .diffuse = &diffuse_light, .specular = &specular_light, .sun = &sun_visibility,
                                   .now = {.frame = drawn_, .view = view_, .jitter = jitter_, .mirrors = s.paths.mirrors, .panes = panes_,
                                           .sun_radius = light_.to_sun.w, .reset = since_cut == 0 && s.paths.mistake != 66},
                                   .things_move = moves(),
                                   .mirror_place = s.paths.mirrors || panes_ ? &mirror_place : nullptr, .mirror_normals = &mirror_normals,
                                   .past_mirror_place = &past_mirror_place, .past_mirror_normals = &past_mirror_normals,
                                   .mirror_came = &mirror_came}, s.denoiser);
        }
        // View 17 shows a distance, which the filter's picture does not have (as in realtime_compose).
        compose(*r.diffuse, s.view == 17 ? specular_light : *r.specular, *r.sun, *r.history, s);
        if (s.add_up || (s.view != 0 && !s.shadows.show)) return;
        const bool foggy = s.fog.density > 0;
        if (foggy) fog_.draw(gbuffer_, hdr, scene_, view_, light_, since_cut, s.fog);
        steam_.draw(gbuffer_, hdr, foggy ? fog_.light() : nullptr, scene_, view_, light_, since_cut, clock, s.fire.wind ? plumes_blown(s.plumes, s.particles.wind, clock, s.paths.mistake) : s.plumes, s.steam, s.fog);
        if (scene_.lights.free.apart != 0) compose(*r.diffuse, *r.specular, *r.sun, *r.history, s, true);
        if (s.paths.moving_shadows && travels()) {
            shadows_.draw({.gbuffer = &gbuffer_, .lost = &lost_light, .whole = &whole_light, .way = &shadow_way, .pane = &pane, .diffuse = r.diffuse, .specular = r.specular,
                           .now = {.frame = drawn_, .view = view_, .output = extent_, .reset = since_cut == 0, .panes = panes_}}, hdr, s.shadows);
        }
        const glm::mat4 view_proj = camera_projection(pose.fov_y, static_cast<float>(extent_.width) / static_cast<float>(extent_.height)) * camera_view(pose);
        if (s.burns) particles_.draw(s.particles, s.fire, gbuffer_, hdr, s.paths.mirrors ? &mirror_place : nullptr, scene_, view_, view_proj, clock, s.fire_coarse);
        if (after) ring_tiles = cpu_rings_draw(gbuffer_, hdr, mirror_place, view_, view_, rain_.data(s.rain, clock, s.paths.mistake));
        RainData falls = rain_.data(s.rain, clock, s.paths.mistake);
        if (s.pane_drops) {
            cpu_pane_drops_draw(rained_panes_, gbuffer_, hdr, view_, view_proj, objects_.moving.instances, falls);
        }
        falls.parts = (s.streaks ? kStreaks : 0) | (s.splashes ? kSplashes : 0) | (s.drips && !drips_.empty() ? kDrips : 0);
        if (falls.parts != 0) rain_.draw(gbuffer_, hdr, scene_, view_, light_, s.fog.lamps, falls, s.drips ? drips_near(drips_, pose.position, view_.ahead) : DripsNear(),
                                          s.fire.wind ? rain_leans(wind_at(s.particles.wind, clock, pose.position.z), s.paths.mistake) : RainFrame().leans);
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
        s.paths.mirrors = s.paths.moving_shadows = false;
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

    const CpuImage& depth() const { return gbuffer_.depth; }
    // Of what draw() has drawn last: metres from the camera, as tools/films/follow.py wants them.
    std::vector<float> distances(uint32_t mistake) const
    {
        std::vector<float> out;
        for (size_t i = 0; i < gbuffer_.depth.pixels.size(); ++i) {
            const glm::vec2 at = (glm::vec2(i % extent_.width, i / extent_.width) + 0.5f) / glm::vec2(extent_.width, extent_.height) * 2.0f - 1.0f;
            const glm::vec3 ray = glm::vec3(view_.forward) + at.x * glm::vec3(view_.right) + at.y * glm::vec3(view_.down);
            const float depth = gbuffer_.depth.pixels[i].x;     // near plane / distance ahead; 0: sky
            out.push_back(depth > 0 ? (mistake == kFilmStraightAhead ? 1 : glm::length(ray)) * view_.camera.w / depth : kSkyDistance);
        }
        return out;
    }

    CpuImage hdr, diffuse_light, specular_light, sun_visibility, sum;
    CpuImage mirror_place, mirror_normals, mirror_color, mirror_direct, past_mirror_place, past_mirror_normals, mirror_came, lost_light, whole_light, shadow_way, pane, free_light, free_over, free_blocked, free_calm;
    std::atomic<uint32_t> dropped = 0, cut_off = 0;
    std::atomic<uint64_t> rays = 0;     // but for those of the G-buffer
    uint32_t ring_tiles = 0;            // of 8 x 8 pixels in the last picture

private:
    bool moves() const { return !objects_.moving.objects.empty(); }
    bool travels() const { return objects_.moving.first_traveller != UINT32_MAX; }
    WaysRef ways() const
    {
        if (!moves()) return {};
        // Nobody makes wind here: what sways stands still.
        return {address(objects_.moving.movement), address(objects_.ways), address(objects_.first_way), objects_.moving.first_instance, objects_.moving.first_traveller};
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
        data.age = scene_.age;
        data.water = scene_.water;
        data.behind_glass = scene_.water ? 2 : 0;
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
        std::vector<glm::vec4> sums[5];
        for (uint32_t i = 0; i < s.paths_per_pixel; ++i, s.paths.seed += 0x10001) {
            trace(frame, s);
            if (s.paths_per_pixel == 1) return;
            const CpuImage* const images[5] = {&diffuse_light, &specular_light, &lost_light, &whole_light, &free_light};
            for (int k = 0; k < 5; ++k) {
                sums[k].resize(images[k]->pixels.size());
                for (size_t j = 0; j < sums[k].size(); ++j) sums[k][j] += images[k]->pixels[j];
            }
        }
        CpuImage* const images[5] = {&diffuse_light, &specular_light, &lost_light, &whole_light, &free_light};
        for (int k = 0; k < 5; ++k) {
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
        s.panes = panes_;
        s = realtime_settings_checked(s, extent_);
        if (panes_) s.features |= kPanesInShader;
        if (scene_.clear) s.features |= kClearInShader;
        if (scene_.leaves != kNoLeaves) s.features |= scene_.leaves == kLeaves ? kLeavesInShader : kBareInShader;
        if (s.light_candidates + s.later_candidates > 0) s.features |= kLampsInShader;
        if (s.later_candidates != 1) s.features &= ~uint32_t{kOneLamp};
        if (s.mirrors && moves()) s.features |= kMirrorsMove;
        if (scene_.rain.wet > 0) s.features |= kWetInShader;
        if (ages_show(scene_.age)) s.features |= kAgedInShader;
        if (s.moving_shadows && travels()) s.features |= kMovingShadows;
        const bool free_lamps = scene_.lights.free.count > 0;
        if (free_lamps) s.features |= kFreeInShader;
        frame_ = {
            .paths = {.view = view_, .light = light_, .options = {s.bounces, s.seed, s.mistake, s.more_for_metal}, .limits = {s.most_light, static_cast<float>(s.features), static_cast<float>(s.mirror_blur), s.mirrors ? 1.0f : 0.0f},
                      .vertices = scene_.vertices, .indices = scene_.indices, .instances = scene_.instances, .materials = scene_.materials,
                      .environment = scene_.environment, .triangles = scene_.triangles, .first_triangles = scene_.first_triangles,
                      .lights = scene_.lights, .rain = scene_.rain, .age = scene_.age, .water = scene_.water, .behind_glass = scene_.water ? 2u : 0u},
            .options = {frame, s.sky_ray ? 1u : 0u, s.later_sky_rays ? 1u : 0u, s.later_candidates},
            .ways = ways(),
        };
        frame_.paths.lights.candidates = s.light_candidates;
        frame_.paths.lights.noticed = light_noticed(glm::dot(glm::vec3(light_.sun_light), glm::vec3(0.2126f, 0.7152f, 0.0722f)) * std::max(light_.to_sun.y, 0.0f) + frame_.paths.environment.params.x * light_.sun_light.w / 4, settings.seldom_lamps);
        const bool shared = s.lamps_by_chance == 2 && (s.features & kLampsInShader) != 0;      // here only if somebody insists
        frame_.show.z = shared ? 1 : 0;
        std::fill(pane.pixels.begin(), pane.pixels.end(), glm::vec4(0));
        std::vector<CpuEntry> passes = {cs_paths, cs_mirrors};
        if (shared) passes = {cs_paths, cs_mirrors, cs_paths, cs_mirrors};       // the first two are for what lies under the open sky
        if (panes_) passes.insert(passes.begin(), {cs_find_panes, cs_panes});
        if (scene_.clear) passes.push_back(cs_clear);     // whose globals come in another order
        if (free_lamps) passes.push_back(cs_free_light);  // likewise
        int for_open_sky = shared ? 2 : 0;
        for (const CpuEntry entry : passes) {
        const bool without_lamps = (entry == cs_paths || entry == cs_mirrors) && for_open_sky-- > 0;
        cpu_dispatch(entry, extent_, [&](const auto& go) {
            RealtimeFrame mine = frame_;
            if (without_lamps) mine.paths.limits.y = static_cast<float>(s.features & ~uint32_t{kLampsInShader});
            uint32_t counters[2] = {}, my_rays = 0;
            CpuScene my_scene = cpu_scene_;
            my_scene.rays = &my_rays;
            mine.paths.counters = reinterpret_cast<VkDeviceAddress>(counters);
            const struct {
                const RealtimeFrame* frame;
                uint32_t first_row, row_count, first_column, column_count;
            } push = {&mine, 0, extent_.height, 0, extent_.width};
            struct {
                const void* push;
                const RealtimeFrame* whole_frame;
                void* world;
                CpuImage *diffuse, *specular, *sun, *hdr, *mirror_place, *mirror_normals, *mirror_color, *mirror_direct, *mirror_came, *pane, *lost_light, *shadow_way, *whole_light, *moved;
                const PaneSheets* sheets;
                uint32_t pipeline_features;    // only GPUs look at it
                CpuGBufferImages gbuffer;
                ImportedGlobals imported;
            } globals = {&push, &mine, nullptr, &diffuse_light, &specular_light, &sun_visibility, &hdr, &mirror_place, &mirror_normals, &mirror_color, &mirror_direct, &mirror_came, &pane, &lost_light, &shadow_way, &whole_light, &gbuffer_.moved,
                         &scene_.pane_sheets, 0, CpuGBufferImages(gbuffer_), {{}, &my_scene}};
            struct {
                CpuGBufferImages gbuffer;
                ImportedGlobals imported;
                const void* push;
                const RealtimeFrame* whole_frame;
                void* world;
                CpuImage *diffuse, *specular, *sun, *hdr, *mirror_place, *mirror_normals, *mirror_color, *mirror_direct, *mirror_came, *pane, *lost_light, *shadow_way, *whole_light, *moved;
                const PaneSheets* sheets;
                uint32_t pipeline_features;
            } clear_globals = {globals.gbuffer, globals.imported, &push, &mine, nullptr, &diffuse_light, &specular_light, &sun_visibility, &hdr, &mirror_place, &mirror_normals, &mirror_color, &mirror_direct,
                               &mirror_came, &pane, &lost_light, &shadow_way, &whole_light, &gbuffer_.moved, &scene_.pane_sheets, 0};
            struct {
                CpuImage *free_light, *free_over, *free_blocked;
                decltype(clear_globals) others;
            } free_globals = {&free_light, &free_over, &free_blocked, clear_globals};
            if (entry == cs_clear) go(&clear_globals);
            else if (entry == cs_free_light) go(&free_globals);
            else go(&globals);
            rays += my_rays;
            dropped += counters[0];
            cut_off += counters[1];
        });
        }
        for (CpuImage* image : {&diffuse_light, &specular_light, &mirror_place, &mirror_normals, &mirror_color, &mirror_direct, &mirror_came, &lost_light, &whole_light, &shadow_way, &pane, &free_light, &free_over, &free_blocked}) image->store();
    }

    // over: not the picture itself, but the light that goes past the denoiser, onto the picture.
    void compose(CpuImage& diffuse, CpuImage& specular, CpuImage& sun, CpuImage& history, const Settings& s, bool over = false)
    {
        frame_.show = {s.shadows.show ? 0 : s.view, in_sum_, 0, 0};
        struct {
            const RealtimeFrame* frame;
            uint32_t level;
        } push = {&frame_, 0};
        struct {
            const void* push;
            CpuImage *lit, *diffuse, *specular, *sun, *history, *sum, *mirror_place, *mirror_color, *mirror_direct, *pane, *free_light, *levels, *levels_read;
            void* sampler;
            CpuImage *free_calm, *free_over, *free_blocked;
            CpuGBufferImages gbuffer;
            ImportedGlobals imported;
        } globals = {&push, &hdr, &diffuse, &specular, &sun, &history, &sum, &mirror_place, &mirror_color, &mirror_direct, &pane, &free_light, &mirror_levels_, &mirror_levels_, nullptr, &free_calm, &free_over, &free_blocked,
                     CpuGBufferImages(gbuffer_), {{}, &cpu_scene_}};
        if (over) {
            cpu_dispatch(cs_lay_over, extent_, [&](const auto& go) { go(&globals); });
            free_calm.store();
            for (size_t i = 0; i < hdr.pixels.size(); ++i) hdr.pixels[i] += glm::vec4(glm::vec3(free_calm.pixels[i]), 0);
            return;
        }
        for (; push.level < 6; ++push.level) {
            const auto shader = push.level == 0 ? cs_first_mirrors : cs_shrink_mirrors;
            cpu_dispatch(shader, {(extent_.width >> push.level) + 1, (extent_.height >> push.level) + 1}, [&](const auto& go) { go(&globals); });
            mirror_levels_.store();
        }
        cpu_dispatch(cs_compose, extent_, [&](const auto& go) { go(&globals); });
        hdr.store();
    }

    std::vector<FreeLamp> free_lamps_;
    CpuFreeLamps free_;
    VkExtent2D extent_;
    PathLight light_;
    struct {
        CameraPose pose, before;
        uint32_t since_cut;
        RainData rings;
        bool rings_missing;
    } last_ = {};               // what draw() was asked for
    CpuImage mirror_levels_;
    bool panes_ = false;        // there is thin glass
    std::vector<PaneShape> pane_shapes_;
    std::optional<Pool> pool_;
    MaterialData filled_;
    WaterData water_;
    CpuGBuffer gbuffer_;
    CpuDenoiser denoiser_;
    CpuMovingShadows shadows_;
    uint64_t drawn_ = 0;
    const Scene& objects_;      // shared by renderers, so none of them moves anything
    CpuScene cpu_scene_ = {};   // draw() renews it; the fog keeps its address
    CpuFog fog_;
    CpuSteam steam_;
    CpuParticles particles_;
    CpuRain rain_;
    AgesFound ages_;
    std::vector<RainedPane> rained_panes_;
    std::vector<Drip> drips_;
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
    for (const glm::vec4& c : settings.add_up ? renderer.sum.pixels : renderer.hdr.pixels) light.push_back(glm::dvec3(c) / (settings.add_up ? static_cast<double>(c.a) : 1.0));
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

// What --film writes besides the pictures: how they were made, where the camera was
// in each, and how far away everything is in the middle one.
bool write_film_notes(const std::filesystem::path& folder, const std::vector<CameraPose>& poses, uint32_t first, double exposure,
                      const std::vector<float>& distances, VkExtent2D extent)
{
    char line[200];
    std::snprintf(line, sizeof line, "fov %.9g\nexposure %.9g\n", static_cast<double>(poses[0].fov_y), exposure);
    std::string text = line;
    for (size_t i = 0; i < poses.size(); ++i) {
        const CameraPose& p = poses[i];
        std::snprintf(line, sizeof line, "%zu %.9g %.9g %.9g %.9g %.9g\n", first + i, static_cast<double>(p.position.x), static_cast<double>(p.position.y),
                      static_cast<double>(p.position.z), static_cast<double>(p.yaw), static_cast<double>(p.pitch));
        text += line;
    }
    std::ofstream file(folder / "film.txt", std::ios::binary);
    file << text;
    FloatImage image = {extent.width, extent.height, {}};
    for (const float d : distances) image.rgb.insert(image.rgb.end(), {d, d, d});
    return file.flush().good() && write_pfm(folder / "distance.pfm", image);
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
        {"sky", 1.0f}, {"night", 0.0f}, {"clouds", 0.0f}, {"city", 1.0f}, {"city_azimuth", 180.0f}, {"stars", 0.0f}, {"moon", 0.0f},
        {"sun_size", 0.0f}, {"sun_strength", 3.0f}, {"sun_azimuth", 47.49f}, {"sun_elevation", 36.39f}, {"exposure", 0.0f},
        {"seed", 0.0f}, {"break", 0.0f}, {"view", 0.0f}, {"jitter", 0.0f}, {"rt_sum", 0.0f}, {"denoise", 1.0f},
        {"time", -1.0f}, {"animate", 1.0f}, {"from", 0.0f}, {"animation", -1.0f}};
    const RealtimeSettings p;
    const DenoiserSettings d;
    const MovingShadowSettings m;
    const FogSettings no_fog;
    const auto as_float = [](uint32_t x) { return static_cast<float>(x); };
    set.insert({{"rt_bounces", as_float(p.bounces)}, {"rt_metal_bounces", as_float(p.more_for_metal)}, {"rt_sky_ray", p.sky_ray ? 1.0f : 0.0f}, {"rt_later_sky", p.later_sky_rays ? 1.0f : 0.0f},
                {"rt_clamp", p.most_light}, {"rt_mirrors", p.mirrors ? 1.0f : 0.0f}, {"rt_mirror_blur", as_float(p.mirror_blur)},
                {"lights", 1.0f}, {"light_regions", 1.0f}, {"rt_light_candidates", as_float(p.light_candidates)}, {"rt_later_candidates", as_float(p.later_candidates)}, {"rt_seldom_lamps", 1.0f}, {"rt_lamps_by_chance", as_float(p.lamps_by_chance)},
                {"denoise_steps", as_float(d.stages)}, {"denoise_frames", as_float(d.most_frames)}, {"denoise_passes", as_float(d.passes)},
                {"denoise_difference", d.difference}, {"denoise_old_light", d.old_light},
                {"file_lamps", 1.0f}, {"lamps_apart", 0.0f}, {"moving_shadows", p.moving_shadows ? 1.0f : 0.0f}, {"moving_frames", as_float(m.most_frames)}, {"moving_passes", as_float(m.passes)}, {"moving_softness", m.softness},
                {"steam", 0.0f}, {"particles", 0.0f}, {"flames", 1.0f}, {"sparks", 1.0f}, {"glow", -1.0f}, {"fire_coarse", 0.0f}, {"wind", 0.0f}, {"rain", 0.0f}, {"rings", 1.0f}, {"streaks", 1.0f}, {"splashes", 1.0f}, {"drips", 1.0f}, {"pane_drops", 1.0f}, {"wet", -1.0f}, {"age", 1.0f}, {"fog", no_fog.density}, {"fog_height", no_fog.height}, {"fog_forward", no_fog.forward},
                {"fog_frames", as_float(no_fog.frames)}, {"fog_passes", as_float(no_fog.passes)}, {"fog_lamps", as_float(no_fog.lamps)}});
    FastChoice fast;
    CameraPose start;
    if (argc < 3 || argc % 2 == 0 || !parse_camera_pose(argv[2], start)) return usage("no model or camera");
    VkExtent2D extent = {160, 90};
    CameraPath path;
    uint32_t frames = 1, truth_count = 0, paths_per_pixel = 1, noisy = 0, late_paths = 0;
    double at_most = 0, mean_within = 0, swim_at_most = 0, late_at_most = 0;
    bool exact = false;
    LampScript lamp_script;
    FreeLamps free_lamps;
    std::string truth_file, out, out_before, environment_file, mask_file, mean_file, film;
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
        else if (option == "--late") late_paths = static_cast<uint32_t>(std::clamp(std::atoi(value.c_str()), 1, 4096));
        else if (option == "--late-at-most") late_at_most = std::atof(value.c_str());
        else if (option == "--film") film = value;
        else if (option == "--swim-at-most") swim_at_most = std::atof(value.c_str());
        else if (option == "--mirrored-mask") mask_file = value;
        else if (option == "--at-most") at_most = std::atof(value.c_str());
        else if (option == "--mean-within") mean_within = std::atof(value.c_str());
        else if (option == "--out") out = value;
        else if (option == "--before") out_before = value;
        else if (option == "--fov") start.fov_y = static_cast<float>(std::clamp(std::atof(value.c_str()), 1.0, 120.0));
        else if (option == "--environment") environment_file = value;
        else if (option == "--lamps") {
            if (!read_lamp_script(value, lamp_script)) return 1;
        } else if (option == "--exact") exact = value == "1";
        else return usage("unknown option");
    }
    if (!film.empty() && noisy == 0) return usage("--film writes the pictures that --noise looks at");
    noisy = std::min(noisy, frames);
    if (std::error_code failed; !film.empty() && !std::filesystem::create_directories(film, failed) && failed) return usage("no such folder can be made");
    static Scene scene;
    EnvironmentData environment;
    const bool night = set["night"] != 0 && environment_file.empty();
    const auto surroundings = [&](EnvironmentData& out) {
        if (!environment_file.empty()) return environment_read(environment_file, out);
        if (!night) return environment_build_sky(out);
        return environment_build_night({.clouds = set["clouds"], .city = set["city"], .city_azimuth = set["city_azimuth"], .stars = set["stars"]}, out);
    };
    const bool burns = set["particles"] != 0;
    const ParticleLines particles = burns || set["wind"] != 0 ? particles_of_model(argv[1]) : ParticleLines();
    std::vector<Plume> plumes = plumes_of_model(argv[1]);
    if (!load(argv[1], scene, set["animation"], burns ? flame_lamps(particles, -1) : std::vector<LightTriangle>(), static_cast<uint32_t>(std::max(set["break"], 0.0f))) || !surroundings(environment)) return 1;
    plumes_find_wind(plumes, rain_map_build(scene.data));
    std::vector<Flicker> flickers = flickers_of(particles, scene.data);
    // As flame_lamps_record and flicker_record, for a lamp that is one colour all over as well.
    const auto burn = [&](double clock) {
        const float glow = set["glow"];
        const std::vector<LightTriangle> flames = flame_lamps(particles, clock);
        for (size_t i = 0; i < flames.size(); ++i) scene.lights.lights[i].light = flames[i].light * (set["flames"] == 0 ? 0.0f : glow >= 0 ? glow : 1.0f);
        for (const Flicker& f : flickers) {
            const glm::vec3 light = f.emissive * (glow >= 0 ? glow : glow_level(particles, f.follows, clock));
            for (int k = 0; k < 3; ++k) scene.materials[f.material].emissive[k] = light[k];
            for (LightTriangle& l : scene.lights.lights) {
                if (l.instance != kNoLight && scene.data.primitives[scene.data.instances[l.instance].primitive].material == f.material) l.flags |= kLightVaries;
            }
        }
    };

    const auto count = [&](const char* name) { return static_cast<uint32_t>(std::max(set[name], 0.0f)); };
    const float azimuth = glm::radians(set["sun_azimuth"]), elevation = glm::radians(set["sun_elevation"]);
    const PathLight light = {.to_sun = {std::sin(azimuth) * std::cos(elevation), std::sin(elevation), std::cos(azimuth) * std::cos(elevation),
                                        std::tan(glm::radians(set["sun_size"]) * 0.5f)},
                             .sun_light = glm::vec4(night ? moon_light(set["moon"]) : glm::vec3(1.0f, 0.96f, 0.90f) * set["sun_strength"], set["sky"])};
    const Settings settings = {
        .paths = {.bounces = count("rt_bounces"), .more_for_metal = count("rt_metal_bounces"), .sky_ray = set["rt_sky_ray"] != 0, .free_apart = set["lamps_apart"] != 0, .mirrors = set["rt_mirrors"] != 0 && set["rt_sum"] == 0, .mirror_blur = count("rt_mirror_blur"),
                  .later_sky_rays = set["rt_later_sky"] != 0, .light_candidates = set["lights"] != 0 ? count("rt_light_candidates") : 0,
                  .later_candidates = set["lights"] != 0 ? count("rt_later_candidates") : 0, .lamps_by_chance = count("rt_lamps_by_chance"), .moving_shadows = set["moving_shadows"] != 0 && set["rt_sum"] == 0 && (set["view"] == 0 || set["view"] == 18), .most_light = set["rt_clamp"], .seed = count("seed"), .mistake = count("break"),
                  .features = fast_possible(fast_features(fast, set["rt_sum"] == 0, kFastRealtime), true, false,
                                            scene.compact.placed && count("break") != kBreakNotPlaced,
                                            scene.compact.bent)},
        .denoiser = {.stages = count("denoise_steps"), .most_frames = count("denoise_frames"), .passes = count("denoise_passes"),
                     .difference = set["denoise_difference"], .old_light = set["denoise_old_light"], .mistake = count("break")},
        .fog = {.density = set["fog"], .height = set["fog_height"], .forward = set["fog_forward"], .lamps = set["lights"] != 0 ? count("fog_lamps") : 0, .frames = count("fog_frames"),
                .passes = count("fog_passes"), .mistake = count("break")},
        .steam = {.amount = set["steam"]},
        .plumes = plumes,
        .burns = burns,
        .particles = particles,
        .fire = {.flames = set["flames"] != 0, .sparks = set["sparks"] != 0, .wind = set["wind"] != 0, .mistake = count("break")},
        .fire_coarse = set["fire_coarse"] != 0,
        .rain = set["rain"],
        .wet = set["wet"] >= 0 ? set["wet"] : set["rain"] > 0 ? 1.0f : 0.0f,
        .age = std::clamp(set["age"], 0.0f, 1.0f),
        .seldom_lamps = std::max(set["rt_seldom_lamps"], 0.0f),
        .rings = count("rings"),
        .streaks = set["streaks"] != 0,
        .splashes = set["splashes"] != 0,
        .drips = set["drips"] != 0,
        .pane_drops = set["pane_drops"] != 0,
        .denoise = set["denoise"] != 0,
        .add_up = set["rt_sum"] != 0,
        .jitter = set["jitter"] != 0,
        .paths_per_pixel = paths_per_pixel,
        .exact = exact,
        .view = count("view"),
        .shadows = {.most_frames = count("moving_frames"), .passes = count("moving_passes"), .softness = set["moving_softness"], .show = set["view"] == 18, .mistake = count("break")},
    };

    const LightListData& lights = scene.lights;
    const LightRegionsData region_data = light_regions_build(lights, scene.data);
    if (const std::string problem = light_regions_problem(lights, region_data); !problem.empty()) {
        std::printf("the regions of the lights are wrong: %s\n", problem.c_str());
        return 1;
    }
    const LightRegionsRef regions = light_regions_ref(region_data, address(region_data.groups), address(region_data.group_of), address(region_data.members),
                                                      address(region_data.slots), address(region_data.arrives));
    FileLamps file_lamps = {scene.data.lamps, {}};
    static Renderer renderer(scene, lights, set["light_regions"] != 0 ? &regions : nullptr, environment, extent, light, count("break"));
    renderer.fill(path_from_text(argv[1]));
    std::unique_ptr<Renderer> other;
    Settings other_settings = settings;
    other_settings.paths.seed += 1337;
    if (noisy > 0) other = std::make_unique<Renderer>(scene, lights, set["light_regions"] != 0 ? &regions : nullptr, environment, extent, light, count("break"));
    Noise noise;
    // For --late: every picture that is asked for with many paths and the same random numbers.
    std::unique_ptr<Renderer> many;
    Settings many_settings = settings;
    many_settings.denoise = many_settings.paths.moving_shadows = false;
    many_settings.paths.mistake = 61;       // kFrozenNoise
    many_settings.paths_per_pixel = late_paths;
    if (late_paths > 0) many = std::make_unique<Renderer>(scene, lights, set["light_regions"] != 0 ? &regions : nullptr, environment, extent, light, count("break"));
    LateLight late;
    std::vector<uint8_t> mask;      // where something that moves was seen in a mirror
    std::vector<CameraPose> film_poses;
    std::vector<float> film_distances;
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
        if (burns) burn(clock);
        file_lamps_play(file_lamps, scene.moving.nodes, set["file_lamps"] != 0, free_lamps);
        lamp_script_play(lamp_script, clock, camera_view(pose), free_lamps);
        for (Renderer* r : {&renderer, other.get(), many.get()}) if (r) r->lamps(free_lamps);
        if (many && (frame + 1 == frames || frame + 16 == frames)) {
            many->draw(pose, before, since_cut, clock, many_settings);
            if (frame + 16 == frames) late = {LateLight::means(light_of(*many, many_settings), extent), many->depth().pixels};
        }
        if (other) other->draw(pose, before, since_cut, clock, other_settings);
        if (frame > 0 && frame + 1 == frames && !out_before.empty() && !write(out_before, light_of(renderer, settings), extent, set["exposure"])) return 1;
        renderer.draw(pose, before, since_cut++, clock, settings);
        mask.resize(size_t{extent.width} * extent.height);
        for (size_t i = 0; i < mask.size(); ++i) {
            const float way = renderer.mirror_place.pixels[i].a;    // 0: no mirror, 50000 or more: it shows the sky
            mask[i] = mask[i] || (way > 0 && way < 50000 && glm::vec3(renderer.mirror_came.pixels[i]) != glm::vec3(0));
        }
        if (other) noise.add(renderer, *other, extent, set["exposure"], frame + noisy >= frames);
        if (!film.empty() && frame + noisy >= frames) {
            for (const auto& [name, drawn] : {std::pair("a", &renderer), std::pair("b", other.get())}) {
                char file[32];
                std::snprintf(file, sizeof file, "%s_%04u.pfm", name, frame);
                if (!write((std::filesystem::path(film) / file).string(), light_of(*drawn, settings), extent, 0)) return 1;
            }
            if (film_poses.size() == (count("break") == kFilmOfTheStart ? 0 : noisy / 2)) film_distances = renderer.distances(count("break"));
            film_poses.push_back(count("break") == kFilmStandsStill ? start : pose);
        }
        before = pose;
    }
    const std::vector<glm::dvec3> picture = light_of(renderer, settings);
    const double missing = many && !late.then.empty() ? late.judge(picture, light_of(*many, many_settings), many->depth(), many->mirror_place, extent) : 1;
    const glm::dvec3 mean = mean_of(picture);
    std::printf("real-time paths on the CPU: %u frames, %u paths dropped, %u rays cut off, %u accesses outside a picture, mean light %.5f %.5f %.5f\n", frames,
                renderer.dropped.load(), renderer.cut_off.load(), CpuImage::faults.load(), mean.r, mean.g, mean.b);
    std::printf("%.3f rays per pixel and frame, %zu lights\n", static_cast<double>(renderer.rays) / (static_cast<double>(extent.width) * extent.height * frames),
                lights.lights.size());
    if (!mean_file.empty() && !write_pfm(mean_file, noise.mean)) return 1;
    if (renderer.ring_tiles > 0) {
        std::printf("rings touch %u of %u tiles of 8x8 pixels\n", renderer.ring_tiles, (extent.width + 7) / 8 * ((extent.height + 7) / 8));
    }
    if (noise.changes > 0) {
        std::printf("noise: pixels %.3f, flicker %.3f, swim %.3f\n", std::sqrt(noise.pixels / noise.pictures), std::sqrt(noise.flicker / noise.changes),
                    std::sqrt(noise.swim / noise.changes));
    }
    if (renderer.dropped + CpuImage::faults > 0) return 1;
    if (late_at_most > 0) {
        const bool in_time = 100 * missing <= late_at_most;
        std::printf("light %s: %.0f %% of all changes are missing\n", in_time ? "in time" : "LATE", 100 * missing);
        if (!in_time) return 1;
    }
    if (!film.empty() && !write_film_notes(film, film_poses, frames - noisy, set["exposure"], film_distances, extent)) return 1;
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
