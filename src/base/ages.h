// How used things look: faded, dirty, with rust. Materials ask for it, "extras": {"age": x, "pale": y, "rust": z} in the glTF file, and
// meshes say where they leave marks on the wall they hang on, "extras": {"marks": [...]}. Here all of it is worked out once, when the scene
// is loaded: how old each thing is, how high the ground is along its foot, and which marks are where. What a surface makes of it is in
// shaders/aged.slang. Arithmetic on the CPU, but for the upload.
#pragma once

#include "base/ages_data.h"
#include "base/buffer.h"
#include "base/model_data.h"

#include <cstdint>
#include <string>
#include <vector>

// book-begin: thing
// One part of a mesh in one place, as shaders see it. Must match AgedThing in shaders/aged.slang.
//
// The foot of a wall is where it meets the ground, and that is no single number: there is a kerb, there are steps. So each thing
// that stands knows the height of the ground at places kFootStep apart along its four sides, seen from above: the box around
// it, turned as it is. First along the side that looks along `along`, then the opposite one, then the one that looks to
// (-along.y, along.x), then its opposite. Always in the direction of the axis that runs along the side.
struct AgedThing {
    uint32_t look = 0;              // 8 bits each: age, pale, rust; from bit 24 kStandsStill. 0: as new
    uint32_t first = 0;             // of its heights
    uint32_t counts = 0;            // 8 bits for each side: how many. 0: nothing to stand on there
    float low = 0;                  // the height of its own lower edge
    glm::vec2 middle = {}, along = {1, 0}, half = {1, 1};       // of the box: x and z, the way of its first axis, half its size along both
};
// book-end: thing
static_assert(sizeof(AgedThing) == 40);
constexpr uint32_t kStandsStill = 1u << 24;     // dirt that comes from the ground or from above does not stick to what moves
constexpr float kFootStep = 0.25f;              // metres
constexpr uint32_t kMostFoot = 255;             // along one side
constexpr float kNoFoot = -1e9f;                // a height: here is no ground
constexpr float kAboveFoot = 0.6f;              // as far above the lower end of a thing the ground may be: a wall reaches down below the pavement,
constexpr float kAboveFootShare = 0.25f;        //   but a crate does not, so no more than this share of its height, and
constexpr float kLeastAboveFoot = 0.12f;        //   at least so much
constexpr float kBelowFoot = 0.1f;              // and so far below: what hangs higher does not stand

// One mark in the world. Must match AgeMark in shaders/aged.slang.
struct AgeMark {
    glm::vec3 at = {};              // on the wall, in the middle of the edge that water runs off
    float half_wide = 0;
    glm::vec2 way = {};             // x and z: which way the wall looks
    float length = 0;               // how far down
    uint32_t more = 0;              // 8 bits each: strength, share of rust; from bit 16 a number of its own
};
static_assert(sizeof(AgeMark) == 32);
constexpr uint32_t kMostInCell = 8;             // marks that a pixel looks at
constexpr uint32_t kMostAgeCells = 1u << 19;
constexpr float kLeastCell = 1.0f;              // metres
constexpr float kMarkReach = 0.10f;             // metres before and behind the wall where a mark still is

struct AgesFound {
    std::vector<AgedThing> things;              // empty: nothing here is old
    std::vector<float> ground;
    std::vector<AgeMark> marks;
    std::vector<uint32_t> cells, members;
    glm::vec3 corner = {};
    float per_metre = 0;
    glm::uvec3 size = {};
    uint32_t standing = 0;                      // things with a foot
    uint32_t dropped = 0;                       // marks left out in a cell that had too many, the smallest ones; counted once per cell
};
// Whether anything in the model asks for it.
bool ages_wanted(const ModelData& data);
AgesFound ages_find(const ModelData& data, uint32_t mistake = 0);
// Says why shaders must not be given this; empty: nothing found. As scene_data_problem in model.h.
std::string ages_problem(const AgesFound& ages, size_t instances);
// For shaders that run on the CPU: the lists where they are.
AgeData ages_on_cpu(const AgesFound& ages, float much, uint32_t mistake = 0);

// Deliberate mistakes on this side (--set break=N); the shader's are in aged.slang. The ground is wherever the thing's box ends;
// things that move get a foot, too; a mark is in the one cell where it begins; every house is as old as the next.
constexpr uint32_t kBreakFootOfBox = 720, kBreakFootMoves = 721, kBreakMarkInOneCell = 722, kBreakAllSameAge = 723;

struct Ages {
    GpuBuffer things, ground, marks, cells, members;
    AgeData data;                               // without `much` and `mistake`
};
// True also if there is nothing to upload. False: no memory, and everything looks new.
bool ages_upload(Gpu& gpu, const AgesFound& found, Ages& out);
void ages_destroy(Gpu& gpu, Ages& ages);
