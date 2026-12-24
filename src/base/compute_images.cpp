#include "base/compute_images.h"

#include "base/log.h"
#include "base/vk_util.h"

#include <array>

void pass_images_push(VkCommandBuffer cmd, VkPipelineLayout layout, std::span<const PassImage> images)
{
    constexpr size_t kMost = 32;   // push descriptors that every Vulkan 1.4 device allows
    std::array<VkDescriptorImageInfo, kMost> infos;
    std::array<VkWriteDescriptorSet, kMost> writes;
    uint32_t count = 0;
    for (const PassImage& p : images) {
        if (count == kMost) break;
        infos[count] = {.imageView = p.image->view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
        writes[count] = {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstBinding = p.binding,
            .descriptorCount = 1,
            .descriptorType = p.written ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
            .pImageInfo = &infos[count],
        };
        ++count;
    }
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 1, count, writes.data());
}

VkDescriptorSetLayoutBinding pass_frame_binding(uint32_t binding)
{
    return {.binding = binding, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT};
}

void pass_frame_push(VkCommandBuffer cmd, VkPipelineLayout layout, uint32_t binding, const GpuBuffer& frame, VkDeviceSize size)
{
    const VkDescriptorBufferInfo info = {.buffer = frame.buffer, .range = size};
    const VkWriteDescriptorSet write = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstBinding = binding,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .pBufferInfo = &info,
    };
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 1, 1, &write);
}

bool pass_layout_create(Gpu& gpu, VkDescriptorSetLayout set0, VkDescriptorSetLayout set1, uint32_t push_size, VkPipelineLayout& out)
{
    const VkDescriptorSetLayout sets[] = {set0, set1};
    const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, push_size};
    const VkPipelineLayoutCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2,
        .pSetLayouts = sets,
        .pushConstantRangeCount = push_size > 0 ? 1u : 0u,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &info, nullptr, &out) == VK_SUCCESS) return true;
    log_error("cannot create a pipeline layout for compute passes");
    return false;
}

void compute_barrier(VkCommandBuffer cmd)
{
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    // Storage writes, then storage and sampled reads would be all that is meant.
    // But then Intel's GPU (Vulkan 1.4.348) does not see what a shader with
    // ray queries has just written to a buffer. It does if any access is named.
    memory_barrier(cmd, compute, VK_ACCESS_2_MEMORY_WRITE_BIT, compute, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT);
}

void memory_barrier(VkCommandBuffer cmd, VkPipelineStageFlags2 from_stage, VkAccessFlags2 written, VkPipelineStageFlags2 to_stage,
                    VkAccessFlags2 use)
{
    const VkMemoryBarrier2 barrier = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = from_stage,
        .srcAccessMask = written,
        .dstStageMask = to_stage,
        .dstAccessMask = use,
    };
    const VkDependencyInfo dependency = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(cmd, &dependency);
}

void image_to_general(VkCommandBuffer cmd, const GpuImage& image)
{
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    image_barrier(cmd, image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, compute, 0, compute,
                  VK_ACCESS_2_SHADER_SAMPLED_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
}
