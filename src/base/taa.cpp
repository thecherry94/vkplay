#include "base/taa.h"

#include "base/compute.h"
#include "base/log.h"
#include "base/tonemap.h"   // kHdrFormat
#include "base/vk_util.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace {

// Must match TaaParams in shaders/taa_core.slang.
struct Push {
    glm::uvec4 size;
    glm::vec4 jitter;
    glm::vec4 previous_depth;
    float exposure;
    uint32_t has_history;
    uint32_t mistake;
    uint32_t things_move;
    glm::vec4 previous_ahead;
};

constexpr VkDescriptorType kBindings[] = {
    VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,   // colour
    VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,   // depth
    VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,   // motion
    VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,   // previous depth
    VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,   // history
    VK_DESCRIPTOR_TYPE_SAMPLER,
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,   // output
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,   // new history
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,   // depth, kept
    VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,   // how far things have moved
    VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,   // where the past holds
    VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,   // the same of the previous frame
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,   // the same, being written
};
constexpr uint32_t kBindingCount = static_cast<uint32_t>(std::size(kBindings));

}   // namespace

bool taa_create(Gpu& gpu, Taa& out)
{
    VkDescriptorSetLayoutBinding bindings[kBindingCount];
    for (uint32_t i = 0; i < kBindingCount; ++i) {
        bindings[i] = {.binding = i, .descriptorType = kBindings[i], .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT};
    }
    const VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = kBindingCount,
        .pBindings = bindings,
    };
    const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Push)};
    const VkSamplerCreateInfo sampler_info = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
    };
    if (vkCreateDescriptorSetLayout(gpu.device, &set_info, nullptr, &out.set_layout) != VK_SUCCESS ||
        vkCreateSampler(gpu.device, &sampler_info, nullptr, &out.sampler) != VK_SUCCESS) {
        log_error("cannot create the descriptor layout or sampler of the anti-aliasing");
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
        log_error("cannot create the pipeline layout of the anti-aliasing");
        return false;
    }
    return compute_pipeline_create(gpu, "taa.spv", "cs_compare", out.layout, out.compare) &&
           compute_pipeline_create(gpu, "taa.spv", "cs_resolve", out.layout, out.resolve) &&
           compute_pipeline_create(gpu, "taa.spv", "cs_keep_depth", out.layout, out.keep_depth);
}

bool taa_resize(Gpu& gpu, VkExtent2D render_size, VkExtent2D output_size, Taa& taa)
{
    const VkImageUsageFlags usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT;
    const VkExtent2D half = {(render_size.width + 1) / 2, (render_size.height + 1) / 2};    // taa_half in taa_core.slang
    bool ok = true;
    for (int i = 0; i < 2; ++i) {
        image_destroy(gpu, taa.history[i]);
        image_destroy(gpu, taa.depth[i]);
        image_destroy(gpu, taa.change[i]);
        ok = ok && image_create(gpu, {.extent = output_size, .format = kHdrFormat, .usage = usage}, taa.history[i]) &&
             image_create(gpu, {.extent = render_size, .format = VK_FORMAT_R32_SFLOAT, .usage = usage}, taa.depth[i]) &&
             image_create(gpu, {.extent = half, .format = VK_FORMAT_B10G11R11_UFLOAT_PACK32, .usage = usage}, taa.change[i]);
    }
    taa.newest = 0;
    taa.fresh = true;
    taa.jitter = {};
    return ok;
}

void taa_destroy(Gpu& gpu, Taa& taa)
{
    for (VkPipeline pipeline : {taa.compare, taa.resolve, taa.keep_depth}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (taa.layout) vkDestroyPipelineLayout(gpu.device, taa.layout, nullptr);
    if (taa.set_layout) vkDestroyDescriptorSetLayout(gpu.device, taa.set_layout, nullptr);
    if (taa.sampler) vkDestroySampler(gpu.device, taa.sampler, nullptr);
    for (int i = 0; i < 2; ++i) {
        image_destroy(gpu, taa.history[i]);
        image_destroy(gpu, taa.depth[i]);
        image_destroy(gpu, taa.change[i]);
    }
    taa = {};
}

// book-begin: evaluate
void taa_evaluate(Taa& taa, const UpscalerInputs& inputs, glm::vec4 previous_depth_terms, const TaaMoved& moved)
{
    const VkCommandBuffer cmd = inputs.cmd;
    const uint32_t before = taa.newest, now = 1 - before;
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    const VkImageLayout readable = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, general = VK_IMAGE_LAYOUT_GENERAL;

    // The older pair was last read by the previous frame, which may still be
    // running. Its contents are not needed any more.
    for (const GpuImage* image : {&taa.history[now], &taa.depth[now], &taa.change[now]}) {
        image_barrier(cmd, image->image, VK_IMAGE_LAYOUT_UNDEFINED, general, compute, 0, compute,
                      VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    }
    // In the very first frame the other pair holds nothing, and the shader
    // is told so. It must still be in the layout the descriptors promise.
    if (taa.fresh) {
        for (const GpuImage* image : {&taa.history[before], &taa.depth[before], &taa.change[before]}) {
            image_barrier(cmd, image->image, VK_IMAGE_LAYOUT_UNDEFINED, readable, VK_PIPELINE_STAGE_2_NONE, 0, compute,
                          VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
        }
    }

    const VkDescriptorImageInfo images[kBindingCount] = {
        {.imageView = inputs.color->view, .imageLayout = readable},
        {.imageView = inputs.depth->view, .imageLayout = readable},
        {.imageView = inputs.motion->view, .imageLayout = readable},
        {.imageView = taa.depth[before].view, .imageLayout = readable},
        {.imageView = taa.history[before].view, .imageLayout = readable},
        {.sampler = taa.sampler},
        {.imageView = inputs.output->view, .imageLayout = general},
        {.imageView = taa.history[now].view, .imageLayout = general},
        {.imageView = taa.depth[now].view, .imageLayout = general},
        // Something has to be bound; where nothing moves, nobody reads it.
        {.imageView = (moved.image ? moved.image : inputs.motion)->view, .imageLayout = readable},
        {.imageView = taa.change[now].view, .imageLayout = readable},
        {.imageView = taa.change[before].view, .imageLayout = readable},
        {.imageView = taa.change[now].view, .imageLayout = general},
    };
    VkWriteDescriptorSet writes[kBindingCount];
    for (uint32_t i = 0; i < kBindingCount; ++i) {
        writes[i] = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = i, .descriptorCount = 1,
                     .descriptorType = kBindings[i], .pImageInfo = &images[i]};
    }
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, taa.layout, 0, kBindingCount, writes);

    const VkExtent2D render = inputs.color->extent, output = inputs.output->extent;
    const Push push = {
        .size = {render.width, render.height, output.width, output.height},
        .jitter = {inputs.jitter, taa.jitter},
        .previous_depth = previous_depth_terms,
        .exposure = std::isfinite(inputs.exposure) ? std::exp2(std::clamp(inputs.exposure, -13.0f, 13.0f)) : 1.0f,
        .has_history = !taa.fresh && !inputs.reset,
        .mistake = taa.mistake,
        .things_move = moved.image != nullptr,
        .previous_ahead = glm::vec4(moved.previous_ahead, 0.0f),
    };
    vkCmdPushConstants(cmd, taa.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
    if (moved.image) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, taa.compare);
        vkCmdDispatch(cmd, (render.width + 15) / 16, (render.height + 15) / 16, 1);     // at half the size
    }
    // As wide as compute_barrier, and for the same reason.
    image_barrier(cmd, taa.change[now].image, general, readable, compute, VK_ACCESS_2_MEMORY_WRITE_BIT, compute, VK_ACCESS_2_MEMORY_READ_BIT);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, taa.resolve);
    vkCmdDispatch(cmd, (output.width + 7) / 8, (output.height + 7) / 8, 1);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, taa.keep_depth);
    vkCmdDispatch(cmd, (render.width + 7) / 8, (render.height + 7) / 8, 1);

    // Written now, read by the next frame.
    for (const GpuImage* image : {&taa.history[now], &taa.depth[now]}) {
        image_barrier(cmd, image->image, general, readable, compute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, compute,
                      VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }
    taa.newest = now;
    taa.fresh = false;
    taa.jitter = inputs.jitter;
}
// book-end: evaluate
