// Meshes: triangles described by a list of vertices and a list of indices
// into it.
//
// One vertex layout for everything: position, normal, texture coordinate.
// Conventions: counter-clockwise seen from outside; texture coordinate
// (0, 0) is the top-left corner of the image.
#pragma once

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
