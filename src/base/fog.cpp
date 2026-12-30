#include "base/fog.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/layouts.h"
#include "base/log.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace {

static_assert(sizeof(FogFrame) == 2 * sizeof(ViewRays) + 128 + 40 + sizeof(PathEnvironment) + sizeof(LightListRef) && sizeof(FogFrame) % 16 == 0);
static_assert(offsetof(FogFrame, environment) % 16 == 8);

// Must match Push in shaders/fog.slang.
struct Push {
    uint32_t first_row, row_count;
    int32_t spacing;
};

// Bindings as in shaders/fog.slang.
constexpr uint32_t kWorld = 6, kFound = 7, kPastFound = 8, kPastMean = 9, kFrom = 10, kTo = 11, kFrame = 12, kBeams = 13, kSeenNow = 14, kSeenBefore = 15;

template <typename Use>
void for_each_image(Fog& fog, Use use)
{
    for (GpuImage* image : {&fog.found[0], &fog.found[1], &fog.mean[0], &fog.mean[1], &fog.blurred[0], &fog.blurred[1]}) use(*image);
}

}   // namespace

FogSettings fog_settings_checked(FogSettings s)
{
    const auto within = [](float x, float least, float most, float otherwise) { return std::isfinite(x) ? std::clamp(x, least, most) : otherwise; };
    s.density = within(s.density, 0.0f, 10.0f, 0.0f);
    s.height = within(s.height, 0.1f, 1e5f, 10.0f);
    s.forward = within(s.forward, -0.9f, 0.9f, 0.0f);
    s.lamps = std::min(s.lamps, kMaxLightCandidates);
    s.frames = std::clamp(s.frames, 1u, kMaxFogFrames);
    s.passes = std::min(s.passes, kMaxFogPasses);
    const float axis = glm::length(glm::vec3(s.room_axis));
    if (!(s.room.w > 0 && s.room_axis.w > 0 && axis > 1e-6f && std::isfinite(axis + s.room.x + s.room.y + s.room.z + s.room.w + s.room_axis.w))) s.room = {}, s.room_axis = {0, 0, 1, 0};
    else s.room_axis = glm::vec4(glm::vec3(s.room_axis) / axis, s.room_axis.w);
    return s;
}

uint32_t fog_passes(const FogSettings& s, const LightListRef& lights)
{
    const bool puffs = lights.by_region > 1 && lights.candidates > 0 && s.passes > 0 && s.mistake != kBreakFogAsInALane;
    return std::min(s.passes + (puffs ? 1 : 0), kMaxFogPasses);
}

VkExtent2D fog_size(VkExtent2D picture) { return {(picture.width + 1) / 2, (picture.height + 1) / 2}; }

std::vector<PathBand> fog_bands(VkExtent2D fog, bool lamps)
{
    const uint64_t rows = kMaxPathSegmentsPerDispatch / ((lamps ? 3 : 2) * uint64_t{std::max(fog.width, 1u)});
    const uint32_t most = static_cast<uint32_t>(std::max<uint64_t>(rows / 8 * 8, 8));   // whole groups of 8x8
    std::vector<PathBand> bands;
    for (uint32_t row = 0; row < fog.height; row += most) bands.push_back({row, std::min(most, fog.height - row), 0});
    return bands;
}

AirLit air_lit(const FogSettings& s, const PathLight& light, const PathScene& scene)
{
    const bool by_the_clock = scene.environment.params.z > 0;       // see day_sky.h
    return {light, s.forward, scene.lights.count > 0 && s.lamps > 0, scene.environment.texels, by_the_clock ? light.sun_light.w * scene.environment.params.x : 0.0f};
}

// book-begin: air-memory
uint32_t air_memory(const AirLit& before, const AirLit& now, uint32_t most, uint32_t mistake)
{
    if (before.lamps != now.lamps || before.surroundings != now.surroundings) return 1;
    // By which share the light has changed since the last frame, roughly. A clock that runs changes
    // sun and sky in every frame, and then what counts is the light of both: a setting sun loses a tenth of
    // itself from frame to frame when hardly anything of it is left.
    const bool day = before.sky > 0 && now.sky > 0 && mistake != kBreakColoursAlone;
    const float sky = day ? std::max(before.sky, now.sky) : 0.0f;
    float changed = 5.0f * std::abs(now.forward - before.forward);
    const auto compare = [&](float a, float b, float besides) {
        if (a != b) changed = std::max(changed, std::abs(a - b) / (std::max(a, b) + besides));
    };
    const PathLight &a = before.light, &b = now.light;
    for (int i = 0; i < 3; ++i) compare(a.sun_light[i], b.sun_light[i], sky);
    compare(a.sun_light.w, b.sun_light.w, 0.0f);                            // the sky's strength
    const float sun = std::max(a.sun_light.g, b.sun_light.g);
    if (day) compare(before.sky, now.sky, sun);
    const glm::vec3 from = a.to_sun, to = b.to_sun;
    const float suns_share = day ? sun / (sun + sky) : 1.0f;                // moving a light that is out changes nothing
    if (from != to) changed = std::max(changed, 3.0f * suns_share * std::atan2(glm::length(glm::cross(from, to)), glm::dot(from, to)));
    // A mean of n frames is about n - 1 frames old. That much change is allowed. Six times as much
    // was tried for the running clock, to have less noise: the fog of the lane then ran 6.6 of 255 behind the
    // light at 500 times the real speed, with this number 2.4.
    constexpr float kAllowed = 0.05f;
    if (!(changed * static_cast<float>(most - 1) > kAllowed)) return most;
    return 1 + static_cast<uint32_t>(kAllowed / changed);
}
// book-end: air-memory

FogFrame fog_frame(const FogSettings& s, const ViewRays& view, const FogPast* previous, const PathLight& light, const PathScene& scene,
                   uint32_t frame)
{
    const ViewRays& before = previous ? previous->view : view;
    const uint32_t memory = !previous ? 1 : s.mistake == kBreakOldLight ? s.frames : air_memory(previous->lit, air_lit(s, light, scene), s.frames, s.mistake);
    LightListRef lights = scene.lights;
    lights.candidates = lights.count > 0 ? s.lamps : 0;
    return {
        .view = view,
        .previous = before,
        .moved = glm::vec4(glm::vec3(view.camera) - glm::vec3(before.camera), 0.0f),
        .light = light,
        .medium = {s.density, s.room.w > 0 ? 0.0f : 1.0f / s.height, s.forward, 0.0f},
        .switched = s.mistake == kBreakOldLight || s.mistake == kBreakFogNotTold ? glm::vec4(0) : s.switched,
        .room = s.room,
        .room_axis = s.room_axis,
        .options = {frame, memory > 1 ? 1u : 0u, memory, s.mistake},
        .vertices = scene.vertices,
        .indices = scene.indices,
        .instances = scene.instances,
        .materials = scene.materials,
        .environment = scene.environment,
        .lights = lights,
    };
}

bool fog_create(Gpu& gpu, VkDescriptorSetLayout textures, Fog& out)
{
    std::vector<VkDescriptorSetLayoutBinding> bindings;
    for (uint32_t i = kWorld; i <= kTo; ++i) {
        bindings.push_back(set_binding(i, i == kWorld ? VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR
                                          : i == kTo  ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE
                                                      : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE));
    }
    bindings.push_back(pass_frame_binding(kFrame));
    for (const uint32_t i : {kBeams, kSeenNow, kSeenBefore}) bindings.push_back(set_binding(i, i == kSeenBefore ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE));
    if (!gbuffer_set_layout_create(gpu, out.set_layout, bindings) ||
        !pass_layout_create(gpu, textures, out.set_layout, sizeof(Push), out.layout)) {
        return false;
    }
    for (GpuBuffer& frame : out.frames) {
        if (!buffer_create(gpu, sizeof(FogFrame), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true, frame)) return false;
    }
    return compute_pipeline_create(gpu, "fog.spv", "cs_scatter", out.layout, out.scatter) &&
           compute_pipeline_create(gpu, "fog.spv", "cs_scatter_small", out.layout, out.scatter_small) &&
           compute_pipeline_create(gpu, "fog.spv", "cs_remember", out.layout, out.remember) &&
           compute_pipeline_create(gpu, "fog.spv", "cs_blur", out.layout, out.blur) &&
           compute_pipeline_create(gpu, "fog.spv", "cs_apply", out.layout, out.apply);
}

// Everything that beams need, when the first of them appears. False: not yet, or never, and then the log says why.
static bool beams_create(Gpu& gpu, Fog& fog)
{
    if (!fog.beam_shaders.there(gpu, fog.layout, {{"beams.spv", "cs_beams"}, {"beams.spv", "cs_beams_small"}, {"beams.spv", "cs_beams_seen"}, {"beams.spv", "cs_beams_mix"}}, fog.patient)) return false;
    if (fog.beams.image) return true;
    bool ok = true;
    for (GpuImage* image : {&fog.beams, &fog.seen[0], &fog.seen[1]}) {
        ok = ok && image_create(gpu, {.extent = fog.mean[0].extent, .format = VK_FORMAT_R16G16B16A16_SFLOAT, .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT}, *image);
    }
    fog.had_beams = false;
    return ok;
}

bool fog_resize(Gpu& gpu, VkExtent2D picture, Fog& fog)
{
    for (GpuImage* image : {&fog.beams, &fog.seen[0], &fog.seen[1]}) image_destroy(gpu, *image);
    for_each_image(fog, [&](GpuImage& image) { image_destroy(gpu, image); });
    fog.fresh = true;
    fog.light = nullptr;
    if (picture.width == 0) return true;
    bool ok = true;
    for_each_image(fog, [&](GpuImage& image) {
        ok = ok && image_create(gpu, {.extent = fog_size(picture), .format = VK_FORMAT_R16G16B16A16_SFLOAT, .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT}, image);
    });
    return ok;
}

void fog_destroy(Gpu& gpu, Fog& fog)
{
    for_each_image(fog, [&](GpuImage& image) { image_destroy(gpu, image); });
    for (GpuImage* image : {&fog.beams, &fog.seen[0], &fog.seen[1]}) image_destroy(gpu, *image);
    for (GpuBuffer& frame : fog.frames) buffer_destroy(gpu, frame);
    fog.beam_shaders.destroy(gpu);
    for (VkPipeline pipeline : {fog.scatter, fog.scatter_small, fog.remember, fog.blur, fog.apply}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (fog.layout) vkDestroyPipelineLayout(gpu.device, fog.layout, nullptr);
    if (fog.set_layout) vkDestroyDescriptorSetLayout(gpu.device, fog.set_layout, nullptr);
    fog = {};
}

// book-begin: trace
namespace {

// One pass over a picture, or over bands of it. Images bound for an earlier pass stay bound.
void fog_pass(const Fog& fog, VkCommandBuffer cmd, VkPipeline pipeline, VkExtent2D extent, std::span<const PathBand> bands, int32_t spacing,
              std::initializer_list<PassImage> images, uint32_t group_rows = 8)
{
    pass_images_push(cmd, fog.layout, images);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
    for (const PathBand& band : bands) {
        const Push push = {band.first_row, band.row_count, spacing};
        vkCmdPushConstants(cmd, fog.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
        vkCmdDispatch(cmd, (extent.width + 7) / 8, (band.row_count + group_rows - 1) / group_rows, 1);
    }
}

}   // namespace

void fog_trace(Gpu& gpu, Fog& fog, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const PathScene& scene, const GBuffer& gbuffer,
               const GpuImage& hdr, const ViewRays& view, const PathLight& light, uint32_t frame, const FogSettings& settings)
{
    const FogSettings s = fog_settings_checked(settings);
    fog.light = nullptr;
    if (!fog.mean[0].image || s.density == 0.0f) return;
    const bool remembers = !fog.fresh && (frame > 0 || s.mistake == kBreakFogIgnoresCut);
    FogFrame data = fog_frame(s, view, remembers ? &fog.past : nullptr, light, scene, frame);
    fog.had_beams = fog.has_beams && remembers;
    const bool new_images = !fog.beams.image;
    fog.has_beams = data.lights.free.count > 0 && beams_create(gpu, fog);
    data.beams = (fog.has_beams && fog.had_beams ? 1u : 0u) | (fog.beams_apart ? 2u : 0u);
    buffer_write(gpu, fog.frames[slot], &data, sizeof(data));
    if (fog.fresh) for_each_image(fog, [&](const GpuImage& image) { image_to_general(cmd, image); });
    fog.newest = 1 - fog.newest;
    fog.fresh = false;
    fog.traced = true;
    fog.past = {view, air_lit(s, light, scene)};
    fog.passes = fog_passes(s, data.lights);

    const WorldEntry world(kWorld, scene.tlas);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, fog.layout, 0, 1, &scene.textures, 0, nullptr);
    gbuffer_push(cmd, fog.layout, 1, gbuffer, hdr, {&world.entry, 1});
    pass_frame_push(cmd, fog.layout, kFrame, fog.frames[slot], sizeof(FogFrame));
    const uint32_t timer = gpu_timer_begin(timers, cmd, "fog rays");
    // Groups of 8 x 4 pixels instead of 8 x 8 are twice as many.
    const VkExtent2D size = fog.mean[0].extent;
    fog_pass(fog, cmd, s.small_groups ? fog.scatter_small : fog.scatter, size, fog_bands(size, data.lights.candidates > 0), 0,
             {{kTo, &fog.found[fog.newest], true}}, s.small_groups && s.mistake != kBreakFogRowsMissing ? 4 : 8);
    if (fog.has_beams) {
        if (new_images) for (const GpuImage* image : {&fog.beams, &fog.seen[0], &fog.seen[1]}) image_to_general(cmd, *image);
        fog_pass(fog, cmd, fog.beam_shaders[s.small_groups ? 1 : 0], size, fog_bands(size, true), 0, {{kBeams, &fog.beams, true}}, s.small_groups ? 4 : 8);
    }
    gpu_timer_end(timers, cmd, timer);
}
// book-end: trace

// book-begin: draw
void fog_draw(Fog& fog, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& hdr)
{
    if (!std::exchange(fog.traced, false)) return;
    const uint32_t now = fog.newest, past = 1 - now;
    const VkExtent2D size = fog.mean[0].extent;
    const PathBand everything[] = {{0, size.height, 0}}, picture[] = {{0, hdr.extent.height, 0}};
    gbuffer_push(cmd, fog.layout, 1, gbuffer, hdr);
    pass_frame_push(cmd, fog.layout, kFrame, fog.frames[slot], sizeof(FogFrame));

    uint32_t timer = gpu_timer_begin(timers, cmd, "fog filter");
    fog_pass(fog, cmd, fog.remember, size, everything, 0,
             {{kFound, &fog.found[now]}, {kPastFound, &fog.found[past]}, {kPastMean, &fog.mean[past]}, {kTo, &fog.mean[now], true}});
    const std::initializer_list<PassImage> beams = {{kBeams, &fog.beams, true}, {kSeenNow, &fog.seen[now], true}, {kSeenBefore, &fog.seen[past]}};
    if (fog.has_beams) fog_pass(fog, cmd, fog.beam_shaders[2], size, everything, 0, beams);
    compute_barrier(cmd);
    const GpuImage* found = &fog.mean[now];
    for (uint32_t i = 0; i < fog.passes; ++i) {
        fog_pass(fog, cmd, fog.blur, size, everything, 1 << i, {{kFrom, found}, {kTo, &fog.blurred[i % 2], true}});
        compute_barrier(cmd);
        found = &fog.blurred[i % 2];
    }
    gpu_timer_end(timers, cmd, timer);

    timer = gpu_timer_begin(timers, cmd, "fog mix");
    fog_pass(fog, cmd, fog.apply, hdr.extent, picture, 0, {{kFrom, found}});
    compute_barrier(cmd);
    if (fog.has_beams && !fog.beams_apart) {
        fog_pass(fog, cmd, fog.beam_shaders[3], hdr.extent, picture, 0, beams);
        compute_barrier(cmd);
    }
    gpu_timer_end(timers, cmd, timer);
    fog.light = found;
}

void fog_lay_beams(Fog& fog, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& to)
{
    if (!fog.has_beams || !fog.beams_apart || !fog.light) return;       // no fog in this frame
    const uint32_t timer = gpu_timer_begin(timers, cmd, "beams");
    const PathBand picture[] = {{0, to.extent.height, 0}};
    gbuffer_push(cmd, fog.layout, 1, gbuffer, to);
    pass_frame_push(cmd, fog.layout, kFrame, fog.frames[slot], sizeof(FogFrame));
    fog_pass(fog, cmd, fog.beam_shaders[3], to.extent, picture, 0, {{kBeams, &fog.beams, true}, {kSeenNow, &fog.seen[fog.newest], true}});
    compute_barrier(cmd);
    gpu_timer_end(timers, cmd, timer);
}
// book-end: draw
