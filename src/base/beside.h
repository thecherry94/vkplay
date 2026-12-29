// Work for the card that has time: a second queue does it while the first one draws. For what is loaded while the scene runs: copies, and the structures of new meshes, of which
// a single one can take longer than a whole picture may. Nobody waits for it: whoever sends something is told in a later frame that it is done.
//
// Only for what no frame reads yet and what nothing else writes. Buffers may be used by both queues (buffer_create), images if they are made for it (ImageDesc::shared).
// A card or driver with one queue only (Intel, the processor's) does the work within the next picture, in the order it was sent, one piece in each.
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
        std::function<void(VkCommandBuffer)> record;    // only with one queue: still to be done,
        uint64_t frame = 0;                             //   or in this frame
    };
    std::deque<Job> jobs;                   // in the order they were sent
    std::vector<Job> idle;                  // to be used again
    bool owes = false;                      // beside_finish has written something that no frame has been told of
};
// `record` may only use what a queue for computing can do. False: it could not be sent and the log says why; then `done` is never called.
bool beside_send(Gpu& gpu, Beside& beside, std::function<void(VkCommandBuffer)> record, std::function<void()> done);
// Once in a frame, before anything of it is recorded that may use what has arrived; calls `done`. Never waits.
void beside_poll(Gpu& gpu, Beside& beside, VkCommandBuffer cmd, uint64_t frame);
// All of it, now, and whatever its `done` sends after it. Only between two frames; the next beside_poll tells the first queue. For somebody who has to wait anyway. False: the card is lost.
bool beside_finish(Gpu& gpu, Beside& beside);
// Waits for what is still on its way, without telling anybody. The card must have finished all frames.
void beside_destroy(Gpu& gpu, Beside& beside);
