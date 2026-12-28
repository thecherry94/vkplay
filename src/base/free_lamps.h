// Lamps that travel, change, appear and vanish from one frame to the next: a torch, headlights, a spell. The list of everything that glows
// (light_list.h) is made once, when a scene is loaded, and says for every place which lamps are close. This one is made anew in every frame.
//
//     Handle torch = lamp_add(lamps, {.place = hand, .light = glm::vec3(500), .ahead = ahead, .cone = 25, .edge = 10});
//     lamp_change(lamps, torch, {...});        // in every frame, if you like
//     lamp_remove(lamps, torch);
//
// Such a lamp is a ball that glows, to all sides or through a cone. No ray can hit it. How surfaces find it: shaders/free_lamps.slang.
#pragma once

#include "base/buffer.h"
#include "base/compute.h"
#include "base/gpu.h"
#include "base/handle.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

struct FreeLamp {
    glm::vec3 place = {};
    float radius = 0.03f;               // metres. The larger, the softer the edges of shadows
    glm::vec3 light = glm::vec3(1);     // what arrives a metre away, straight ahead, on a surface that faces it; in the scene's units, like the sun's
    glm::vec3 ahead = {0, 0, -1};       // where it shines, of any length
    float cone = 0;                     // degrees from there to where its light ends; 0: it shines to all sides
    float edge = 0;                     // and to where it begins to get weaker
    bool body = false;                  // a thing that glows stands where it is (light_first_of_body in light_list.h): smooth surfaces mirror that, and leave the lamp's highlight out

    bool operator==(const FreeLamp&) const = default;
};
constexpr uint32_t kMostFreeLamps = 512;

struct FreeLamps {
    std::vector<FreeLamp> lamps;        // side by side, in no order that means anything
    // For the handles: which lamp each number stands for, how often it was given out (odd: it is), and back again.
    std::vector<uint32_t> lamp_of, turns, number_of, unused;
    uint32_t version = 0;               // changes whenever any of them has
    bool refused = false;               // said once in the log
};
// Nothing comes back if there are too many, or if it is no lamp (free_lamp_problem); the log says so once.
Handle lamp_add(FreeLamps& lamps, const FreeLamp& lamp);
bool lamp_change(FreeLamps& lamps, Handle handle, const FreeLamp& lamp);    // false: it is not there any more, or would be no lamp: then it stays as it was
bool lamp_remove(FreeLamps& lamps, Handle handle);                          // false: that was so before
void lamps_shift(FreeLamps& lamps, glm::vec3 by);       // all of them, when the middle of the world moves
const FreeLamp* lamp_find(const FreeLamps& lamps, Handle handle);
// Why shaders must not be given this one; empty: nothing found.
std::string free_lamp_problem(const FreeLamp& lamp);

// Those that anybody could notice in this light (light_noticed in light_list.h): half a metre away they bring at least as much as `noticed`. A lamp that is out is none of them.
std::vector<FreeLamp> lamps_noticed(std::span<const FreeLamp> lamps, float noticed);

// ---- What shaders get ----------------------------------------------------------------

// Must match FreeLamp in shaders/free_lamps.slang.
struct FreeLampData {
    glm::vec3 place;
    float radius;                       // below 0: it has a body
    glm::vec3 light;
    float cos_cone;                     // below -1: to all sides
    glm::vec3 ahead;                    // of length 1
    float cos_edge;
};
static_assert(sizeof(FreeLampData) == 48);
struct FreeSlot {
    float own;                          // the chance that a slot of the alias table keeps, instead of handing on to the other
    uint32_t other;
};
FreeLampData free_lamp_data(const FreeLamp& lamp);
// The chance to draw each is as large as its share of the brightness of all, `whole`.
std::vector<FreeSlot> free_lamp_table(std::span<const FreeLamp> lamps, float& whole);

// book-begin: grid
// With more than a few lamps nobody looks at all of them. Space around the camera is divided into cells, three sizes of them one within the other,
// and in every frame the card finds for each cell the lamps that are strongest there.
constexpr uint32_t kFewLamps = 8;                               // so many are looked at one by one, without cells
constexpr glm::uvec3 kFreeCells = {32, 16, 32};                 // of each size; whole blocks of 4 x 4 x 4
constexpr uint32_t kFreeLevels = 3, kFreeBest = 8;              // each size is four times the one before
constexpr float kFinestCell = 1.0f;                             // metres
constexpr uint32_t kCellsOfLevel = kFreeCells.x * kFreeCells.y * kFreeCells.z, kAllFreeCells = kFreeLevels * kCellsOfLevel;
constexpr uint32_t kFreeBlocks = kAllFreeCells / 64;
// book-end: grid
// Must match FreeCell and FreeBlock in shaders/free_lamps.slang.
struct FreeCell {
    uint32_t best[kFreeBest / 2];       // numbers, 16 bits each, the strongest first; kNoFreeLamp: no more
    uint32_t chances[2];                // of each of them, in 255ths, for whoever wants one only; what is missing is the chance of all others together
};
struct FreeBlock {
    float least[kFreeBest];             // see shaders/free_cells.slang
    uint32_t keeps[kMostFreeLamps / 32];
    float others[kMostFreeLamps / 32];
};
constexpr uint32_t kNoFreeLamp = 0xffff;

// Must match FreeLampsRef in shaders/free_lamps.slang, behind an address and in uniform buffers. All 0: there are none.
struct FreeLampsRef {
    glm::vec4 grid = {};                // xyz: what lies in the middle of the cells, w: metres of the finest; 0: there are no cells
    VkDeviceAddress lamps = 0, table = 0, cells = 0;
    uint32_t count = 0;
    float whole = 0;
    uint32_t bodies = 0;                // LightListRef::first says of some things that they are the body of a lamp
    uint32_t apart = 0;                 // 1: the light of the brightest is not for the denoiser (RealtimeSettings::free_apart)
    uint32_t unused[2] = {};
};
static_assert(sizeof(FreeLampsRef) == 64);

// Deliberate mistakes (--set break=N) are in shaders/free_lamps.slang, from 960 on.

struct FreeLampsPass {
    VkPipelineLayout layout = VK_NULL_HANDLE;
    SoonPipelines shaders;              // two for the blocks, and one for the cells
    bool patient = true;                // wait for them, so that every run has the same pictures. A window does not, and has the first few lamps until then
    GpuBuffer lists[kFramesInFlight];   // FreeLampData and FreeSlot for each lamp
    GpuBuffer blocks, cells;            // only once there have been more than a few
};
// Nothing is made before there is a lamp.
void free_lamps_destroy(Gpu& gpu, FreeLampsPass& pass);
// Hands the lamps to the card and has the cells filled. What it returns belongs into LightListRef::free. Without memory there are none (logged).
FreeLampsRef free_lamps_draw(Gpu& gpu, FreeLampsPass& pass, VkCommandBuffer cmd, uint32_t slot, std::span<const FreeLamp> lamps, glm::vec3 eye, uint32_t mistake);
