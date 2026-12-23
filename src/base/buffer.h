// GPU buffers: vertex and index data, uniform data, staging copies.
#pragma once

#include "base/gpu.h"

struct GpuBuffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    VmaAllocation allocation = VK_NULL_HANDLE;
    void* mapped = nullptr;      // set for host-visible buffers only
    VkDeviceSize size = 0;
};

// host_visible = the CPU writes to it directly (uniform data that changes
// every frame, staging copies). Otherwise the buffer lives in GPU memory
// and is filled through buffer_create_with_data.
bool buffer_create(Gpu& gpu, VkDeviceSize size, VkBufferUsageFlags usage, bool host_visible, GpuBuffer& out);

// Memory the GPU writes and the CPU reads through `mapped`: counters. Starts
// with zeros. The CPU has to invalidate the allocation before it reads.
bool buffer_create_for_reading(Gpu& gpu, VkDeviceSize size, VkBufferUsageFlags usage, GpuBuffer& out);

// A GPU-memory buffer with these contents: the data is written to a
// temporary host-visible buffer and copied across. Blocks until done.
bool buffer_create_with_data(Gpu& gpu, VkBufferUsageFlags usage, const void* data, VkDeviceSize size, GpuBuffer& out);

// Writes to a host-visible buffer, `offset` bytes from its start.
bool buffer_write(Gpu& gpu, GpuBuffer& buffer, const void* data, VkDeviceSize size, VkDeviceSize offset = 0);

// Copies a GPU-memory buffer (created with TRANSFER_SRC usage) back to the
// CPU. Blocks until done.
bool buffer_read(Gpu& gpu, const GpuBuffer& buffer, void* out, VkDeviceSize size);

// The address shaders read the buffer through (SHADER_DEVICE_ADDRESS usage).
VkDeviceAddress buffer_address(Gpu& gpu, const GpuBuffer& buffer);

void buffer_destroy(Gpu& gpu, GpuBuffer& buffer);
