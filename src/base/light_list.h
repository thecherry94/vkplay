// Every triangle that glows, in one list, so that a path can choose a point on
// a lamp instead of waiting until it hits one by chance. Shader side:
// shaders/lights.slang. The list is made and checked on the CPU; the GPU
// follows its numbers without asking.
#pragma once

#include "base/buffer.h"
#include "base/model_data.h"

#include <cstdint>
#include <string>
#include <vector>

// book-begin: entry
enum LightFlags : uint32_t {
    kLightVaries = 1,       // a texture decides what glows, or where there are holes
    kLightOneSided = 2,     // its material is not made to be seen from behind
    kLightMirrored = 4,     // its corners run clockwise seen from the front
};

// Must match LightTriangle in shaders/lights.slang. In world space.
struct LightTriangle {
    glm::vec3 corner;
    float density;          // chance of being chosen, per square metre; 0: never
    glm::vec3 edge1;        // from there to the second corner
    uint32_t instance;
    glm::vec3 edge2;        // and to the third
    uint32_t triangle;      // counted within the instance
    glm::vec3 light;        // what it sends out, averaged over it
    uint32_t flags;         // LightFlags
};
static_assert(sizeof(LightTriangle) == 64);

// Must match LightSlot. A slot of the alias table: with chance `own` the light
// of the same number, otherwise `other`.
struct LightSlot {
    float own;
    uint32_t other;
};

constexpr uint32_t kNoLight = 0xffffffff;
struct LightListData {
    std::vector<LightTriangle> lights;
    std::vector<LightSlot> table;          // one slot per light
    // Per instance: the number of its first triangle in `lights`, the others
    // follow in order. kNoLight: it does not glow.
    std::vector<uint32_t> first;
};
// book-end: entry

// Choosing uses 24 random bits; with more lights than this some would be
// noticeably preferred. 72 MiB.
constexpr uint64_t kMaxLights = 1u << 20;

// A deliberate mistake (--set break=109): `also_moving` below is true.
constexpr uint32_t kBreakMovingLamps = 109;

// Empty if nothing glows, or if too much does (with a warning): lamps are then
// found by chance as before, and the picture is the same but for its noise.
// The corners are places in the world and stay as they are made here, so what
// can move is left out: those lamps are still found by chance.
LightListData light_list_build(const ModelData& data, bool also_moving = false);
// Whether there are such lamps. A path must not end early then in the belief
// that all lamps have been asked for (kNoLastLook in fast_paths.h).
bool light_list_leaves_out(const ModelData& data);

// Says why shaders must not be given this list; empty = nothing found.
std::string light_list_problem(const ModelData& data, const LightListData& list);

// Must match LightListRef in shaders/lights.slang, behind an address.
struct LightListRef {
    VkDeviceAddress lights = 0, table = 0, first = 0;
    uint32_t count = 0;
    uint32_t candidates = 0;               // points looked at per choice; 0: do not choose, wait for chance
};
constexpr uint32_t kMaxLightCandidates = 32;   // MAX_LIGHT_CANDIDATES in lights.slang

struct LightList {
    GpuBuffer lights, table, first;
    uint32_t count = 0;
};
// Leaves `out` empty if there is nothing to choose from, or if the list must
// not reach the GPU (logged), or no memory for it: paths then find lamps by
// chance, which is no failure.
void light_list_create(Gpu& gpu, const ModelData& data, LightList& out, bool also_moving = false);
LightListRef light_list_ref(Gpu& gpu, const LightList& list);   // candidates: 0
void light_list_destroy(Gpu& gpu, LightList& list);
