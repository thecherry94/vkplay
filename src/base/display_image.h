// The display image: the offscreen colour image every scene draws into. It
// is blitted to the window each frame and read back for screenshots.
#pragma once

#include "base/gpu.h"

#include <cstdint>
#include <vector>

// 8-bit sRGB: scenes write linear colour, the GPU encodes it.
constexpr VkFormat kDisplayFormat = VK_FORMAT_R8G8B8A8_SRGB;
constexpr VkFormat kDisplayFormatUi = VK_FORMAT_R8G8B8A8_UNORM;   // see DisplayImage::view_ui

struct DisplayImage {
    VkExtent2D extent = {};
    VkImage image = VK_NULL_HANDLE;
    VmaAllocation allocation = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;      // sRGB: what scenes draw through
    // The same pixels seen as plain 8-bit values, without the sRGB encoding
    // step. For drawing things whose colours are already sRGB-encoded: the UI.
    VkImageView view_ui = VK_NULL_HANDLE;
};

bool display_image_create(Gpu& gpu, VkExtent2D extent, DisplayImage& out);

// Recreates the image at a new size (waits for the GPU to go idle). Does
// nothing if the size is unchanged.
bool display_image_resize(Gpu& gpu, DisplayImage& display, VkExtent2D extent);
void display_image_destroy(Gpu& gpu, DisplayImage& display);

// Bracket a scene's drawing. After begin the image is a colour attachment
// (COLOR_ATTACHMENT_OPTIMAL) with undefined contents; after end it is in
// TRANSFER_SRC_OPTIMAL, ready to be blitted or read back.
void display_image_begin_frame(DisplayImage& display, VkCommandBuffer cmd);
void display_image_end_frame(DisplayImage& display, VkCommandBuffer cmd);
// Between the two, instead of drawing: all black.
void display_image_clear(DisplayImage& display, VkCommandBuffer cmd);

// Copies the image to memory: width * height * 4 bytes, RGBA, tightly packed.
// Call after a frame has been submitted.
bool display_image_read_pixels(Gpu& gpu, DisplayImage& display, std::vector<uint8_t>& rgba);
