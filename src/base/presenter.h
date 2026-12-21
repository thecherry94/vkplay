// Gets finished images onto the window: the swapchain, the per-frame
// command buffers and synchronisation, and the acquire -> record -> blit ->
// present sequence.
#pragma once

#include "base/gpu.h"
#include "base/swapchain.h"

#include <cstdint>
#include <functional>
#include <vector>

constexpr uint32_t kFramesInFlight = 2;

// book-begin: frame-slot
// What one frame in flight needs for itself.
struct FrameSlot {
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    VkSemaphore acquired = VK_NULL_HANDLE;   // signalled when the swapchain image is ours
    VkFence done = VK_NULL_HANDLE;           // signalled when the GPU finished the frame
};
// book-end: frame-slot

struct Presenter {
    VkSurfaceKHR surface = VK_NULL_HANDLE;    // owned by the caller
    Swapchain swapchain;
    std::vector<VkSemaphore> present_ready;   // one per swapchain image
    FrameSlot frames[kFramesInFlight];
    uint32_t frame_index = 0;
    uint64_t presented = 0;                   // frames shown so far
    bool stale = true;                        // swapchain must be (re)built before the next frame
    int built_for_width = 0, built_for_height = 0;   // framebuffer size at the last build
};

enum class FrameResult { Presented, Skipped, Failed };

bool presenter_create(Gpu& gpu, VkSurfaceKHR surface, Presenter& out);
void presenter_destroy(Gpu& gpu, Presenter& p);

// Makes sure a swapchain for this framebuffer size exists. Returns false on
// a real error. While the window is minimised nothing can be built: the call
// returns true and p.stale stays set, so check it before presenter_frame.
bool presenter_prepare(Gpu& gpu, Presenter& p, int framebuffer_width, int framebuffer_height);

// One frame. `record` fills the command buffer and must leave `source` in
// TRANSFER_SRC_OPTIMAL; the source is then scaled onto the window.
// Skipped means the swapchain went out of date: call presenter_prepare again.
FrameResult presenter_frame(Gpu& gpu, Presenter& p, VkImage source, VkExtent2D source_extent,
                            const std::function<void(VkCommandBuffer)>& record);
