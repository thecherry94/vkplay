#include "base/lake.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/guides.h"
#include "base/image_io.h"
#include "base/layouts.h"
#include "base/log.h"
#include "base/platform.h"
#include "base/vk_util.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

namespace {

// The bindings of set 1: up to 29 those of realtime_paths.slang, from 30 on those of lake.slang and lake_paths.slang.
enum : uint32_t { kWorld = 6, kDiffuseLight = 7, kMirrorColor = 17, kMirrorDirect = 18, kSheets = 28, kFrame = 29,
                  kWaveMap = 30, kAlong = 31, kFarShore = 32, kFarAway = 33, kBetween = 34, kDepths = 35, kLake = 36, kFirstGuide = 37, kShoreLight = 42, kShoreAway = 43, kAfter = 44, kAround = 45, kFarAndWide = 46, kCalm = 47, kAroundLevel = 48, kEdge = 49, kDaylight = 50 };

// Must match LakeFrame in shaders/lake.slang.
struct LakeFrame {
    glm::vec4 shore, next_shore;
    glm::uvec4 turn;
    glm::vec4 depths, edge, more;
    VkDeviceAddress water, motion;
};
static_assert(sizeof(LakeFrame) == 112);
// Must match AfterFrame in shaders/lake_after.slang.
struct AfterFrame {
    ViewRays whole, drawn;
    PathLight light;
    PathEnvironment environment;
};
static_assert(offsetof(AfterFrame, light) == 192 && offsetof(AfterFrame, environment) == 224 && sizeof(AfterFrame) >= 280);
struct AfterPush {
    uint32_t first[2], size[2];
};

constexpr uint32_t kLakeFeatures = kFastInShader | kWetInShader | kAgedInShader | kPanesInShader | kLeavesInShader | kBareInShader | kMovingHits | kDeformingHits;
constexpr float kCalmer = 3;                // the network sees waves filtered over so many of its pixels
constexpr float kNewPlace = 16;             // metres: the panorama is taken from places on a grid this wide
constexpr VkPipelineStageFlags2 kCompute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
constexpr VkAccessFlags2 kBoth = VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;

std::array<const GpuImage*, 5> guide_images(const Lake& lake, const Guides* g)
{
    if (g) return {&g->diffuse_albedo, &g->specular_albedo, &g->normal_roughness, &g->motion, &g->depth};
    const GpuImage* const other = &lake.shore[1 - lake.shown];
    return {other, other, other, &lake.nothing, &lake.shore_away[1 - lake.shown]};
}

// What both passes read of the lake itself.
struct LakeEntries {
    VkDescriptorImageInfo maps[kWaveMaps], along, shore, away, between, depths, edge;
    VkDescriptorBufferInfo frame;
    std::array<VkWriteDescriptorSet, 8> entries;
    LakeEntries(const Lake& lake, uint32_t slot)
    {
        constexpr VkImageLayout kRead = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        for (uint32_t i = 0; i < kWaveMaps; ++i) maps[i] = {.imageView = lake.waves.maps[i].view, .imageLayout = kRead};
        along = {.sampler = lake.along};
        between = {.sampler = lake.between};
        shore = {.imageView = lake.shore[lake.shown].view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
        away = {.imageView = lake.shore_away[lake.shown].view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
        depths = {.imageView = lake.depths.view, .imageLayout = kRead};
        edge = {.imageView = lake.edge.view, .imageLayout = kRead};
        frame = {.buffer = lake.frames[slot].buffer, .range = sizeof(LakeFrame)};
        entries = {image_entry(kWaveMap, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, maps[0]), image_entry(kAlong, VK_DESCRIPTOR_TYPE_SAMPLER, along), image_entry(kFarShore, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, shore),
                   image_entry(kFarAway, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, away), image_entry(kBetween, VK_DESCRIPTOR_TYPE_SAMPLER, between), image_entry(kDepths, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, depths),
                   image_entry(kEdge, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, edge), uniform_entry(kLake, frame)};
        entries[0].descriptorCount = kWaveMaps;
    }
    LakeEntries(const LakeEntries&) = delete;       // the entries point into this one
};

std::vector<VkDescriptorSetLayoutBinding> lake_bindings()
{
    std::vector<VkDescriptorSetLayoutBinding> b = {set_binding(kWaveMap, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE), set_binding(kAlong, VK_DESCRIPTOR_TYPE_SAMPLER), set_binding(kFarShore, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE),
                                                   set_binding(kFarAway, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE), set_binding(kBetween, VK_DESCRIPTOR_TYPE_SAMPLER), set_binding(kDepths, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE),
                                                   set_binding(kEdge, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE), pass_frame_binding(kLake)};
    b[0].descriptorCount = kWaveMaps;
    return b;
}

// A map beside the model, and where it lies: x, z, 1 / its size. Without it `instead` is everywhere, and all of that is 0.
bool read_map(Gpu& gpu, const std::filesystem::path& file, const glm::vec4& lies, uint8_t instead, GpuImage& out, glm::vec4& place)
{
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> rgba;
    if (lies.z > 0 && read_image(file, width, height, rgba) && texture_create(gpu, rgba.data(), width, height, out, false)) {        // numbers, not colours
        place = {lies.x, lies.y, 1 / lies.z, 1 / lies.w};
        return true;
    }
    if (lies.z > 0) log_warn("the lake does without {}", path_text(file.filename()));
    const uint8_t all[4] = {instead, instead, instead, 255};
    return texture_create(gpu, all, 1, 1, out, false);
}

VkPipeline pipeline_for(Gpu& gpu, const Lake& lake, std::map<uint32_t, VkPipeline>& pipelines, uint32_t features, const char* entry)
{
    if (!pipelines.contains(features) && !compute_pipeline_create(gpu, "lake_paths.spv", entry, lake.layout, pipelines[features], features)) log_error("lake: no pipeline for {}", entry);
    return pipelines[features];
}

}   // namespace

bool lake_create(Gpu& gpu, VkDescriptorSetLayout textures, const Pool& pool, const std::filesystem::path& model, Lake& out)
{
    if (!wind_waves_create(gpu, pool.wind, out.waves) || !sampler_create(gpu, out.along) || !picture_sampler_create(gpu, out.between) ||
        !read_map(gpu, model.parent_path() / "depths.png", pool.depths, 255, out.depths, out.depths_place) || !read_map(gpu, model.parent_path() / "shore.png", pool.edge, 0, out.edge, out.edge_place)) {
        return false;
    }
    const VkImageUsageFlags usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    for (uint32_t i = 0; i < 2; ++i) {
        if (!image_create(gpu, {.extent = kFarShoreSize, .format = VK_FORMAT_R16G16B16A16_SFLOAT, .usage = usage}, out.shore[i]) ||
            !image_create(gpu, {.extent = kFarShoreSize, .format = VK_FORMAT_R32_SFLOAT, .usage = usage}, out.shore_away[i])) {
            return false;
        }
    }
    if (!image_create(gpu, {.extent = {1, 1}, .format = VK_FORMAT_R16G16_SFLOAT, .usage = usage}, out.nothing) ||
        !image_create(gpu, {.extent = kAroundSize, .format = VK_FORMAT_R16G16B16A16_SFLOAT, .usage = usage, .mip_levels = kAroundLevels}, out.around) ||
        !sampler_create(gpu, out.far_and_wide, VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE)) {
        return false;
    }
    for (GpuImage& texel : out.daylight) {
        if (!image_create(gpu, {.extent = {1, 1}, .format = VK_FORMAT_R16G16B16A16_SFLOAT, .usage = usage | VK_IMAGE_USAGE_TRANSFER_DST_BIT}, texel)) return false;
    }
    for (uint32_t level = 0; level < kAroundLevels; ++level) {
        const VkImageViewCreateInfo view = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = out.around.image, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = VK_FORMAT_R16G16B16A16_SFLOAT,
                                            .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, level, 1, 0, 1}};
        if (vkCreateImageView(gpu.device, &view, nullptr, &out.around_levels[level]) != VK_SUCCESS) return false;
    }
    for (uint32_t i = 0; i < kFramesInFlight; ++i) {
        if (!buffer_create(gpu, sizeof(LakeFrame), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true, out.frames[i]) || !buffer_create(gpu, sizeof(AfterFrame), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true, out.after_frames[i])) return false;
    }
    std::vector<VkDescriptorSetLayoutBinding> light = lake_bindings(), after = lake_bindings();
    light.push_back(set_binding(kWorld, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR));
    for (const uint32_t image : {uint32_t{kDiffuseLight}, uint32_t{kMirrorColor}, uint32_t{kMirrorDirect}, uint32_t{kShoreLight}, uint32_t{kShoreAway}, uint32_t{kCalm}}) light.push_back(set_binding(image, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE));
    for (uint32_t i = 0; i < 5; ++i) light.push_back(set_binding(kFirstGuide + i, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE));
    light.push_back(set_binding(kDaylight, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE));
    light.push_back(pass_frame_binding(kSheets));
    light.push_back(pass_frame_binding(kFrame));
    // Apart, since a set may hold 32 entries.
    VkDescriptorSetLayoutBinding around[] = {set_binding(kFarShore, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE), set_binding(kFarAway, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE), set_binding(kBetween, VK_DESCRIPTOR_TYPE_SAMPLER),
                                             pass_frame_binding(kLake), pass_frame_binding(kFrame), set_binding(kAroundLevel, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE),
                                             set_binding(kDaylight, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE)};
    around[5].descriptorCount = kAroundLevels;
    if (!push_set_layout_create(gpu, around, out.around_set_layout)) return false;
    const VkDescriptorSetLayout sets[] = {textures, out.around_set_layout};
    after.push_back(set_binding(kMirrorDirect, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE));
    after.push_back(set_binding(kCalm, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE));
    after.push_back(set_binding(kAround, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE));
    after.push_back(set_binding(kFarAndWide, VK_DESCRIPTOR_TYPE_SAMPLER));
    after.push_back(pass_frame_binding(kAfter));
    return gbuffer_set_layout_create(gpu, out.set_layout, light) && pass_layout_create(gpu, textures, out.set_layout, sizeof(PathsPush), out.layout) &&
           gbuffer_set_layout_create(gpu, out.after_set_layout, after) && pass_layout_create(gpu, textures, out.after_set_layout, sizeof(AfterPush), out.after_layout) &&
           compute_pipeline_create(gpu, "lake_after.spv", "cs_lake_after", out.after_layout, out.after) && 
           pipeline_layout_create(gpu, sets, VK_SHADER_STAGE_COMPUTE_BIT, 0, out.around_layout) && compute_pipeline_create(gpu, "lake_around.spv", "cs_around", out.around_layout, out.all_around);
}

bool lake_resize(Gpu& gpu, VkExtent2D drawn, Lake& lake)
{
    image_destroy(gpu, lake.calm);
    lake.fresh_size = true;
    return drawn.width == 0 || image_create(gpu, {.extent = drawn, .format = VK_FORMAT_R16G16B16A16_SFLOAT, .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT}, lake.calm);
}

void lake_destroy(Gpu& gpu, Lake& lake)
{
    wind_waves_destroy(gpu, lake.waves);
    for (const auto* pipelines : {&lake.light, &lake.panorama}) {
        for (const auto& [features, pipeline] : *pipelines) {
            if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
        }
    }
    for (VkPipeline pipeline : {lake.after, lake.all_around}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    for (VkImageView view : lake.around_levels) {
        if (view) vkDestroyImageView(gpu.device, view, nullptr);
    }
    for (VkPipelineLayout layout : {lake.layout, lake.after_layout, lake.around_layout}) {
        if (layout) vkDestroyPipelineLayout(gpu.device, layout, nullptr);
    }
    for (VkDescriptorSetLayout layout : {lake.set_layout, lake.after_set_layout, lake.around_set_layout}) {
        if (layout) vkDestroyDescriptorSetLayout(gpu.device, layout, nullptr);
    }
    for (VkSampler sampler : {lake.along, lake.between, lake.far_and_wide}) {
        if (sampler) vkDestroySampler(gpu.device, sampler, nullptr);
    }
    for (uint32_t i = 0; i < kFramesInFlight; ++i) {
        buffer_destroy(gpu, lake.frames[i]);
        buffer_destroy(gpu, lake.after_frames[i]);
    }
    for (GpuImage* image : {&lake.shore[0], &lake.shore[1], &lake.shore_away[0], &lake.shore_away[1], &lake.nothing, &lake.depths, &lake.edge, &lake.around, &lake.daylight[0], &lake.daylight[1], &lake.calm}) image_destroy(gpu, *image);
    lake = {};
}

void lake_waves(Lake& lake, const LakeNow& now)
{
    wind_waves_draw(lake.waves, now.cmd, now.timers, now.clock);
}

void lake_guides_wanted(const LakeNow& now, const Guides* guides)
{
    if (!guides) return;
    for (const GpuImage* image : {&guides->diffuse_albedo, &guides->specular_albedo, &guides->normal_roughness, &guides->motion, &guides->depth}) {
        image_barrier(now.cmd, image->image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, kCompute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, kCompute, kBoth);
    }
}

void lake_guides_ready(const LakeNow& now, const Guides* guides)
{
    if (!guides) return;
    for (const GpuImage* image : {&guides->diffuse_albedo, &guides->specular_albedo, &guides->normal_roughness, &guides->motion, &guides->depth}) {
        image_barrier(now.cmd, image->image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, kCompute, kBoth, kCompute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }
}

// book-begin: lake-light
void lake_light(Gpu& gpu, Lake& lake, const LakeNow& now, const RealtimePaths& paths, uint32_t features, const PathScene& scene, const GBuffer& gbuffer, const GpuImage& hdr, const ViewRays& view,
                VkDeviceAddress motion, const Guides* guides, const VkRect2D& area)
{
    features &= kLakeFeatures;
    const bool small = (features & kSmallGroups) != 0;
    const VkPipeline light = pipeline_for(gpu, lake, lake.light, features, small ? "cs_lake_small" : "cs_lake"), panorama = pipeline_for(gpu, lake, lake.panorama, features, "cs_far_shore");
    if (!light || !panorama) return;

    if (lake.fresh) {
        for (const GpuImage* image : {&lake.shore[0], &lake.shore[1], &lake.shore_away[0], &lake.shore_away[1], &lake.nothing, &lake.around, &lake.daylight[0], &lake.daylight[1]}) image_to_general(now.cmd, *image);
        // No daylight is known yet.
        const VkClearColorValue none = {};
        const VkImageSubresourceRange all = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        memory_barrier(now.cmd, kCompute, kBoth, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        for (const GpuImage& texel : lake.daylight) vkCmdClearColorImage(now.cmd, texel.image, VK_IMAGE_LAYOUT_GENERAL, &none, 1, &all);
        memory_barrier(now.cmd, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, kCompute, kBoth);
        lake.fresh = false;
    }
    if (std::exchange(lake.fresh_size, false)) image_to_general(now.cmd, lake.calm);

    // One panorama is mirrored while the other is made, a few columns in each frame. The first one is made at once: a picture without it has no far shore.
    lake.shown = lake.in_use;
    const uint32_t next = 1 - lake.shown;
    if (lake.turn == 0) lake.taken[next] = {glm::round(glm::vec2(view.camera.x, view.camera.z) / kNewPlace) * kNewPlace, 0};
    const bool first = lake.taken[lake.shown].z == 0, whole = first && lake.turn == 0;
    const glm::vec3 taken = lake.taken[lake.shown], other = lake.taken[next];
    LakeFrame data = {
        .shore = {taken, first ? 1e9f : kFarShoreFrom},
        .next_shore = {other.x, other.y, 0, kFarShoreFrom},
        .turn = {whole ? 0 : lake.turn, whole ? 1 : kFarShoreTurns, now.number, now.mistake},
        .depths = lake.depths_place,
        .edge = lake.edge_place,
        .more = {guides ? 1.0f : 0.0f, kCalmer, 0, 0},
        .water = scene.water,
        .motion = motion,
    };
    buffer_write(gpu, lake.frames[now.slot], &data, sizeof(data));

    const LakeEntries both(lake, now.slot);
    const WorldEntry world(kWorld, scene.tlas);
    const VkDescriptorBufferInfo sheets = {.buffer = paths.sheets[now.slot].buffer, .range = VK_WHOLE_SIZE}, frame = {.buffer = paths.frames[now.slot].buffer, .range = sizeof(RealtimeFrame)};
    std::vector<VkWriteDescriptorSet> entries(both.entries.begin(), both.entries.end());
    entries.push_back(world.entry);
    // The two texels of daylight take turns: one is read, the other made for the next frame.
    const VkDescriptorImageInfo daylight = {.imageView = lake.daylight[lake.day].view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL}, next_daylight = {.imageView = lake.daylight[1 - lake.day].view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
    lake.day = 1 - lake.day;
    entries.push_back(image_entry(kDaylight, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, daylight));
    entries.push_back(uniform_entry(kSheets, sheets));
    entries.push_back(uniform_entry(kFrame, frame));
    const std::array<const GpuImage*, 5> guide = guide_images(lake, guides);
    const std::pair<uint32_t, const GpuImage*> images[] = {{kDiffuseLight, &paths.signals.diffuse_light}, {kMirrorColor, &paths.signals.mirror_color}, {kMirrorDirect, &paths.signals.mirror_direct},
                                                           {kShoreLight, &lake.shore[next]}, {kShoreAway, &lake.shore_away[next]}, {kCalm, &lake.calm},
                                                           {kFirstGuide, guide[0]}, {kFirstGuide + 1, guide[1]}, {kFirstGuide + 2, guide[2]}, {kFirstGuide + 3, guide[3]}, {kFirstGuide + 4, guide[4]}};
    VkDescriptorImageInfo infos[std::size(images)];
    for (size_t i = 0; i < std::size(images); ++i) {
        infos[i] = {.imageView = images[i].second->view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
        entries.push_back(image_entry(images[i].first, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, infos[i]));
    }
    VkDescriptorImageInfo levels[kAroundLevels];
    for (uint32_t level = 0; level < kAroundLevels; ++level) levels[level] = {.imageView = lake.around_levels[level], .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
    VkWriteDescriptorSet around[] = {image_entry(kFarShore, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, both.shore), image_entry(kFarAway, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, both.away), image_entry(kBetween, VK_DESCRIPTOR_TYPE_SAMPLER, both.between),
                                     uniform_entry(kLake, both.frame), uniform_entry(kFrame, frame), image_entry(kAroundLevel, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, levels[0]), image_entry(kDaylight, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, next_daylight)};
    around[5].descriptorCount = kAroundLevels;
    vkCmdBindDescriptorSets(now.cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lake.layout, 0, 1, &scene.textures, 0, nullptr);
    gbuffer_push(now.cmd, lake.layout, 1, gbuffer, hdr, entries);

    compute_barrier(now.cmd);               // for what the last frame has left
    const uint32_t timer = gpu_timer_begin(now.timers, now.cmd, "lake");
    const uint32_t rows = small ? 4 : 8;
    const PathsPush push = {paths.frames[now.slot].address, static_cast<uint32_t>(area.offset.y), area.extent.height, static_cast<uint32_t>(area.offset.x), area.extent.width};
    vkCmdPushConstants(now.cmd, lake.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
    vkCmdBindPipeline(now.cmd, VK_PIPELINE_BIND_POINT_COMPUTE, light);
    vkCmdDispatch(now.cmd, (area.extent.width + 7) / 8, (area.extent.height + rows - 1) / rows, 1);
    vkCmdBindPipeline(now.cmd, VK_PIPELINE_BIND_POINT_COMPUTE, panorama);
    vkCmdDispatch(now.cmd, (kFarShoreSize.width / (whole ? 1 : kFarShoreTurns) + 7) / 8, kFarShoreSize.height / 8, 1);
    vkCmdPushDescriptorSet(now.cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lake.around_layout, 1, static_cast<uint32_t>(std::size(around)), around);
    vkCmdBindPipeline(now.cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lake.all_around);
    vkCmdDispatch(now.cmd, kAroundSize.width / 32, kAroundSize.height / 32, 1);
    gpu_timer_end(now.timers, now.cmd, timer);

    if (whole || ++lake.turn == kFarShoreTurns) {
        lake.taken[next].z = 1;
        lake.in_use = next;         // from the next frame on; before it all of this has to be done, as for everything that this frame leaves behind
        lake.turn = 0;
    }
}
// book-end: lake-light

void lake_after(Gpu& gpu, Lake& lake, const LakeNow& now, const RealtimePaths& paths, const GBuffer& gbuffer, const GpuImage& picture, const ViewRays& whole, const ViewRays& drawn,
                const PathScene& scene, const PathLight& light, const VkRect2D& area)
{
    if (lake.fresh || lake.fresh_size) return;          // nobody has lit it
    const AfterFrame data = {whole, drawn, light, scene.environment};
    buffer_write(gpu, lake.after_frames[now.slot], &data, sizeof(data));
    const LakeEntries both(lake, now.slot);
    const VkDescriptorBufferInfo frame = {.buffer = lake.after_frames[now.slot].buffer, .range = sizeof(AfterFrame)};
    const VkDescriptorImageInfo lit = {.imageView = paths.signals.mirror_direct.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
    std::vector<VkWriteDescriptorSet> entries(both.entries.begin(), both.entries.end());
    entries.push_back(uniform_entry(kAfter, frame));
    entries.push_back(image_entry(kMirrorDirect, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, lit));
    const VkDescriptorImageInfo calm = {.imageView = lake.calm.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL}, around = {.imageView = lake.around.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL}, wide = {.sampler = lake.far_and_wide};
    entries.push_back(image_entry(kCalm, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, calm));
    entries.push_back(image_entry(kAround, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, around));
    entries.push_back(image_entry(kFarAndWide, VK_DESCRIPTOR_TYPE_SAMPLER, wide));
    vkCmdBindDescriptorSets(now.cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lake.after_layout, 0, 1, &scene.textures, 0, nullptr);
    gbuffer_push(now.cmd, lake.after_layout, 1, gbuffer, picture, entries);
    compute_barrier(now.cmd);               // the picture
    const uint32_t timer = gpu_timer_begin(now.timers, now.cmd, "fine waves");
    const AfterPush push = {{static_cast<uint32_t>(area.offset.x), static_cast<uint32_t>(area.offset.y)}, {area.extent.width, area.extent.height}};
    vkCmdPushConstants(now.cmd, lake.after_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
    vkCmdBindPipeline(now.cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lake.after);
    vkCmdDispatch(now.cmd, (area.extent.width + 7) / 8, (area.extent.height + 7) / 8, 1);
    gpu_timer_end(now.timers, now.cmd, timer);
    compute_barrier(now.cmd);
}
