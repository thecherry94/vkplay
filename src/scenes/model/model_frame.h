// What does not change during a frame, for every pass of the model scene: model_frame.slang on the C++ side.
#pragma once

#include "base/ages_data.h"
#include "base/day_sky.h"     // AirNearData, CloudShade
#include "base/gbuffer.h"     // ViewRays
#include "base/motion.h"      // MotionCamera
#include "base/rain_data.h"

#include <glm/glm.hpp>

#include <cstddef>

// Must match FrameData in model_frame.slang.
struct FrameData {
    glm::mat4 view_proj;
    ViewRays view;
    glm::vec4 to_sun, sun_light;
    glm::uvec4 options;
    MotionCamera motion;
    glm::vec4 jitter;   // xy: pixels, z: added to the texture level, w: how much the shine of curved things is spread
    glm::vec4 night_zenith, night_horizon, night_ground;   // SkyColours
    RainData rain;
    AgeData age;
    VkDeviceAddress water;
    glm::uvec2 pool;
    AirNearData air;
    CloudShade shade;
};
static_assert(offsetof(FrameData, air) % 16 == 0 && offsetof(FrameData, age) % 16 == 0);
