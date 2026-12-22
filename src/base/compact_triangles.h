// Every triangle of the scene in one piece, already in its place in the
// world: one read at a hit instead of an object, three indices and three
// vertices one after the other. Costs 96 bytes for each triangle of each
// object. Read by shaders/compact.slang. No GPU involved.
// Triangles of objects that move have no lasting place in the world. They stay
// as they are in the file, and the shader reads the object's matrix as well.
#pragma once

#include "base/model_data.h"

#include <array>
#include <vector>

// Must match CompactTriangle in shaders/compact.slang: the bits of numbers.
// tangents.w: 1 = its object moves, and this is the triangle before that; 2 =
// it is bent by a skin, and of this only the texture coordinates stay true.
struct CompactTriangle {
    glm::uvec4 uv01, uv2_density_material, corner_n0, edge1_n1, edge2_n2, tangents;
};

struct CompactTriangles {
    std::vector<CompactTriangle> triangles;
    std::vector<uint32_t> first;       // where each instance's triangles start
};

constexpr uint64_t kMaxCompactTriangles = 1u << 23;    // 768 MiB

// Logs the reason and returns false if there are too many.
bool compact_triangles(const ModelData& data, CompactTriangles& out);

// Directions in 32 bits, see compact.slang.
uint32_t pack_normal(glm::vec3 direction);
uint32_t pack_tangent(glm::vec3 direction, float side);

// The sizes of a material's textures for choosing mip levels: log2 of the
// side in sixteenths, 8 bits each: base colour, metal-rough, normal, emissive.
uint32_t pack_texture_sizes(const ModelData& data, const MaterialData& material);
