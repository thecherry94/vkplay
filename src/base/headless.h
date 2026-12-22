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
bool headless_run(Gpu& gpu, uint32_t frames,
                  const std::function<void(VkCommandBuffer cmd, uint32_t slot, uint64_t index)>& record);
