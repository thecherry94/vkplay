// Unit tests for the mesh generators and image reading. No GPU needed.
// Plain executable: returns the failure count.
#include "base/image.h"
#include "base/image_io.h"
#include "base/mesh.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

static int g_failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

static bool close_to(float a, float b, float eps = 1e-4f)
{
    return std::fabs(a - b) <= eps;
}

static bool normals_are_unit(const MeshData& mesh)
{
    for (const Vertex& v : mesh.vertices) {
        if (!close_to(glm::length(v.normal), 1.0f)) return false;
    }
    return true;
}

static bool indices_are_valid(const MeshData& mesh)
{
    if (mesh.indices.size() % 3 != 0) return false;
    for (uint32_t i : mesh.indices) {
        if (i >= mesh.vertices.size()) return false;
    }
    return true;
}

// For a closed shape around the origin: every triangle with an area must be
// counter-clockwise seen from outside, i.e. its geometric normal points away
// from the origin, and agree with the vertex normals.
static bool triangles_face_outward(const MeshData& mesh)
{
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const Vertex& a = mesh.vertices[mesh.indices[i]];
        const Vertex& b = mesh.vertices[mesh.indices[i + 1]];
        const Vertex& c = mesh.vertices[mesh.indices[i + 2]];
        const glm::vec3 n = glm::cross(b.position - a.position, c.position - a.position);
        if (glm::length(n) < 1e-9f) continue;   // the sphere's poles have degenerate triangles
        const glm::vec3 centroid = (a.position + b.position + c.position) / 3.0f;
        if (glm::dot(n, centroid) <= 0.0f) return false;
        if (glm::dot(n, a.normal + b.normal + c.normal) <= 0.0f) return false;
    }
    return true;
}

static void cube_is_well_formed()
{
    const MeshData cube = mesh_cube(2.0f);
    CHECK(cube.vertices.size() == 24);
    CHECK(cube.indices.size() == 36);
    CHECK(indices_are_valid(cube));
    CHECK(normals_are_unit(cube));
    CHECK(triangles_face_outward(cube));
    for (const Vertex& v : cube.vertices) {
        CHECK(close_to(std::fabs(v.position.x), 1.0f) && close_to(std::fabs(v.position.y), 1.0f) &&
              close_to(std::fabs(v.position.z), 1.0f));
        CHECK(v.uv.x >= 0.0f && v.uv.x <= 1.0f && v.uv.y >= 0.0f && v.uv.y <= 1.0f);
    }
}

static void cube_side_textures_are_upright()
{
    // On the four side faces the top edge of the texture (v = 0) is the top
    // edge of the face.
    const MeshData cube = mesh_cube(1.0f);
    for (const Vertex& v : cube.vertices) {
        if (std::fabs(v.normal.y) > 0.5f) continue;
        CHECK(close_to(v.uv.y, v.position.y > 0.0f ? 0.0f : 1.0f));
    }
}

static void sphere_is_well_formed()
{
    const MeshData sphere = mesh_sphere(0.5f, 16, 8);
    CHECK(sphere.vertices.size() == 17 * 9);
    CHECK(sphere.indices.size() == 16 * 8 * 6);
    CHECK(indices_are_valid(sphere));
    CHECK(normals_are_unit(sphere));
    CHECK(triangles_face_outward(sphere));
    for (const Vertex& v : sphere.vertices) {
        CHECK(close_to(glm::length(v.position), 0.5f));
        CHECK(close_to(glm::length(v.position - v.normal * 0.5f), 0.0f));   // normal = direction from the centre
    }
}

static void plane_is_well_formed()
{
    const MeshData plane = mesh_plane(20.0f, 10.0f);
    CHECK(plane.vertices.size() == 4);
    CHECK(plane.indices.size() == 6);
    CHECK(indices_are_valid(plane));
    float max_u = 0.0f, max_v = 0.0f;
    for (const Vertex& v : plane.vertices) {
        CHECK(close_to(v.position.y, 0.0f));
        CHECK(close_to(std::fabs(v.position.x), 10.0f) && close_to(std::fabs(v.position.z), 10.0f));
        CHECK(close_to(v.normal.y, 1.0f));
        max_u = std::max(max_u, v.uv.x);
        max_v = std::max(max_v, v.uv.y);
    }
    CHECK(close_to(max_u, 10.0f) && close_to(max_v, 10.0f));
    // Counter-clockwise seen from above.
    for (size_t i = 0; i < 6; i += 3) {
        const glm::vec3 a = plane.vertices[plane.indices[i]].position;
        const glm::vec3 b = plane.vertices[plane.indices[i + 1]].position;
        const glm::vec3 c = plane.vertices[plane.indices[i + 2]].position;
        CHECK(glm::cross(b - a, c - a).y > 0.0f);
    }
}

static void read_image_reads_the_uv_grid()
{
    const std::filesystem::path file = std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "textures" / "uv_grid.png";
    uint32_t w = 0, h = 0;
    std::vector<uint8_t> rgba;
    CHECK(read_image(file, w, h, rgba));
    CHECK(w == 512 && h == 512);
    CHECK(rgba.size() == 512u * 512u * 4u);
    if (rgba.size() != 512u * 512u * 4u) return;

    auto pixel = [&](uint32_t x, uint32_t y) { return &rgba[(static_cast<size_t>(y) * w + x) * 4]; };
    // Top-left pixel lies on a grid line: white.
    CHECK(pixel(0, 0)[0] == 255 && pixel(0, 0)[1] == 255 && pixel(0, 0)[2] == 255 && pixel(0, 0)[3] == 255);
    // Centre of the first cell, and of the cell 3 to the right and 5 down.
    CHECK(pixel(32, 32)[0] == 40 && pixel(32, 32)[1] == 80 && pixel(32, 32)[2] == 120);
    CHECK(pixel(32 + 3 * 64, 32 + 5 * 64)[0] == 40);
    CHECK(pixel(32 + 3 * 64, 32 + 5 * 64)[1] == 80 + 20 * 3);
    CHECK(pixel(32 + 3 * 64, 32 + 5 * 64)[2] == 120 + 15 * 5);
    // The texture must never look like the red sphere: no red-dominant pixel.
    bool any_red = false;
    for (size_t i = 0; i < rgba.size(); i += 4) {
        if (rgba[i] > rgba[i + 1] * 3 / 2 && rgba[i] > rgba[i + 2] * 3 / 2) any_red = true;
    }
    CHECK(!any_red);
}

static void read_image_fails_for_a_missing_file()
{
    uint32_t w = 0, h = 0;
    std::vector<uint8_t> rgba;
    CHECK(!read_image("no-such-file.png", w, h, rgba));
}

static void mip_levels_halve_down_to_one()
{
    CHECK(mip_level_count(1, 1) == 1);
    CHECK(mip_level_count(2, 2) == 2);
    CHECK(mip_level_count(128, 128) == 8);
    CHECK(mip_level_count(512, 256) == 10);
    CHECK(mip_level_count(3, 5) == 3);       // 5 -> 2 -> 1
}

int main()
{
    mip_levels_halve_down_to_one();
    cube_is_well_formed();
    cube_side_textures_are_upright();
    sphere_is_well_formed();
    plane_is_well_formed();
    read_image_reads_the_uv_grid();
    read_image_fails_for_a_missing_file();

    if (g_failures == 0) std::printf("all mesh tests passed\n");
    return g_failures;
}
