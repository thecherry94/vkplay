// Wind over land: a meadow and its trees move. Two layers, both worked out from the clock alone, so that where a thing was
// in the last frame needs no memory:
//   each object leans as a whole, by its matrix, where the gust is just now (shaders/sway.slang). That is one matrix each, for 20,000 of them.
//   the few meshes that all of them share are bent vertex by vertex, once per frame, and their structures refitted (shaders/bend.slang). Leaves turn on their stalks there.
// The wind itself is in shaders/gust.slang. What sways says so in the glTF file, and how much: "extras": {"sways": x} at a
// node, 1 for grass, and {"windy": 1} for grass, 2 for a tree or 3 for a conifer at a mesh that shall be bent. Things that sway are neither those that stand still nor
// those of moving.h: they come between the two.
#pragma once

#include "base/buffer.h"
#include "base/model_data.h"
#include "base/vertex_pack.h"

#include <span>
#include <string>
#include <vector>

// Deliberate mistakes (--set break=N) of the shaders: nothing ever leant differently; each has a clock of its own; the feet move;
// structures lean as in the last frame; normals stay; the ways of bent vertices are forgotten; leaves turn about their tips; all alike; trees do not lag behind the gust; light falls on leaves as if they had not turned; what hangs is taken along at its line; flags in
// a street wave in the gusts of the open land; all squares of grass tremble alike; nobody is told how far they have come by that.
constexpr uint32_t kBreakNothingLeant = 530, kBreakOwnClocks = 531, kBreakFeetSlide = 532, kBreakOldLean = 533, kBreakNormalsStiff = 534, kBreakNoWaysBent = 535,
                   kBreakTurnsAboutTip = 700, kBreakAllAlike = 701, kBreakNoDelay = 702, kBreakLeavesUnlit = 703, kBreakHangsUpwards = 861, kBreakOtherGust = 871, kBreakAllTremble = 940, kBreakTrembleUntold = 941;

struct Wind {                       // must match Wind in gust.slang
    glm::vec2 way = {0.95f, -0.312f};      // where it blows to, along x and z
    float strength = 0;             // 0: none, 1: a fresh breeze
    float street = 0;               // 1: it blows between houses, and its gusts are those of base/wind.h, which carry rain and steam there
};
// Which of the two winds a scene has. street_gust: what its particles.txt says of gusts, or 0; land: something on it is bent by the wind, grass or trees.
Wind wind_of_scene(glm::vec2 street_gust, bool land, float strength, uint32_t mistake = 0);
// As in gust.slang.
float gust_at(const Wind& wind, glm::vec2 place, float clock);
glm::vec2 lean_at(const Wind& wind, glm::vec2 place, float clock, float ripples, bool hangs = false);
glm::vec2 tremble_at(const Wind& wind, glm::vec2 place, float clock, float ripples);     // of grass and corn, on top of that
constexpr float kTrunkHertz = 0.25f, kTrunkDamping = 0.16f, kBoughHertz = 0.8f, kBoughDamping = 0.20f, kClothHertz = 0.55f, kClothDamping = 0.35f;
float swing_at(const Wind& wind, glm::vec2 place, float clock, float hertz, float damping);      // the gust as something heavy feels it
// Seconds that numbers in a shader can hold finely enough. All over again after 68 minutes.
float wind_clock(double clock, bool street = false);

struct SwayPlace {                  // must match SwayPlace in sway.slang
    glm::vec2 place = {};
    float sways = 0, ripples = 0;
    glm::vec3 up = {0, 1, 0};
    uint32_t parts = 0, instance = 0, listed = 0;
    glm::uvec2 unused = {};
};
static_assert(sizeof(SwayPlace) == 48);

// book-begin: wind-turns
// To bend three million triangles and to refit the boxes around them takes 2.4 ms on an RTX 3080. So the meshes take turns: half of the triangles in one
// frame, the others in the next. Nobody sees that blades tremble thirty times a second and not sixty; how plants lean is new in every frame. Says for
// each mesh whose turn it is in: 1 or 2; 0 for those that wind does not bend.
std::vector<uint8_t> wind_turns(const ModelData& data);
// book-end: wind-turns
constexpr uint32_t kTurnShift = 30;     // the turn of a mesh stands above the place of its ways (ways.slang)

// One mesh that is bent: one job for each of its materials.
struct BendJob {
    uint32_t count = 0, first_rest = 0, first_way = 0, first_vertex = 0, first_attribute = 0, attribute_words = 0;
    float height = 1, reach = 0;    // reach 0: grass
    uint32_t leaves = 0;            // 1: its vertices are leaves, one after the other, each beginning with the end of its stalk and its tip
    glm::vec2 place = {};           // where it stands, or the first of those that share it
    float turned = 0;               // and how far its X axis is turned to the left, in radians
    bool alone = false, few = false;    // it stands there only; it and a few others do
    uint32_t turn = 1;              // wind_turns
};
struct LeanPush {                   // must match LeanPush in sway.slang
    VkDeviceAddress places = 0, instances = 0, movement = 0, list = 0;
    Wind wind;
    float clock = 0, clock_before = 0;
    uint32_t count = 0, first_moving = 0;
    uint32_t mistake = 0, trembles = 0;
};
struct BendPush {                   // must match Push in bend.slang
    VkDeviceAddress rest = 0, vertices = 0, ways = 0;
    uint32_t count = 0, first_rest = 0, first_way = 0, first_vertex = 0, first_attribute = 0, attribute_words = 0;
    glm::vec2 wind = {};
    float gust = 0, strength = 0;
    float height = 1, reach = 0;
    float clock = 0;
    uint32_t leaves = 0;
    uint32_t fresh = 0, mistake = 0;
    float swing = 0;
    uint32_t unused = 0;
};
static_assert(sizeof(LeanPush) == 72 && sizeof(BendPush) == 96);
constexpr uint32_t kSwayGroup = 64; // places or vertices per workgroup; numthreads in both shaders
constexpr uint32_t kBendRestWords = 5;

// Everything that sways or bends in a scene, as the shaders want it. Empty if nothing does.
struct SwayTables {
    std::vector<SwayPlace> places;
    std::vector<uint32_t> rest;     // of the meshes that are bent, as they are in the file; of leaves the last word says which corner of its leaf it is
    std::vector<BendJob> jobs;
    std::vector<uint32_t> first_way;        // of each instance that sways: where the ways of its vertices begin, and above that its turn; kNoWay if it only leans
    uint32_t bent_vertices = 0;
    bool trembles = true;                   // squares of grass and corn do so by their matrix; not if the wind bends blades (Windy::Grass)
};
constexpr uint32_t kNoWay = UINT32_MAX;
std::vector<uint32_t> leaf_corners(const ModelData& data, const Primitive& leaves);
SwayTables sway_tables(const ModelData& data, const PackedVertices& packed);
// Says why the shaders must not be given these; empty = nothing found. Follows every number: only objects that
// sway may be changed, each once, and only vertices of meshes that nothing else uses.
std::string sway_problem(const ModelData& data, const PackedVertices& packed, const SwayTables& tables);
BendPush bend_push(const BendJob& job, const Wind& wind, float clock);     // without the addresses

// ---- On the GPU ------------------------------------------------------------------
struct Sway {
    VkPipelineLayout lean_layout = VK_NULL_HANDLE, bend_layout = VK_NULL_HANDLE;
    VkPipeline lean = VK_NULL_HANDLE, bend = VK_NULL_HANDLE;
    GpuBuffer places, rest;
    uint32_t count = 0;             // of `places`; 0: nothing sways
    uint32_t calm = 0;              // so many frames in a row nothing has been to do, because there is no wind
    float clock = 0;                // of the last frame, and the wind then
    float strength = 0;
    bool started = false;
    uint32_t frames = 0;
    uint32_t turns = 0;             // whose turn it was in the last frame: 1, 2, 3 for both, 0 for nobody
};
bool sway_create(Gpu& gpu, const SwayTables& tables, Sway& out);        // tables that sway_problem has seen
void sway_destroy(Gpu& gpu, Sway& sway);

// What of the scene is changed: the table of all objects, their movements from first_moving on, the list that this frame's top level is
// built from, all vertices, and how far the bent ones have come.
struct SwayTargets {
    VkDeviceAddress instances = 0, movement = 0, list = 0, vertices = 0, ways = 0;
    uint32_t first_moving = 0;
};
// Not while rendering, before structures are refitted and the top level is built. fresh: there is no last frame to compare with. `changed`: whether
// anything stands differently now; without wind nothing does, after a few frames.
void sway_record(Sway& sway, const SwayTables& tables, VkCommandBuffer cmd, const SwayTargets& targets, const Wind& wind, double clock, bool fresh, uint32_t mistake,
                 bool& changed);

// How far away from its resting place a point of height `high` may get, in metres: for boxes around things.
float sway_reach(float sways, float high);
