// Writes the test scene for moving pictures: <dir>/motion_scene.gltf + .bin.
//   make_motion_scene <dir>
// In metres; the camera of the tests stands at about (0, 1.2, 1.5) and looks
// along -Z:
//   ground  12 x 12 at y = 0, a texture with detail at every scale
//   wall    10 x 2.5 at z = -6, hard-edged squares of 0.31 m
//   post    0.16 x 3 x 0.16 at (0.25, 1.5, -1.5), leaning by 6 degrees, plain
//           orange: what it uncovers when the camera passes shows every trail
//   rails   four bars 3 cm thick, slightly tilted: long flat edges, the
//           hardest ones to smooth
#include "base/mesh.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <algorithm>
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
    g_views += std::format("{}\n    {{\"buffer\": 0, \"byteOffset\": {}, \"byteLength\": {}}}", g_view_count ? "," : "", offset, size);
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
                               std::format(", \"min\": [{}, {}, {}], \"max\": [{}, {}, {}]", lo.x, lo.y, lo.z, hi.x, hi.y, hi.z));
    const int n = add_accessor(add_view(normals.data(), normals.size() * 12), normals.size(), "VEC3", 5126);
    const int t = add_accessor(add_view(uvs.data(), uvs.size() * 8), uvs.size(), "VEC2", 5126);
    const int i = add_accessor(add_view(indices.data(), indices.size() * 2), indices.size(), "SCALAR", 5123);
    g_meshes += std::format("{}\n    {{\"primitives\": [{{\"attributes\": {{\"POSITION\": {}, \"NORMAL\": {}, \"TEXCOORD_0\": {}}}, "
                            "\"indices\": {}, \"material\": {}}}]}}",
                            g_mesh_count++ ? "," : "", p, n, t, i, material);
}

MeshData box(glm::vec3 size)
{
    MeshData mesh = mesh_cube(1.0f);
    for (Vertex& v : mesh.vertices) v.position *= size;
    return mesh;
}

int add_png(int size, const std::vector<uint8_t>& rgba)
{
    std::vector<uint8_t> png;
    stbi_write_png_to_func(
        [](void* out, void* data, int n) {
            auto* bytes = static_cast<uint8_t*>(data);
            auto* to = static_cast<std::vector<uint8_t>*>(out);
            to->insert(to->end(), bytes, bytes + n);
        },
        &png, size, size, 4, rgba.data(), size * 4);
    return add_view(png.data(), png.size());
}

// Random squares of every size on top of each other, each size with the same
// contrast: from any distance there is detail about as fine as a pixel.
std::vector<uint8_t> detail_image(int size)
{
    std::vector<float> value(static_cast<size_t>(size) * size, 0.45f);
    uint32_t state = 12345;
    for (int cells = 4; cells <= size; cells *= 2) {
        std::vector<float> random(static_cast<size_t>(cells) * cells);
        for (float& r : random) {
            state = state * 1664525u + 1013904223u;
            r = (static_cast<float>(state >> 16) / 65535.0f - 0.5f) * 0.3f;
        }
        const int cell = size / cells;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) value[static_cast<size_t>(y) * size + x] += random[static_cast<size_t>(y / cell) * cells + x / cell];
        }
    }
    std::vector<uint8_t> rgba;
    for (float v : value) {
        const auto level = [&](float factor) { return static_cast<uint8_t>(std::clamp(v * factor, 0.04f, 0.96f) * 255.0f); };
        rgba.insert(rgba.end(), {level(1.0f), level(0.95f), level(0.85f), 255});
    }
    return rgba;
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
        std::printf("usage: make_motion_scene <dir>\n");
        return 2;
    }
    MeshData ground = mesh_plane(12.0f, 1.0f);
    for (Vertex& v : ground.vertices) v.uv = {v.position.x / 1.5f, v.position.z / 1.5f};
    MeshData wall = box({10.0f, 2.5f, 0.1f});
    for (Vertex& v : wall.vertices) v.uv = {v.position.x / 0.62f, v.position.y / 0.62f};
    add_mesh(ground, 0);
    add_mesh(wall, 1);
    add_mesh(box({0.16f, 3.0f, 0.16f}), 2);
    add_mesh(box({3.0f, 0.03f, 0.03f}), 3);

    constexpr int kDetail = 256, kSquares = 64;
    const int detail = add_png(kDetail, detail_image(kDetail));
    std::vector<uint8_t> squares;
    for (int i = 0; i < kSquares * kSquares; ++i) {
        const bool light = ((i % kSquares) / (kSquares / 2) + (i / kSquares) / (kSquares / 2)) % 2 != 0;
        if (light) squares.insert(squares.end(), {220, 215, 200, 255});
        else squares.insert(squares.end(), {60, 95, 75, 255});
    }
    const int squares_view = add_png(kSquares, squares);

    std::string json = R"({
  "asset": {"version": "2.0", "generator": "vkplay tools/make_motion_scene"},
  "scene": 0,
  "scenes": [{"nodes": [0, 1, 2, 3, 4, 5, 6]}],
  "nodes": [
    {"name": "ground", "mesh": 0},
    {"name": "wall", "mesh": 1, "translation": [0, 1.25, -6.05]},
    {"name": "post", "mesh": 2, "translation": [0.25, 1.5, -1.5], "rotation": [0, 0, -0.052336, 0.998630]},
    {"name": "rail", "mesh": 3, "translation": [-1.9, 0.5, -3], "rotation": [0, 0, 0.008727, 0.999962]},
    {"name": "rail", "mesh": 3, "translation": [-1.9, 0.8, -3], "rotation": [0, 0, 0.026177, 0.999657]},
    {"name": "rail", "mesh": 3, "translation": [-1.9, 1.1, -3], "rotation": [0, 0, 0.043619, 0.999048]},
    {"name": "rail", "mesh": 3, "translation": [-1.9, 1.5, -3], "rotation": [0, 0, 0.104528, 0.994522]}
  ],
  "materials": [
    {"name": "ground", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "wall", "pbrMetallicRoughness": {"baseColorTexture": {"index": 1}, "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "post", "pbrMetallicRoughness": {"baseColorFactor": [0.9, 0.35, 0.05, 1], "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "rail", "pbrMetallicRoughness": {"baseColorFactor": [0.8, 0.8, 0.8, 1], "metallicFactor": 0, "roughnessFactor": 1}}
  ],
  "textures": [{"source": 0}, {"source": 1}],
)";
    json += std::format("  \"images\": [{{\"bufferView\": {}, \"mimeType\": \"image/png\"}}, {{\"bufferView\": {}, \"mimeType\": \"image/png\"}}],\n",
                        detail, squares_view);
    json += "  \"meshes\": [" + g_meshes + "\n  ],\n  \"accessors\": [" + g_accessors + "\n  ],\n  \"bufferViews\": [" + g_views + "\n  ],\n";
    json += std::format("  \"buffers\": [{{\"uri\": \"motion_scene.bin\", \"byteLength\": {}}}]\n}}\n", g_bin.size());

    const std::filesystem::path dir = argv[1];
    return write(dir / "motion_scene.gltf", json) && write(dir / "motion_scene.bin", std::string(g_bin.begin(), g_bin.end())) ? 0 : 1;
}
