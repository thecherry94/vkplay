#include "base/buffer.h"

#include "base/compute_images.h"   // memory_barrier
#include "base/log.h"

// 0 unless shaders may read it that way.
static VkDeviceAddress address_of(Gpu& gpu, VkBuffer buffer, VkBufferUsageFlags usage)
{
    if (!(usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT)) return 0;
    const VkBufferDeviceAddressInfo info = {.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = buffer};
    return vkGetBufferDeviceAddress(gpu.device, &info);
}

bool buffer_create(Gpu& gpu, VkDeviceSize size, VkBufferUsageFlags usage, bool host_visible, GpuBuffer& out, VkDeviceSize alignment)
{
    const VkBufferCreateInfo buffer_info = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = usage,
    };
    VmaAllocationCreateInfo alloc_info = {.usage = VMA_MEMORY_USAGE_AUTO};
    if (host_visible) {
        // Written front to back, never read: lets the allocator pick
        // write-combined memory. Mapped for the buffer's whole life.
        alloc_info.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
    }
    VmaAllocationInfo info = {};
    const VkResult result = gpu.out_of_memory
                                ? VK_ERROR_OUT_OF_DEVICE_MEMORY
                                : vmaCreateBufferWithAlignment(gpu.allocator, &buffer_info, &alloc_info, alignment, &out.buffer, &out.allocation, &info);
    if (result != VK_SUCCESS) {
        log_error("cannot create a buffer of {} bytes (VkResult {})", size, static_cast<int>(result));
        out = {};
        return false;
    }
    out.mapped = host_visible ? info.pMappedData : nullptr;
    out.size = size;
    out.address = address_of(gpu, out.buffer, usage);
    return true;
}

bool buffer_create_to_read(Gpu& gpu, VkDeviceSize size, VkBufferUsageFlags usage, GpuBuffer& out)
{
    const VkBufferCreateInfo buffer_info = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size, .usage = usage};
    const VmaAllocationCreateInfo alloc_info = {
        .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,   // cached memory
        .usage = VMA_MEMORY_USAGE_AUTO,
    };
    VmaAllocationInfo info = {};
    if (vmaCreateBuffer(gpu.allocator, &buffer_info, &alloc_info, &out.buffer, &out.allocation, &info) != VK_SUCCESS) {
        log_error("cannot create a buffer of {} bytes to read back", size);
        out = {};
        return false;
    }
    out.mapped = info.pMappedData;
    out.size = size;
    out.address = address_of(gpu, out.buffer, usage);
    return true;
}

// book-begin: staging-upload
bool buffer_create_with_data(Gpu& gpu, VkBufferUsageFlags usage, const void* data, VkDeviceSize size, GpuBuffer& out)
{
    GpuBuffer staging;
    if (!buffer_create(gpu, size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, staging)) return false;

    bool ok = buffer_write(gpu, staging, data, size) &&
              buffer_create(gpu, size, usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, out);
    if (ok) {
        ok = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
            const VkBufferCopy region = {.size = size};
            vkCmdCopyBuffer(cmd, staging.buffer, out.buffer, 1, &region);
            // Waiting for the commands to finish is not enough: only a barrier
            // makes what they wrote visible to later ones.
            const VkMemoryBarrier2 written = {
                .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
                .srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
                .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT,
            };
            const VkDependencyInfo dependency = {
                .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &written};
            vkCmdPipelineBarrier2(cmd, &dependency);
        });
        if (!ok) buffer_destroy(gpu, out);
    }
    buffer_destroy(gpu, staging);
    return ok;
}
// book-end: staging-upload

bool buffer_write(Gpu& gpu, GpuBuffer& buffer, const void* data, VkDeviceSize size, VkDeviceSize offset)
{
    // Copies and, where the memory type needs it, flushes.
    const VkResult result = vmaCopyMemoryToAllocation(gpu.allocator, data, buffer.allocation, offset, size);
    if (result != VK_SUCCESS) {
        log_error("cannot write {} bytes to a buffer (VkResult {})", size, static_cast<int>(result));
        return false;
    }
    return true;
}

bool buffer_read(Gpu& gpu, const GpuBuffer& buffer, void* out, VkDeviceSize size)
{
    GpuBuffer staging;
    if (!buffer_create_to_read(gpu, size, VK_BUFFER_USAGE_TRANSFER_DST_BIT, staging)) return false;
    const bool ok = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        const VkBufferCopy region = {.size = size};
        vkCmdCopyBuffer(cmd, buffer.buffer, staging.buffer, 1, &region);
        // Waiting for the fence tells that the copy is done, not that the processor sees it.
        memory_barrier(cmd, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_HOST_BIT, VK_ACCESS_2_HOST_READ_BIT);
    }) && vmaCopyAllocationToMemory(gpu.allocator, staging.allocation, 0, out, size) == VK_SUCCESS;
    buffer_destroy(gpu, staging);
    if (!ok) log_error("cannot read a buffer back");
    return ok;
}

void buffer_destroy(Gpu& gpu, GpuBuffer& buffer)
{
    if (buffer.buffer) vmaDestroyBuffer(gpu.allocator, buffer.buffer, buffer.allocation);
    buffer = {};
}
