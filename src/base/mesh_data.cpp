// The mesh generators. Pure geometry: no GPU.
#include "base/mesh.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

// book-begin: cube
MeshData mesh_cube(float size)
{
    const float h = size * 0.5f;

    // A face is given by its outward normal and the direction that is "up"
    // on it. "Right" follows as up x normal, which makes right x up = normal:
    // walking right then up turns counter-clockwise seen from outside.
    struct Face {
        glm::vec3 normal, up;
    };
    const Face faces[6] = {
        {{0, 0, 1}, {0, 1, 0}},    // front  (+Z)
        {{0, 0, -1}, {0, 1, 0}},   // back   (-Z)
        {{1, 0, 0}, {0, 1, 0}},    // right  (+X)
        {{-1, 0, 0}, {0, 1, 0}},   // left   (-X)
        {{0, 1, 0}, {0, 0, -1}},   // top    (+Y)
        {{0, -1, 0}, {0, 0, 1}},   // bottom (-Y)
    };

    MeshData mesh;
    for (const Face& face : faces) {
        const glm::vec3 right = glm::cross(face.up, face.normal);
        const glm::vec3 centre = face.normal * h;
        const uint32_t first = static_cast<uint32_t>(mesh.vertices.size());

        // Bottom-left, bottom-right, top-right, top-left. In the image, v = 0
        // is the top row.
        mesh.vertices.push_back({centre + (-right - face.up) * h, face.normal, {0, 1}});
        mesh.vertices.push_back({centre + (right - face.up) * h, face.normal, {1, 1}});
        mesh.vertices.push_back({centre + (right + face.up) * h, face.normal, {1, 0}});
        mesh.vertices.push_back({centre + (-right + face.up) * h, face.normal, {0, 0}});

        for (uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) mesh.indices.push_back(first + i);
    }
    return mesh;
}
// book-end: cube

// book-begin: sphere
MeshData mesh_sphere(float radius, uint32_t segments, uint32_t rings)
{
    MeshData mesh;
    // A grid of points: ring 0 is the top pole, the last ring the bottom
    // pole; segment 0 and the last segment are the same meridian, once with
    // u = 0 and once with u = 1.
    for (uint32_t ring = 0; ring <= rings; ++ring) {
        const float v = static_cast<float>(ring) / static_cast<float>(rings);
        const float phi = v * glm::pi<float>();   // angle down from the top pole
        // Exact at the poles: sin(pi) in floating point is about -9e-8, not
        // 0, which would scatter the pole's vertices around the axis and
        // turn its zero-area triangles into slivers facing any which way.
        const bool pole = ring == 0 || ring == rings;
        const float sin_phi = pole ? 0.0f : std::sin(phi);
        const float cos_phi = ring == 0 ? 1.0f : ring == rings ? -1.0f : std::cos(phi);
        for (uint32_t segment = 0; segment <= segments; ++segment) {
            const float u = static_cast<float>(segment) / static_cast<float>(segments);
            const float theta = u * glm::two_pi<float>();
            const glm::vec3 direction = {sin_phi * std::cos(theta), cos_phi, sin_phi * std::sin(theta)};
            mesh.vertices.push_back({direction * radius, direction, {u, v}});
        }
    }

    // Two triangles per grid cell. Seen from outside, a larger segment
    // number is further left and a larger ring number further down.
    const uint32_t row = segments + 1;
    for (uint32_t ring = 0; ring < rings; ++ring) {
        for (uint32_t segment = 0; segment < segments; ++segment) {
            const uint32_t top_right = ring * row + segment;
            const uint32_t top_left = top_right + 1;
            const uint32_t bottom_right = top_right + row;
            const uint32_t bottom_left = bottom_right + 1;
            for (uint32_t i : {top_right, top_left, bottom_left, top_right, bottom_left, bottom_right}) {
                mesh.indices.push_back(i);
            }
        }
    }
    return mesh;
}
// book-end: sphere

MeshData mesh_plane(float size, float uv_repeat)
{
    const float h = size * 0.5f;
    const glm::vec3 up = {0, 1, 0};
    MeshData mesh;
    // Seen from above with -Z at the top of the view: bottom-left,
    // bottom-right, top-right, top-left.
    mesh.vertices = {
        {{-h, 0, h}, up, {0, uv_repeat}},
        {{h, 0, h}, up, {uv_repeat, uv_repeat}},
        {{h, 0, -h}, up, {uv_repeat, 0}},
        {{-h, 0, -h}, up, {0, 0}},
    };
    mesh.indices = {0, 1, 2, 0, 2, 3};
    return mesh;
}
