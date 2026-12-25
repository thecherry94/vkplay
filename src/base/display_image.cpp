#include "base/display_image.h"

#include "base/compute_images.h"   // memory_barrier
#include "base/log.h"
#include "base/vk_util.h"

#include <cstring>

bool display_image_create(Gpu& gpu, VkExtent2D extent, DisplayImage& out)
{
    // book-begin: two-views
    // The image will be viewed in two formats. That must be announced when
    // it is created; naming the formats lets the driver keep its fast paths.
    const VkFormat view_formats[] = {kDisplayFormat, kDisplayFormatUi};
    const VkImageFormatListCreateInfo format_list = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO,
        .viewFormatCount = 2,
        .pViewFormats = view_formats,
    };
    const VkImageCreateInfo image_info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .pNext = &format_list,
        .flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = kDisplayFormat,
        .extent = {extent.width, extent.height, 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    // book-end: two-views
    const VmaAllocationCreateInfo alloc_info = {.usage = VMA_MEMORY_USAGE_AUTO};
    VkResult result = vmaCreateImage(gpu.allocator, &image_info, &alloc_info, &out.image, &out.allocation, nullptr);
    if (result != VK_SUCCESS) {
        log_error("cannot create the {}x{} display image (VkResult {})", extent.width, extent.height,
                  static_cast<int>(result));
        return false;
    }

    VkImageViewCreateInfo view_info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = out.image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = kDisplayFormat,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
    };
    result = vkCreateImageView(gpu.device, &view_info, nullptr, &out.view);
    if (result == VK_SUCCESS) {
        view_info.format = kDisplayFormatUi;
        result = vkCreateImageView(gpu.device, &view_info, nullptr, &out.view_ui);
    }
    if (result != VK_SUCCESS) {
        log_error("cannot create the display image view (VkResult {})", static_cast<int>(result));
        display_image_destroy(gpu, out);
        return false;
    }
    out.extent = extent;
    return true;
}

bool display_image_resize(Gpu& gpu, DisplayImage& display, VkExtent2D extent)
{
    if (extent.width == display.extent.width && extent.height == display.extent.height) return true;
    vkDeviceWaitIdle(gpu.device);
    display_image_destroy(gpu, display);
    return display_image_create(gpu, extent, display);
}

void display_image_destroy(Gpu& gpu, DisplayImage& display)
{
    if (display.view_ui) vkDestroyImageView(gpu.device, display.view_ui, nullptr);
    if (display.view) vkDestroyImageView(gpu.device, display.view, nullptr);
    if (display.image) vmaDestroyImage(gpu.allocator, display.image, display.allocation);
    display = {};
}

// book-begin: frame-barriers
void display_image_begin_frame(DisplayImage& display, VkCommandBuffer cmd)
{
    // The previous frame's copy out of the image must finish before it is
    // overwritten. Its old contents are not needed (UNDEFINED).
    image_barrier(cmd, display.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                  VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT,
                  VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
}

void display_image_end_frame(DisplayImage& display, VkCommandBuffer cmd)
{
    image_barrier(cmd, display.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                  VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                  VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
}
// book-end: frame-barriers

void display_image_clear(DisplayImage& display, VkCommandBuffer cmd)
{
    const VkRenderingAttachmentInfo color = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = display.view,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.color = {.float32 = {0.0f, 0.0f, 0.0f, 1.0f}}},
    };
    const VkRenderingInfo info = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, display.extent},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color,
    };
    vkCmdBeginRendering(cmd, &info);
    vkCmdEndRendering(cmd);
}

// book-begin: read-pixels
bool display_image_read_pixels(Gpu& gpu, DisplayImage& display, std::vector<uint8_t>& rgba)
{
    const VkDeviceSize size = static_cast<VkDeviceSize>(display.extent.width) * display.extent.height * 4;

    const VkBufferCreateInfo buffer_info = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
    };
    const VmaAllocationCreateInfo alloc_info = {
        .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
        .usage = VMA_MEMORY_USAGE_AUTO,
    };
    VkBuffer buffer = VK_NULL_HANDLE;
    VmaAllocation allocation = VK_NULL_HANDLE;
    VmaAllocationInfo mapped = {};
    if (vmaCreateBuffer(gpu.allocator, &buffer_info, &alloc_info, &buffer, &allocation, &mapped) != VK_SUCCESS) {
        log_error("cannot allocate {} bytes to read the image back", size);
        return false;
    }

    const bool ok = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        const VkBufferImageCopy region = {
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
            .imageExtent = {display.extent.width, display.extent.height, 1},
        };
        vkCmdCopyImageToBuffer(cmd, display.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer, 1, &region);
        // Waiting for the fence tells that the copy is done, not that the processor sees it.
        memory_barrier(cmd, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_HOST_BIT, VK_ACCESS_2_HOST_READ_BIT);
    });
    if (ok) {
        vmaInvalidateAllocation(gpu.allocator, allocation, 0, VK_WHOLE_SIZE);
        rgba.resize(static_cast<size_t>(size));
        std::memcpy(rgba.data(), mapped.pMappedData, rgba.size());
    }
    vmaDestroyBuffer(gpu.allocator, buffer, allocation);
    return ok;
}
// book-end: read-pixels
