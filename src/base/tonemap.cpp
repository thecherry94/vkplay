#include "base/tonemap.h"

#include "base/log.h"
#include "base/pipeline.h"
#include "base/vk_util.h"

#include <glm/glm.hpp>

#include <cmath>
#include <iterator>

namespace {
// Must match Push in shaders/tonemap.slang.
struct Push {
    VkDeviceAddress automatic;
    float exposure;
    uint32_t mapper;
    glm::vec2 glow_size;
    float glow_share;
    uint32_t options;                                     // of these:
};
constexpr uint32_t kAutomatic = 1, kGlowAdded = 2;
constexpr VkDescriptorType kBindings[] = {
    VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,   // the picture
    VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,   // its glow
    VK_DESCRIPTOR_TYPE_SAMPLER,
};
constexpr uint32_t kBindingCount = static_cast<uint32_t>(std::size(kBindings));
}   // namespace

bool tonemap_create(Gpu& gpu, VkFormat target_format, Tonemap& out)
{
    VkDescriptorSetLayoutBinding bindings[kBindingCount];
    for (uint32_t i = 0; i < kBindingCount; ++i) {
        bindings[i] = {.binding = i, .descriptorType = kBindings[i], .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT};
    }
    const VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = kBindingCount,
        .pBindings = bindings,
    };
    if (vkCreateDescriptorSetLayout(gpu.device, &set_info, nullptr, &out.set_layout) != VK_SUCCESS) {
        log_error("cannot create the tone-map descriptor layout");
        return false;
    }
    const VkPushConstantRange range = {VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Push)};
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &out.set_layout,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &out.layout) != VK_SUCCESS) {
        log_error("cannot create the tone-map pipeline layout");
        return false;
    }
    return picture_sampler_create(gpu, out.sampler) &&
           graphics_pipeline_create(gpu,
                                    {
                                        .shader_file = "tonemap.spv",
                                        .color_format = target_format,
                                        .cull = VK_CULL_MODE_NONE,
                                        .layout = out.layout,
                                    },
                                    out.pipeline);
}

void tonemap_destroy(Gpu& gpu, Tonemap& tonemap)
{
    if (tonemap.pipeline) vkDestroyPipeline(gpu.device, tonemap.pipeline, nullptr);
    if (tonemap.layout) vkDestroyPipelineLayout(gpu.device, tonemap.layout, nullptr);
    if (tonemap.sampler) vkDestroySampler(gpu.device, tonemap.sampler, nullptr);
    if (tonemap.set_layout) vkDestroyDescriptorSetLayout(gpu.device, tonemap.set_layout, nullptr);
    tonemap = {};
}

// book-begin: draw
void tonemap_draw(Tonemap& tonemap, VkCommandBuffer cmd, VkImageView hdr, VkImageView target, VkExtent2D extent,
                  float exposure_stops, ToneMapper mapper, const LensLight& lens)
{
    const VkRenderingAttachmentInfo color = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = target,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,   // every pixel is written
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
    };
    const VkRenderingInfo rendering = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, extent},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color,
    };
    vkCmdBeginRendering(cmd, &rendering);
    set_viewport_scissor(cmd, extent);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, tonemap.pipeline);

    const bool glows = lens.glow && lens.glow_share > 0.0f;
    const VkDescriptorImageInfo images[kBindingCount] = {
        {.imageView = hdr, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
        // Without a glow nobody reads this, but something must be there.
        {.imageView = glows ? lens.glow->view : hdr, .imageLayout = glows ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
        {.sampler = tonemap.sampler},
    };
    VkWriteDescriptorSet writes[kBindingCount];
    for (uint32_t i = 0; i < kBindingCount; ++i) {
        writes[i] = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = i, .descriptorCount = 1, .descriptorType = kBindings[i], .pImageInfo = &images[i]};
    }
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, tonemap.layout, 0, kBindingCount, writes);
    const Push push = {
        .automatic = lens.exposure,
        .exposure = std::exp2(exposure_stops),
        .mapper = static_cast<uint32_t>(mapper),
        .glow_size = glows ? glm::vec2(lens.glow->extent.width, lens.glow->extent.height) : glm::vec2(1),
        .glow_share = glows ? lens.glow_share : 0.0f,
        .options = (lens.exposure ? kAutomatic : 0) | (lens.glow_added ? kGlowAdded : 0),
    };
    vkCmdPushConstants(cmd, tonemap.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), &push);
    vkCmdDraw(cmd, 3, 1, 0, 0);
    vkCmdEndRendering(cmd);
}
// book-end: draw
