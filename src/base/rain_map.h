// Where rain can fall: how high the highest thing is over each square of the
// ground, seen from above. Made once, on the CPU, from the triangles; it knows
// no camera. No GPU involved.
#pragma once

#include "base/model_data.h"

#include <vector>

// One square of the ground, as shaders read it. Distances: 65535 is kFarthest.
struct RainSquare {
    float height = -1e9f;               // of the highest thing over it; kNoGround: nothing there
    uint16_t shelter = 0;               // to the closest square where rain gets clearly lower: how deep under a roof
    uint16_t foot = 65535;              // to the closest one that is a kerb or a step higher: where water gathers
};
static_assert(sizeof(RainSquare) == 8);
struct RainMap {
    glm::vec2 corner = {};              // x and z of the first square's corner
    float per_metre = 1.0f;             // squares per metre
    glm::uvec2 size = {};               // squares along x and z; 0: empty
    std::vector<RainSquare> squares;    // rows along x, one after the other
};
constexpr uint32_t kMaxRainSquares = 1024;      // along each side
constexpr float kNoGround = -1e9f;
constexpr float kFarthest = 1.5f;           // metres

// Objects that can move count where they are when nothing has moved yet;
// what a skin bends (somebody who walks through) does not count, nor do parts
// with holes, like leaves.
RainMap rain_map_build(const ModelData& data);

// Whether a drop is still falling at this place, or has met something above it.
bool open_to_sky(const RainMap& map, glm::vec3 at);
