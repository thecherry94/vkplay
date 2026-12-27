// Faster ways to trace the same paths, each with a switch of its own. For any
// path tracer: the reference (base/pathtracer.h) and those for real time.
//
// How to use it. Somebody chooses (fast_set, fast_features), fast_possible
// removes what this scene and GPU cannot do, and the rest is a sum of
// FastFeature. kMicromaps goes to accel_build, and nothing else has to know.
// For kCompactHits call fast_triangles_create once per
// model, hand its two addresses to the shader, and let that ask
// compact_surface instead of surface_at at every hit (shaders/
// path_surface.slang). For kTextureCones a Cone travels along the path and opens at each bounce
// by cone_from; compact_surface takes it, and so does surface_in_cone. A path may start anywhere, also at a G-buffer: then the cone
// begins there, with width 0. kBandsTogether and kEarlyRoulette are one line
// each in the tracer: no barrier between dispatches that write different
// pixels, and roulette from the second surface on. kSmallGroups is an entry
// point of its own, and a dispatch of twice as many groups.
#pragma once

#include "base/buffer.h"
#include "base/compact_triangles.h"
#include "base/model_data.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// book-begin: features
// Everything that a shader of paths is told when its pipeline is made, one bit each. The shaders have the same list in path_features.slang.
enum FastFeature : uint32_t {
    // Choices: ways to be faster.
    kBandsTogether = 1 << 0,      // the bands of one sample at the same time
    kCompactHits = 1 << 1,        // each triangle in one piece (compact_triangles.h)
    kTextureCones = 1 << 2,       // coarser textures after a bounce. Slightly biased
    kEarlyRoulette = 1 << 3,      // paths may end from the second surface on. More noise
    kMicromaps = 1 << 4,          // holes worked out beforehand (opacity.h); decided when the model is loaded
    kOneLaterRay = 1 << 5,        // sun, sky and lamp share one ray, at the surfaces after the visible one
    kOneVisibleRay = 1 << 6,      // sky and lamp share one, at the visible one and at what is seen in a mirror
    kSmallGroups = 1 << 7,        // the shader runs in groups of 32 threads instead of 64
    kOneLamp = 1 << 16,           // surfaces after the visible one take their one candidate among the lamps unweighed

    // Nobody's choice, but what there is in the scene. Each has a bit of its own, so that others keep their shader as it is.
    kLampsInShader = 1 << 8,      // lamps are chosen on purpose
    kMovingHits = 1 << 10,        // kCompactHits: triangles lie as their object has them, not in the world, because it moves or there are several of it
    kDeformingHits = 1 << 11,     // likewise for skins and wind: triangles that are bent are not kept in one piece
    kMirrorsMove = 1 << 12,       // mirrors may show things that move
    kWetInShader = 1 << 13,       // rain has made something wet (RainData::wet)
    kPanesInShader = 1 << 14,     // there is thin glass (shaders/glass.slang)
    kMovingShadows = 1 << 15,     // shadows of moving things are kept apart
    kClearInShader = 1 << 17,     // there are clear bodies (shaders/clear.slang)
    kPoolAlone = 1 << 18,         // clear_paths.slang for the pixels of the pool, and for no others
    kLeavesInShader = 1 << 19,    // there are leaves that light goes through, perhaps also things without a skin (shaders/leaves.slang)
    kBareInShader = 1 << 20,      // there are things without a skin that mirrors, such as hair, but no leaves. Only in real time: the others take the one above
    kAgedInShader = 1 << 21,      // there are things that look used (shaders/aged.slang)
    kFreeInShader = 1 << 22,      // there are lamps that travel, change and vanish (shaders/free_lamps.slang)
    kLastFeature = kFreeInShader,

    kAllFast = 255 | kOneLamp,
    // What `fast` stands for in the path tracer that adds up samples: there
    // roulette costs more in noise than it saves.
    kFast = kAllFast & ~(kEarlyRoulette | kOneLaterRay | kOneVisibleRay | kOneLamp),
};
static_assert(kLastFeature < 1 << 24, "the frame's data carry them in a float, which is exact only that far");
// What pathfast.slang does; the others need no other shader.
constexpr uint32_t kFastInShader = kCompactHits | kTextureCones | kEarlyRoulette | kSmallGroups | kMovingHits | kDeformingHits;
// And what it is told of the scene. Other bits would only make a second pipeline that does the same.
constexpr uint32_t kSceneInPathfast = kLampsInShader | kWetInShader | kAgedInShader | kPanesInShader | kLeavesInShader | kClearInShader | kFreeInShader;
// What realtime_paths.slang does. The other path tracers have nothing to share.
constexpr uint32_t kFastInRealtime = kFastInShader | kOneLaterRay | kOneVisibleRay | kOneLamp;
// What `fast` stands for there, judged by films (tools/films): behind a filter
// a little more noise is hardly seen, and time counts.
constexpr uint32_t kFastRealtime = kFast | kEarlyRoulette | kOneLaterRay | kOneVisibleRay | kOneLamp;

struct FastSwitch {
    FastFeature feature;
    const char* setting;     // --set <setting>=0/1
    const char* label;       // in the panel
};
constexpr FastSwitch kFastSwitches[] = {
    {kBandsTogether, "fast_bands", "bands side by side"},
    {kCompactHits, "fast_triangles", "triangles in one piece"},
    {kTextureCones, "fast_cones", "coarser textures after a bounce"},
    {kEarlyRoulette, "fast_roulette", "early roulette"},
    {kMicromaps, "fast_micromaps", "opacity micromaps"},
    {kSmallGroups, "fast_groups", "groups of 32 threads"},
    {kOneLaterRay, "fast_later_ray", "one ray to all lights after a bounce"},
    {kOneVisibleRay, "fast_visible_ray", "one ray to sky and lamps"},
    {kOneLamp, "fast_one_lamp", "one lamp unweighed after a bounce"},
};
// book-end: features

// What was asked for: kFast or nothing (`fast`), and exceptions.
struct FastChoice {
    std::optional<bool> all;
    uint32_t on = 0, off = 0;
};
// Returns false if the name is neither "fast" nor in kFastSwitches.
bool fast_set(FastChoice& choice, std::string_view name, float value);
// `otherwise`: whether to be fast if nobody has said. all: what that means,
// kFast or kFastRealtime.
uint32_t fast_features(const FastChoice& choice, bool otherwise, uint32_t all = kFast);
// `shared`: see CompactTriangles::placed.
uint32_t fast_possible(uint32_t features, bool has_triangles, bool has_micromaps, bool shared = false, bool deforms = false);
// book-begin: worth-it
// What `fast` leaves out on this GPU, because it was measured to cost time
// there or was never measured. Who asks for it by name still gets it.
//   Micromaps: before Ada the driver reads them in a shader of its own, which
//     takes longer than asking ours (RTX 3080: 11 to 16 % in Sponza).
//   Small groups: 22 % less for the path tracer in the dyer's court on an RTX
//     3080, 12 to 19 % for the real-time paths. Nobody has looked on Ada or on
//     other makers' cards yet.
constexpr uint32_t fast_worth_it(bool rays_before_ada) { return kAllFast & ~uint32_t{rays_before_ada ? kMicromaps : kSmallGroups}; }
const char* fast_why(bool rays_before_ada);     // the reason, for the log
// book-end: worth-it
// What was made when the scene was loaded, and cannot be had later.
struct FastBuilt {
    bool triangles = false, micromaps = false;
    uint32_t worth_it = kAllFast;   // fast_worth_it of this GPU
};
// What is on now. Asked in every frame: the renderer may have been changed, and
// `fast` stands for something else in each.
uint32_t fast_now(const FastChoice& choice, bool otherwise, bool realtime, const FastBuilt& built);
// The switches that do something there, without building anything anew.
uint32_t fast_switches(bool realtime, const FastBuilt& built);
// "off", or the settings that are on.
std::string fast_text(uint32_t features);

// compact_triangles.h on the GPU.
struct FastTriangles {
    GpuBuffer triangles, first;
    bool placed = false, bent = false;  // see CompactTriangles
    uint32_t first_free = 0;            // where the room for those of other meshes begins
};
// Leaves `out` empty if there are none, because the model has too many for this, or if there is
// no memory: that is no failure, fast_possible then does without.
// room: for so many triangles more (ModelData::room).
void fast_triangles_create(Gpu& gpu, const CompactTriangles& compact, FastTriangles& out, uint32_t room = 0);
void fast_triangles_destroy(Gpu& gpu, FastTriangles& triangles);
