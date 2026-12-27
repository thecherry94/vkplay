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
// Which of the two winds a scene has. street_gust: what its particles.txt says of gusts, or 0; land: SwayTables::land.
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

// What is bent, and how often. Each mesh that wind bends is in one of 31 hands, by itself if there are no more than that; 0 for all others. A set of hands is a word with a bit for each.
std::vector<uint8_t> wind_hands(const ModelData& data);
constexpr uint32_t kHands = 32, kHandShift = 27;     // the hand of a mesh stands above the place of its ways (ways.slang)

// book-begin: wind-pace
// To bend a lime of 1.3 million triangles and to refit the boxes around it takes 0.4 ms on an RTX 3080. So a mesh is bent as often as one can notice from where the nearest
// of its places is: near ones in every second frame; further off, where a bough goes less than a third of a pixel meanwhile, more seldom; and far away the wind in it dies
// down until it only leans, which costs nothing. How plants lean is new in every frame. Whoever can be noticed nowhere, not even by a shadow, has time as well.
struct WindPace {
    uint32_t every = 8;             // bent in one of so many frames: 2, 4 or 8
    float share = 0;                // of the wind that is felt in the crown
};
constexpr uint32_t kSeldomest = 8;
constexpr float kOftenWithin = 30, kSometimesWithin = 60, kDiesDownFrom = 100, kOnlyLeansFrom = 140;        // metres
WindPace wind_pace(float away, bool noticed);
// In which of its frames each hand is bent, so that no frame has much more to do than the others.
std::vector<uint32_t> wind_phases(std::span<const uint32_t> triangles, std::span<const uint32_t> every);
// book-end: wind-pace

// One mesh that is bent: one job for each of its materials.
struct BendJob {
    uint32_t count = 0, first_rest = 0, first_way = 0, first_vertex = 0, first_attribute = 0, attribute_words = 0;
    float height = 1, reach = 0;    // reach 0: grass
    uint32_t leaves = 0;            // 1: its vertices are leaves, one after the other, each beginning with the end of its stalk and its tip
    glm::vec2 place = {};           // where it stands, or the first of those that share it
    float turned = 0;               // and how far its X axis is turned to the left, in radians
    bool alone = false, few = false;    // it stands there only; it and a few others do
    uint32_t hand = 1;              // wind_hands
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

// Where a mesh stands that is bent, with room for the wind.
struct BendPlace {
    glm::vec3 min = {}, max = {};
    uint32_t hand = 0;
};

// Everything that sways or bends in a scene, as the shaders want it. Empty if nothing does.
struct SwayTables {
    std::vector<SwayPlace> places;
    std::vector<uint32_t> rest;     // of the meshes that are bent, as they are in the file; of leaves the last word says which corner of its leaf it is
    std::vector<BendJob> jobs;
    std::vector<uint32_t> first_way;        // of each instance that sways: where the ways of its vertices begin, and above that its hand; kNoWay if it only leans
    std::vector<BendPlace> bend_places;
    std::vector<uint32_t> hand_triangles;   // of each hand, from 0 on
    uint32_t bent_vertices = 0;
    bool trembles = true;                   // squares of grass and corn do so by their matrix; not if the wind bends blades (Windy::Blades)
    bool land = false;                      // there are grass or trees of open land: its gusts blow, not those of a street (wind_of_scene)
};
constexpr uint32_t kNoWay = UINT32_MAX;
std::vector<uint32_t> leaf_corners(const ModelData& data, const Primitive& leaves);
SwayTables sway_tables(const ModelData& data, const PackedVertices& packed);
// How much the waves in the grass move a thing of this mesh (SwayPlace::ripples).
float sway_ripples(const ModelData& data, const MeshRange& mesh, float sways);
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
    struct Hand {
        float clock = 0, blows = -1;        // how it was bent last: when, and how strongly the wind blew in it
        float share = 0;
    };
    std::vector<Hand> hands;
    uint32_t turns = 0;             // which hands have been bent in this frame
};
struct Onlooker;                    // base/unwatched.h
// Decides that. who: nullptr: all are bent as if they stood close by; now: the wind's clock; still: nothing has changed since the last frame, so whatever is behind catches up; all: there is no last frame.
void sway_choose(Sway& sway, const SwayTables& tables, const Onlooker* who, float strength, float now, bool still, bool all);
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
void sway_record(Sway& sway, const SwayTables& tables, VkCommandBuffer cmd, const SwayTargets& targets, const Onlooker* who, const Wind& wind, double clock, bool fresh, uint32_t mistake,
                 bool& changed);

// How far away from its resting place a point of height `high` may get, in metres: for boxes around things.
float sway_reach(float sways, float high);
