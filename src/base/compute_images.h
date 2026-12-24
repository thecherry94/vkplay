// For passes that read and write many images of their own, one after the
// other. Such images stay in the layout GENERAL for good, in which they can
// be both read and written; between two passes one memory barrier then does
// for all of them.
#pragma once

#include "base/buffer.h"
#include "base/gpu.h"
#include "base/image.h"

#include <span>

// An image at its place in descriptor set 1.
struct PassImage {
    uint32_t binding = 0;
    const GpuImage* image = nullptr;
    bool written = false;           // a storage image (RWTexture2D), otherwise only read (Texture2D)
};
void pass_images_push(VkCommandBuffer cmd, VkPipelineLayout layout, std::span<const PassImage> images);

// What is the same for the whole frame, as a uniform buffer at its place in
// descriptor set 1. Not behind an address: see shaders/fog.slang.
VkDescriptorSetLayoutBinding pass_frame_binding(uint32_t binding);
void pass_frame_push(VkCommandBuffer cmd, VkPipelineLayout layout, uint32_t binding, const GpuBuffer& frame, VkDeviceSize size);

// A pipeline layout for compute shaders: two descriptor sets, the second one
// of push descriptors, and `push_size` bytes of push constants (0: none).
bool pass_layout_create(Gpu& gpu, VkDescriptorSetLayout set0, VkDescriptorSetLayout set1, uint32_t push_size, VkPipelineLayout& out);

// What earlier compute passes have written is visible to all that follow.
void compute_barrier(VkCommandBuffer cmd);

// The same between any stages, for everything they have written in memory.
void memory_barrier(VkCommandBuffer cmd, VkPipelineStageFlags2 from_stage, VkAccessFlags2 written, VkPipelineStageFlags2 to_stage,
                    VkAccessFlags2 use);

// From UNDEFINED, forgetting the contents, to GENERAL. Waits for compute
// passes that may still use the image.
void image_to_general(VkCommandBuffer cmd, const GpuImage& image);
