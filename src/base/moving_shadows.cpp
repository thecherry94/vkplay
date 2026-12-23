#include "base/moving_shadows.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/log.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

static_assert(sizeof(MovingShadowFrame) == 2 * sizeof(ViewRays) + 48);

// Must match Push in shaders/moving_shadows.slang.
struct Push {
    VkDeviceAddress frame;
    int32_t spacing;
    uint32_t number;
};

// Bindings as in shaders/moving_shadows.slang.
constexpr uint32_t kMotion = 6, kMoved = 7, kDiffuse = 8, kSpecular = 9, kLostLight = 10, kShadowWay = 11, kInGuide = 12, kInLost = 13,
                   kInWhole = 14, kInWays = 15, kPastGuide = 16, kPastLost = 17, kPastWhole = 18, kOutGuide = 19, kOutLost = 20,
                   kOutWhole = 21, kOutWays = 22, kInLeft = 23, kOutLeft = 24, kBetween = 25, kWholeLight = 26, kPane = 27;
static_assert(kPane < kMostPushDescriptors);

VkDescriptorType type_of(uint32_t binding)
{
    if (binding == kBetween) return VK_DESCRIPTOR_TYPE_SAMPLER;
    const bool written = (binding >= kOutGuide && binding <= kOutWays) || binding == kOutLeft;
    return written ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
}

template <typename Use>
void for_each_image(MovingShadows& s, Use use)
{
    for (MovingShadows::Memory& m : s.memory) {
        for (GpuImage* image : {&m.guide, &m.lost, &m.whole}) use(*image, true);
    }
    for (uint32_t i = 0; i < 2; ++i) {
        for (GpuImage* image : {&s.lost[i], &s.whole[i], &s.ways[i]}) use(*image, true);
        use(s.left[i], false);
    }
}

void run(Gpu& gpu, const MovingShadows& s, VkCommandBuffer cmd, uint32_t slot, VkPipeline pipeline, VkExtent2D extent, uint32_t number,
         std::initializer_list<PassImage> images)
{
    pass_images_push(cmd, s.layout, images);
    const Push push = {buffer_address(gpu, s.frames[slot]), 1 << number, number};
    vkCmdPushConstants(cmd, s.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
    vkCmdDispatch(cmd, (extent.width + 7) / 8, (extent.height + 7) / 8, 1);
    compute_barrier(cmd);
}

}   // namespace

MovingShadowSettings moving_shadow_settings_checked(MovingShadowSettings s)
{
    s.most_frames = std::clamp(s.most_frames, 1u, kMaxShadowFrames);
    s.passes = std::min(s.passes, kMaxShadowPasses);
    s.softness = std::isfinite(s.softness) ? std::clamp(s.softness, 0.0f, 1.0f) : 0.0f;
    return s;
}

MovingShadowFrame moving_shadow_frame(const MovingShadowSettings& s, const MovingShadowPast& past, const MovingShadowNow& now)
{
    const bool remembers = past.exists && !now.reset && now.frame == past.frame + 1;
    const ViewRays& before = past.exists ? past.view : now.view;
    return {
        .view = now.view,
        .previous = before,
        .moved = glm::vec4(glm::vec3(now.view.camera) - glm::vec3(before.camera), s.softness),
        .jitter = {now.jitter, now.output.width, now.output.height},
        .options = {(remembers ? 1u : 0u) | (s.show ? 2u : 0u) | (now.panes ? 4u : 0u), s.most_frames, s.mistake, s.passes},
    };
}

bool moving_shadows_create(Gpu& gpu, MovingShadows& out)
{
    std::vector<VkDescriptorSetLayoutBinding> bindings;
    for (uint32_t i = kMotion; i <= kPane; ++i) {
        bindings.push_back({.binding = i, .descriptorType = type_of(i), .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT});
    }
    // The G-buffer is always set 1; nothing is needed from set 0.
    const VkDescriptorSetLayoutCreateInfo empty = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    const VkSamplerCreateInfo linear = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
    };
    if (vkCreateDescriptorSetLayout(gpu.device, &empty, nullptr, &out.empty_layout) != VK_SUCCESS ||
        vkCreateSampler(gpu.device, &linear, nullptr, &out.between) != VK_SUCCESS) {
        log_error("moving shadows: cannot create a sampler or a descriptor layout");
        return false;
    }
    if (!gbuffer_set_layout_create(gpu, out.set_layout, bindings) || !pass_layout_create(gpu, out.empty_layout, out.set_layout, sizeof(Push), out.layout)) {
        return false;
    }
    for (GpuBuffer& buffer : out.frames) {
        if (!buffer_create(gpu, sizeof(MovingShadowFrame), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, true, buffer)) {
            return false;
        }
    }
    const auto pipeline = [&](const char* entry, VkPipeline& p) { return compute_pipeline_create(gpu, "moving_shadows.spv", entry, out.layout, p); };
    return pipeline("cs_shadow_tiles", out.to_tiles) && pipeline("cs_shadow_ways", out.average_ways) && pipeline("cs_shadow_widen", out.widen) &&
           pipeline("cs_shadow_remember", out.remember) && pipeline("cs_shadow_left", out.find_left) && pipeline("cs_shadow_even", out.even) &&
           pipeline("cs_shadow_lay", out.lay);
}

bool moving_shadows_resize(Gpu& gpu, VkExtent2D extent, MovingShadows& shadows)
{
    bool ok = true;
    for_each_image(shadows, [&](GpuImage& image, bool of_tiles) {
        image_destroy(gpu, image);
        const VkExtent2D size = of_tiles ? shadow_tiles(extent) : extent;
        if (extent.width > 0) ok = ok && image_create(gpu, {.extent = size, .format = kHdrFormat, .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT}, image);
    });
    shadows.newest = 0;
    shadows.past = {};
    return ok;
}

void moving_shadows_destroy(Gpu& gpu, MovingShadows& s)
{
    for (VkPipeline pipeline : {s.to_tiles, s.average_ways, s.widen, s.remember, s.find_left, s.even, s.lay}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (s.layout) vkDestroyPipelineLayout(gpu.device, s.layout, nullptr);
    for (VkDescriptorSetLayout set : {s.set_layout, s.empty_layout}) {
        if (set) vkDestroyDescriptorSetLayout(gpu.device, set, nullptr);
    }
    if (s.between) vkDestroySampler(gpu.device, s.between, nullptr);
    for (GpuBuffer& buffer : s.frames) buffer_destroy(gpu, buffer);
    for_each_image(s, [&](GpuImage& image, bool) { image_destroy(gpu, image); });
    s = {};
}

// book-begin: find
void moving_shadows_find(Gpu& gpu, MovingShadows& s, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer,
                         const LightSignals& signals, const FilteredLight& light, const GpuImage& hdr, const MovingShadowNow& now,
                         const MovingShadowSettings& settings)
{
    const MovingShadowSettings checked = moving_shadow_settings_checked(settings);
    const VkExtent2D pixels = s.left[0].extent, tiles = shadow_tiles(pixels);
    const MovingShadows::Memory &past = s.memory[s.newest], &kept = s.memory[1 - s.newest];
    const MovingShadowFrame data = moving_shadow_frame(checked, s.past, now);
    buffer_write(gpu, s.frames[slot], &data, sizeof(data));

    const uint32_t timer = gpu_timer_begin(timers, cmd, "moving shadows");
    if (!s.past.exists) for_each_image(s, [&](const GpuImage& image, bool) { image_to_general(cmd, image); });
    // The previous frame's passes must be done with the images written now.
    compute_barrier(cmd);
    const VkDescriptorImageInfo infos[] = {
        {.imageView = gbuffer.motion.view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
        {.imageView = gbuffer.moved.view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
    };
    VkWriteDescriptorSet motion[2];
    for (uint32_t i = 0; i < 2; ++i) {
        motion[i] = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = kMotion + i, .descriptorCount = 1,
                     .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &infos[i]};
    }
    gbuffer_push(cmd, s.layout, 1, gbuffer, hdr, motion);

    run(gpu, s, cmd, slot, s.to_tiles, tiles, 0,
        {{kLostLight, &signals.lost_light}, {kWholeLight, &signals.whole_light}, {kShadowWay, &signals.shadow_way},
         {kOutGuide, &kept.guide, true}, {kOutLost, &s.lost[0], true}, {kOutWhole, &s.whole[0], true}, {kOutWays, &s.ways[0], true}});
    // First where the shadows come from, for that says how widely the light may be averaged.
    uint32_t from = 0;
    for (uint32_t i = 0; i < checked.passes; ++i, from = 1 - from) {
        run(gpu, s, cmd, slot, s.average_ways, tiles, i, {{kInGuide, &kept.guide}, {kInWays, &s.ways[from]}, {kOutWays, &s.ways[1 - from], true}});
    }
    const GpuImage* ways = &s.ways[from];
    from = 0;
    for (uint32_t i = 0; i < checked.passes; ++i, from = 1 - from) {
        run(gpu, s, cmd, slot, s.widen, tiles, i,
            {{kInGuide, &kept.guide}, {kInWays, ways}, {kInLost, &s.lost[from]}, {kInWhole, &s.whole[from]}, {kOutLost, &s.lost[1 - from], true},
             {kOutWhole, &s.whole[1 - from], true}});
    }
    run(gpu, s, cmd, slot, s.remember, tiles, 0,
        {{kInGuide, &kept.guide}, {kInWays, ways}, {kInLost, &s.lost[from]}, {kInWhole, &s.whole[from]}, {kPastGuide, &past.guide},
         {kPastLost, &past.lost}, {kPastWhole, &past.whole}, {kOutLost, &kept.lost, true}, {kOutWhole, &kept.whole, true}});
    run(gpu, s, cmd, slot, s.find_left, pixels, 0,
        {{kDiffuse, light.diffuse}, {kSpecular, light.specular}, {kInLost, &kept.lost}, {kInWhole, &kept.whole},
         {kPane, now.panes ? &signals.pane : &signals.lost_light}, {kOutLeft, &s.left[0], true}});      // something has to be bound
    run(gpu, s, cmd, slot, s.even, pixels, 0, {{kInLeft, &s.left[0]}, {kOutLeft, &s.left[1], true}});
    gpu_timer_end(timers, cmd, timer);

    s.newest = 1 - s.newest;
    s.past = {true, now.frame, now.view};
}
// book-end: find

void moving_shadows_lay(Gpu& gpu, MovingShadows& s, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer,
                        const GpuImage& picture)
{
    const uint32_t timer = gpu_timer_begin(timers, cmd, "lay shadows");
    compute_barrier(cmd);
    const VkDescriptorImageInfo between = {.sampler = s.between};
    const VkWriteDescriptorSet sampler = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = kBetween, .descriptorCount = 1,
                                          .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER, .pImageInfo = &between};
    gbuffer_push(cmd, s.layout, 1, gbuffer, picture, {&sampler, 1});
    run(gpu, s, cmd, slot, s.lay, picture.extent, 0, {{kInLeft, &s.left[1]}});
    gpu_timer_end(timers, cmd, timer);
}
