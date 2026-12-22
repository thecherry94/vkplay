#include "base/tonemap.h"

#include "base/log.h"
#include "base/pipeline.h"
#include "base/vk_util.h"

#include <cmath>

namespace {
struct Push {
    float exposure;
    uint32_t mapper;
};
}   // namespace

bool tonemap_create(Gpu& gpu, VkFormat target_format, Tonemap& out)
{
    const VkDescriptorSetLayoutBinding binding = {
        .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
    };
    const VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = 1,
        .pBindings = &binding,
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
    return graphics_pipeline_create(gpu,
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
    if (tonemap.set_layout) vkDestroyDescriptorSetLayout(gpu.device, tonemap.set_layout, nullptr);
    tonemap = {};
}

// book-begin: draw
void tonemap_draw(Tonemap& tonemap, VkCommandBuffer cmd, VkImageView hdr, VkImageView target, VkExtent2D extent,
                  float exposure_stops, ToneMapper mapper)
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

    const VkDescriptorImageInfo image = {.imageView = hdr, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    const VkWriteDescriptorSet write = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstBinding = 0,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
        .pImageInfo = &image,
    };
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, tonemap.layout, 0, 1, &write);
    const Push push = {std::exp2(exposure_stops), static_cast<uint32_t>(mapper)};
    vkCmdPushConstants(cmd, tonemap.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), &push);
    vkCmdDraw(cmd, 3, 1, 0, 0);
    vkCmdEndRendering(cmd);
}
// book-end: draw
