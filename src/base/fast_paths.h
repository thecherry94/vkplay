// Faster ways to trace the same paths, each with a switch of its own. For any
// path tracer: the reference (base/pathtracer.h) and those for real time.
//
// How to use it. Somebody chooses (fast_set, fast_features), fast_possible
// removes what this scene and GPU cannot do, and the rest is a sum of
// FastFeature. kMicromaps goes to accel_build, and nothing else has to know.
// For kCompactHits and kTextureCones call fast_triangles_create once per
// model, hand its two addresses to the shader, and let that ask
// compact_surface instead of surface_at at every hit (shaders/
// path_surface.slang); a Cone travels along the path and opens at each bounce
// by cone_from. A path may start anywhere, also at a G-buffer: then the cone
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
enum FastFeature : uint32_t {
    kBandsTogether = 1,      // the bands of one sample at the same time
    kCompactHits = 2,        // each triangle in one piece (compact_triangles.h)
    kTextureCones = 4,       // coarser textures after a bounce; needs kCompactHits. Slightly biased
    kEarlyRoulette = 8,      // paths may end from the second surface on. More noise
    kMicromaps = 16,         // holes worked out beforehand (opacity.h); decided when the model is loaded
    kOneLaterRay = 32,       // sun, sky and lamp share one ray, at the surfaces after the visible one
    kOneVisibleRay = 64,     // sky and lamp share one, at the visible one and at what is seen in a mirror
    kSmallGroups = 128,      // the shader runs in groups of 32 threads instead of 64
    kOneLamp = 65536,        // surfaces after the visible one take their one candidate among the lamps unweighed
    kAllFast = 255 | kOneLamp,   // 256 is kLampsInShader in pathtracer.h
    // What `fast` stands for in the path tracer that adds up samples: there
    // roulette costs more in noise than it saves.
    kFast = kAllFast & ~(kEarlyRoulette | kOneLaterRay | kOneVisibleRay | kOneLamp),
    // Nobody's choice: kCompactHits needs it when triangles do not lie in the
    // world but as their object has them, because it moves or because there are
    // several of it. A bit of its own, so that others keep their shader as it is.
    kMovingHits = 1024,
    kDeformingHits = 2048,   // likewise for skins: triangles that are bent cannot be kept in one piece
};
// What pathfast.slang does; the others need no other shader.
constexpr uint32_t kFastInShader = kCompactHits | kTextureCones | kEarlyRoulette | kSmallGroups | kMovingHits | kDeformingHits;
// And realtime_paths.slang. The other path tracers have nothing to share.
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
    bool placed = false;                // see CompactTriangles
};
// Leaves `out` empty if there are none, because the model has too many for this, or if there is
// no memory: that is no failure, fast_possible then does without.
void fast_triangles_create(Gpu& gpu, const CompactTriangles& compact, FastTriangles& out);
void fast_triangles_destroy(Gpu& gpu, FastTriangles& triangles);
