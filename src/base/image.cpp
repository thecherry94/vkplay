#include "base/image.h"

#include "base/buffer.h"
#include "base/image_io.h"
#include "base/log.h"

#include <algorithm>
#include <vector>

namespace {

// Layout transition of a range of mip levels.
void mip_barrier(VkCommandBuffer cmd, VkImage image, uint32_t first_level, uint32_t level_count,
                 VkImageLayout old_layout, VkImageLayout new_layout, VkPipelineStageFlags2 src_stage,
                 VkAccessFlags2 src_access, VkPipelineStageFlags2 dst_stage, VkAccessFlags2 dst_access)
{
    const VkImageMemoryBarrier2 barrier = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = src_stage,
        .srcAccessMask = src_access,
        .dstStageMask = dst_stage,
        .dstAccessMask = dst_access,
        .oldLayout = old_layout,
        .newLayout = new_layout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, first_level, level_count, 0, 1},
    };
    const VkDependencyInfo dependency = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &barrier,
    };
    vkCmdPipelineBarrier2(cmd, &dependency);
}

}   // namespace

bool image_create(Gpu& gpu, const ImageDesc& desc, GpuImage& out)
{
    // Only the second view may be stored into: hence EXTENDED_USAGE, which lets the image have a usage that its own format does not allow.
    const VkFormat both[] = {desc.format, desc.raw};
    const VkImageFormatListCreateInfo formats = {.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO, .viewFormatCount = 2, .pViewFormats = both};
    const VkImageCreateInfo image_info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .pNext = desc.raw ? &formats : nullptr,
        .flags = desc.raw ? VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT | VK_IMAGE_CREATE_EXTENDED_USAGE_BIT : VkImageCreateFlags{0},
        .imageType = VK_IMAGE_TYPE_2D,
        .format = desc.format,
        .extent = {desc.extent.width, desc.extent.height, 1},
        .mipLevels = desc.mip_levels,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = desc.usage | (desc.raw ? VK_IMAGE_USAGE_STORAGE_BIT : VkImageUsageFlags{0}),
        .sharingMode = desc.shared && gpu.beside ? VK_SHARING_MODE_CONCURRENT : VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount = desc.shared && gpu.beside ? 2u : 0u,
        .pQueueFamilyIndices = gpu.families,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    const VmaAllocationCreateInfo alloc_info = {.usage = VMA_MEMORY_USAGE_AUTO};
    VkResult result = gpu.out_of_memory ? VK_ERROR_OUT_OF_DEVICE_MEMORY
                                        : vmaCreateImage(gpu.allocator, &image_info, &alloc_info, &out.image, &out.allocation, nullptr);
    if (result != VK_SUCCESS) {
        log_error("cannot create a {}x{} image (VkResult {})", desc.extent.width, desc.extent.height,
                  static_cast<int>(result));
        out = {};
        return false;
    }

    const VkImageViewUsageCreateInfo usual = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_USAGE_CREATE_INFO, .usage = desc.usage};
    VkImageViewCreateInfo view_info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .pNext = desc.raw ? &usual : nullptr,
        .image = out.image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = desc.format,
        .subresourceRange = {desc.aspect, 0, desc.mip_levels, 0, 1},
    };
    result = vkCreateImageView(gpu.device, &view_info, nullptr, &out.view);
    if (result == VK_SUCCESS && desc.raw) {
        const VkImageViewUsageCreateInfo stored = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_USAGE_CREATE_INFO, .usage = VK_IMAGE_USAGE_STORAGE_BIT};
        view_info.pNext = &stored, view_info.format = desc.raw;
        result = vkCreateImageView(gpu.device, &view_info, nullptr, &out.raw);
    }
    if (result != VK_SUCCESS) {
        log_error("cannot create an image view (VkResult {})", static_cast<int>(result));
        image_destroy(gpu, out);
        return false;
    }
    out.format = desc.format;
    out.extent = desc.extent;
    out.mip_levels = desc.mip_levels;
    return true;
}

void image_destroy(Gpu& gpu, GpuImage& image)
{
    if (image.view) vkDestroyImageView(gpu.device, image.view, nullptr);
    if (image.raw) vkDestroyImageView(gpu.device, image.raw, nullptr);
    if (image.image) vmaDestroyImage(gpu.allocator, image.image, image.allocation);
    image = {};
}

uint32_t mip_level_count(uint32_t width, uint32_t height)
{
    uint32_t levels = 1;
    for (uint32_t size = std::max(width, height); size > 1; size /= 2) ++levels;
    return levels;
}

bool texture_create(Gpu& gpu, const uint8_t* rgba, uint32_t width, uint32_t height, GpuImage& out, bool srgb)
{
    VkPhysicalDeviceProperties properties = {};
    vkGetPhysicalDeviceProperties(gpu.physical, &properties);
    const uint32_t limit = properties.limits.maxImageDimension2D;
    if (width == 0 || height == 0 || width > limit || height > limit) {
        log_error("a texture of {}x{} is not possible on this GPU (at most {} each way)", width, height, limit);
        return false;
    }
    const uint32_t levels = mip_level_count(width, height);
    const VkDeviceSize bytes = static_cast<VkDeviceSize>(width) * height * 4;

    GpuBuffer staging;
    if (!buffer_create(gpu, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, staging)) return false;

    // TRANSFER_SRC as well: each mip level is the source for the next.
    const ImageDesc desc = {
        .extent = {width, height},
        .format = srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM,
        .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        .mip_levels = levels,
    };
    bool ok = buffer_write(gpu, staging, rgba, bytes) && image_create(gpu, desc, out);
    if (ok) {
        // book-begin: mip-chain
        ok = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
            const VkPipelineStageFlags2 transfer = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
            const VkPipelineStageFlags2 shaders = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;

            // Every level will be written first: level 0 by the copy, the
            // others by a blit.
            mip_barrier(cmd, out.image, 0, levels, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                        VK_PIPELINE_STAGE_2_NONE, 0, transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT);

            const VkBufferImageCopy region = {
                .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                .imageExtent = {width, height, 1},
            };
            vkCmdCopyBufferToImage(cmd, staging.buffer, out.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

            // Each level is the previous one scaled to half size. The GPU
            // filters in linear light: it decodes sRGB, averages, encodes.
            int32_t w = static_cast<int32_t>(width), h = static_cast<int32_t>(height);
            for (uint32_t level = 1; level < levels; ++level) {
                const int32_t next_w = std::max(w / 2, 1), next_h = std::max(h / 2, 1);

                // The level just written becomes the source.
                mip_barrier(cmd, out.image, level - 1, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                            VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT, transfer,
                            VK_ACCESS_2_TRANSFER_READ_BIT);

                const VkImageBlit2 blit_region = {
                    .sType = VK_STRUCTURE_TYPE_IMAGE_BLIT_2,
                    .srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level - 1, 0, 1},
                    .srcOffsets = {{0, 0, 0}, {w, h, 1}},
                    .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level, 0, 1},
                    .dstOffsets = {{0, 0, 0}, {next_w, next_h, 1}},
                };
                const VkBlitImageInfo2 blit = {
                    .sType = VK_STRUCTURE_TYPE_BLIT_IMAGE_INFO_2,
                    .srcImage = out.image,
                    .srcImageLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                    .dstImage = out.image,
                    .dstImageLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                    .regionCount = 1,
                    .pRegions = &blit_region,
                    .filter = VK_FILTER_LINEAR,
                };
                vkCmdBlitImage2(cmd, &blit);

                // Done with the source level: make it readable by shaders.
                mip_barrier(cmd, out.image, level - 1, 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, transfer, VK_ACCESS_2_TRANSFER_READ_BIT,
                            shaders, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
                w = next_w;
                h = next_h;
            }
            // The last level was only ever written.
            mip_barrier(cmd, out.image, levels - 1, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                        shaders, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
        });
        // book-end: mip-chain
        if (!ok) image_destroy(gpu, out);
    }
    buffer_destroy(gpu, staging);
    return ok;
}

bool texture_load(Gpu& gpu, const std::filesystem::path& file, GpuImage& out)
{
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> rgba;
    return read_image(file, width, height, rgba) && texture_create(gpu, rgba.data(), width, height, out);
}

// With anisotropic filtering Vulkan lets the GPU filter as it likes. Intel's
// then blends also where hard edges were asked for. NVIDIA's keeps them hard,
// and without the filter pictures with such textures are noisier there.
static bool softens_hard_edges(const Gpu& gpu)
{
    constexpr uint32_t kIntel = 0x8086;
    VkPhysicalDeviceProperties properties = {};
    vkGetPhysicalDeviceProperties(gpu.physical, &properties);
    return properties.vendorID == kIntel;
}

// book-begin: sampler
bool sampler_create(Gpu& gpu, VkSampler& out, VkSamplerAddressMode wrap_u, VkSamplerAddressMode wrap_v, bool nearest)
{
    const VkSamplerCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = nearest ? VK_FILTER_NEAREST : VK_FILTER_LINEAR,   // closer than the texture's resolution: blend 4 texels
        .minFilter = VK_FILTER_LINEAR,                     // further: blend 4 texels of a mip level ...
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,       // ... and blend the two nearest levels
        .addressModeU = wrap_u,
        .addressModeV = wrap_v,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .anisotropyEnable = nearest && softens_hard_edges(gpu) ? VK_FALSE : VK_TRUE,   // surfaces seen at a flat angle stay sharp
        .maxAnisotropy = 16.0f,                            // every Vulkan 1.4 device supports 16
        .minLod = 0.0f,
        .maxLod = VK_LOD_CLAMP_NONE,                       // use every mip level there is
    };
    const VkResult result = vkCreateSampler(gpu.device, &info, nullptr, &out);
    if (result != VK_SUCCESS) {
        log_error("cannot create a sampler (VkResult {})", static_cast<int>(result));
        return false;
    }
    return true;
}
// book-end: sampler

bool picture_sampler_create(Gpu& gpu, VkSampler& out)
{
    const VkSamplerCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
    };
    if (vkCreateSampler(gpu.device, &info, nullptr, &out) == VK_SUCCESS) return true;
    log_error("cannot create a sampler for pictures");
    return false;
}
