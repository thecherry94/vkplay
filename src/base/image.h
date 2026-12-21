// GPU images: render targets such as a depth buffer, and textures with
// their mip chain.
#pragma once

#include "base/gpu.h"

#include <cstdint>
#include <filesystem>

struct GpuImage {
    VkImage image = VK_NULL_HANDLE;
    VmaAllocation allocation = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;   // the whole image, all mip levels
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkExtent2D extent = {};
    uint32_t mip_levels = 0;
};

struct ImageDesc {
    VkExtent2D extent = {};
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkImageUsageFlags usage = 0;
    VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT;   // DEPTH for a depth buffer
    uint32_t mip_levels = 1;
};

// A 2D image and a view of it. Its layout starts as UNDEFINED.
bool image_create(Gpu& gpu, const ImageDesc& desc, GpuImage& out);
void image_destroy(Gpu& gpu, GpuImage& image);

// How many mip levels a full chain has: each level halves the size (rounding
// down) until it is 1x1.
uint32_t mip_level_count(uint32_t width, uint32_t height);

// A colour texture from 8-bit RGBA pixels (sRGB-encoded, top row first),
// with a full mip chain, ready to be sampled (SHADER_READ_ONLY_OPTIMAL).
// Blocks until the upload is done.
bool texture_create(Gpu& gpu, const uint8_t* rgba, uint32_t width, uint32_t height, GpuImage& out);

// The same from a PNG or JPEG file.
bool texture_load(Gpu& gpu, const std::filesystem::path& file, GpuImage& out);

// The sampler for surface textures: repeating, trilinear, 16x anisotropic
// (or as much as the GPU offers).
bool sampler_create(Gpu& gpu, VkSampler& out);
