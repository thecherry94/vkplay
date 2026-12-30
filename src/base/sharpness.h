// How many lines are drawn before the upscaler makes the whole picture out of them: as many as the card has time for. In steps, since Ray Reconstruction cannot change its size without beginning anew:
// that is one late frame of 30 ms and four soft ones. So it happens seldom, and best when the picture changes altogether anyway. Pure arithmetic; who asks is a scene in a window.
#pragma once

#include <array>
#include <cstdint>

struct Sharpness {
    float budget = 15;                  // ms that a frame may take on the card: 67 a second
    uint32_t lines = 720;               // now
    std::array<float, 31> times = {};   // of the last frames, ms
    uint32_t many = 0;                  // how many came since the last change
    float since = 0, slow = 0, idle = 0;        // seconds: since the last change, for how long it has been too slow, for how long there would have been room for more
    bool fell = false;                  // the last change was one down: now it waits longer before it tries again
};

// What a frame takes at another size: some of it does not depend on that. Measured on an RTX 3080 outside a station and in its harbour, from 540 to 960 lines: right within half a millisecond.
float sharpness_guess(float ms, uint32_t lines, uint32_t other);
// Once for each frame. ms: what the card took for the newest finished one, 0: not known; most: the lines of the screen; cut: the picture is another one from now on. The answer: how many lines to draw.
uint32_t sharpness_step(Sharpness& s, float ms, float dt, uint32_t most, bool cut);
