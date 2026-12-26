// Skins: meshes whose vertices hang on joints, nodes that move. Data and plain
// arithmetic, no GPU; shaders/skin.slang does the same for all vertices in
// every frame, and tests compare the two.
#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

struct ModelData;
struct ModelVertex;

constexpr uint32_t kNoSkin = UINT32_MAX;

// book-begin: skin-data
// On which joints a vertex hangs, and how much. The four weights add up to
// exactly 65535, which stands for 1.
struct SkinWeights {
    uint16_t joints[4] = {};
    uint16_t weights[4] = {};
};

struct SkinData {
    std::vector<uint32_t> joints;          // numbers of AnimationData::nodes
    std::vector<glm::mat4> inverse_bind;   // per joint: from the undeformed mesh to the joint's own space
};

// A Primitive that is deformed. Its place in ModelData::vertices holds it as
// it is at the start, already in the world; what it is made from is kept in
// ModelData::rest and ModelData::weights.
struct SkinnedPart {
    uint32_t primitive = 0, skin = 0;
    uint32_t first_rest = 0;               // as many as the primitive has vertices
    float side = 1.0f;                     // -1: its joints mirror it
};

// The upper three rows of (the joint's place in the world) * inverse_bind. Must
// match the shader.
struct JointMatrix {
    glm::vec4 rows[3];
};
// book-end: skin-data

JointMatrix joint_matrix(const glm::mat4& world, const glm::mat4& inverse_bind);
// Whether a GPU may be given it: finite, and not so large that a sum of
// vertices moved by it is not.
bool joint_usable(const JointMatrix& m);

// Four or fewer weights from a file, as whole numbers. False if they are no
// weights: all 0, negative or undefined; then the first joint gets everything.
bool skin_weights(const float joints[4], const float weights[4], SkinWeights& out);

// A vertex where its joints put it.
ModelVertex skin_vertex(const ModelVertex& rest, const SkinWeights& weights, std::span<const JointMatrix> joints, float side);

// -1 if most of the joints mirror what hangs on them.
float skin_side(std::span<const JointMatrix> joints);
// By how much the joints make it larger, at most: a mesh may be drawn in centimetres.
float skin_scale(std::span<const JointMatrix> joints);

// ---- For the GPU --------------------------------------------------------------
// An undeformed vertex: position, normal and tangent as in vertex_pack.h, then
// joints and weights, 16 bits each.
constexpr uint32_t kRestWords = 9;

// One dispatch: a part of a mesh. All `first_...` count what their buffers
// hold.
struct SkinJob {
    uint32_t count = 0;                    // vertices
    uint32_t first_rest = 0;               // in the undeformed ones, also in the ways
    uint32_t first_vertex = 0;             // position number in the vertex buffer
    uint32_t first_attribute = 0;          // word in it
    uint32_t attribute_words = 0;          // per vertex
    uint32_t first_joint = 0, joint_count = 0;
    float side = 1.0f;
    uint32_t first_before = 0;             // not 0: the vertices were not bent in the last frame (unwatched.h). Where its joints begin tells where they would have been
};
constexpr uint32_t kSkinGroup = 64;        // vertices per workgroup; numthreads in skin.slang

// Must match Push in shaders/skin.slang.
struct SkinPush {
    uint64_t rest = 0, joints = 0, vertices = 0, ways = 0;      // addresses
    SkinJob job;
    uint32_t fresh = 0;                    // 1: there is no last frame, nothing has come from anywhere
    uint32_t mistake = 0;
    uint32_t unused = 0;
};
static_assert(sizeof(SkinPush) == 80);

struct PackedVertices;
std::vector<uint32_t> skin_pack(const ModelData& data);
std::vector<SkinJob> skin_jobs(const ModelData& data, const PackedVertices& packed);

// Says why the shader must not be given these jobs; empty = nothing found.
// Follows every number to the last word that would be read or written: only
// words of deformed parts may be written, and no two jobs write the same one.
std::string skin_problem(const ModelData& data, const PackedVertices& packed, std::span<const uint32_t> rest, std::span<const SkinJob> jobs,
                         uint32_t joint_count, uint32_t most_groups);
