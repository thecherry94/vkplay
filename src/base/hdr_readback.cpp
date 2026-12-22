#include "base/hdr_readback.h"

#include "base/buffer.h"
#include "base/log.h"
#include "base/vk_util.h"

#include <glm/gtc/packing.hpp>

#include <cstring>

// book-begin: read-back
bool hdr_read_back(Gpu& gpu, const GpuImage& image, VkImageLayout layout, FloatImage& out, std::vector<float>* fourth)
{
    const bool half = image.format == VK_FORMAT_R16G16B16A16_SFLOAT;
    if (!half && image.format != VK_FORMAT_R32G32B32A32_SFLOAT) {
        log_error("cannot read an image of format {} back as light", static_cast<int>(image.format));
        return false;
    }
    const size_t pixels = size_t{image.extent.width} * image.extent.height;
    const VkDeviceSize size = pixels * (half ? 8 : 16);
    GpuBuffer buffer;
    if (!buffer_create(gpu, size, VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, buffer)) return false;

    const bool copied = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        // Whatever wrote the image last must be finished, and visible.
        image_barrier(cmd, image.image, layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                      VK_ACCESS_2_MEMORY_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
        const VkBufferImageCopy region = {
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
            .imageExtent = {image.extent.width, image.extent.height, 1},
        };
        vkCmdCopyImageToBuffer(cmd, image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer.buffer, 1, &region);
        image_barrier(cmd, image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, layout, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, 0,
                      VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT);
        // The next copy, in buffer_read, is a submission of its own.
        const VkMemoryBarrier2 written = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
            .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
            .dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT,
        };
        const VkDependencyInfo dependency = {
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &written};
        vkCmdPipelineBarrier2(cmd, &dependency);
    });
    std::vector<uint8_t> bytes(size);
    const bool ok = copied && buffer_read(gpu, buffer, bytes.data(), size);
    buffer_destroy(gpu, buffer);
    if (!ok) return false;

    out.width = image.extent.width;
    out.height = image.extent.height;
    out.rgb.resize(pixels * 3);
    if (fourth) fourth->resize(pixels);
    const auto number = [&](size_t pixel, size_t channel) {
        float v = 0.0f;
        uint16_t h = 0;
        if (half) std::memcpy(&h, &bytes[pixel * 8 + channel * 2], 2);
        else std::memcpy(&v, &bytes[pixel * 16 + channel * 4], 4);
        return half ? glm::unpackHalf1x16(h) : v;
    };
    for (size_t i = 0; i < pixels; ++i) {
        for (size_t c = 0; c < 3; ++c) out.rgb[i * 3 + c] = number(i, c);
        if (fourth) (*fourth)[i] = number(i, 3);
    }
    return true;
}
// book-end: read-back
