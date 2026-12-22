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
// pixels, and roulette from the second surface on.
#pragma once

#include "base/buffer.h"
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
    kNoLastLook = 128,       // the last surface of a path asks sky and lamps instead of sending the path on once more. Not if lamps move
    // 256 is kLampsInShader in pathtracer.h
    kLampBlocks = 512,       // neighbouring pixels choose from the same few lamps, which are in the cache then
    kAllFast = 255 | kLampBlocks,
    // What `fast` stands for in the path tracer that adds up samples: there
    // roulette costs more in noise than it saves.
    kFast = kAllFast & ~(kEarlyRoulette | kOneLaterRay | kOneVisibleRay | kNoLastLook | kLampBlocks),
    // Nobody's choice: kCompactHits needs it when something in the scene
    // moves. A bit of its own, so that still scenes keep their shader as it is.
    kMovingHits = 1024,
};
// What pathfast.slang does; the others need no other shader.
constexpr uint32_t kFastInShader = kCompactHits | kTextureCones | kEarlyRoulette | kMovingHits;
// And realtime_paths.slang. The other path tracers have nothing to share.
constexpr uint32_t kFastInRealtime = kFastInShader | kOneLaterRay | kOneVisibleRay | kNoLastLook | kLampBlocks;
// What `fast` stands for there, judged by films (tools/films): behind a filter
// a little more noise is hardly seen, and time counts.
constexpr uint32_t kFastRealtime = kFast | kEarlyRoulette;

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
    {kOneLaterRay, "fast_later_ray", "one ray to all lights after a bounce"},
    {kOneVisibleRay, "fast_visible_ray", "one ray to sky and lamps"},
    {kNoLastLook, "fast_last_ray", "no last look for sky and lamps"},
    {kLampBlocks, "fast_lamp_blocks", "neighbours choose from the same lamps"},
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
// `moves`: something in the scene does. `lamps_move`: something that glows
// does, and only chance finds it (light_list.h).
uint32_t fast_possible(uint32_t features, bool has_triangles, bool has_micromaps, bool moves = false, bool lamps_move = false);
// "off", or the settings that are on.
std::string fast_text(uint32_t features);

// compact_triangles.h on the GPU.
struct FastTriangles {
    GpuBuffer triangles, first;
};
// Leaves `out` empty if the model has too many triangles for this or there is
// no memory: that is no failure, fast_possible then does without.
void fast_triangles_create(Gpu& gpu, const ModelData& data, FastTriangles& out);
void fast_triangles_destroy(Gpu& gpu, FastTriangles& triangles);
