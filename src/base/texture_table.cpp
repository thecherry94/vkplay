#include "base/texture_table.h"

#include "base/log.h"

#include <algorithm>

// book-begin: table
bool texture_table_create(Gpu& gpu, TextureTable& out)
{
    // Partially bound: unused entries may stay empty as long as no shader
    // reads them. Update after bind: entries may be added while command
    // buffers that use the table are in flight.
    const VkDescriptorBindingFlags flags =
        VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT;
    const VkDescriptorSetLayoutBindingFlagsCreateInfo flags_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO,
        .bindingCount = 1,
        .pBindingFlags = &flags,
    };
    const VkDescriptorSetLayoutBinding binding = {
        .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = TextureTable::kCapacity,
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT,
    };
    const VkDescriptorSetLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .pNext = &flags_info,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT,
        .bindingCount = 1,
        .pBindings = &binding,
    };
    const VkDescriptorPoolSize size = {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, TextureTable::kCapacity * kFramesInFlight};
    const VkDescriptorPoolCreateInfo pool_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT,
        .maxSets = kFramesInFlight,
        .poolSizeCount = 1,
        .pPoolSizes = &size,
    };
    VkResult result = vkCreateDescriptorSetLayout(gpu.device, &layout_info, nullptr, &out.layout);
    if (result == VK_SUCCESS) result = vkCreateDescriptorPool(gpu.device, &pool_info, nullptr, &out.pool);
    if (result == VK_SUCCESS) {
        VkDescriptorSetLayout layouts[kFramesInFlight];
        std::ranges::fill(layouts, out.layout);
        const VkDescriptorSetAllocateInfo alloc_info = {
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            .descriptorPool = out.pool,
            .descriptorSetCount = kFramesInFlight,
            .pSetLayouts = layouts,
        };
        result = vkAllocateDescriptorSets(gpu.device, &alloc_info, out.sets);
    }
    if (result != VK_SUCCESS) log_error("cannot create the texture table (VkResult {})", static_cast<int>(result));
    return result == VK_SUCCESS;
}
// book-end: table

void texture_table_destroy(Gpu& gpu, TextureTable& table)
{
    if (table.pool) vkDestroyDescriptorPool(gpu.device, table.pool, nullptr);
    if (table.layout) vkDestroyDescriptorSetLayout(gpu.device, table.layout, nullptr);
    table = {};
}

uint32_t texture_table_add(Gpu& gpu, TextureTable& table, VkImageView view, VkSampler sampler)
{
    if (table.count >= TextureTable::kCapacity) {
        log_error("the texture table is full ({} textures)", TextureTable::kCapacity);
        return UINT32_MAX;
    }
    for (uint32_t slot = 0; slot < kFramesInFlight; ++slot) texture_table_set(gpu, table, slot, table.count, view, sampler);
    return table.count++;
}

void texture_table_set(Gpu& gpu, TextureTable& table, uint32_t slot, uint32_t number, VkImageView view, VkSampler sampler)
{
    const VkDescriptorImageInfo image = {sampler, view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    const VkWriteDescriptorSet write = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = table.sets[slot],
        .dstBinding = 0,
        .dstArrayElement = number,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .pImageInfo = &image,
    };
    vkUpdateDescriptorSets(gpu.device, 1, &write, 0, nullptr);
}
