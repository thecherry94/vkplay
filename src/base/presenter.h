// Gets finished images onto the window: the swapchain, the per-frame
// command buffers and synchronisation, and the acquire -> record -> blit ->
// present sequence.
#pragma once

#include "base/gpu.h"
#include "base/swapchain.h"

#include <cstdint>
#include <functional>
#include <vector>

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
    uint32_t image_index = 0;                 // swapchain image taken by presenter_acquire
    uint32_t frame_index = 0;
    uint64_t presented = 0;                   // frames shown so far
    uint64_t last_id = 0;                     // number of the newest picture given to this swapchain; 0 = none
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

// How many finished pictures may wait in line for the screen. None, and a picture is as fresh as it can be; but a frame that needs more than half of
// the time between two refreshes would then miss every second one, and at 170 Hz (5.9 ms) that is any frame above 3 ms.
uint32_t pictures_in_line(double gpu_ms, double refresh_ms);

// Waits until the picture before the newest `queued` ones is on the screen,
// if the GPU can tell. Keeps the program in step with the display: without
// it, frames may be drawn in pairs, 1 ms and 32 ms apart, and motion jerks
// although the display gets a new picture every time.
void presenter_wait_shown(Gpu& gpu, Presenter& p, uint32_t queued);

// Waits until the next frame may be drawn: its slot is free and the display
// has an image for us. With vsync this is where the program spends most of
// its time, so read mouse and keyboard after it, not before. Presented means
// ready: presenter_frame must follow. Skipped means the swapchain went out
// of date: call presenter_prepare again.
FrameResult presenter_acquire(Gpu& gpu, Presenter& p);

// One frame. `record` fills the command buffer and must leave `source` in
// TRANSFER_SRC_OPTIMAL; the source is then scaled onto the window.
// Skipped means the swapchain went out of date: call presenter_prepare again.
FrameResult presenter_frame(Gpu& gpu, Presenter& p, VkImage source, VkExtent2D source_extent,
                            const std::function<void(VkCommandBuffer)>& record);
