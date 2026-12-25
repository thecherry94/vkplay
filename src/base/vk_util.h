// Small Vulkan helpers shared by the foundation and the scenes.
#pragma once

#include <volk.h>

// Layout transition of a whole image, all its mip levels
// (synchronization2). The source scope names what last touched the image,
// the destination scope what will touch it next.
void image_barrier(VkCommandBuffer cmd, VkImage image, VkImageLayout old_layout, VkImageLayout new_layout,
                   VkPipelineStageFlags2 src_stage, VkAccessFlags2 src_access, VkPipelineStageFlags2 dst_stage,
                   VkAccessFlags2 dst_access, VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT);

// For everything that these stages have written in memory: buffers, and images that keep their layout.
void memory_barrier(VkCommandBuffer cmd, VkPipelineStageFlags2 from_stage, VkAccessFlags2 written, VkPipelineStageFlags2 to_stage,
                    VkAccessFlags2 use);

// Viewport and scissor covering a whole target of this size, depth 0..1.
void set_viewport_scissor(VkCommandBuffer cmd, VkExtent2D extent);
