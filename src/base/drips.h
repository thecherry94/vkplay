// Water that drips from edges: awnings, roofs, umbrellas, signs. Where it falls
// is found out once, when a scene is loaded: rain runs down what it falls on, and
// where it reaches an edge with air below, it gathers and falls, always from the same
// places. Drawn with the rain (shaders/drips.slang, used by rain.slang).
//
// What it leaves out: water does not run from one roof on to the next, or down a wall
// or a pipe. What moves drips where it was when nothing had moved yet.
#pragma once

#include "base/model_data.h"
#include "base/rain_map.h"

#include <span>
#include <vector>

constexpr float kDripsSeenTo = 14.0f, kSplashesSeenTo = 8.0f;     // metres; DRIPS_TO and SPLASH_TO in shaders/rain.slang
constexpr uint32_t kMostDrips = 512;        // in one frame, the closest ones
constexpr float kMostDropsPerSecond = 12.0f;        // from one place

// Must match Drip in shaders/drips.slang.
struct Drip {
    glm::vec3 from = {};                    // where drops let go
    float lands = 0.0f;                     // the height of what is below
    float rate = 0.0f;                      // drops per second in heavy rain, in sixteenths
    uint32_t own = 0;                       // a number of its own
    glm::uvec2 unused = {};
};
static_assert(sizeof(Drip) == 32);

// Deliberate mistakes (--set break=N) of this file; those of the shader are listed there.
constexpr uint32_t kBreakDripsFromWalls = 310;      // drops fall along walls, too
constexpr uint32_t kBreakDripsAnywhere = 311;       // water does not gather: every edge drips alike
constexpr uint32_t kBreakDripsFirstSquare = 440;    // a triangle is only known in the first of its squares

// All places in the scene that drip.
std::vector<Drip> drips_find(const ModelData& data, const RainMap& map, uint32_t mistake = 0);
// Those that may be seen from here, the closest first. The compass is divided into
// sectors, so that whoever looks in one direction need not ask them all.
constexpr uint32_t kDripSectors = 256;      // SECTORS in shaders/rain.slang
constexpr uint32_t kMostInSectors = 32768;
struct DripsNear {
    std::vector<Drip> drips;                // at most kMostDrips
    std::vector<uint32_t> sectors;          // where the numbers of each sector begin, and where those of the last one end; behind them the numbers
};
DripsNear drips_near(std::span<const Drip> drips, glm::vec3 eye, glm::vec3 ahead);
// The compass from 0 to 4, as in rain.slang.
float compass(glm::vec2 direction);
