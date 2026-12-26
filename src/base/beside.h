// Work for the card that has time: a second queue does it while the first one draws. For what is loaded while the scene runs: copies, and the structures of new meshes, of which
// a single one can take longer than a whole picture may. Nobody waits for it: whoever sends something is told in a later frame that it is done.
//
// Only for what no frame reads yet and what nothing else writes. Buffers that both queues use are made for both (Gpu::shared_families). A card or driver with one queue only
// (Intel, the processor's) has none of this; then beside_send says no, and the work has to go into the frame, a little at a time.
#pragma once

#include "base/gpu.h"

#include <deque>
#include <functional>

struct Beside {
    struct Job {
        VkCommandPool pool = VK_NULL_HANDLE;
        VkCommandBuffer cmd = VK_NULL_HANDLE;
        VkFence fence = VK_NULL_HANDLE;
        std::function<void()> done;
    };
    std::deque<Job> jobs;                   // in the order they were sent
    std::vector<Job> idle;                  // to be used again
};
// `done` is called by beside_poll. False: there is no second queue, or it did not work and the log says why; then `done` is never called.
bool beside_send(Gpu& gpu, Beside& beside, const std::function<void(VkCommandBuffer)>& record, std::function<void()> done);
// Once in a frame. Never waits.
void beside_poll(Gpu& gpu, Beside& beside);
// Waits for what is still on its way, without telling anybody.
void beside_destroy(Gpu& gpu, Beside& beside);
