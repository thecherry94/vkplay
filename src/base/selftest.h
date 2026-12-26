// --selftest: drives the window through hiding the UI panel, resize,
// minimise, restore and close on a script, so those paths are exercised
// without a person.
#pragma once

#include <volk.h>

#include <cstdint>

struct GLFWwindow;
struct Ui;

struct SelfTest {
    enum Phase { Initial, PanelHidden, Smaller, Larger, Minimised, Restored, Done };
    static constexpr uint64_t kFramesPerPhase = 30;
    static constexpr uint64_t kExpectedFrames = 5 * kFramesPerPhase;

    Phase phase = Initial;
    uint64_t phase_start = 0;     // frames presented when the phase began
    double minimised_at = 0.0;
    uint64_t presented_then = 0;  // frames presented when the window had been minimised for a moment
    double began = -1.0;          // when the first frame came, in seconds

    // Call once per loop iteration, also while minimised. Returns false if
    // the script got stuck or found something wrong. `ui` may be null.
    bool step(GLFWwindow* window, uint64_t presented, VkExtent2D swapchain_extent, Ui* ui);

    // True once the whole script ran and enough frames were shown.
    bool passed(uint64_t presented) const { return phase == Done && presented >= kExpectedFrames; }
};
