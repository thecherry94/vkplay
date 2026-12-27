// GPU buffers: vertex and index data, uniform data, staging copies.
#pragma once

#include "base/gpu.h"

struct GpuBuffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    VmaAllocation allocation = VK_NULL_HANDLE;
    void* mapped = nullptr;      // set for host-visible buffers only
    VkDeviceSize size = 0;
    VkDeviceAddress address = 0; // through which shaders read it, if its usage says so (SHADER_DEVICE_ADDRESS)
};

// host_visible = the CPU writes to it directly (uniform data that changes
// every frame, staging copies). Otherwise the buffer lives in GPU memory
// and is filled through buffer_create_with_data. Its address is a multiple of `alignment`.
bool buffer_create(Gpu& gpu, VkDeviceSize size, VkBufferUsageFlags usage, bool host_visible, GpuBuffer& out, VkDeviceSize alignment = 1);

// Memory that the GPU writes and the CPU reads. That of buffer_create is made for the other way: reading it back would be slow.
bool buffer_create_to_read(Gpu& gpu, VkDeviceSize size, VkBufferUsageFlags usage, GpuBuffer& out);

// A GPU-memory buffer with these contents: the data is written to a
// temporary host-visible buffer and copied across. Blocks until done.
// `room`: so many bytes more behind them, for what comes later (meshes.h).
bool buffer_create_with_data(Gpu& gpu, VkBufferUsageFlags usage, const void* data, VkDeviceSize size, GpuBuffer& out, VkDeviceSize room = 0);

// Writes to a host-visible buffer, `offset` bytes from its start.
bool buffer_write(Gpu& gpu, GpuBuffer& buffer, const void* data, VkDeviceSize size, VkDeviceSize offset = 0);

// Copies a GPU-memory buffer (created with TRANSFER_SRC usage) back to the
// CPU. Blocks until done.
bool buffer_read(Gpu& gpu, const GpuBuffer& buffer, void* out, VkDeviceSize size);

void buffer_destroy(Gpu& gpu, GpuBuffer& buffer);
