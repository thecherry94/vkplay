#include "base/headless.h"

#include "base/frame_stamps.h"
#include "base/log.h"

namespace {

struct Slot {
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    VkFence done = VK_NULL_HANDLE;
};

bool slot_create(Gpu& gpu, Slot& slot)
{
    const VkCommandPoolCreateInfo pool_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex = gpu.queue_family,
    };
    const VkFenceCreateInfo fence_info = {
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
        .flags = VK_FENCE_CREATE_SIGNALED_BIT,   // the first wait must not block
    };
    if (vkCreateCommandPool(gpu.device, &pool_info, nullptr, &slot.pool) != VK_SUCCESS ||
        vkCreateFence(gpu.device, &fence_info, nullptr, &slot.done) != VK_SUCCESS) {
        return false;
    }
    const VkCommandBufferAllocateInfo alloc_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = slot.pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };
    return vkAllocateCommandBuffers(gpu.device, &alloc_info, &slot.cmd) == VK_SUCCESS;
}

VkResult slot_submit(Gpu& gpu, const Slot& slot)
{
    const VkCommandBufferSubmitInfo cmd_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .commandBuffer = slot.cmd,
    };
    const VkSubmitInfo2 submit = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &cmd_info,
    };
    return vkQueueSubmit2(gpu.queue, 1, &submit, slot.done);
}

}   // namespace

// book-begin: headless-run
bool headless_run(Gpu& gpu, uint32_t frames,
                  const std::function<void(VkCommandBuffer cmd, uint32_t slot, uint64_t index)>& record, bool late)
{
    Slot slots[kFramesInFlight];
    bool ok = true;
    for (Slot& slot : slots) ok = ok && slot_create(gpu, slot);
    if (!ok) log_error("cannot create per-frame resources");
    const Slot* kept = nullptr;            // late: recorded, but not sent yet

    for (uint64_t index = 0; ok && index < frames; ++index) {
        const uint32_t i = static_cast<uint32_t>(index % kFramesInFlight);
        Slot& slot = slots[i];
        frame_stamps_begin(index);

        // The only thing that ever holds the CPU back: the slot's previous
        // frame must be finished before its command buffer is reused.
        if (const VkResult waited = vkWaitForFences(gpu.device, 1, &slot.done, VK_TRUE, UINT64_MAX); waited != VK_SUCCESS) {
            log_error("the GPU did not finish an earlier frame (VkResult {})", static_cast<int>(waited));
            ok = false;
            break;
        }
        frame_stamp("the fence of an earlier frame");
        vkResetFences(gpu.device, 1, &slot.done);
        vkResetCommandPool(gpu.device, slot.pool, 0);

        const VkCommandBufferBeginInfo begin = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
        };
        VkResult result = vkBeginCommandBuffer(slot.cmd, &begin);
        if (result == VK_SUCCESS) {
            const uint32_t errors = validation_error_count();
            record(slot.cmd, i, index);
            result = vkEndCommandBuffer(slot.cmd);
            frame_stamp("the end of recording");
            if (validation_error_count() != errors) {
                log_error("frame {} is not sent to the GPU: validation found it to be wrong", index);
                ok = false;
                break;
            }
        }
        if (result == VK_SUCCESS && kept) result = slot_submit(gpu, *kept);
        kept = late ? &slot : nullptr;
        if (result == VK_SUCCESS && (!late || index + 1 == frames)) result = slot_submit(gpu, slot);
        frame_stamp("handing it to the card");
        if (result != VK_SUCCESS) {
            log_error("cannot record or submit frame {} (VkResult {})", index, static_cast<int>(result));
            ok = false;
        }
    }

    if (const VkResult waited = vkDeviceWaitIdle(gpu.device); waited != VK_SUCCESS) {
        log_error("the GPU did not finish the last frames (VkResult {})", static_cast<int>(waited));
        ok = false;
    }
    for (Slot& slot : slots) {
        if (slot.done) vkDestroyFence(gpu.device, slot.done, nullptr);
        if (slot.pool) vkDestroyCommandPool(gpu.device, slot.pool, nullptr);
    }
    return ok;
}
// book-end: headless-run
