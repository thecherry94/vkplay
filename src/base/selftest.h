// --selftest: drives the window through resize, minimise, restore and close
// on a script, so the swapchain recreation path is exercised without a person.
#pragma once

#include <volk.h>

#include <cstdint>

struct GLFWwindow;

struct SelfTest {
    enum Phase { Initial, Smaller, Larger, Minimised, Restored, Done };
    static constexpr uint64_t kFramesPerPhase = 30;
    static constexpr uint64_t kExpectedFrames = 4 * kFramesPerPhase;

    Phase phase = Initial;
    uint64_t phase_start = 0;     // frames presented when the phase began
    double minimised_at = 0.0;

    // Call once per loop iteration, also while minimised. Returns false if
    // the script got stuck.
    bool step(GLFWwindow* window, uint64_t presented, VkExtent2D swapchain_extent);

    // True once the whole script ran and enough frames were shown.
    bool passed(uint64_t presented) const { return phase == Done && presented >= kExpectedFrames; }
};
