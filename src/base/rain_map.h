// Where rain can fall: how high the highest thing is over each square of the
// ground, seen from above, and how far gusts carry rain in under it. Made once,
// on the CPU, from the triangles; it knows no camera. No GPU involved.
#pragma once

#include "base/model_data.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// One square of the ground, as shaders read it (shaders/rain_data.slang).
struct RainSquare {
    float height = -1e9f;               // of the highest thing over it; kNoGround: nothing there
    uint16_t shelter = 0;               // how far it is to where rain gets clearly lower: how deep under a roof. 65535: kFarthest
    uint8_t foot = 255;                 // to the closest square that is a kerb or a step higher: where water gathers. 255: kStepEnds
    uint8_t lid = 0;                    // what holds below the roof, see kIndoors
};
static_assert(sizeof(RainSquare) == 8);
// Not only the roof keeps rain out. The lower seven bits of `lid` are a height,
// in steps of kLayer down from `height`. Below it stands a room: kIndoors is
// set, and no gust gets in. Or the lintel of a door: rain comes in under it, as
// if it were the roof. Above it, and with 0, only the roof counts.
constexpr uint8_t kIndoors = 128;
constexpr float kLayer = 0.1f;          // metres
struct RainMap {
    glm::vec2 corner = {};              // x and z of the first square's corner
    float per_metre = 1.0f;             // squares per metre
    glm::uvec2 size = {};               // squares along x and z; 0: empty
    std::vector<RainSquare> squares;    // rows along x, one after the other
};
constexpr uint32_t kMaxRainSquares = 1024;      // along each side
constexpr float kNoGround = -1e9f;
constexpr float kFarthest = 1.5f, kStepEnds = 0.4f;     // metres

// Objects that can move count where they are when nothing has moved yet;
// what a skin bends (somebody who walks through) does not count, nor do parts
// with holes, like leaves. Nor does what is sheltered from rain wherever it is
// (MaterialData::sheltered): the houses at the end of the world, to which nobody goes, say so, and
// the squares can be smaller where people do.
RainMap rain_map_build(const ModelData& data, uint32_t mistake = 0);
// A deliberate mistake (--set break=230): walls keep nothing out, there are only roofs.
constexpr uint32_t kBreakNoWalls = 230;
// Another: what is sheltered counts, too.
constexpr uint32_t kBreakFarCounts = 460;

// book-begin: triangles
// The triangles it is made from, in the world. A town out of one street has 29
// million of them, a gigabyte, so they are not kept: whoever wants them gets them one
// by one, object by object, and several threads can each take an object.
using RainTriangle = std::array<glm::vec3, 3>;
class RainTriangles {
public:
    explicit RainTriangles(const ModelData& data, bool also_sheltered = false);
    uint32_t objects() const { return static_cast<uint32_t>(objects_.size()); }
    // Calls each(triangle) for all of one object, always in the same order.
    template <typename Each>
    void of(uint32_t object, const Each& each) const
    {
        const Instance& instance = data_.instances[objects_[object]];
        const Primitive& part = data_.primitives[instance.primitive];
        std::vector<glm::vec3> corners(part.vertex_count);
        for (uint32_t i = 0; i < part.vertex_count; ++i) corners[i] = instance.world * glm::vec4(data_.vertices[part.first_vertex + i].position, 1.0f);
        const uint32_t* index = &data_.indices[part.first_index];
        for (uint32_t i = 0; i + 2 < part.index_count; i += 3) {
            const RainTriangle t = {corners[index[i]], corners[index[i + 1]], corners[index[i + 2]]};
            if (plain(t[0]) && plain(t[1]) && plain(t[2])) each(t);
        }
    }

private:
    static bool plain(glm::vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
    const ModelData& data_;
    std::vector<uint32_t> objects_;     // numbers of instances
};
// book-end: triangles

// Whether a drop is still falling at this place, or has met something above it.
bool open_to_sky(const RainMap& map, glm::vec3 at);
// How far gusts carry rain in under a roof, after a fall of so many metres.
constexpr float kGusts = 0.12f;         // metres sideways per metre that it falls
inline float rain_reach(float falls, float gusts = kGusts) { return 0.1f + gusts * std::clamp(falls, 0.0f, 8.0f); }
// How much of the rain gets to a place under the roof of a square, with the
// gusts: 1 as in the open, 0 none. As blown_in in shaders/wet.slang, where noise
// shifts the border by up to half of its distance, inwards at -0.5.
float rain_blown_in(const RainSquare& square, float y, float shift = 0, float gusts = kGusts);
