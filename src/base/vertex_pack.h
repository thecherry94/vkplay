// The vertices as the GPU gets them: small, and with the positions apart
// from the rest. Plain CPU code. The other side of it, and the description of
// the layout, is shaders/scene_data.slang.
#pragma once

#include "base/model_data.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

constexpr uint32_t kPositionWords = 3;   // of 32 bits; each vertex
constexpr uint32_t kPositionBytes = kPositionWords * sizeof(uint32_t);

// How far a texture coordinate may end up from where it was, in texels of
// the largest texture on the part. Beyond that it stays a float.
constexpr float kMaxUvError = 1.0f / 16.0f;

// The attributes of one Primitive.
struct PackedPart {
    uint32_t first_attribute = 0;        // word in PackedVertices::words
    bool wide_uv = false;                // texture coordinates are floats
    glm::vec2 uv_offset = {}, uv_step = {};
    uint32_t attribute_words() const { return wide_uv ? 4 : 3; }   // per vertex
};

struct PackedVertices {
    std::vector<uint32_t> words;         // all positions, then the attributes part by part
    std::vector<PackedPart> parts;       // one per ModelData::primitives
};

// Logs the reason and returns false if there is more than can be addressed.
bool vertices_pack(const ModelData& data, PackedVertices& out);

// What the shader makes of a vertex; `number` counts within the primitive.
ModelVertex vertex_unpack(const PackedVertices& packed, const Primitive& primitive, const PackedPart& part, uint32_t number);

// Says why shaders must not be given this; empty = nothing found. Follows
// every index of every triangle to the words that would be read.
std::string vertices_problem(const ModelData& data, const PackedVertices& packed);

// Words 0 and 1 of the attributes: normal and tangent.
void pack_directions(const ModelVertex& v, uint32_t* to);

// A unit vector as two whole numbers: x in -most.x to most.x, y likewise. Of
// the four possible roundings the one that ends up nearest.
glm::ivec2 octahedral_nearest(glm::vec3 n, glm::ivec2 most);
glm::vec3 octahedral_decode(glm::vec2 p);
