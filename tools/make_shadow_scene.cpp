// Writes the shadow test scene: <dir>/shadow_scene.gltf + shadow_scene.bin.
//   make_shadow_scene <dir>
// Every object exists to catch a way of getting shadows wrong. The checker
// (src/scenes/model/check_shadows.cpp) describes the same objects a second
// time, on purpose without sharing code; change both together.
//
// The sun stands towards (0.6, 0.6, 0.55), so a shadow lands 1 m further
// towards -X and 0.92 m towards -Z per metre of height. In file order, sizes
// in metres:
//    0 ground       40 x 40 at y = 0
//    1 box          1 m cube, turned by 30 degrees through its parent, sunk 5 cm into the ground
//    2 sphere       radius 0.5, 24 x 12 flat facets, 10 cm above the ground
//    3 holes        1.6 m sheet at y = 1.6 with 0.2 m holes in no symmetric pattern
//    4 mirrored L   sheet at y = 1.2, scale x = -1, turned by 20 degrees
//    5 post         20 mm square, 1.5 m high, sunk 5 cm
//    6 shelf        0.6 x 0.4, 4 mm thick, its underside 20 mm above the ground
//    7 facing away  0.8 m one-sided sheet at y = 0.9, facing down: shadow rays meet its front
//    8 facing sun   0.8 m one-sided sheet at y = 0.7, facing up: shadow rays meet its back
//    9 room         closed, 3 x 2.2 x 3, walls 2 mm thick, 5 cm above the ground
//   10 tilted plane 100 x 100, tilted by 20 degrees, far from everything else: no
//                   coordinate is a round number there, so rounding shows
// No two surfaces lie in the same plane.
#include "base/mesh.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <vector>

namespace {

std::vector<uint8_t> g_bin;
std::string g_views, g_accessors, g_meshes;
int g_view_count = 0, g_accessor_count = 0, g_mesh_count = 0;

int add_view(const void* data, size_t size)
{
    while (g_bin.size() % 4 != 0) g_bin.push_back(0);
    const size_t offset = g_bin.size();
    g_bin.resize(offset + size);
    std::memcpy(g_bin.data() + offset, data, size);
    g_views += std::format("{}\n    {{\"buffer\": 0, \"byteOffset\": {}, \"byteLength\": {}}}", g_view_count ? "," : "",
                           offset, size);
    return g_view_count++;
}

int add_accessor(int view, size_t count, const char* type, int component, const std::string& extra = "")
{
    g_accessors += std::format("{}\n    {{\"bufferView\": {}, \"componentType\": {}, \"count\": {}, \"type\": \"{}\"{}}}",
                               g_accessor_count ? "," : "", view, component, count, type, extra);
    return g_accessor_count++;
}

void add_mesh(const MeshData& mesh, int material)
{
    std::vector<glm::vec3> positions, normals;
    std::vector<glm::vec2> uvs;
    const std::vector<uint16_t> indices(mesh.indices.begin(), mesh.indices.end());
    glm::vec3 lo(1e9f), hi(-1e9f);
    for (const Vertex& v : mesh.vertices) {
        positions.push_back(v.position);
        normals.push_back(v.normal);
        uvs.push_back(v.uv);
        lo = glm::min(lo, v.position);
        hi = glm::max(hi, v.position);
    }
    const int p = add_accessor(add_view(positions.data(), positions.size() * 12), positions.size(), "VEC3", 5126,
                               std::format(", \"min\": [{}, {}, {}], \"max\": [{}, {}, {}]", lo.x, lo.y, lo.z, hi.x,
                                           hi.y, hi.z));
    const int n = add_accessor(add_view(normals.data(), normals.size() * 12), normals.size(), "VEC3", 5126);
    const int t = add_accessor(add_view(uvs.data(), uvs.size() * 8), uvs.size(), "VEC2", 5126);
    const int i = add_accessor(add_view(indices.data(), indices.size() * 2), indices.size(), "SCALAR", 5123);
    g_meshes += std::format("{}\n    {{\"primitives\": [{{\"attributes\": {{\"POSITION\": {}, \"NORMAL\": {}, "
                            "\"TEXCOORD_0\": {}}}, \"indices\": {}, \"material\": {}}}]}}",
                            g_mesh_count++ ? "," : "", p, n, t, i, material);
}

MeshData box(glm::vec3 size)
{
    MeshData mesh = mesh_cube(1.0f);
    for (Vertex& v : mesh.vertices) v.position *= size;
    return mesh;
}

// Outer walls seen from outside, inner walls seen from inside.
MeshData hollow_box(glm::vec3 size, float wall)
{
    MeshData mesh = box(size);
    const MeshData inner = box(size - glm::vec3(2.0f * wall));
    const uint32_t first = static_cast<uint32_t>(mesh.vertices.size());
    for (Vertex v : inner.vertices) {
        v.normal = -v.normal;
        mesh.vertices.push_back(v);
    }
    for (size_t i = 0; i < inner.indices.size(); i += 3) {
        for (size_t k : {0, 2, 1}) mesh.indices.push_back(first + inner.indices[i + k]);
    }
    return mesh;
}

// An L lying flat, facing up. Its corner is at the origin; the long arm
// reaches 1.2 m along +X, the short one 0.8 m along +Z, both 0.3 m wide.
MeshData l_shape()
{
    MeshData mesh;
    const glm::vec2 outline[] = {{0, 0}, {1.2f, 0}, {1.2f, 0.3f}, {0.3f, 0.3f}, {0.3f, 0.8f}, {0, 0.8f}};
    for (glm::vec2 p : outline) {
        mesh.vertices.push_back({{p.x, 0, p.y}, {0, 1, 0}, p});
    }
    mesh.indices = {0, 2, 1, 0, 3, 2, 0, 4, 3, 0, 5, 4};
    return mesh;
}

// '#' is solid, '.' a hole; the first row is at the sheet's -Z edge. No
// mirroring or turning maps the pattern onto itself.
constexpr const char* kHoles[8] = {
    "########",
    "#....###",
    "#.######",
    "#...##.#",
    "#.######",
    "#.###..#",
    "#####..#",
    "########",
};

int add_holes_image()
{
    constexpr int kSize = 64;
    std::vector<uint8_t> pixels, png;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            // Fully solid or fully open: averaged or interpolated, alpha
            // still crosses the cutoff exactly at the border of a cell.
            const uint8_t alpha = kHoles[y / 8][x / 8] == '#' ? 255 : 0;
            pixels.insert(pixels.end(), {40, 80, 220, alpha});
        }
    }
    stbi_write_png_to_func(
        [](void* out, void* data, int n) {
            auto* bytes = static_cast<uint8_t*>(data);
            auto* to = static_cast<std::vector<uint8_t>*>(out);
            to->insert(to->end(), bytes, bytes + n);
        },
        &png, kSize, kSize, 4, pixels.data(), kSize * 4);
    return add_view(png.data(), png.size());
}

// A turn about an axis as glTF writes it.
std::string rotation(glm::dvec3 axis, double degrees)
{
    const double half = degrees * 3.14159265358979323846 / 360.0;
    axis *= std::sin(half);
    return std::format("\"rotation\": [{:.9f}, {:.9f}, {:.9f}, {:.9f}]", axis.x, axis.y, axis.z, std::cos(half));
}

bool write(const std::filesystem::path& file, const std::string& bytes)
{
    std::ofstream out(file, std::ios::binary);
    out << bytes;
    out.close();
    if (!out) std::printf("cannot write %s\n", file.string().c_str());
    return static_cast<bool>(out);
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::printf("usage: make_shadow_scene <dir>\n");
        return 2;
    }
    MeshData facing_down = mesh_plane(0.8f, 1.0f);
    for (Vertex& v : facing_down.vertices) v.normal = -v.normal;
    facing_down.indices = {0, 2, 1, 0, 3, 2};

    add_mesh(mesh_plane(40.0f, 1.0f), 0);
    add_mesh(box(glm::vec3(1.0f)), 1);
    add_mesh(mesh_sphere(0.5f, 24, 12), 2);
    add_mesh(mesh_plane(1.6f, 1.0f), 3);
    add_mesh(l_shape(), 4);
    add_mesh(box({0.02f, 1.55f, 0.02f}), 5);
    add_mesh(box({0.6f, 0.004f, 0.4f}), 6);
    add_mesh(facing_down, 7);
    add_mesh(mesh_plane(0.8f, 1.0f), 8);
    add_mesh(hollow_box({3.0f, 2.2f, 3.0f}, 0.002f), 9);
    add_mesh(mesh_plane(100.0f, 1.0f), 0);
    const int holes = add_holes_image();

    std::string json = R"({
  "asset": {"version": "2.0", "generator": "vkplay tools/make_shadow_scene"},
  "scene": 0,
  "scenes": [{"nodes": [0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11]}],
  "nodes": [
    {"name": "ground", "mesh": 0},
    {"name": "turned", "translation": [2, 0.45, 1], )" + rotation({0, 1, 0}, 30) + R"(, "children": [2]},
    {"name": "box", "mesh": 1, "translation": [0.5, 0, 0]},
    {"name": "sphere", "mesh": 2, "translation": [0.2, 0.6, 2.2]},
    {"name": "holes", "mesh": 3, "translation": [4.5, 1.6, -2]},
    {"name": "mirrored L", "mesh": 4, "translation": [-3, 1.2, 3], )" + rotation({0, 1, 0}, 20) + R"(, "scale": [-1, 1, 1]},
    {"name": "post", "mesh": 5, "translation": [-1.5, 0.725, 1.5]},
    {"name": "shelf", "mesh": 6, "translation": [-1.5, 0.022, -0.8]},
    {"name": "facing away", "mesh": 7, "translation": [0.6, 0.9, -1.6]},
    {"name": "facing sun", "mesh": 8, "translation": [1.4, 0.7, -3.2]},
    {"name": "room", "mesh": 9, "translation": [5.5, 1.15, 6]},
    {"name": "tilted plane", "mesh": 10, "translation": [-130, 5, -100], )" + rotation({-0.6, 0, 0.8}, 20) + R"(}
  ],
  "materials": [
)";
    struct Look {
        const char *name, *color;
    };
    const Look looks[] = {{"ground", "0.4, 0.4, 0.4"},  {"box", "0.7, 0.2, 0.1"},    {"sphere", "0.8, 0.6, 0.2"},
                          {"holes", ""},                {"mirrored L", "0.2, 0.6, 0.2"}, {"post", "0.7, 0.7, 0.7"},
                          {"shelf", "0.6, 0.3, 0.6"},   {"facing away", "0.8, 0.3, 0.5"}, {"facing sun", "0.2, 0.6, 0.6"},
                          {"room", "0.6, 0.5, 0.4"}};
    for (const Look& look : looks) {
        const bool masked = look.color[0] == '\0';
        json += std::format("    {{\"name\": \"{}\", {}\"pbrMetallicRoughness\": {{{}, \"metallicFactor\": 0, \"roughnessFactor\": 0.9}}}}{}\n",
                            look.name, masked ? "\"alphaMode\": \"MASK\", \"alphaCutoff\": 0.5, \"doubleSided\": true, " : "",
                            masked ? std::string("\"baseColorTexture\": {\"index\": 0}")
                                   : std::format("\"baseColorFactor\": [{}, 1]", look.color),
                            &look == &looks[std::size(looks) - 1] ? "" : ",");
    }
    // Nearest when magnified: interpolation would round the holes' corners.
    json += R"(  ],
  "samplers": [{"magFilter": 9728, "minFilter": 9987, "wrapS": 33071, "wrapT": 33071}],
  "textures": [{"source": 0, "sampler": 0}],
)";
    json += std::format("  \"images\": [{{\"bufferView\": {}, \"mimeType\": \"image/png\"}}],\n", holes);
    json += "  \"meshes\": [" + g_meshes + "\n  ],\n  \"accessors\": [" + g_accessors + "\n  ],\n  \"bufferViews\": [" + g_views +
            "\n  ],\n";
    json += std::format("  \"buffers\": [{{\"uri\": \"shadow_scene.bin\", \"byteLength\": {}}}]\n}}\n", g_bin.size());

    const std::filesystem::path dir = argv[1];
    return write(dir / "shadow_scene.gltf", json) &&
                   write(dir / "shadow_scene.bin", std::string(g_bin.begin(), g_bin.end()))
               ? 0
               : 1;
}
