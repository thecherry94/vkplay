// Writes the test scene: <dir>/test_scene.gltf + test_scene.bin, and the same
// as one file, test_scene.glb.
//   make_test_model <dir>
// Every object exists to be checked by a test; see src/scenes/model/check_model.cpp.
//   front row, y = 0.5: spheres of radius 0.5 at x =
//     -3.0 smooth gold, -1.8 rough gold (metalness and roughness from a texture),
//     -0.6 smooth red, 0.6 rough red, 1.8 no material (through a turned parent node)
//   upper row, y = 2: 1 m squares facing +Z at x =
//     -1.8 a normal map leaning right / left / up / down in its four quarters,
//      1.8 the same, mirrored by a scale of -1,
//      0.0 blue with holes, a glowing green square behind it
//      3.0 grey, flattened to nothing along its normal (scale z = 0)
//   top row, y = 3.3, at x =
//     -3.0 a square whose left half is occluded, -1.8 one whose left quarter glows red (a texture
//     that would repeat but is told to stop at its edge),
//     -0.6 the normal map with strength 0, 0.6 the normal map on a mirrored tangent,
//      1.8 a sphere squashed along z, 3.0 a two-coloured texture repeated twice
//   ground: 10 m square, grey
#include "base/mesh.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

namespace {

std::vector<uint8_t> g_bin;
std::string g_views, g_accessors;
int g_view_count = 0, g_accessor_count = 0;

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

// Returns the primitive's JSON without a material.
std::string add_mesh(const MeshData& mesh, bool with_normals, bool mirrored_tangents = false)
{
    std::vector<glm::vec3> positions, normals;
    std::vector<glm::vec2> uvs;
    std::vector<uint16_t> indices(mesh.indices.begin(), mesh.indices.end());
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
    const int t = add_accessor(add_view(uvs.data(), uvs.size() * 8), uvs.size(), "VEC2", 5126);
    std::string attributes = std::format("\"POSITION\": {}, \"TEXCOORD_0\": {}", p, t);
    if (with_normals) {
        attributes += std::format(", \"NORMAL\": {}",
                                  add_accessor(add_view(normals.data(), normals.size() * 12), normals.size(), "VEC3", 5126));
    }
    if (mirrored_tangents) {
        const std::vector<glm::vec4> tangents(positions.size(), glm::vec4(1, 0, 0, -1));
        attributes += std::format(", \"TANGENT\": {}",
                                  add_accessor(add_view(tangents.data(), tangents.size() * 16), tangents.size(), "VEC4", 5126));
    }
    const int i = add_accessor(add_view(indices.data(), indices.size() * 2), indices.size(), "SCALAR", 5123);
    return std::format("\"attributes\": {{{}}}, \"indices\": {}", attributes, i);
}

int add_png(int size, const std::function<void(int, int, uint8_t*)>& paint)
{
    std::vector<uint8_t> pixels(static_cast<size_t>(size) * size * 4), png;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) paint(x, y, &pixels[(static_cast<size_t>(y) * size + x) * 4]);
    }
    stbi_write_png_to_func(
        [](void* out, void* data, int n) {
            auto* bytes = static_cast<uint8_t*>(data);
            static_cast<std::vector<uint8_t>*>(out)->insert(static_cast<std::vector<uint8_t>*>(out)->end(), bytes, bytes + n);
        },
        &png, size, size, 4, pixels.data(), size * 4);
    return add_view(png.data(), png.size());
}

void put(uint8_t* p, int r, int g, int b, int a)
{
    p[0] = static_cast<uint8_t>(r);
    p[1] = static_cast<uint8_t>(g);
    p[2] = static_cast<uint8_t>(b);
    p[3] = static_cast<uint8_t>(a);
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
        std::printf("usage: make_test_model <dir>\n");
        return 2;
    }
    // A square standing upright, facing +Z.
    MeshData quad = mesh_cube(1.0f);
    quad.vertices.resize(4);
    quad.indices.resize(6);
    for (Vertex& v : quad.vertices) v.position.z = 0.0f;

    const std::string sphere = add_mesh(mesh_sphere(0.5f, 48, 24), true);
    const std::string square = add_mesh(quad, true);
    const std::string bare_square = add_mesh(quad, false);   // the loader must make up normals
    const std::string mirrored_square = add_mesh(quad, true, true);
    MeshData twice = quad;
    for (Vertex& v : twice.vertices) v.uv *= 2.0f;
    const std::string repeated_square = add_mesh(twice, true);
    const std::string ground = add_mesh(mesh_plane(10.0f, 1.0f), true);

    // Normal map: x and y of the normal are 0.6 one way, z is 0.8.
    const int normal_png = add_png(64, [](int x, int y, uint8_t* p) {
        const int near_zero = 128, plus = 204, minus = 51, z = 230;
        if (y < 32) put(p, x < 32 ? plus : minus, near_zero, z, 255);   // upper: right, left
        else put(p, near_zero, x < 32 ? plus : minus, z, 255);          // lower: up, down
    });
    // glTF: roughness in green, metalness in blue. Red must be ignored.
    const int metal_rough_png = add_png(4, [](int, int, uint8_t* p) { put(p, 255, 204, 255, 255); });
    // 4 x 4 cells, every other one a hole. Their alpha is below the cutoff
    // of 0.5 but not zero, so the cutoff itself matters.
    const int holes_png = add_png(64, [](int x, int y, uint8_t* p) {
        put(p, 40, 80, 220, (x / 16 + y / 16) % 2 == 0 ? 255 : 100);
    });
    const int occlusion_png = add_png(16, [](int x, int, uint8_t* p) { put(p, x < 8 ? 0 : 255, 255, 255, 255); });
    const int glow_png = add_png(16, [](int x, int, uint8_t* p) { put(p, x < 8 ? 255 : 0, 0, 0, 255); });
    const int two_colours_png = add_png(16, [](int x, int, uint8_t* p) {
        if (x < 8) put(p, 128, 64, 32, 255);
        else put(p, 32, 64, 128, 255);
    });

    std::string json = R"({
  "asset": {"version": "2.0", "generator": "vkplay tools/make_test_model"},
  "scene": 0,
  "scenes": [{"nodes": [0, 5, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18]}],
  "nodes": [
    {"name": "front row", "translation": [0, 0.5, 0], "children": [1, 2, 3, 4]},
    {"mesh": 0, "translation": [-3.0, 0, 0]},
    {"mesh": 1, "translation": [-1.8, 0, 0]},
    {"mesh": 2, "translation": [-0.6, 0, 0]},
    {"mesh": 3, "translation": [0.6, 0, 0]},
    {"name": "turned", "translation": [0, 0.5, 0], "rotation": [0, 0.70710678, 0, 0.70710678], "children": [6]},
    {"mesh": 4, "translation": [0, 0, 1.8]},
    {"mesh": 5, "translation": [-1.8, 2, 0]},
    {"mesh": 5, "translation": [1.8, 2, 0], "scale": [-1, 1, 1]},
    {"mesh": 6, "translation": [0, 2, 0]},
    {"mesh": 7, "translation": [0, 2, -0.4]},
    {"mesh": 8},
    {"mesh": 9, "translation": [-3.0, 3.3, 0]},
    {"mesh": 10, "translation": [-1.8, 3.3, 0]},
    {"mesh": 11, "translation": [-0.6, 3.3, 0]},
    {"mesh": 12, "translation": [0.6, 3.3, 0]},
    {"mesh": 13, "translation": [1.8, 3.3, 0], "scale": [1, 1, 0.25]},
    {"mesh": 14, "translation": [3.0, 3.3, 0]},
    {"mesh": 15, "translation": [3.0, 2, 0], "scale": [1, 1, 0]}
  ],
)";
    json += "  \"meshes\": [\n";
    const auto mesh = [&](const std::string& primitive, int material, bool last = false) {
        json += "    {\"primitives\": [{" + primitive +
                (material >= 0 ? std::format(", \"material\": {}", material) : "") + "}]}" + (last ? "\n" : ",\n");
    };
    mesh(sphere, 0);
    mesh(sphere, 1);
    mesh(sphere, 2);
    mesh(sphere, 3);
    mesh(sphere, -1);
    mesh(square, 4);
    mesh(bare_square, 5);
    mesh(square, 6);
    mesh(ground, 7);
    mesh(square, 8);
    mesh(repeated_square, 9);
    mesh(square, 10);
    mesh(mirrored_square, 4);
    mesh(sphere, 3);
    mesh(repeated_square, 11);
    mesh(square, 12, true);
    json += R"(  ],
  "materials": [
    {"name": "smooth gold", "pbrMetallicRoughness": {"baseColorFactor": [1.0, 0.77, 0.34, 1], "metallicFactor": 1, "roughnessFactor": 0.15}},
    {"name": "rough gold", "pbrMetallicRoughness": {"baseColorFactor": [1.0, 0.77, 0.34, 1], "metallicRoughnessTexture": {"index": 1}}},
    {"name": "smooth red", "pbrMetallicRoughness": {"baseColorFactor": [0.7, 0.05, 0.03, 1], "metallicFactor": 0, "roughnessFactor": 0.15}},
    {"name": "rough red", "pbrMetallicRoughness": {"baseColorFactor": [0.7, 0.05, 0.03, 1], "metallicFactor": 0, "roughnessFactor": 0.9}},
    {"name": "normal map", "pbrMetallicRoughness": {"baseColorFactor": [0.5, 0.5, 0.5, 1], "metallicFactor": 0, "roughnessFactor": 1}, "normalTexture": {"index": 0}},
    {"name": "holes", "alphaMode": "MASK", "alphaCutoff": 0.5, "doubleSided": true, "pbrMetallicRoughness": {"baseColorTexture": {"index": 2}, "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "glowing green", "emissiveFactor": [0, 1, 0], "pbrMetallicRoughness": {"baseColorFactor": [0, 0, 0, 1], "metallicFactor": 0}},
    {"name": "ground", "pbrMetallicRoughness": {"baseColorFactor": [0.3, 0.3, 0.3, 1], "metallicFactor": 0, "roughnessFactor": 0.9}},
    {"name": "occluded", "occlusionTexture": {"index": 3}, "pbrMetallicRoughness": {"baseColorFactor": [0.5, 0.5, 0.5, 1], "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "glowing half", "emissiveFactor": [1, 1, 1], "emissiveTexture": {"index": 4}, "pbrMetallicRoughness": {"baseColorFactor": [0, 0, 0, 1], "metallicFactor": 0}},
    {"name": "normal map, strength 0", "pbrMetallicRoughness": {"baseColorFactor": [0.5, 0.5, 0.5, 1], "metallicFactor": 0, "roughnessFactor": 1}, "normalTexture": {"index": 0, "scale": 0}},
    {"name": "two colours", "pbrMetallicRoughness": {"baseColorTexture": {"index": 5}, "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "grey", "pbrMetallicRoughness": {"baseColorFactor": [0.5, 0.5, 0.5, 1], "metallicFactor": 0, "roughnessFactor": 1}}
  ],
  "samplers": [{"magFilter": 9729, "minFilter": 9987, "wrapS": 33071, "wrapT": 33071}],
  "textures": [{"source": 0, "sampler": 0}, {"source": 1}, {"source": 2, "sampler": 0},
               {"source": 3, "sampler": 0}, {"source": 4, "sampler": 0}, {"source": 5}],
)";
    json += "  \"images\": [";
    for (int view : {normal_png, metal_rough_png, holes_png, occlusion_png, glow_png, two_colours_png}) {
        json += std::format("{}{{\"bufferView\": {}, \"mimeType\": \"image/png\"}}", view == normal_png ? "" : ", ", view);
    }
    json += "],\n";
    json += "  \"accessors\": [" + g_accessors + "\n  ],\n  \"bufferViews\": [" + g_views + "\n  ],\n";
    while (g_bin.size() % 4 != 0) g_bin.push_back(0);
    const std::string bin(g_bin.begin(), g_bin.end());

    const std::filesystem::path dir = argv[1];
    const std::string gltf = json + std::format("  \"buffers\": [{{\"uri\": \"test_scene.bin\", \"byteLength\": {}}}]\n}}\n", bin.size());
    std::string inner = json + std::format("  \"buffers\": [{{\"byteLength\": {}}}]\n}}", bin.size());
    while (inner.size() % 4 != 0) inner += ' ';

    // GLB: a header and two chunks, all numbers little-endian.
    std::string glb;
    const auto u32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i) glb += static_cast<char>((v >> (8 * i)) & 0xff);
    };
    u32(0x46546C67);   // "glTF"
    u32(2);
    u32(static_cast<uint32_t>(12 + 8 + inner.size() + 8 + bin.size()));
    u32(static_cast<uint32_t>(inner.size()));
    u32(0x4E4F534A);   // "JSON"
    glb += inner;
    u32(static_cast<uint32_t>(bin.size()));
    u32(0x004E4942);   // "BIN"
    glb += bin;
    return write(dir / "test_scene.gltf", gltf) && write(dir / "test_scene.bin", bin) && write(dir / "test_scene.glb", glb) ? 0 : 1;
}
