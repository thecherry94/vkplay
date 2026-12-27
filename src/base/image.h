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
    VkImageView raw = VK_NULL_HANDLE;    // of an sRGB image that a compute shader writes (ImageDesc::raw): the same bytes as plain numbers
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
    VkFormat raw = VK_FORMAT_UNDEFINED;     // no shader can store into an sRGB image; through a view of this format it can, and does the encoding itself
    bool shared = false;             // the second queue fills it (beside.h)
};

// A 2D image and a view of it. Its layout starts as UNDEFINED.
bool image_create(Gpu& gpu, const ImageDesc& desc, GpuImage& out);
void image_destroy(Gpu& gpu, GpuImage& image);

// How many mip levels a full chain has: each level halves the size (rounding
// down) until it is 1x1.
uint32_t mip_level_count(uint32_t width, uint32_t height);

// A texture from 8-bit RGBA pixels (top row first), with a full mip chain,
// ready to be sampled (SHADER_READ_ONLY_OPTIMAL). srgb: the pixels are
// colours, to be decoded on reading; false for normals, roughness and other
// plain numbers. Blocks until the upload is done.
bool texture_create(Gpu& gpu, const uint8_t* rgba, uint32_t width, uint32_t height, GpuImage& out, bool srgb = true);

// The same from a PNG or JPEG file.
bool texture_load(Gpu& gpu, const std::filesystem::path& file, GpuImage& out);

// A sampler for surface textures: trilinear, 16x anisotropic, repeating
// unless told otherwise.
// `nearest` keeps hard pixels when magnified.
bool sampler_create(Gpu& gpu, VkSampler& out, VkSamplerAddressMode wrap_u = VK_SAMPLER_ADDRESS_MODE_REPEAT,
                    VkSamplerAddressMode wrap_v = VK_SAMPLER_ADDRESS_MODE_REPEAT, bool nearest = false);

// For pictures read between their pixels: linear, the edge goes on outside.
bool picture_sampler_create(Gpu& gpu, VkSampler& out);
