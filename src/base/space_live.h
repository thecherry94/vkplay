// The light of space while somebody travels through it. Another thread works it out whenever a body has moved or grown so far that things would be lit otherwise; the frame then copies it into
// whichever of two buffers nobody reads. No frame waits.
#pragma once

#include "base/space_sky.h"

#include <future>
#include <optional>
#include <vector>

struct SpaceLive {
    std::vector<glm::vec3> behind;
    std::future<std::optional<EnvironmentData>> making;
    SpaceBodies made_for, making_for;
    Environment rooms[2];
    GpuBuffer staging[2];
    int shown = -1;                         // which room; -1: none yet
    uint64_t frames = 0, last = 0;          // frames so far; the one in which the room was changed
};
// Whether things would notice: a body has gone 2 degrees across the sky or a twentieth of its own width, whichever is more, or looks 5 % larger or smaller; the sun has moved by a degree; another one is there.
bool space_light_differs(const SpaceBodies& before, const SpaceBodies& now);

// Once a frame, before anybody reads the light. eyes: of space_eyes_upload, pixel: as there. patient: this frame waits for its own light, so the same frame is always the same picture.
// Returns true if the light is another one from this frame on. False with `shown` -1: use what there was.
bool space_live_step(Gpu& gpu, SpaceLive& live, VkCommandBuffer cmd, const SpaceSky& sky, const SpaceBodies& bodies, VkDeviceAddress eyes, float pixel, bool patient);
void space_live_destroy(Gpu& gpu, SpaceLive& live);
