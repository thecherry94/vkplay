// What a pipeline is given from outside: sets of images, samplers and buffers, and a few bytes of push constants. Vulkan
// wants both described before the pipeline is made. The first scenes write that out (triangle, shapes); from here on it is one line each.
#pragma once

#include "base/gpu.h"

#include <span>

// One entry of a set, for these stages.
VkDescriptorSetLayoutBinding set_binding(uint32_t binding, VkDescriptorType type, VkShaderStageFlags stages = VK_SHADER_STAGE_COMPUTE_BIT);

// A set whose entries are given while recording (push descriptors): either these bindings, or one of each type, numbered from 0.
bool push_set_layout_create(Gpu& gpu, std::span<const VkDescriptorSetLayoutBinding> bindings, VkDescriptorSetLayout& out);
bool push_set_layout_create(Gpu& gpu, std::span<const VkDescriptorType> types, VkShaderStageFlags stages, VkDescriptorSetLayout& out);

// The sets in their order, and `push_size` bytes of push constants (0: none).
bool pipeline_layout_create(Gpu& gpu, std::span<const VkDescriptorSetLayout> sets, VkShaderStageFlags stages, uint32_t push_size, VkPipelineLayout& out);

// Entries of such a set, for vkCmdPushDescriptorSet or gbuffer_push. They point at what they are given, which must live until then.
VkWriteDescriptorSet image_entry(uint32_t binding, VkDescriptorType type, const VkDescriptorImageInfo& info);    // or a sampler
VkWriteDescriptorSet uniform_entry(uint32_t binding, const VkDescriptorBufferInfo& info);
// The scene for rays. Here Vulkan wants a structure behind the entry; both are kept together.
struct WorldEntry {
    WorldEntry(uint32_t binding, const VkAccelerationStructureKHR& tlas);
    WorldEntry(const WorldEntry&) = delete;     // a copy would point into the other one

    VkWriteDescriptorSetAccelerationStructureKHR world;
    VkWriteDescriptorSet entry;
};
