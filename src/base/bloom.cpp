#include "base/bloom.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/log.h"
#include "base/vk_util.h"

#include <algorithm>
#include <cmath>
#include <iterator>

BloomSettings bloom_settings_checked(BloomSettings s)
{
    const auto share = [](float x) { return x > 0.0f ? std::min(x, 1.0f) : 0.0f; };   // NaN becomes 0
    s.share = share(s.share);
    s.width = share(s.width);
    return s;
}

// ---- The plan ----------------------------------------------------------------

// book-begin: plan
// Rounded up: at an odd size the last pixel lies half outside the picture.
// The last image is about 8 to 12 pixels high, whatever the size, so that the
// glow is as wide on every display.
std::vector<VkExtent2D> bloom_sizes(VkExtent2D output)
{
    std::vector<VkExtent2D> sizes;
    if (output.width == 0 || output.height == 0) return sizes;
    const double halvings = std::round(std::log2(static_cast<double>(std::min(output.width, output.height)))) - 3;
    const uint32_t count = static_cast<uint32_t>(std::clamp(halvings, 1.0, static_cast<double>(kMaxBloomLevels)));
    for (VkExtent2D size = output; sizes.size() < count;) {
        size = {(size.width + 1) / 2, (size.height + 1) / 2};
        sizes.push_back(size);
    }
    return sizes;
}

std::vector<BloomPass> bloom_passes(VkExtent2D output, const BloomSettings& settings)
{
    const BloomSettings s = bloom_settings_checked(settings);
    const std::vector<VkExtent2D> sizes = bloom_sizes(output);
    std::vector<BloomPass> passes;
    const auto pass = [&](bool up, uint32_t from, uint32_t to) {
        const VkExtent2D read = from == 0 ? output : sizes[from - 1], written = sizes[to - 1];
        passes.push_back({up, from, to,
                          {
                              .from_end = glm::vec2(output.width, output.height) / static_cast<float>(1u << from),
                              .from_size = {read.width, read.height},
                              .to_size = {written.width, written.height},
                              .blurrier = s.width,
                              .small_format = s.small_format,
                              .mistake = s.mistake,
                              .unused = 0,
                          }});
    };
    const uint32_t count = static_cast<uint32_t>(sizes.size());
    for (uint32_t i = 1; i <= count; ++i) pass(false, i - 1, i);
    for (uint32_t i = count; i > 1; --i) pass(true, i, i - 1);
    return passes;
}
// book-end: plan

// ---- On the GPU ----------------------------------------------------------------

bool bloom_create(Gpu& gpu, Bloom& out)
{
    constexpr VkDescriptorType kTypes[] = {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLER, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE};
    VkDescriptorSetLayoutBinding bindings[std::size(kTypes)];
    for (uint32_t i = 0; i < std::size(kTypes); ++i) {
        bindings[i] = {.binding = i, .descriptorType = kTypes[i], .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT};
    }
    const VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = static_cast<uint32_t>(std::size(bindings)),
        .pBindings = bindings,
    };
    const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(BloomPush)};
    if (vkCreateDescriptorSetLayout(gpu.device, &set_info, nullptr, &out.set_layout) != VK_SUCCESS) {
        log_error("cannot create the descriptor layout of the bloom");
        return false;
    }
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &out.set_layout,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &out.layout) != VK_SUCCESS) {
        log_error("cannot create the pipeline layout of the bloom");
        return false;
    }
    return picture_sampler_create(gpu, out.sampler) && compute_pipeline_create(gpu, "bloom.spv", "cs_bloom_down", out.layout, out.down) &&
           compute_pipeline_create(gpu, "bloom.spv", "cs_bloom_up", out.layout, out.up);
}

bool bloom_resize(Gpu& gpu, VkExtent2D output, Bloom& bloom)
{
    for (GpuImage& level : bloom.levels) image_destroy(gpu, level);
    bloom.levels.clear();
    bloom.output = output;
    bloom.fresh = true;
    // To be copied: only so that a test can look at the glow.
    constexpr VkImageUsageFlags kUsage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    for (const VkExtent2D size : bloom_sizes(output)) {
        GpuImage level;
        if (!image_create(gpu, {.extent = size, .format = kBloomFormat, .usage = kUsage}, level)) return false;
        bloom.levels.push_back(level);
    }
    return true;
}

void bloom_destroy(Gpu& gpu, Bloom& bloom)
{
    for (GpuImage& level : bloom.levels) image_destroy(gpu, level);
    for (VkPipeline pipeline : {bloom.down, bloom.up}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (bloom.layout) vkDestroyPipelineLayout(gpu.device, bloom.layout, nullptr);
    if (bloom.set_layout) vkDestroyDescriptorSetLayout(gpu.device, bloom.set_layout, nullptr);
    if (bloom.sampler) vkDestroySampler(gpu.device, bloom.sampler, nullptr);
    bloom = {};
}

// book-begin: draw
const GpuImage& bloom_draw(Bloom& bloom, VkCommandBuffer cmd, const GpuImage& hdr, const BloomSettings& settings, GpuTimers* timers)
{
    if (bloom.fresh) {
        for (const GpuImage& level : bloom.levels) image_to_general(cmd, level);
        bloom.fresh = false;
    }
    // The previous frame may still be at it: its tone mapping reads the glow.
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, fragment = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    memory_barrier(cmd, compute | fragment, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, compute,
                   VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);

    const std::vector<BloomPass> passes = bloom_passes(bloom.output, settings);
    VkPipeline bound = VK_NULL_HANDLE;
    uint32_t timer = 0;
    for (const BloomPass& pass : passes) {
        const VkPipeline pipeline = pass.up ? bloom.up : bloom.down;
        if (pipeline != bound) {
            if (bound) gpu_timer_end(timers, cmd, timer);
            timer = gpu_timer_begin(timers, cmd, pass.up ? "bloom up" : "bloom down");
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
            bound = pipeline;
        }
        const VkDescriptorImageInfo images[] = {
            {.imageView = pass.from == 0 ? hdr.view : bloom.levels[pass.from - 1].view,
             .imageLayout = pass.from == 0 ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_GENERAL},
            {.sampler = bloom.sampler},
            {.imageView = bloom.levels[pass.to - 1].view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL},
        };
        constexpr VkDescriptorType kTypes[] = {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLER, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE};
        VkWriteDescriptorSet writes[std::size(images)];
        for (uint32_t i = 0; i < std::size(images); ++i) {
            writes[i] = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = i, .descriptorCount = 1,
                         .descriptorType = kTypes[i], .pImageInfo = &images[i]};
        }
        vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, bloom.layout, 0, static_cast<uint32_t>(std::size(writes)), writes);
        vkCmdPushConstants(cmd, bloom.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(pass.push), &pass.push);
        vkCmdDispatch(cmd, (pass.push.to_size.x + 7) / 8, (pass.push.to_size.y + 7) / 8, 1);
        compute_barrier(cmd);
    }
    if (bound) gpu_timer_end(timers, cmd, timer);
    memory_barrier(cmd, compute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, fragment, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    return bloom.levels.front();
}
// book-end: draw
