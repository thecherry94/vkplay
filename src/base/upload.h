// Getting much data to the GPU quickly: textures and buffers go through one
// piece of staging memory, used in turns. While the GPU copies out of one
// part of it, the CPU fills the next, and the GPU is told once per part
// instead of once per texture.
#pragma once

#include "base/buffer.h"
#include "base/image.h"
#include "base/upload_plan.h"

#include <span>

struct Uploader {
    static constexpr uint32_t kSegments = 3;
    struct Segment {
        VkCommandPool pool = VK_NULL_HANDLE;
        VkCommandBuffer cmd = VK_NULL_HANDLE;
        VkFence done = VK_NULL_HANDLE;
        bool submitted = false;          // and not waited for yet
    };

    Gpu* gpu = nullptr;
    GpuBuffer staging;
    Segment segments[kSegments];
    uint32_t current = 0;                // being filled
    StagingCursor cursor;
    uint32_t errors_before = 0;          // validation errors when the current segment was begun
    bool failed = false;                 // nothing more is submitted
    uint32_t submits = 0;
    VkDeviceSize bytes = 0;
};

constexpr VkDeviceSize kUploadSegment = 32ull << 20;

// `segment_size`: at least a row of blocks of the widest texture.
bool uploader_create(Gpu& gpu, Uploader& out, VkDeviceSize segment_size = kUploadSegment);

// Creates a buffer in GPU memory and starts filling it. `data` is no longer
// needed on return; the buffer can be used after uploader_finish.
// `room`: so many bytes more behind them, for what comes later (meshes.h).
bool upload_buffer(Uploader& uploader, VkBufferUsageFlags usage, std::span<const uint8_t> data, GpuBuffer& out, VkDeviceSize room = 0);

// The same for a texture with its mip levels, to be sampled by any shader.
// `also`: what else it is for (the test copies it back).
bool upload_texture(Uploader& uploader, const TextureImage& image, GpuImage& out, VkImageUsageFlags also = 0);

// Submits the rest, waits for everything and releases the staging memory.
// False if anything went wrong since uploader_create. Must be called in any
// case, before anything that was uploaded is used or destroyed.
bool uploader_finish(Uploader& uploader);

VkFormat texture_vk_format(TextureFormat format, bool srgb);
