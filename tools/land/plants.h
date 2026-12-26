// The parts that plants of the meadow and of the track are put together from (meadow.cpp).
#pragma once

#include "land.h"

namespace land {

// Lower half of the picture of the meadow: sixteen colours from dark to light.
enum Swatch { White, Yellow, DeepYellow, Pink, Violet, Blue, Stalk, DryStalk, HeadPurple, HeadStraw, HeadGreen, FlowerGreen, Rust, DeadLeaf, OldStraw };
vec2 swatch(int which, float light);
inline vec2 deep_shade(int which) { return {(static_cast<float>(which) + 0.5f) / 16, 0.9945f}; }      // what no light gets to: the inside of a field, seen from afar
// Its upper half: blades from root to tip, side by side, each with a rib along its middle. The middle of one of them; the last four are dry.
inline constexpr int kShades = 32;
float shade(Rng& rng, float dry);
inline constexpr float kShadeWide = 0.80f / kShades;        // how much of the picture a blade takes from edge to edge

std::vector<vec3> bow(vec3 root, float a, float high, float out, float hang, int pieces);       // a curve that rises from `root` and leans over: `out` metres to the side at its tip
// How finely: Close has folded blades and round stalks.
void blade(MeshData& to, Rng& rng, vec3 root, float high, float wide, float dry, int pieces, Look look, float towards = -1);     // towards: the way it leans, in radians; below 0 any
std::vector<vec3> stalk(MeshData& to, Rng& rng, vec3 root, float high, float wide, int color, Look look);
void head(MeshData& to, Rng& rng, const std::vector<vec3>& path, int kind, Look look);
// A leaf that begins at `root` and goes to `way`; it rises by `rise` and its tip comes down again. Widest at `widest` of its length.
void broad_leaf(MeshData& to, Rng& rng, vec3 root, float a, float length, float wide, float rise, float hang, float widest, int pieces);
void ball(MeshData& to, Rng& rng, vec3 at, float radius, int scales, float long_, int color);

}   // namespace land
