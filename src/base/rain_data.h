// What shaders are told about the rain: the streaks (rain.h) and the rings,
// which every renderer has on its puddles (shaders/rain_rings.slang).
#pragma once

#include <glm/glm.hpp>

#include <cstdint>

constexpr uint32_t kStreaks = 1, kSplashes = 2, kDrips = 4;
// Must match Rain in shaders/rain_data.slang.
struct RainData {
    float amount = 0.0f;                    // of what falls and of rings; 0: none, 1: heavy
    float clock = 0.0f;                     // seconds; starts again after 256
    uint32_t mistake = 0;
    uint32_t parts = 0;                     // of what falls: kStreaks, kSplashes, kDrips
    glm::vec2 corner = {};                  // as in RainMap
    float per_metre = 0.0f;
    float wet = 0.0f;                       // surfaces that rain reaches: 0: dry, 1: soaked (shaders/wet.slang)
    glm::uvec2 size = {};
    uint64_t squares = 0;                   // the map's, for shaders
};
static_assert(sizeof(RainData) == 48);
