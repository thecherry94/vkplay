// Rendering without a window: no surface, no swapchain, no waiting for the
// display. Screenshots and benchmarks run this way, so they also work where
// there is no desktop.
#pragma once

#include "base/gpu.h"

#include <cstdint>
#include <functional>

// Records and submits `frames` frames as fast as the GPU takes them, with
// the same number of frames in flight as the windowed presenter. `record`
// gets the command buffer, the frame slot (0 .. kFramesInFlight-1) and the
// frame's index. Returns when the GPU has finished all of them.
//
// `late` is a test: each frame is sent only when the next one is recorded. If
// recording overwrites anything the frame before still has to read, that one
// is wrong then every time, not only when the GPU happens to be slow. Nothing
// may be destroyed while recording: a frame that uses it may not be sent yet.
bool headless_run(Gpu& gpu, uint32_t frames,
                  const std::function<void(VkCommandBuffer cmd, uint32_t slot, uint64_t index)>& record, bool late = false);
