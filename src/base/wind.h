// One wind for whatever it moves: the umbrellas of the lane sway in it (tools/night_alley/wind.cpp
// made their movement with the same function), rain slants, steam is blown away, sparks drift. So a gust that
// shakes the lanterns is the one that drives the rain.
#pragma once

#include "base/rain_map.h"
#include "base/steam.h"

#include <glm/glm.hpp>

#include <cmath>
#include <vector>

// Deliberate mistakes (--set break=N): it blows indoors as well; rain leans against it.
constexpr uint32_t kBreakWindIndoors = 428, kBreakRainAgainst = 429;

// book-begin: wind
// What the lane's umbrellas swing to, from about -1 to 1, all over again every 24 seconds. Sums of sines that repeat
// together: an animation can only hold what comes again. Below 0 it carries them the way the gusts go.
inline float wind_wave(float seconds)
{
    constexpr float once = 2 * 3.14159265f / 24;
    return 0.50f * std::sin(once * seconds) + 0.30f * std::sin(2 * once * seconds + 1.9f) + 0.20f * std::sin(3 * once * seconds + 4.1f);
}
constexpr float kGustWalks = 1.5f;      // metres per second, from +Z to -Z: it gets to different places at different times
// Metres per second along x and z at a place, now. strongest: in the hardest gust. Between two gusts it is calm.
// As wind_at in shaders/sparks.slang.
glm::vec2 wind_at(glm::vec2 strongest, double clock, float z);
// book-end: wind

// The plumes that it gets to, for Plume::outside: those that end under the open sky.
void plumes_find_wind(std::vector<Plume>& plumes, const RainMap& map);
// How they lean now.
std::vector<Plume> plumes_blown(std::vector<Plume> plumes, glm::vec2 strongest, double clock, uint32_t mistake = 0);
// How far a drop is carried for each metre that it falls, in the wind there always is and in that gust.
glm::vec2 rain_leans(glm::vec2 wind, uint32_t mistake = 0);
