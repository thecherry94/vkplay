// What the GPU tests of upscalers share: images filled from numbers, and a
// result read back as numbers.
#pragma once

#include "base/buffer.h"
#include "base/image.h"
#include "base/tests/test_upscaler_pattern.h"
#include "base/tonemap.h"   // kHdrFormat
#include "base/upscaler.h"
#include "base/vk_util.h"

#include <glm/gtc/packing.hpp>

#include <cmath>
#include <cstdio>
#include <span>
#include <vector>

// An image an upscaler reads, and the buffer its contents come from.
struct InputImage {
    GpuImage image;
    GpuBuffer data;
    VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT;

    // T: one pixel as it lies in memory.
    template <typename T>
    bool create(Gpu& gpu, VkExtent2D size, VkFormat format)
    {
        const bool depth = format == VK_FORMAT_D32_SFLOAT;
        aspect = depth ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
        const VkImageUsageFlags usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                                        (depth ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : 0u);
        return image_create(gpu, {.extent = size, .format = format, .usage = usage, .aspect = aspect}, image) &&
               buffer_create(gpu, VkDeviceSize{size.width} * size.height * sizeof(T), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, data);
    }
    template <typename T>
    bool write(Gpu& gpu, const std::vector<T>& pixels)
    {
        return pixels.size() * sizeof(T) == data.size && buffer_write(gpu, data, pixels.data(), data.size);
    }
    void destroy(Gpu& gpu)
    {
        image_destroy(gpu, image);
        buffer_destroy(gpu, data);
    }

    // To SHADER_READ_ONLY_OPTIMAL.
    void upload(VkCommandBuffer cmd) const
    {
        image_barrier(cmd, image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                      VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0, VK_PIPELINE_STAGE_2_COPY_BIT,
                      VK_ACCESS_2_TRANSFER_WRITE_BIT, aspect);
        const VkBufferImageCopy region = {.imageSubresource = {aspect, 0, 0, 1},
                                          .imageExtent = {image.extent.width, image.extent.height, 1}};
        vkCmdCopyBufferToImage(cmd, data.buffer, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        image_barrier(cmd, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                      VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                      VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, aspect);
    }
};

// The image an upscaler writes, and the way back.
struct OutputImage {
    GpuImage image;
    GpuBuffer data;

    bool create(Gpu& gpu, VkExtent2D size)
    {
        return image_create(gpu, {.extent = size, .format = kHdrFormat,
                                  .usage = kUpscalerOutputUsage | VK_IMAGE_USAGE_SAMPLED_BIT |
                                           VK_IMAGE_USAGE_TRANSFER_SRC_BIT}, image) &&
               buffer_create(gpu, VkDeviceSize{size.width} * size.height * 8,
                             VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, data);
    }
    void destroy(Gpu& gpu)
    {
        image_destroy(gpu, image);
        buffer_destroy(gpu, data);
    }

    // To GENERAL, contents lost.
    void begin(VkCommandBuffer cmd) const
    {
        image_barrier(cmd, image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL,
                      VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                      VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    }
    // After the upscaler, for read().
    void copy(VkCommandBuffer cmd) const
    {
        image_barrier(cmd, image.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                      VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT, VK_PIPELINE_STAGE_2_COPY_BIT,
                      VK_ACCESS_2_TRANSFER_READ_BIT);
        const VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                                          .imageExtent = {image.extent.width, image.extent.height, 1}};
        vkCmdCopyImageToBuffer(cmd, image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, data.buffer, 1, &region);
        const VkMemoryBarrier2 barrier = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
            .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
            .dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT,
        };
        const VkDependencyInfo dependency = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                                             .memoryBarrierCount = 1,
                                             .pMemoryBarriers = &barrier};
        vkCmdPipelineBarrier2(cmd, &dependency);
    }
    // False also when a pixel is not a finite number.
    bool read(Gpu& gpu, pattern::Image& out) const
    {
        std::vector<uint64_t> halves(out.pixels.size());
        if (halves.size() * 8 != data.size || !buffer_read(gpu, data, halves.data(), halves.size() * 8)) return false;
        for (size_t i = 0; i < halves.size(); ++i) {
            const glm::vec3 c = glm::vec3(glm::unpackHalf4x16(halves[i]));
            if (!std::isfinite(c.x) || !std::isfinite(c.y) || !std::isfinite(c.z)) {
                std::printf("FAIL pixel %zu is not a finite number\n", i);
                return false;
            }
            out.pixels[i] = c;
        }
        return true;
    }
};

inline std::vector<uint64_t> as_halves(const pattern::Image& image)
{
    std::vector<uint64_t> halves(image.pixels.size());
    for (size_t i = 0; i < halves.size(); ++i) halves[i] = glm::packHalf4x16(glm::vec4(image.pixels[i], 1.0f));
    return halves;
}
