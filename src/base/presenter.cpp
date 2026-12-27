#include "base/presenter.h"

#include "base/frame_stamps.h"
#include "base/log.h"
#include "base/vk_util.h"

namespace {

void destroy_present_semaphores(Gpu& gpu, Presenter& p)
{
    for (VkSemaphore s : p.present_ready) vkDestroySemaphore(gpu.device, s, nullptr);
    p.present_ready.clear();
}

// book-begin: blit
// Scales the source image onto the swapchain image and makes it presentable.
void record_blit_to_swapchain(VkCommandBuffer cmd, VkImage source, VkExtent2D src, VkImage target, VkExtent2D dst)
{
    image_barrier(cmd, target, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                  VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, 0, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                  VK_ACCESS_2_TRANSFER_WRITE_BIT);

    const VkImageBlit2 region = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_BLIT_2,
        .srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .srcOffsets = {{0, 0, 0}, {static_cast<int32_t>(src.width), static_cast<int32_t>(src.height), 1}},
        .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .dstOffsets = {{0, 0, 0}, {static_cast<int32_t>(dst.width), static_cast<int32_t>(dst.height), 1}},
    };
    const VkBlitImageInfo2 blit = {
        .sType = VK_STRUCTURE_TYPE_BLIT_IMAGE_INFO_2,
        .srcImage = source,
        .srcImageLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        .dstImage = target,
        .dstImageLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .regionCount = 1,
        .pRegions = &region,
        .filter = VK_FILTER_LINEAR,
    };
    vkCmdBlitImage2(cmd, &blit);

    image_barrier(cmd, target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                  VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_NONE, 0);
}
// book-end: blit

}   // namespace

bool presenter_create(Gpu& gpu, VkSurfaceKHR surface, Presenter& out)
{
    out.surface = surface;
    for (FrameSlot& f : out.frames) {
        const VkCommandPoolCreateInfo pool_info = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
            .queueFamilyIndex = gpu.queue_family,
        };
        const VkSemaphoreCreateInfo semaphore_info = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        const VkFenceCreateInfo fence_info = {
            .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
            .flags = VK_FENCE_CREATE_SIGNALED_BIT,   // the first wait must not block
        };
        if (vkCreateCommandPool(gpu.device, &pool_info, nullptr, &f.pool) != VK_SUCCESS ||
            vkCreateSemaphore(gpu.device, &semaphore_info, nullptr, &f.acquired) != VK_SUCCESS ||
            vkCreateFence(gpu.device, &fence_info, nullptr, &f.done) != VK_SUCCESS) {
            log_error("cannot create per-frame resources");
            return false;
        }
        const VkCommandBufferAllocateInfo alloc_info = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            .commandPool = f.pool,
            .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
            .commandBufferCount = 1,
        };
        if (vkAllocateCommandBuffers(gpu.device, &alloc_info, &f.cmd) != VK_SUCCESS) {
            log_error("cannot allocate a frame command buffer");
            return false;
        }
    }
    return true;
}

void presenter_destroy(Gpu& gpu, Presenter& p)
{
    if (gpu.device) vkDeviceWaitIdle(gpu.device);
    for (FrameSlot& f : p.frames) {
        if (f.done) vkDestroyFence(gpu.device, f.done, nullptr);
        if (f.acquired) vkDestroySemaphore(gpu.device, f.acquired, nullptr);
        if (f.pool) vkDestroyCommandPool(gpu.device, f.pool, nullptr);
    }
    destroy_present_semaphores(gpu, p);
    swapchain_destroy(gpu, p.swapchain);
    p = {};
}

// book-begin: prepare
bool presenter_prepare(Gpu& gpu, Presenter& p, int framebuffer_width, int framebuffer_height)
{
    if (!p.stale && framebuffer_width == p.built_for_width && framebuffer_height == p.built_for_height) return true;

    p.stale = true;
    vkDeviceWaitIdle(gpu.device);
    const VkExtent2D desired = {static_cast<uint32_t>(framebuffer_width), static_cast<uint32_t>(framebuffer_height)};
    if (!swapchain_create(gpu, p.surface, desired, p.swapchain)) return false;
    if (p.swapchain.extent.width == 0) return true;   // minimised: stays stale

    p.last_id = 0;
    destroy_present_semaphores(gpu, p);
    for (size_t i = 0; i < p.swapchain.images.size(); ++i) {
        const VkSemaphoreCreateInfo info = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VkSemaphore semaphore = VK_NULL_HANDLE;
        if (vkCreateSemaphore(gpu.device, &info, nullptr, &semaphore) != VK_SUCCESS) {
            log_error("cannot create a present semaphore");
            return false;
        }
        p.present_ready.push_back(semaphore);
    }

    p.built_for_width = framebuffer_width;
    p.built_for_height = framebuffer_height;
    p.stale = false;
    return true;
}
// book-end: prepare

// book-begin: frame
uint32_t pictures_in_line(double gpu_ms, double refresh_ms) { return gpu_ms < 0.5 * refresh_ms ? 0 : 1; }

void presenter_wait_shown(Gpu& gpu, Presenter& p, uint32_t queued)
{
    if (!gpu.present_wait || p.last_id <= queued) return;
    // At most 50 ms: a covered window may never be shown.
    vkWaitForPresentKHR(gpu.device, p.swapchain.handle, p.last_id - queued, 50'000'000);
}

FrameResult presenter_acquire(Gpu& gpu, Presenter& p)
{
    FrameSlot& frame = p.frames[p.frame_index];
    frame_stamps_begin(p.presented);

    VkResult result = vkWaitForFences(gpu.device, 1, &frame.done, VK_TRUE, UINT64_MAX);
    if (result != VK_SUCCESS) {
        log_error("the GPU did not finish an earlier frame (VkResult {})", static_cast<int>(result));
        return FrameResult::Failed;
    }

    frame_stamp("the fence of an earlier frame");
    result = vkAcquireNextImageKHR(gpu.device, p.swapchain.handle, UINT64_MAX, frame.acquired,
                                            VK_NULL_HANDLE, &p.image_index);
    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        p.stale = true;
        return FrameResult::Skipped;
    }
    if (result == VK_SUBOPTIMAL_KHR) {
        p.stale = true;   // still usable for this frame
    } else if (result != VK_SUCCESS) {
        log_error("cannot acquire a swapchain image (VkResult {})", static_cast<int>(result));
        return FrameResult::Failed;
    }
    return FrameResult::Presented;
}

FrameResult presenter_frame(Gpu& gpu, Presenter& p, VkImage source, VkExtent2D source_extent,
                            const std::function<void(VkCommandBuffer)>& record)
{
    FrameSlot& frame = p.frames[p.frame_index];
    const uint32_t image_index = p.image_index;

    frame_stamp("an image of the window, keys and mouse");
    // Only now: an out-of-date acquire above must leave the fence signalled.
    vkResetFences(gpu.device, 1, &frame.done);
    vkResetCommandPool(gpu.device, frame.pool, 0);

    const VkCommandBufferBeginInfo begin = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    vkBeginCommandBuffer(frame.cmd, &begin);
    const uint32_t errors = validation_error_count();
    record(frame.cmd);
    record_blit_to_swapchain(frame.cmd, source, source_extent, p.swapchain.images[image_index], p.swapchain.extent);
    vkEndCommandBuffer(frame.cmd);
    frame_stamp("recording");
    if (validation_error_count() != errors) {
        log_error("the frame is not sent to the GPU: validation found it to be wrong");
        return FrameResult::Failed;
    }

    const VkSemaphoreSubmitInfo wait = {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = frame.acquired,
        .stageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,   // first use of the swapchain image
    };
    const VkSemaphoreSubmitInfo signal = {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = p.present_ready[image_index],
        .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
    };
    const VkCommandBufferSubmitInfo cmd_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .commandBuffer = frame.cmd,
    };
    const VkSubmitInfo2 submit = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = 1,
        .pWaitSemaphoreInfos = &wait,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &cmd_info,
        .signalSemaphoreInfoCount = 1,
        .pSignalSemaphoreInfos = &signal,
    };
    VkResult result = vkQueueSubmit2(gpu.queue, 1, &submit, frame.done);
    if (result != VK_SUCCESS) {
        log_error("cannot submit the frame (VkResult {})", static_cast<int>(result));
        return FrameResult::Failed;
    }

    const uint64_t id = p.last_id + 1;
    const VkPresentIdKHR present_id = {
        .sType = VK_STRUCTURE_TYPE_PRESENT_ID_KHR,
        .swapchainCount = 1,
        .pPresentIds = &id,
    };
    const VkPresentInfoKHR present = {
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .pNext = gpu.present_wait ? &present_id : nullptr,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &p.present_ready[image_index],
        .swapchainCount = 1,
        .pSwapchains = &p.swapchain.handle,
        .pImageIndices = &image_index,
    };
    result = vkQueuePresentKHR(gpu.queue, &present);
    frame_stamp("handing it to the card and to the window");
    p.frame_index = (p.frame_index + 1) % kFramesInFlight;

    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        p.stale = true;
        return FrameResult::Skipped;
    }
    if (result == VK_SUBOPTIMAL_KHR) {
        p.stale = true;
    } else if (result != VK_SUCCESS) {
        log_error("cannot present (VkResult {})", static_cast<int>(result));
        return FrameResult::Failed;
    }
    p.last_id = id;
    ++p.presented;
    return FrameResult::Presented;
}
// book-end: frame
