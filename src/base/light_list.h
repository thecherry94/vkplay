// Every triangle that glows, in one list, so that a path can choose a point on
// a lamp instead of waiting until it hits one by chance. Shader side:
// shaders/lights.slang. The list is made and checked on the CPU; the GPU
// follows its numbers without asking.
#pragma once

#include "base/free_lamps.h"
#include "base/buffer.h"
#include "base/model_data.h"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

// book-begin: entry
enum LightFlags : uint32_t {
    kLightVaries = 1,       // a texture decides what glows, or where there are holes, or the light flickers: ask the material
    kLightOneSided = 2,     // its material is not made to be seen from behind
    kLightMirrored = 4,     // its corners run clockwise seen from the front
    kLightUnseen = 8,       // no ray can hit it, since there is nothing solid: a flame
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
// Among the numbers of LightListData::first: what glows here is the body of a free lamp of this radius (free_lamps.h), and that lamp gives its light. The radius as half a float in the lower
// 16 bits; the list never gets that long. Whoever finds the body by chance weighs its light against the lamp's.
constexpr uint32_t kLightBodies = 0xffff0000;
uint32_t light_first_of_body(float radius);
struct LightListData {
    std::vector<LightTriangle> lights;
    uint32_t unseen = 0;                   // the first so many of them are kLightUnseen and belong to no instance
    uint32_t bodies = 0;                   // instances that are light_first_of_body in `first`. With them there is `first` even if `lights` is empty
    std::vector<LightSlot> table;          // one slot per light
    // Per instance: the number of its first triangle in `lights`, the others
    // follow in order. kNoLight: it does not glow.
    std::vector<uint32_t> first;
};
// book-end: entry

// book-begin: regions
// The same choice, but knowing where one stands: the scene in boxes of equal
// size, and in each a table of its own, in which close lamps are likelier. It
// does not name lamps but groups of them, or it would be too large. A group is
// a piece of the list, cut so that it lies together in the world. Large scenes have
// more of them: with 128 for 64 night lanes a group was half a lane, and a table that
// cannot tell its two ends apart sends more rays for nothing (paths: 2.89 ms, with 568 groups 2.83).
constexpr uint32_t kLeastLightGroups = 128, kMaxLightGroups = 1024, kLampsPerGroup = 256;
constexpr uint32_t kLeastLightRegions = 4096, kMaxLightRegions = 8192;
// How many a list of so many triangles is cut into, if it can be.
constexpr uint32_t light_groups_for(size_t lights)
{
    return static_cast<uint32_t>(std::clamp<size_t>(lights / kLampsPerGroup, kLeastLightGroups, kMaxLightGroups));
}
// And how many regions there are at most: more only where there are more groups to tell apart.
constexpr uint32_t light_regions_for(size_t lights)
{
    return static_cast<uint32_t>(std::clamp<size_t>(size_t{kLeastLightRegions} * light_groups_for(lights) / kLeastLightGroups, kLeastLightRegions, kMaxLightRegions));
}

// What LightListRef::by_region says about them. The fog asks them only where there are more groups than the least: one street has so
// few lamps that it finds the right ones anyway, and asking costs 0.03 ms.
constexpr uint32_t light_regions_use(size_t groups) { return groups == 0 ? 0 : groups <= kLeastLightGroups ? 1 : 2; }

// Must match LightGroup: lamps `first` to first + count - 1.
struct LightGroup {
    uint32_t first, count;
};
// Must match RegionSlot. A slot of a region's alias table, and beside it what
// the region thinks of the group with the slot's number: how many times as
// likely as in the table for everywhere each of its lamps is.
struct RegionSlot {
    float own;
    uint32_t other;
    float factor;
};
struct LightRegionsData {
    glm::vec3 corner = {};                  // of the first region
    float per_metre = 0;                    // regions per metre
    glm::uvec3 size = {};                   // regions along x, y, z
    std::vector<LightGroup> groups;
    std::vector<uint32_t> group_of;         // per lamp
    std::vector<LightSlot> members;         // per group an alias table over its lamps; numbers as in `lights`
    std::vector<RegionSlot> slots;          // groups.size() per region
    std::vector<float> arrives;             // per region, about how much light all lamps together bring there if nothing is in the way, on a surface that faces them
};
// Empty if the list is. lo, hi: the space in which surfaces lie; outside, the
// closest region is used.
LightRegionsData light_regions_build(const LightListData& list, glm::vec3 lo, glm::vec3 hi);
LightRegionsData light_regions_build(const LightListData& list, const ModelData& data);     // around the model, but for what is sheltered from rain wherever it is, as in rain_map.h
std::string light_regions_problem(const LightListData& list, const LightRegionsData& regions);
// book-end: regions

// Choosing uses 24 random bits; with more lights than this some would be
// noticeably preferred. 72 MiB.
constexpr uint64_t kMaxLights = 1u << 20;

// Empty if nothing glows, or if too much does (with a warning): lamps are then
// found by chance as before, and the picture is the same but for its noise.
// The corners are places in the world. Lamps that move are the last ones, and
// moving.h brings them up to date in every frame.
// unseen: triangles that send out light and are no part of the model. Those of them that change
// must be handed over as they are on average: that decides how often they are chosen.
LightListData light_list_build(const ModelData& data, std::span<const LightTriangle> unseen = {});
// Whether triangles of this material belong in it.
bool light_glows(const MaterialData& material);

// Says why shaders must not be given this list; empty = nothing found.
std::string light_list_problem(const ModelData& data, const LightListData& list);

// Must match LightRegions in shaders/lights.slang.
struct LightRegionsRef {
    glm::vec4 corner = {};                 // w: per_metre
    glm::uvec4 size = {};                  // w: number of groups
    VkDeviceAddress groups = 0, group_of = 0, members = 0, slots = 0, arrives = 0;
    uint64_t unused = 0;
};
static_assert(sizeof(LightRegionsRef) == 80);
LightRegionsRef light_regions_ref(const LightRegionsData& regions, VkDeviceAddress groups, VkDeviceAddress group_of, VkDeviceAddress members,
                                  VkDeviceAddress slots, VkDeviceAddress arrives);

// Must match LightListRef in shaders/lights.slang, behind an address.
struct LightListRef {
    VkDeviceAddress lights = 0, table = 0, first = 0;
    uint32_t count = 0;
    uint32_t candidates = 0;               // points looked at per choice; 0: do not choose, wait for chance
    VkDeviceAddress regions = 0;           // LightRegionsRef; 0: the same table everywhere
    uint32_t by_region = 0;                // 1: `regions` is there; 2: and the fog asks them, too (light_regions_use)
    float noticed = 0;                     // light_noticed: where lamps bring less than this, real-time paths ask for one only now and then. 0: always
    FreeLampsRef free;                     // those that travel, change and vanish: not in the list, and nothing of the above is about them
};
static_assert(sizeof(LightListRef) == 112);
constexpr uint32_t kMaxLightCandidates = 32;   // MAX_LIGHT_CANDIDATES in lights.slang

// book-begin: noticed
// By day a lamp a kilometre away is nothing, and yet every point of a meadow would ask for one. So whoever stands where all lamps together bring less than
// a thousandth of the daylight asks the more seldom the less they bring, but once in sixteen times at least (SELDOM in lights.slang), and what is found counts as many times
// more. On average nothing changes. daylight: on level ground under the open sky.
constexpr float kNoticed = 1e-3f;
// And where daylight on the ground is so many times what the brightest lamp glows with, what lies under the open sky may find lamps by chance
// (RealtimeSettings::lamps_by_chance): a path that meets one there brings hardly more than one that meets a wall.
constexpr float kOutshines = 30;
constexpr float light_noticed(float daylight, float times = 1) { return times * kNoticed * daylight; }
// book-end: noticed

struct LightList {
    GpuBuffer lights, table, first;
    GpuBuffer regions, groups, group_of, members, slots, arrives;   // may be missing
    uint32_t count = 0, by_region = 0;                     // light_regions_use
    float brightest = 0;                                   // luminance of the lamp that glows most
    uint32_t bodies = 0;                                   // as in LightListData
};
// Everything about the lamps that needs no GPU, checked: what must not reach one is empty, and the log says why.
struct LightListMade {
    LightListData list;
    LightRegionsData regions;
};
LightListMade light_list_make(const ModelData& data, std::span<const LightTriangle> unseen = {});
// Leaves `out` empty if there is nothing to choose from, or if the list must
// not reach the GPU (logged), or no memory for it: paths then find lamps by
// chance, which is no failure. Returns what is on the GPU now.
LightListData light_list_create(Gpu& gpu, LightListMade made, LightList& out);
// candidates: 0. by_region: each region has a table of its own, if there are any.
LightListRef light_list_ref(const LightList& list, bool by_region);
void light_list_destroy(Gpu& gpu, LightList& list);
