#include "base/compute_images.h"

#include "base/layouts.h"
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
        writes[count] = image_entry(p.binding, p.written ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, infos[count]);
        ++count;
    }
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 1, count, writes.data());
}

VkDescriptorSetLayoutBinding pass_frame_binding(uint32_t binding)
{
    return set_binding(binding, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
}

void pass_frame_push(VkCommandBuffer cmd, VkPipelineLayout layout, uint32_t binding, const GpuBuffer& frame, VkDeviceSize size)
{
    const VkDescriptorBufferInfo info = {.buffer = frame.buffer, .range = size};
    const VkWriteDescriptorSet write = uniform_entry(binding, info);
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 1, 1, &write);
}

bool pass_layout_create(Gpu& gpu, VkDescriptorSetLayout set0, VkDescriptorSetLayout set1, uint32_t push_size, VkPipelineLayout& out)
{
    const VkDescriptorSetLayout sets[] = {set0, set1};
    return pipeline_layout_create(gpu, sets, VK_SHADER_STAGE_COMPUTE_BIT, push_size, out);
}

void compute_barrier(VkCommandBuffer cmd)
{
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    // Storage writes, then storage and sampled reads would be all that is meant.
    // But then Intel's GPU (Vulkan 1.4.348) does not see what a shader with
    // ray queries has just written to a buffer. It does if any access is named.
    memory_barrier(cmd, compute, VK_ACCESS_2_MEMORY_WRITE_BIT, compute, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT);
}

void image_to_general(VkCommandBuffer cmd, const GpuImage& image)
{
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    image_barrier(cmd, image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, compute, 0, compute,
                  VK_ACCESS_2_SHADER_SAMPLED_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
}
