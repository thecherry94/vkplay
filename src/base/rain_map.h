// Where rain can fall: how high the highest thing is over each square of the
// ground, seen from above. Made once, on the CPU, from the triangles; it knows
// no camera. No GPU involved.
#pragma once

#include "base/model_data.h"

#include <vector>

// One square of the ground, as shaders read it.
struct RainSquare {
    float height = kNoGroundHeight;     // of the highest thing over it
    float shelter = 0.0f;               // metres to the closest square where rain gets clearly lower, at most kMostShelter
    static constexpr float kNoGroundHeight = -1e9f;
};
struct RainMap {
    glm::vec2 corner = {};              // x and z of the first square's corner
    float per_metre = 1.0f;             // squares per metre
    glm::uvec2 size = {};               // squares along x and z; 0: empty
    std::vector<RainSquare> squares;    // rows along x, one after the other
};
constexpr uint32_t kMaxRainSquares = 1024;      // along each side
constexpr float kNoGround = RainSquare::kNoGroundHeight;    // nothing there
constexpr float kMostShelter = 1.5f, kClearlyLower = 0.3f;  // metres

// Objects that can move count where they are when nothing has moved yet;
// what a skin bends (somebody who walks through) does not count, nor do parts
// with holes, like leaves.
RainMap rain_map_build(const ModelData& data);

// Whether a drop is still falling at this place, or has met something above it.
bool open_to_sky(const RainMap& map, glm::vec3 at);
