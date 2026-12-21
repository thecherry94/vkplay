// Small Vulkan helpers shared by the foundation and the scenes.
#pragma once

#include <volk.h>

// Layout transition of a whole single-mip, single-layer image
// (synchronization2). The source scope names what last touched the image,
// the destination scope what will touch it next.
void image_barrier(VkCommandBuffer cmd, VkImage image, VkImageLayout old_layout, VkImageLayout new_layout,
                   VkPipelineStageFlags2 src_stage, VkAccessFlags2 src_access, VkPipelineStageFlags2 dst_stage,
                   VkAccessFlags2 dst_access, VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT);
