#include "base/realtime_paths.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/fast_paths.h"
#include "base/layouts.h"
#include "base/log.h"
#include "base/vk_util.h"

#include <algorithm>
#include <chrono>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <format>

namespace {

static_assert(offsetof(RealtimeFrame, options) == sizeof(PathFrame) && sizeof(PathFrame) % 16 == 0 &&
              sizeof(RealtimeFrame) == sizeof(PathFrame) + 32 + sizeof(WaysRef));

// Must match PathsPush in shaders/realtime_paths.slang.
struct PathsPush {
    VkDeviceAddress frame;
    uint32_t first_row, row_count;
    uint32_t first_column = 0, column_count = 0;
};

// PathCounters in shaders/pathtrace.slang.
struct Counters {
    uint32_t dropped, gave_up;
};

// Bindings after the G-buffer's, in both shaders.
constexpr uint32_t kWorld = 6, kDiffuseOut = 7, kSpecularOut = 8, kSunOut = 9, kDiffuseIn = 10, kSpecularIn = 11, kSunIn = 12,
                   kHistoryIn = 13, kSum = 14, kMirrorPlace = 15, kMirrorNormals = 16, kMirrorColor = 17, kMirrorDirect = 18,
                   kMirrorCame = 19, kMirrorLevelsOut = 20, kMirrorLevelsIn = 21, kBetween = 22, kPane = 23,
                   kLostLight = 24, kShadowWay = 25, kMoved = 26, kWholeLight = 27, kSheets = 28, kFrame = 29,     // only paths
                   kFreeLight = 30, kFreeOver = 31,
                   kFreeCalm = 24, kBlockedIn = 30,         // in cs_lay_over, which knows no lost light and no free_light
                   kBlockedOut = kLostLight;                // in free_light.slang, which knows none either
constexpr uint32_t kMirrorLevels = 6;       // the same in shaders/realtime_compose.slang

std::array<GpuImage*, 9> signal_images(LightSignals& s)
{
    return {&s.diffuse_light, &s.specular_light, &s.sun_visibility, &s.mirror_place, &s.mirror_normals, &s.mirror_color,
            &s.mirror_direct, &s.past_mirror_place, &s.past_mirror_normals};
}

std::array<GpuImage*, 4> images_of_free_lamps(LightSignals& s) { return {&s.free_light, &s.free_over, &s.free_blocked, &s.free_calm}; }

// Those that exist only where something can move; all but the first only where something leaves its place.
std::array<GpuImage*, 4> images_of_movement(LightSignals& s) { return {&s.mirror_came, &s.lost_light, &s.whole_light, &s.shadow_way}; }

void collect_counters(Gpu& gpu, RealtimePaths& paths, uint32_t slot)
{
    GpuBuffer& buffer = paths.counters[slot];
    if (!buffer.mapped) return;
    vmaInvalidateAllocation(gpu.allocator, buffer.allocation, 0, VK_WHOLE_SIZE);
    Counters counted = {};
    std::memcpy(&counted, buffer.mapped, sizeof(counted));
    if (counted.dropped + counted.gave_up == 0) return;
    if (paths.dropped == 0 && counted.dropped > 0) log_warn("real-time paths: {} paths came to no plain number", counted.dropped);
    paths.dropped += counted.dropped;
    paths.gave_up += counted.gave_up;
    const Counters zero = {};
    buffer_write(gpu, buffer, &zero, sizeof(zero));
}

bool make_shaders(Gpu& gpu, VkPipelineLayout layout, uint32_t features, bool pool, TraceShaders& out)
{
    const bool small = (features & kSmallGroups) != 0;
    const auto make = [&](const char* entry, VkPipeline& pipeline) { return compute_pipeline_create(gpu, "realtime_paths.spv", entry, layout, pipeline, features); };
    return make(small ? "cs_paths_small" : "cs_paths", out.paths) && make(small ? "cs_mirrors_small" : "cs_mirrors", out.mirrors) &&
           ((features & kPanesInShader) == 0 || (make(small ? "cs_panes_small" : "cs_panes", out.panes) && make("cs_find_panes", out.find_panes))) &&
           ((features & kClearInShader) == 0 || compute_pipeline_create(gpu, "clear_paths.spv", small ? "cs_clear_small" : "cs_clear", layout, out.clear, features)) &&
           ((features & kClearInShader) == 0 || !pool || compute_pipeline_create(gpu, "clear_paths.spv", small ? "cs_clear_small" : "cs_clear", layout, out.pool, features | kPoolAlone));
}
// While others are made too (PipelineBatch), a handle is there only when all are. So each is made where it stays.
bool make_variant(Gpu& gpu, RealtimePaths& paths, uint32_t features, bool pool)
{
    return make_shaders(gpu, paths.layout, features, pool, paths.trace[features]);
}
// book-begin: made-soon
// Whether the shaders with free lamps are there. If not, they are being made.
bool free_shaders_there(Gpu& gpu, RealtimePaths& paths, uint32_t features, bool pool)
{
    if (paths.patient || paths.trace.contains(features)) return true;
    SoonShaders& soon = paths.soon[features];           // a map: it stays where it is, whatever else is added
    if (!soon.making.valid()) {
        log_info("real-time paths: shaders for lamps that come and go are made beside the pictures");
        soon.making = std::async(std::launch::async, [&gpu, layout = paths.layout, features, pool, &soon] { return make_shaders(gpu, layout, features, pool, soon.shaders); });
    }
    if (soon.making.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
    if (!soon.making.get()) log_error("real-time paths: no pipeline for {}, going on without", fast_text(features));
    paths.trace[features] = soon.shaders;
    paths.soon.erase(features);
    return true;
}
// book-end: made-soon

// The pipelines for these features, or the plain ones if they cannot be had.
TraceShaders trace_shaders(Gpu& gpu, RealtimePaths& paths, uint32_t& features, bool pool)
{
    if ((features & kFreeInShader) != 0 && !free_shaders_there(gpu, paths, features, pool)) features &= ~uint32_t{kFreeInShader};
    if (!paths.trace.contains(features)) {
        log_info("real-time paths: shaders for {} are made while a picture waits", fast_text(features));
        if (!make_variant(gpu, paths, features, pool)) log_error("real-time paths: no pipeline for {}, going on without", fast_text(features));
    }
    const TraceShaders& t = paths.trace[features];
    const bool panes = (features & kPanesInShader) != 0;
    if (!t.paths || !t.mirrors || (panes && (!t.find_panes || !t.panes)) || ((features & kClearInShader) != 0 && (!t.clear || (pool && !t.pool)))) features = 0;
    return paths.trace[features];
}

// The light of free lamps on what one sees, and what lays it over the picture. The features that the first of these shaders asks for.
constexpr uint32_t kFreeLightAsks = kSmallGroups | kPanesInShader | kClearInShader | kLeavesInShader | kBareInShader;
// If the paths' own shaders for such lamps are there already, because the scene has had some from the start, this small one is waited for: else the picture would wait
// for the paths' shaders without them, which are large.
bool free_light_there(Gpu& gpu, RealtimePaths& paths, uint32_t features)
{
    const bool patient = paths.patient || paths.trace.contains(features);
    features &= kFreeLightAsks;
    return paths.free_light[features].there(gpu, paths.layout, {{"free_light.spv", (features & kSmallGroups) != 0 ? "cs_free_light_small" : "cs_free_light", features}, {"realtime_compose.spv", "cs_lay_over"}}, patient);
}

// Their images.
bool free_images_there(Gpu& gpu, RealtimePaths& paths, VkCommandBuffer cmd, bool apart)
{
    LightSignals& s = paths.signals;
    for (GpuImage* image : images_of_free_lamps(s)) {
        if (image->image || (image != &s.free_light && !apart)) continue;
        if (!image_create(gpu, {.extent = s.diffuse_light.extent, .format = kHdrFormat, .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT}, *image)) return false;
        image_to_general(cmd, *image);
    }
    return true;
}

bool make_open_sky(Gpu& gpu, const RealtimePaths& paths, uint32_t features, OpenSkyShaders& out)
{
    const bool small = (features & kSmallGroups) != 0;
    const uint32_t without_lamps = features & ~uint32_t{kLampsInShader};
    return compute_pipeline_create(gpu, "realtime_paths.spv", small ? "cs_paths_small" : "cs_paths", paths.layout, out.paths, without_lamps) &&
           compute_pipeline_create(gpu, "realtime_paths.spv", small ? "cs_mirrors_small" : "cs_mirrors", paths.layout, out.mirrors, without_lamps);
}
// book-begin: made-beside
// Null as long as they are not there.
const OpenSkyShaders* open_sky_shaders(Gpu& gpu, RealtimePaths& paths, uint32_t features)
{
    OpenSkyShaders& o = paths.open_sky[features];           // a map: it stays where it is, whatever else is added
    if (!o.ready) {
        if (!o.making.valid()) {
            log_info("real-time paths: a second shader for what lies under the open sky is made{}", paths.patient ? "" : " beside the pictures");
            o.making = std::async(std::launch::async, [&gpu, &paths, features, &o] { return make_open_sky(gpu, paths, features, o); });
        }
        if (!paths.patient && o.making.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return nullptr;
        o.ready = true;
        if (!o.making.get()) log_warn("real-time paths: no second shader for {}, one does all", fast_text(features));
    }
    return o.paths && o.mirrors ? &o : nullptr;
}
// book-end: made-beside

}   // namespace

void realtime_open_sky_prepare(Gpu& gpu, RealtimePaths& paths, uint32_t features)
{
    if (paths.open_sky.contains(features)) return;
    paths.open_sky[features].ready = make_open_sky(gpu, paths, features, paths.open_sky[features]);
}

// book-begin: bands
RealtimeSettings realtime_settings_checked(RealtimeSettings s, VkExtent2D extent)
{
    const uint64_t pixels = std::max<uint64_t>(uint64_t{extent.width} * extent.height, 1);
    s.bounces = std::clamp(s.bounces, 1u, kMaxRealtimeBounces);
    s.more_for_metal = std::min(s.more_for_metal, kMaxMoreForMetal);
    s.light_candidates = std::min(s.light_candidates, kMaxLightCandidates);
    s.later_candidates = std::min(s.later_candidates, kMaxLightCandidates);
    const auto too_much = [&] { return pixels * realtime_rays(s) > kMaxPictureRays; };
    if (too_much()) s.later_sky_rays = false;
    if (too_much()) s.mirrors = false;
    for (uint32_t* candidates : {&s.later_candidates, &s.light_candidates}) {
        if (too_much()) *candidates = 0;
    }
    while (s.bounces > 1 && too_much()) --s.bounces;
    if (!(s.most_light > 0.0f) || !std::isfinite(s.most_light)) s.most_light = 0.0f;
    return s;
}

std::string realtime_settings_less(const RealtimeSettings& wanted, const RealtimeSettings& traced)
{
    std::string less;
    const auto add = [&](bool left_out, const std::string& what) {
        if (left_out) less += (less.empty() ? "" : ", ") + what;
    };
    add(wanted.later_sky_rays && !traced.later_sky_rays, "no sky rays from later surfaces");
    add(wanted.mirrors && !traced.mirrors, "mirrors are not looked through");
    add(traced.light_candidates < wanted.light_candidates, "lamps are found by chance");
    add(traced.light_candidates == wanted.light_candidates && traced.later_candidates < wanted.later_candidates, "later surfaces find lamps by chance");
    add(traced.bounces < wanted.bounces, std::format("paths touch {} surfaces instead of {}", traced.bounces, wanted.bounces));
    return less;
}

std::vector<PathBand> realtime_bands(VkExtent2D extent, const RealtimeSettings& settings)
{
    const RealtimeSettings s = realtime_settings_checked(settings, extent);
    const uint64_t rows = kMaxPathSegmentsPerDispatch / (uint64_t{std::max(extent.width, 1u)} * realtime_segments(s));
    const uint32_t most = static_cast<uint32_t>(rows >= 8 ? rows / 8 * 8 : 8);   // whole groups of 8x8
    std::vector<PathBand> bands;
    for (uint32_t row = 0; row < extent.height; row += most) bands.push_back({row, std::min(most, extent.height - row), 0});
    return bands;
}
// book-end: bands

bool realtime_paths_create(Gpu& gpu, VkDescriptorSetLayout textures, RealtimePaths& out)
{
    std::vector<VkDescriptorSetLayoutBinding> bindings;
    for (uint32_t i = kWorld; i <= kPane; ++i) {
        const bool written = (i >= kDiffuseOut && i <= kSunOut) || (i >= kSum && i <= kMirrorLevelsOut) || i == kPane;
        bindings.push_back(set_binding(i, i == kWorld     ? VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR
                              : i == kBetween ? VK_DESCRIPTOR_TYPE_SAMPLER
                              : written   ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE
                                          : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE));
    }
    for (const uint32_t i : {kLostLight, kShadowWay, kMoved, kWholeLight, kFreeLight, kFreeOver}) {
        bindings.push_back(set_binding(i, i == kMoved ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE));
    }
    for (const uint32_t i : {kSheets, kFrame}) {
        bindings.push_back(set_binding(i, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER));
    }
    if (!gbuffer_set_layout_create(gpu, out.set_layout, bindings) ||
        !pass_layout_create(gpu, textures, out.set_layout, sizeof(PathsPush), out.layout)) {
        return false;
    }
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    const Counters zero = {};
    for (uint32_t i = 0; i < kFramesInFlight; ++i) {
        if (!buffer_create(gpu, sizeof(RealtimeFrame), usage | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true, out.frames[i]) ||
            !buffer_create(gpu, sizeof(PaneSheets), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true, out.sheets[i]) ||
            !buffer_create(gpu, sizeof(Counters), usage, true, out.counters[i]) ||
            !buffer_write(gpu, out.counters[i], &zero, sizeof(zero))) {
            return false;
        }
    }
    return picture_sampler_create(gpu, out.between) && compute_pipeline_create(gpu, "realtime_paths.spv", "cs_paths", out.layout, out.trace[0].paths) &&
           compute_pipeline_create(gpu, "realtime_compose.spv", "cs_first_mirrors", out.layout, out.first_mirrors) &&
           compute_pipeline_create(gpu, "realtime_compose.spv", "cs_shrink_mirrors", out.layout, out.shrink_mirrors) &&
           compute_pipeline_create(gpu, "realtime_paths.spv", "cs_mirrors", out.layout, out.trace[0].mirrors) &&
           compute_pipeline_create(gpu, "realtime_compose.spv", "cs_compose", out.layout, out.compose);
}

bool realtime_paths_resize(Gpu& gpu, VkExtent2D extent, RealtimePaths& paths, bool moves, bool travels, bool panes)
{
    for (GpuImage* image : signal_images(paths.signals)) image_destroy(gpu, *image);
    for (GpuImage* image : images_of_movement(paths.signals)) image_destroy(gpu, *image);
    for (GpuImage* image : images_of_free_lamps(paths.signals)) image_destroy(gpu, *image);
    image_destroy(gpu, paths.signals.pane);
    image_destroy(gpu, paths.mirror_levels);
    image_destroy(gpu, paths.sum);
    paths.fresh = true;
    paths.in_sum = 0;
    if (extent.width == 0) return true;
    const VkImageUsageFlags usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    bool ok = true;
    for (GpuImage* image : signal_images(paths.signals)) {
        const VkFormat format = image == &paths.signals.sun_visibility ? VK_FORMAT_R32_SFLOAT : kHdrFormat;
        ok = ok && image_create(gpu, {.extent = extent, .format = format, .usage = usage | VK_IMAGE_USAGE_TRANSFER_DST_BIT}, *image);
    }
    for (GpuImage* image : images_of_movement(paths.signals)) {
        if (image == &paths.signals.mirror_came ? moves : travels) ok = ok && image_create(gpu, {.extent = extent, .format = kHdrFormat, .usage = usage}, *image);
    }
    if (panes) ok = ok && image_create(gpu, {.extent = extent, .format = kHdrFormat, .usage = usage | VK_IMAGE_USAGE_TRANSFER_DST_BIT}, paths.signals.pane);
    // Halves are rounded up, so that together they may be a few pixels higher than the first.
    const VkExtent2D levels = {extent.width + (extent.width + 1) / 2, extent.height + kMirrorLevels};
    ok = ok && image_create(gpu, {.extent = levels, .format = kHdrFormat, .usage = usage}, paths.mirror_levels);
    return ok;
}

void realtime_paths_destroy(Gpu& gpu, RealtimePaths& paths)
{
    for (uint32_t i = 0; i < kFramesInFlight; ++i) {
        collect_counters(gpu, paths, i);
        buffer_destroy(gpu, paths.frames[i]);
        buffer_destroy(gpu, paths.sheets[i]);
        buffer_destroy(gpu, paths.counters[i]);
    }
    if (paths.dropped + paths.gave_up > 0) log_info("real-time paths: {} paths dropped, {} rays cut off", paths.dropped, paths.gave_up);
    for (auto& [features, second] : paths.open_sky) {
        if (second.making.valid()) second.making.wait();
        for (VkPipeline pipeline : {second.paths, second.mirrors}) if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    for (auto& [features, soon] : paths.soon) {
        soon.making.wait();
        paths.trace[features] = soon.shaders;
    }
    for (const auto& [features, t] : paths.trace) {
        for (VkPipeline pipeline : {t.paths, t.mirrors, t.find_panes, t.panes, t.clear, t.pool}) if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    for (auto& [features, shaders] : paths.free_light) shaders.destroy(gpu);
    for (VkPipeline pipeline : {paths.compose, paths.first_mirrors, paths.shrink_mirrors}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (paths.between) vkDestroySampler(gpu.device, paths.between, nullptr);
    if (paths.layout) vkDestroyPipelineLayout(gpu.device, paths.layout, nullptr);
    if (paths.set_layout) vkDestroyDescriptorSetLayout(gpu.device, paths.set_layout, nullptr);
    for (GpuImage* image : signal_images(paths.signals)) image_destroy(gpu, *image);
    for (GpuImage* image : images_of_movement(paths.signals)) image_destroy(gpu, *image);
    for (GpuImage* image : images_of_free_lamps(paths.signals)) image_destroy(gpu, *image);
    image_destroy(gpu, paths.signals.pane);
    image_destroy(gpu, paths.mirror_levels);
    image_destroy(gpu, paths.sum);
    paths = {};
}

uint32_t realtime_features(const RealtimeSettings& s, const PathScene& scene, bool travels)
{
    uint32_t features = fast_possible(s.features, scene.triangles != 0 && scene.first_triangles != 0, false,
                                      scene.shared_triangles && s.mistake != kBreakNotPlaced, scene.deforms) & kFastInRealtime;
    if (s.light_candidates + s.later_candidates > 0) features |= kLampsInShader;
    if (s.later_candidates != 1) features &= ~uint32_t{kOneLamp};
    if ((s.mirrors || s.panes || scene.clear) && scene.moves) features |= kMirrorsMove;
    if (scene.rain.wet > 0.0f) features |= kWetInShader;
    if (ages_show(scene.age)) features |= kAgedInShader;
    if (s.panes) features |= kPanesInShader;
    if (scene.clear) features |= kClearInShader;
    if (scene.leaves != kNoLeaves) features |= scene.leaves == kLeaves ? kLeavesInShader : kBareInShader;
    if (s.moving_shadows && scene.moves && travels) features |= kMovingShadows;
    if (scene.lights.free.count > 0 && s.free_lamps) features |= kFreeInShader;
    return features;
}

void realtime_paths_prepare(Gpu& gpu, RealtimePaths& paths, uint32_t features, bool pool)
{
    if (!paths.trace.contains(features) && !make_variant(gpu, paths, features, pool)) log_warn("real-time paths: no shaders for {}", fast_text(features));
}

// book-begin: draw
void realtime_paths_draw(Gpu& gpu, RealtimePaths& paths, VkCommandBuffer cmd, uint32_t slot, const PathScene& scene,
                         const GBuffer& gbuffer, const GpuImage& hdr, const ViewRays& view, const PathLight& light,
                         uint32_t frame, const RealtimeSettings& settings, const std::function<void()>& first)
{
    LightSignals& out = paths.signals;
    std::swap(out.mirror_place, out.past_mirror_place);
    std::swap(out.mirror_normals, out.past_mirror_normals);
    const VkExtent2D extent = out.diffuse_light.extent;
    RealtimeSettings s = settings;
    if (scene.lights.count == 0) s.light_candidates = s.later_candidates = 0;   // before they are counted
    s.panes = scene.panes && out.pane.image;
    s.free_lamps = scene.lights.free.count > 0;
    // Until everything is there for them, it is as if they were not.
    s.free_lamps = s.free_lamps && free_light_there(gpu, paths, realtime_features(s, scene, out.lost_light.image != VK_NULL_HANDLE)) && free_images_there(gpu, paths, cmd, s.free_apart);
    paths.lays_over = s.free_lamps && s.free_apart;
    s = realtime_settings_checked(s, extent);
    collect_counters(gpu, paths, slot);
    uint32_t features = realtime_features(s, scene, out.lost_light.image != VK_NULL_HANDLE);
    paths.light_features = features & kFreeLightAsks;           // before anything is left out of them
    const TraceShaders trace = trace_shaders(gpu, paths, features, scene.water != 0);
    const OpenSkyShaders* open_sky = nullptr;
    if ((features & kLampsInShader) != 0 && (s.lamps_by_chance == 2 || (s.lamps_by_chance == 1 && scene.rain.squares != 0))) open_sky = open_sky_shaders(gpu, paths, features);
    if ((open_sky != nullptr) != paths.two_shaders) {
        paths.two_shaders = open_sky != nullptr;
        log_info("real-time paths: {}", paths.two_shaders ? "daylight outshines the lamps, a second shader takes what lies under the open sky" : "lamps count again, one shader does all");
    }
    paths.moving_shadows = (features & kMovingShadows) != 0;

    RealtimeFrame data = {
        .paths =
            {
                .view = view,
                .light = light,
                .options = {s.bounces, s.seed, s.mistake, s.more_for_metal},
                .limits = {s.most_light, static_cast<float>(features), static_cast<float>(s.mirror_blur), s.mirrors ? 1.0f : 0.0f},
                .vertices = scene.vertices,
                .indices = scene.indices,
                .instances = scene.instances,
                .materials = scene.materials,
                .counters = paths.counters[slot].address,
                .environment = scene.environment,
                .triangles = scene.triangles,
                .first_triangles = scene.first_triangles,
                .lights = scene.lights,
                .rain = scene.rain,
                .age = scene.age,
                .water = scene.water,
                .behind_glass = scene.water ? 2u : 0u,
                .air = scene.air,
                .shade = scene.shade,
            },
        .options = {frame, s.sky_ray ? 1u : 0u, s.later_sky_rays ? 1u : 0u, s.later_candidates},
        .show = {0, 0, open_sky ? 1 : 0, 0},
        .ways = scene.ways,
    };
    data.paths.lights.candidates = s.light_candidates;
    if (!s.free_lamps) data.paths.lights.free = {};
    data.paths.lights.free.apart = paths.lays_over ? 1 : 0;
    paths.soft_mirrors = s.mirrors && s.mirror_blur > 0;
    buffer_write(gpu, paths.frames[slot], &data, sizeof(data));
    buffer_write(gpu, paths.sheets[slot], &scene.pane_sheets, sizeof(scene.pane_sheets));

    // The previous frame's passes must have finished with the images.
    if (paths.fresh) {
        // They start with nothing in them, not with what the memory held before.
        const float empty = paths.show_unwritten ? -10000.0f : 0.0f;
        const VkClearColorValue nothing = {.float32 = {empty, empty, empty, 0}}, none = {};
        const VkImageSubresourceRange all = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        for (const GpuImage* image : signal_images(out)) image_to_general(cmd, *image);
        memory_barrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        // The colour of what a mirror shows is multiplied by its light: below 0 both would be bright together.
        for (const GpuImage* image : signal_images(out)) vkCmdClearColorImage(cmd, image->image, VK_IMAGE_LAYOUT_GENERAL, image == &out.mirror_color ? &none : &nothing, 1, &all);
        memory_barrier(cmd, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                       VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT | VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
        for (const GpuImage* image : images_of_movement(out)) {
            if (image->image) image_to_general(cmd, *image);
        }
        if (out.pane.image) image_to_general(cmd, out.pane);
        image_to_general(cmd, paths.mirror_levels);
        paths.fresh = false;
    }
    compute_barrier(cmd);
    const bool panes = (features & kPanesInShader) != 0;
    if (panes) {
        // No pane anywhere, until cs_panes finds one.
        const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, clear = VK_PIPELINE_STAGE_2_CLEAR_BIT;
        const VkAccessFlags2 both = VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
        const VkClearColorValue nothing = {};
        const VkImageSubresourceRange all = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        memory_barrier(cmd, compute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, clear, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        vkCmdClearColorImage(cmd, out.pane.image, VK_IMAGE_LAYOUT_GENERAL, &nothing, 1, &all);
        memory_barrier(cmd, clear, VK_ACCESS_2_TRANSFER_WRITE_BIT, compute, both);
    }

    const WorldEntry world(kWorld, scene.tlas);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, paths.layout, 0, 1, &scene.textures, 0, nullptr);
    const VkDescriptorBufferInfo sheets = {.buffer = paths.sheets[slot].buffer, .range = VK_WHOLE_SIZE};
    const VkDescriptorBufferInfo whole_frame = {.buffer = paths.frames[slot].buffer, .range = sizeof(RealtimeFrame)};
    const VkWriteDescriptorSet more[] = {world.entry,
                                         uniform_entry(kSheets, sheets),
                                         uniform_entry(kFrame, whole_frame)};
    gbuffer_push(cmd, paths.layout, 1, gbuffer, hdr, more);
    const PassImage images[] = {{kDiffuseOut, &out.diffuse_light, true}, {kSpecularOut, &out.specular_light, true}, {kSunOut, &out.sun_visibility, true},
                                {kMirrorPlace, &out.mirror_place, true}, {kMirrorNormals, &out.mirror_normals, true},
                                {kMirrorColor, &out.mirror_color, true}, {kMirrorDirect, &out.mirror_direct, true},
                                // Something has to be bound; without kMirrorsMove nobody writes it.
                                {kMirrorCame, out.mirror_came.image ? &out.mirror_came : &out.mirror_direct, true},
                                {kLostLight, out.lost_light.image ? &out.lost_light : &out.mirror_direct, true},
                                {kWholeLight, out.whole_light.image ? &out.whole_light : &out.mirror_direct, true},
                                {kShadowWay, out.shadow_way.image ? &out.shadow_way : &out.mirror_direct, true},
                                {kFreeLight, out.free_light.image ? &out.free_light : &out.mirror_direct, true},
                                {kFreeOver, out.free_over.image ? &out.free_over : &out.mirror_direct, true},
                                {kPane, panes ? &out.pane : &out.mirror_direct, true}};
    pass_images_push(cmd, paths.layout, images);
    const VkDescriptorImageInfo moved_info = {.imageView = (gbuffer.moved.image ? gbuffer.moved : gbuffer.motion).view,
                                              .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    const VkWriteDescriptorSet moved = image_entry(kMoved, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, moved_info);
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, paths.layout, 1, 1, &moved);
    // book-begin: draw-panes
    // Panes first, for the others have to know in which pixels one is seen. The
    // areas have no pixel in common.
    const uint32_t group_rows = (features & kSmallGroups) != 0 && s.mistake != kBreakRowsMissing ? 4 : 8;
    const auto within = [&](const std::vector<VkRect2D>& areas, VkPipeline pipeline, uint32_t rows) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        for (const VkRect2D& area : areas) {
            for (const PathBand& band : realtime_bands(area.extent, s)) {
                const PathsPush push = {paths.frames[slot].address, static_cast<uint32_t>(area.offset.y) + band.first_row, band.row_count,
                                        static_cast<uint32_t>(area.offset.x), area.extent.width};
                vkCmdPushConstants(cmd, paths.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
                vkCmdDispatch(cmd, (area.extent.width + 7) / 8, (band.row_count + rows - 1) / rows, 1);
            }
        }
    };
    if (panes && !scene.pane_areas.empty()) {
        within(scene.pane_areas, trace.find_panes, 8);
        compute_barrier(cmd);
        within(scene.pane_areas, trace.panes, group_rows);
        // The paths need nothing of this. But side by side both take longer: 0.13 ms of 2.7
        // where the panes of 64 lanes may be in view, 0.02 with one lane (RTX 3080).
        compute_barrier(cmd);
    }
    // book-end: draw-panes
    // In portions, so that the GPU can be interrupted. They write different
    // rows, and the three shaders different pixels: none has to wait. Except with
    // panes and a sun: cs_paths writes its colour into the image in which
    // cs_mirrors looks for panes.
    if (first) {
        first();                    // it has bound buffers and images of its own
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, paths.layout, 0, 1, &scene.textures, 0, nullptr);
        gbuffer_push(cmd, paths.layout, 1, gbuffer, hdr, more);
        pass_images_push(cmd, paths.layout, images);
        vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, paths.layout, 1, 1, &moved);
    }
    // Lamps that come and go, on what one sees: few rays, sent off before the many. Nobody waits for them until the picture is put together.
    if (s.free_lamps) {
        const auto lend = [&](const GpuImage& image) {          // there are only so many places for images
            const PassImage one[] = {{kBlockedOut, &image, true}};
            pass_images_push(cmd, paths.layout, one);
        };
        if (paths.lays_over) lend(out.free_blocked);
        within({{{0, 0}, extent}}, paths.free_light[paths.light_features][0], (paths.light_features & kSmallGroups) != 0 ? 4 : 8);
        if (paths.lays_over) lend(out.lost_light.image ? out.lost_light : out.mirror_direct);
    }
    const bool coloured_sun = panes && glm::any(glm::greaterThan(glm::vec3(light.sun_light), glm::vec3(0.0f)));
    // Of two that share the picture each leaves the other's pixels alone (others_business), so they need not wait for each other either.
    std::vector<VkPipeline> pipelines = {trace.paths, trace.mirrors};
    if (open_sky) pipelines = {open_sky->paths, trace.paths, open_sky->mirrors, trace.mirrors};
    const size_t first_mirrors = pipelines.size() / 2;
    for (size_t i = 0; i < pipelines.size(); ++i) {
        const VkPipeline pipeline = pipelines[i];
        if (coloured_sun && i == first_mirrors) compute_barrier(cmd);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        for (const PathBand& band : realtime_bands(extent, s)) {
            const PathsPush push = {paths.frames[slot].address, band.first_row, band.row_count};
            vkCmdPushConstants(cmd, paths.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
            vkCmdDispatch(cmd, (extent.width + 7) / 8, (band.row_count + group_rows - 1) / group_rows, 1);
        }
    }
    // The same for pixels that show glass or water; the other two leave them alone. (Sent off before them it held them up:
    // 0.4 ms more in the lane, on an RTX 3080.)
    if ((features & kClearInShader) != 0) {
        within(scene.clear_areas, trace.clear, group_rows);         // few pixels; while the last of them are at work, the pool's begin
        if (trace.pool) within(scene.pool_areas, trace.pool, group_rows);
    }
}
// book-end: draw

FilteredLight unfiltered(const RealtimePaths& paths)
{
    const LightSignals& s = paths.signals;
    return {&s.diffuse_light, &s.specular_light, &s.sun_visibility, &s.diffuse_light};
}

const GpuImage* realtime_lay_over(RealtimePaths& paths, VkCommandBuffer cmd, uint32_t slot, const GBuffer& gbuffer, const GpuImage& hdr)
{
    if (!paths.lays_over) return nullptr;
    const VkExtent2D extent = hdr.extent;
    gbuffer_push(cmd, paths.layout, 1, gbuffer, hdr);
    const PassImage images[] = {{kFreeCalm, &paths.signals.free_calm, true}, {kFreeOver, &paths.signals.free_over, true}, {kBlockedIn, &paths.signals.free_blocked, true},
                                {kPane, paths.signals.pane.image ? &paths.signals.pane : &paths.signals.mirror_direct, true}};
    pass_images_push(cmd, paths.layout, images);
    const PathsPush push = {paths.frames[slot].address, 0, 0};
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, paths.free_light[paths.light_features][1]);
    vkCmdPushConstants(cmd, paths.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
    vkCmdDispatch(cmd, (extent.width + 7) / 8, (extent.height + 7) / 8, 1);
    compute_barrier(cmd);
    return &paths.signals.free_calm;
}

bool realtime_compose(Gpu& gpu, RealtimePaths& paths, VkCommandBuffer cmd, uint32_t slot, const GBuffer& gbuffer,
                      const GpuImage& hdr, const FilteredLight& light, uint32_t view, bool add_up)
{
    const VkExtent2D extent = hdr.extent;
    if (!paths.sum.image) {
        // The descriptor must name something even while nothing is added up.
        const VkExtent2D size = add_up ? extent : VkExtent2D{1, 1};
        if (!image_create(gpu, {.extent = size, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT},
                          paths.sum)) {
            return false;
        }
        image_to_general(cmd, paths.sum);
    }
    add_up = add_up && paths.sum.extent.width == extent.width && paths.sum.extent.height == extent.height;
    paths.in_sum = add_up ? paths.in_sum + 1 : 0;

    // Added to what realtime_paths_draw wrote for this frame; the GPU has not
    // seen either yet.
    const glm::uvec2 show = {view, paths.in_sum};           // and not the third number: the paths, which come before this on the card, have not read it yet
    std::memcpy(static_cast<char*>(paths.frames[slot].mapped) + offsetof(RealtimeFrame, show), &show, sizeof(show));
    if (vmaFlushAllocation(gpu.allocator, paths.frames[slot].allocation, 0, VK_WHOLE_SIZE) != VK_SUCCESS) return false;

    const bool raw = view >= 9 && view <= 11;
    const FilteredLight shown = raw ? unfiltered(paths) : light;
    gbuffer_push(cmd, paths.layout, 1, gbuffer, hdr);
    const PassImage images[] = {{kDiffuseIn, shown.diffuse}, {kSpecularIn, view == 17 ? &paths.signals.specular_light : shown.specular},
                                {kSunIn, shown.sun}, {kHistoryIn, light.history}, {kSum, &paths.sum, true},
                                {kMirrorPlace, &paths.signals.mirror_place, true}, {kMirrorColor, &paths.signals.mirror_color, true},
                                {kMirrorDirect, &paths.signals.mirror_direct, true}, {kMirrorLevelsOut, &paths.mirror_levels, true},
                                {kMirrorLevelsIn, &paths.mirror_levels},
                                {kFreeLight, paths.signals.free_light.image ? &paths.signals.free_light : &paths.signals.mirror_direct, true},
                                {kPane, paths.signals.pane.image ? &paths.signals.pane : &paths.signals.mirror_direct, true}};
    pass_images_push(cmd, paths.layout, images);
    const VkDescriptorImageInfo between = {.sampler = paths.between};
    const VkWriteDescriptorSet sampler = image_entry(kBetween, VK_DESCRIPTOR_TYPE_SAMPLER, between);
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, paths.layout, 1, 1, &sampler);
    const auto dispatch = [&](VkPipeline pipeline, uint32_t level) {
        const PathsPush push = {paths.frames[slot].address, level, 0};
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdPushConstants(cmd, paths.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
        const uint32_t pixels = 8u << level;        // of the first level, in a group
        vkCmdDispatch(cmd, (extent.width + pixels - 1) / pixels, (extent.height + pixels - 1) / pixels, 1);
    };
    if (paths.soft_mirrors) {
        for (uint32_t level = 0; level < kMirrorLevels; ++level) {
            dispatch(level == 0 ? paths.first_mirrors : paths.shrink_mirrors, level);
            compute_barrier(cmd);
        }
    }
    dispatch(paths.compose, 0);
    compute_barrier(cmd);

    // The CPU reads the counters once the frame has finished.
    memory_barrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_PIPELINE_STAGE_2_HOST_BIT, VK_ACCESS_2_HOST_READ_BIT);
    return true;
}
