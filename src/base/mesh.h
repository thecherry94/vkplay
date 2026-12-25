// Meshes: triangles described by a list of vertices and a list of indices
// into it.
//
// One vertex layout for all of these: position, normal, texture coordinate.
// (Loaded models have their own, see vertex_pack.h.)
// Conventions: counter-clockwise seen from outside; texture coordinate
// (0, 0) is the top-left corner of the image.
#pragma once

#include "base/buffer.h"
#include "base/pipeline.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 uv;
};

// A mesh in ordinary memory, before it is copied to the GPU.
struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;   // three per triangle
};

// Axis-aligned cube centred at the origin, edge length `size`. Each face has
// its own four vertices (24 in all) because corners need a different normal
// per face; each face shows the whole texture, upright on the four sides.
MeshData mesh_cube(float size);

// Sphere centred at the origin. `segments` around, `rings` from pole to pole:
// (segments + 1) * (rings + 1) vertices, the seam and the poles duplicated so
// the texture wraps once around without a gap.
MeshData mesh_sphere(float radius, uint32_t segments, uint32_t rings);

// Square in the y = 0 plane, facing up, `size` on a side, centred at the
// origin. The texture repeats `uv_repeat` times across it.
MeshData mesh_plane(float size, float uv_repeat);

// ---- On the GPU ------------------------------------------------------------

// How `Vertex` is laid out, for graphics_pipeline_create. Shader inputs:
// location 0 position, 1 normal, 2 texture coordinate.
VertexLayout mesh_vertex_layout();

struct Mesh {
    GpuBuffer vertices;
    GpuBuffer indices;
    uint32_t index_count = 0;
};

// Copies the mesh into GPU memory. Blocks until done.
bool mesh_upload(Gpu& gpu, const MeshData& data, Mesh& out);
void mesh_destroy(Gpu& gpu, Mesh& mesh);

// Binds the mesh's buffers and draws it. Pipeline, descriptors and push
// constants must be bound already.
void mesh_draw(VkCommandBuffer cmd, const Mesh& mesh);
