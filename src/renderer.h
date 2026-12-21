// Draws the scene into the "display image", an offscreen colour image that
// is later copied to the window and read back for screenshots.
#pragma once

#include "gpu.h"

#include <cstdint>
#include <vector>

// 8-bit sRGB: shaders write linear colour, the GPU encodes it.
constexpr VkFormat kDisplayFormat = VK_FORMAT_R8G8B8A8_SRGB;

struct Renderer {
    VkExtent2D extent = {};
    VkImage image = VK_NULL_HANDLE;   // the display image
    VmaAllocation allocation = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
};

bool renderer_create(Gpu& gpu, VkExtent2D extent, Renderer& out);

// Recreates the display image at a new size. Waits for the GPU to go idle.
bool renderer_resize(Gpu& gpu, Renderer& r, VkExtent2D extent);

// Records one frame. Leaves the display image in TRANSFER_SRC_OPTIMAL,
// ready to be blitted or read back.
void renderer_draw(Renderer& r, VkCommandBuffer cmd);

// Copies the display image to memory: width * height * 4 bytes, RGBA, tightly
// packed. Call after a frame recorded by renderer_draw has been submitted.
bool renderer_read_pixels(Gpu& gpu, Renderer& r, std::vector<uint8_t>& rgba);

void renderer_destroy(Gpu& gpu, Renderer& r);

// Layout transition of a whole single-mip colour image (synchronization2).
void image_barrier(VkCommandBuffer cmd, VkImage image, VkImageLayout old_layout, VkImageLayout new_layout,
                   VkPipelineStageFlags2 src_stage, VkAccessFlags2 src_access, VkPipelineStageFlags2 dst_stage,
                   VkAccessFlags2 dst_access);
