#include "base/layouts.h"

#include "base/log.h"

#include <vector>

VkDescriptorSetLayoutBinding set_binding(uint32_t binding, VkDescriptorType type, VkShaderStageFlags stages)
{
    return {.binding = binding, .descriptorType = type, .descriptorCount = 1, .stageFlags = stages};
}

bool push_set_layout_create(Gpu& gpu, std::span<const VkDescriptorSetLayoutBinding> bindings, VkDescriptorSetLayout& out)
{
    const VkDescriptorSetLayoutCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = static_cast<uint32_t>(bindings.size()),
        .pBindings = bindings.data(),
    };
    const VkResult result = vkCreateDescriptorSetLayout(gpu.device, &info, nullptr, &out);
    if (result != VK_SUCCESS) log_error("cannot create a descriptor layout with {} entries (VkResult {})", bindings.size(), static_cast<int>(result));
    return result == VK_SUCCESS;
}

bool push_set_layout_create(Gpu& gpu, std::span<const VkDescriptorType> types, VkShaderStageFlags stages, VkDescriptorSetLayout& out)
{
    std::vector<VkDescriptorSetLayoutBinding> bindings;
    for (const VkDescriptorType type : types) bindings.push_back(set_binding(static_cast<uint32_t>(bindings.size()), type, stages));
    return push_set_layout_create(gpu, bindings, out);
}

bool pipeline_layout_create(Gpu& gpu, std::span<const VkDescriptorSetLayout> sets, VkShaderStageFlags stages, uint32_t push_size, VkPipelineLayout& out)
{
    const VkPushConstantRange range = {stages, 0, push_size};
    const VkPipelineLayoutCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = static_cast<uint32_t>(sets.size()),
        .pSetLayouts = sets.data(),
        .pushConstantRangeCount = push_size > 0 ? 1u : 0u,
        .pPushConstantRanges = &range,
    };
    const VkResult result = vkCreatePipelineLayout(gpu.device, &info, nullptr, &out);
    if (result != VK_SUCCESS) log_error("cannot create a pipeline layout with {} sets (VkResult {})", sets.size(), static_cast<int>(result));
    return result == VK_SUCCESS;
}

VkWriteDescriptorSet image_entry(uint32_t binding, VkDescriptorType type, const VkDescriptorImageInfo& info)
{
    return {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = binding, .descriptorCount = 1, .descriptorType = type, .pImageInfo = &info};
}

VkWriteDescriptorSet uniform_entry(uint32_t binding, const VkDescriptorBufferInfo& info)
{
    return {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = binding, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &info};
}

WorldEntry::WorldEntry(uint32_t binding, const VkAccelerationStructureKHR& tlas)
    : world{.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR, .accelerationStructureCount = 1, .pAccelerationStructures = &tlas},
      entry{.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .pNext = &world, .dstBinding = binding, .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR}
{
}
