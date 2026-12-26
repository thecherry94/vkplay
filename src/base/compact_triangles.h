// Every triangle of the scene in one piece: one read at a hit instead of an
// object, three indices and three vertices one after the other. 96 bytes each.
// Read by shaders/compact.slang. No GPU involved.
// The fastest is a triangle that lies in its place in the world already. But then
// each copy of a thing needs its own, and a town out of one street 64 times as many.
// So if that would be much, what is placed more than once is kept once, as it is in the
// file, and the shader reads the object's matrix as well. The same goes for things
// that move: they have no lasting place in the world.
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
    IfMany,         // Repeated, but Never as long as that takes no more than kMostInTheWorld
};
// 96 MiB. Paths take 9 % longer in the night lane and 4 % in the dyer's court if repeated
// things are kept once (RTX 3080, 2026-12-24), so where memory is no matter they are not.
constexpr uint64_t kMostInTheWorld = 1u << 20;

constexpr uint64_t kMaxCompactTriangles = 1u << 23;    // 768 MiB

// Whether CompactTriangles::placed will be set, without making them.
bool compact_will_be_placed(const ModelData& data, ShareTriangles share = ShareTriangles::IfMany);
// Logs the reason and returns false if there are too many.
bool compact_triangles(const ModelData& data, CompactTriangles& out, ShareTriangles share = ShareTriangles::IfMany, uint32_t mistake = 0);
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
