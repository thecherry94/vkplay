// Every triangle of the scene in one piece: one read at a hit instead of an
// object, three indices and three vertices one after the other. 96 bytes each.
// Read by shaders/compact.slang. No GPU involved.
// The fastest is a triangle that lies in its place in the world already. But then
// each copy of a thing needs its own, and a town out of one street 64 times as many.
// Things that move have no lasting place in the world: they are kept once, as they are in the
// file, and the shader reads the object's matrix as well. The same can be done with things that are placed more than once.
// But where there are so many triangles that it would pay, none of all this made paths faster on the card we have measured. There large
// scenes do without: rays ask the vertices, and up to a quarter of the scene's memory is free (compact_wanted).
// Of what a skin or the wind bends nothing is kept: its triangles are others in every frame, and only its vertices know them.
#pragma once

#include "base/model_data.h"

#include <array>
#include <string>
#include <vector>

// Must match CompactTriangle in shaders/compact.slang: the bits of numbers.
// tangents.w: 1 = this is the triangle before its object was placed.
struct CompactTriangle {
    glm::uvec4 uv01, uv2_density_material, corner_n0, edge1_n1, edge2_n2, tangents;
};

// Instead of the number of its first triangle: the object bends, ask its vertices. Must match compact.slang.
constexpr uint32_t kNoEntries = UINT32_MAX;

struct CompactTriangles {
    std::vector<CompactTriangle> triangles;     // one that nobody uses if everything bends
    std::vector<uint32_t> first;       // where each instance's triangles start; several may start at the same. Or kNoEntries
    bool placed = false;               // some of them still have to be placed by their object: 1 in tangents.w
    bool bent = false;                 // some objects have no entries; whoever reads the table must ask for that
};

// Which things that stand still are kept as they are in the file (--set share_triangles=0 to 3).
enum class ShareTriangles {
    Never,          // each object has its own, in the world
    Repeated,       // those of which there are several
    Always,
    IfFew,          // Never; with more than kMostInTheWorld no table at all, or Repeated where compact_wanted still wants one
};
// 96 MiB. Below it, paths take 9 % longer in the night lane and 4 % in the dyer's court if repeated things are kept once (RTX 3080, 2026-12-24).
// Above it, on the same card two days later: with the table and without it, paths take 2.02 and 2.03 ms in the open land (306 MiB), 2.32 and 2.31 in the
// town with its people (99 MiB).
constexpr uint64_t kMostInTheWorld = 1u << 20;

constexpr uint64_t kMaxCompactTriangles = 1u << 23;    // 768 MiB

// Whether a scene shall have them at all. rays_before_ada: Gpu's. On Ada the table took 28 % off the paths in Sponza, on the RTX 3080 5 %, and nobody has
// measured large scenes there. So all but the older cards keep it until somebody has: tools/measure/passes.py with share_triangles=1 against fast_triangles=0.
bool compact_wanted(const ModelData& data, ShareTriangles share, bool rays_before_ada);
// Whether CompactTriangles::placed will be set, without making them.
bool compact_will_be_placed(const ModelData& data, ShareTriangles share = ShareTriangles::IfFew);
// Logs the reason and returns false if there are too many.
bool compact_triangles(const ModelData& data, CompactTriangles& out, ShareTriangles share = ShareTriangles::IfFew, uint32_t mistake = 0);
// A deliberate mistake (--set break=165): what bends is taken as it was loaded.
constexpr uint32_t kBreakUnbent = 165;

// Says why shaders must not be given this; empty = nothing found. They follow its numbers without asking.
std::string compact_triangles_problem(const ModelData& data, const CompactTriangles& compact);

// Directions in 32 bits, see compact.slang.
uint32_t pack_normal(glm::vec3 direction);
uint32_t pack_tangent(glm::vec3 direction, float side);

// The sizes of a material's textures for choosing mip levels: log2 of the
// side in sixteenths, 8 bits each: base colour, metal-rough, normal, emissive.
uint32_t pack_texture_sizes(const ModelData& data, const MaterialData& material);
