// How long the GPU spends on each part of a frame, from timestamps the GPU
// itself writes. Results arrive a few frames late, when the frame they
// belong to has finished.
#pragma once

#include "base/gpu.h"
#include "base/presenter.h"   // kFramesInFlight

#include <span>
#include <string>
#include <vector>

struct PassTime {
    std::string name;
    double ms = 0.0;
};

struct GpuTimers {
    // With everything on, the model scene times 28 (six filter passes, fog,
    // steam, bloom, automatic exposure, things that move, the panel).
    static constexpr uint32_t kMaxPasses = 48;

    VkDevice device = VK_NULL_HANDLE;
    VkQueryPool pools[kFramesInFlight] = {};         // two timestamps per pass
    std::vector<std::string> names[kFramesInFlight]; // passes recorded in each slot, not read back yet
    uint32_t slot = 0;                               // slot being recorded
    double ms_per_tick = 0.0;
    uint64_t valid_mask = 0;                         // timestamps may have fewer than 64 meaningful bits
    std::vector<PassTime> results;                   // of the newest finished frame
    std::string left_out;                            // the first pass there was no room for; empty: none
};

bool gpu_timers_create(Gpu& gpu, GpuTimers& out);
void gpu_timers_destroy(Gpu& gpu, GpuTimers& timers);

// Reads the times of the frame last recorded in this slot into `results`.
// That frame must have finished on the GPU. Returns false if there was none.
bool gpu_timers_collect(GpuTimers& timers, uint32_t slot);

// Start of a frame, after the slot's fence was waited for. Collects the
// slot's previous frame first and returns whether there was one.
bool gpu_timers_begin_frame(GpuTimers& timers, VkCommandBuffer cmd, uint32_t slot);

// Around the commands to be timed. Passes may be nested. `timers` may be
// null. More than kMaxPasses are not timed, and the log says so once.
uint32_t gpu_timer_begin(GpuTimers* timers, VkCommandBuffer cmd, const char* name);
void gpu_timer_end(GpuTimers* timers, VkCommandBuffer cmd, uint32_t pass);
