// Writes the test scenes for moving pictures, <dir>/motion_scene.gltf,
// <dir>/moving_scene.gltf and <dir>/moving_lamps.gltf, each with its .bin.
//   make_motion_scene <dir>
//   make_motion_scene <dir> --crowd <count> [--still]
//                                  only crowd.*: so many turning things in rows that rise and
//                                  sink, or the same without animation; for measuring, not committed
// In metres; the camera of the tests stands at about (0, 1.2, 1.5) and looks
// along -Z. In motion_scene only the camera moves:
//   ground  12 x 12 at y = 0, a texture with detail at every scale
//   wall    10 x 2.5 at z = -6, hard-edged squares of 0.31 m
//   post    0.16 x 3 x 0.16 at (0.25, 1.5, -1.5), leaning by 6 degrees, plain
//           orange: what it uncovers when the camera passes shows every trail
//   rails   four bars 3 cm thick, slightly tilted: long flat edges, the
//           hardest ones to smooth
// In moving_scene things move, again and again in 4 seconds, in front of the
// same wall, on the same ground:
//   door    1.1 x 0.8 x 0.12 at (-1.7, 1.1, -2.6), turning once
//   lamp    0.25, glowing, fixed to the door's edge
//   slider  0.35, plain orange, from x = -0.2 to 1.8 and back, 1 m/s
//   grower  0.6 at (1.9, 1.2, -4), plain blue, up to 1.8 times as large
//   flipper 0.5 x 0.5 x 0.05 at (0.4, 2, -4): its width goes from 1 to -1 and
//           back, so for a moment it is nothing, and then its own mirror image
//   slat    0.12 x 0.7 x 0.02 at (0.8, 0.55, -1.6), and it stands still, in front
//           of the slider's way. Its material may have holes but has none, so its
//           outline is the same for rays and rasterizer
// In moving_lamps two lamps are the only light, for paths that choose lamps:
//   still   0.3 x 0.05 x 0.3 at (-0.8, 1.2, -2), warm
//   slider  the same, bluish, from x = 0 to 1.6 and back in 4 seconds
//   ball    radius 0.3 at (0.3, 0.3, -2.2), smooth metal, on a grey floor
#include "base/mesh.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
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

void clear_scene()
{
    g_bin.clear();
    g_views = g_accessors = g_meshes = "";
    g_view_count = g_accessor_count = g_mesh_count = 0;
}

// Starts a scene with what most have: the ground and the wall.
void begin_scene()
{
    clear_scene();
    MeshData ground = mesh_plane(12.0f, 1.0f);
    for (Vertex& v : ground.vertices) v.uv = {v.position.x / 1.5f, v.position.z / 1.5f};
    MeshData wall = box({10.0f, 2.5f, 0.1f});
    for (Vertex& v : wall.vertices) v.uv = {v.position.x / 0.62f, v.position.y / 0.62f};
    add_mesh(ground, 0);
    add_mesh(wall, 1);
}

std::string add_pictures()
{
    constexpr int kDetail = 256, kSquares = 64;
    const int detail = add_png(kDetail, detail_image(kDetail));
    std::vector<uint8_t> squares;
    for (int i = 0; i < kSquares * kSquares; ++i) {
        const bool light = ((i % kSquares) / (kSquares / 2) + (i / kSquares) / (kSquares / 2)) % 2 != 0;
        if (light) squares.insert(squares.end(), {220, 215, 200, 255});
        else squares.insert(squares.end(), {60, 95, 75, 255});
    }
    const int squares_view = add_png(kSquares, squares);
    return std::format("  \"images\": [{{\"bufferView\": {}, \"mimeType\": \"image/png\"}}, {{\"bufferView\": {}, \"mimeType\": \"image/png\"}}],\n",
                       detail, squares_view);
}

// What every scene ends with, after its nodes, materials and textures.
bool finish_scene(const std::filesystem::path& dir, const std::string& name, std::string json)
{
    json += "  \"meshes\": [" + g_meshes + "\n  ],\n  \"accessors\": [" + g_accessors + "\n  ],\n  \"bufferViews\": [" + g_views + "\n  ],\n";
    json += std::format("  \"buffers\": [{{\"uri\": \"{}.bin\", \"byteLength\": {}}}]\n}}\n", name, g_bin.size());
    return write(dir / (name + ".gltf"), json) && write(dir / (name + ".bin"), std::string(g_bin.begin(), g_bin.end()));
}

int add_floats(const std::vector<float>& values, int each)
{
    const size_t count = values.size() / static_cast<size_t>(each);
    std::string range;
    if (each == 1) range = std::format(", \"min\": [{}], \"max\": [{}]", values.front(), values.back());     // times must say so
    const char* types[] = {"", "SCALAR", "", "VEC3", "VEC4"};
    return add_accessor(add_view(values.data(), values.size() * 4), count, types[each], 5126, range);
}

bool write_moving_scene(const std::filesystem::path& dir)
{
    begin_scene();
    add_mesh(box({1.1f, 0.8f, 0.12f}), 1);
    add_mesh(box({0.25f, 0.25f, 0.25f}), 2);
    add_mesh(box({0.35f, 0.35f, 0.35f}), 3);
    add_mesh(box({0.6f, 0.6f, 0.6f}), 4);
    add_mesh(box({0.5f, 0.5f, 0.05f}), 1);
    add_mesh(box({0.12f, 0.7f, 0.02f}), 5);
    std::string json = R"({
  "asset": {"version": "2.0", "generator": "vkplay tools/make_motion_scene"},
  "scene": 0,
  "scenes": [{"nodes": [0, 1, 2, 4, 5, 6, 7]}],
  "nodes": [
    {"name": "ground", "mesh": 0},
    {"name": "wall", "mesh": 1, "translation": [0, 1.25, -6.05]},
    {"name": "door", "mesh": 2, "translation": [-1.7, 1.1, -2.6], "children": [3]},
    {"name": "lamp", "mesh": 3, "translation": [0.675, 0.2, 0]},
    {"name": "slider", "mesh": 4, "translation": [-0.2, 0.5, -2]},
    {"name": "grower", "mesh": 5, "translation": [1.9, 1.2, -4]},
    {"name": "flipper", "mesh": 6, "translation": [0.4, 2, -4]},
    {"name": "slat", "mesh": 7, "translation": [0.8, 0.55, -1.6]}
  ],
  "materials": [
    {"name": "ground", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "squares", "pbrMetallicRoughness": {"baseColorTexture": {"index": 1}, "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "lamp", "emissiveFactor": [1, 0.7, 0.3], "pbrMetallicRoughness": {"baseColorFactor": [0, 0, 0, 1], "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "slider", "pbrMetallicRoughness": {"baseColorFactor": [0.9, 0.35, 0.05, 1], "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "grower", "pbrMetallicRoughness": {"baseColorFactor": [0.05, 0.2, 0.8, 1], "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "slat", "alphaMode": "MASK", "pbrMetallicRoughness": {"baseColorFactor": [0.6, 0.6, 0.6, 1], "metallicFactor": 0, "roughnessFactor": 1}}
  ],
  "textures": [{"source": 0}, {"source": 1}],
)";
    json += add_pictures();
    const float half = 0.70710678f;
    const int seconds = add_floats({0, 1, 2, 3, 4}, 1), there_and_back = add_floats({0, 2, 4}, 1);
    const int turn = add_floats({0, 0, 0, 1, 0, half, 0, half, 0, 1, 0, 0, 0, half, 0, -half, 0, 0, 0, -1}, 4);
    const int slide = add_floats({-0.2f, 0.5f, -2, 1.8f, 0.5f, -2, -0.2f, 0.5f, -2}, 3);
    // A cubic spline: speed when arriving, value, speed when leaving. It rests at every key.
    const int grow = add_floats({0, 0, 0, 1, 1, 1, 0, 0, 0,  0, 0, 0, 1.8f, 1.8f, 1.8f, 0, 0, 0,  0, 0, 0, 1, 1, 1, 0, 0, 0}, 3);
    const int flip = add_floats({1, 1, 1, -1, 1, 1, 1, 1, 1}, 3);
    json += std::format(R"(  "animations": [{{
    "name": "all",
    "samplers": [
      {{"input": {}, "output": {}}},
      {{"input": {}, "output": {}}},
      {{"input": {}, "output": {}, "interpolation": "CUBICSPLINE"}},
      {{"input": {}, "output": {}}}
    ],
    "channels": [
      {{"sampler": 0, "target": {{"node": 2, "path": "rotation"}}}},
      {{"sampler": 1, "target": {{"node": 4, "path": "translation"}}}},
      {{"sampler": 2, "target": {{"node": 5, "path": "scale"}}}},
      {{"sampler": 3, "target": {{"node": 6, "path": "scale"}}}}
    ]
  }}],
)", seconds, turn, there_and_back, slide, there_and_back, grow, there_and_back, flip);
    return finish_scene(dir, "moving_scene", json);
}

// Two lamps, one of which moves. No textures, no sun: whatever is seen came
// from them.
bool write_moving_lamps(const std::filesystem::path& dir)
{
    clear_scene();
    add_mesh(mesh_plane(6.0f, 1.0f), 0);
    add_mesh(box({6.0f, 2.5f, 0.1f}), 0);
    add_mesh(mesh_sphere(0.3f, 32, 16), 1);
    add_mesh(box({0.3f, 0.05f, 0.3f}), 2);
    add_mesh(box({0.3f, 0.05f, 0.3f}), 3);
    std::string json = R"({
  "asset": {"version": "2.0", "generator": "vkplay tools/make_motion_scene"},
  "extensionsUsed": ["KHR_materials_emissive_strength"],
  "scene": 0,
  "scenes": [{"nodes": [0, 1, 2, 3, 4]}],
  "nodes": [
    {"name": "floor", "mesh": 0},
    {"name": "wall", "mesh": 1, "translation": [0, 1.25, -3.05]},
    {"name": "ball", "mesh": 2, "translation": [0.3, 0.3, -2.2]},
    {"name": "still lamp", "mesh": 3, "translation": [-0.8, 1.2, -2]},
    {"name": "sliding lamp", "mesh": 4, "translation": [0, 1.2, -2]}
  ],
  "materials": [
    {"name": "grey", "pbrMetallicRoughness": {"baseColorFactor": [0.6, 0.6, 0.6, 1], "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "metal", "pbrMetallicRoughness": {"baseColorFactor": [0.9, 0.85, 0.8, 1], "metallicFactor": 1, "roughnessFactor": 0.3}},
    {"name": "warm", "emissiveFactor": [1, 0.7, 0.4], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 6}},
     "pbrMetallicRoughness": {"baseColorFactor": [0, 0, 0, 1], "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "bluish", "emissiveFactor": [0.4, 0.7, 1], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 6}},
     "pbrMetallicRoughness": {"baseColorFactor": [0, 0, 0, 1], "metallicFactor": 0, "roughnessFactor": 1}}
  ],
)";
    const int seconds = add_floats({0, 2, 4}, 1), slide = add_floats({0, 1.2f, -2, 1.6f, 1.2f, -2, 0, 1.2f, -2}, 3);
    json += std::format(R"(  "animations": [{{
    "samplers": [{{"input": {}, "output": {}}}],
    "channels": [{{"sampler": 0, "target": {{"node": 4, "path": "translation"}}}}]
  }}],
)", seconds, slide);
    return finish_scene(dir, "moving_lamps", json);
}

// Boxes and balls in a square, 10 x 10. Each row is a node that rises and
// sinks; each thing in it turns by itself.
bool write_crowd(const std::filesystem::path& dir, int count, bool still)
{
    begin_scene();
    const int side = static_cast<int>(std::ceil(std::sqrt(static_cast<float>(count))));
    const float space = 10.0f / static_cast<float>(side), middle = static_cast<float>(side - 1) * 0.5f;
    add_mesh(box(glm::vec3(space * 0.5f)), 2);
    add_mesh(mesh_sphere(space * 0.3f, 24, 12), 3);

    // Node 0 is the ground, 1 to `side` are the rows, then come the things.
    std::string roots = "0", rows, things, channels;
    for (int row = 0; row < side; ++row) {
        std::string children;
        for (int i = row * side; i < std::min((row + 1) * side, count); ++i) {
            children += std::format("{}{}", children.empty() ? "" : ", ", 1 + side + i);
            things += std::format(",\n    {{\"mesh\": {}, \"translation\": [{}, 0, {}]}}", 2 + (i % side + row) % 2,
                                  (static_cast<float>(i % side) - middle) * space, (static_cast<float>(row) - middle) * space);
            channels += std::format("      {{\"sampler\": {}, \"target\": {{\"node\": {}, \"path\": \"rotation\"}}}},\n", i % 2, 1 + side + i);
        }
        roots += std::format(", {}", 1 + row);
        rows += std::format(",\n    {{\"name\": \"row\", \"translation\": [0, {}, 0]{}}}", space,      // their mean height
                            children.empty() ? "" : ", \"children\": [" + children + "]");
        channels += std::format("      {{\"sampler\": {}, \"target\": {{\"node\": {}, \"path\": \"translation\"}}}}{}\n", 2 + row % 3, 1 + row,
                                row + 1 < side ? "," : "");
    }
    std::string json = std::format(R"({{
  "asset": {{"version": "2.0", "generator": "vkplay tools/make_motion_scene"}},
  "scene": 0,
  "scenes": [{{"nodes": [{}]}}],
  "nodes": [
    {{"name": "ground", "mesh": 0}}{}{}
  ],
)", roots, rows, things);
    json += R"(  "materials": [
    {"name": "ground", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "wall", "pbrMetallicRoughness": {"baseColorTexture": {"index": 1}, "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "box", "pbrMetallicRoughness": {"baseColorFactor": [0.9, 0.35, 0.05, 1], "metallicFactor": 0, "roughnessFactor": 0.6}},
    {"name": "ball", "pbrMetallicRoughness": {"baseColorFactor": [0.05, 0.2, 0.8, 1], "metallicFactor": 0, "roughnessFactor": 0.3}}
  ],
  "textures": [{"source": 0}, {"source": 1}],
)" + add_pictures();
    if (still) return finish_scene(dir, "crowd", json);

    const float half = 0.70710678f, low = space * 0.5f, high = space * 1.5f, mean = space;
    const int seconds = add_floats({0, 1, 2, 3, 4}, 1);
    const int left = add_floats({0, 0, 0, 1, 0, half, 0, half, 0, 1, 0, 0, 0, half, 0, -half, 0, 0, 0, -1}, 4);
    const int right = add_floats({0, 0, 0, 1, half, 0, 0, half, 1, 0, 0, 0, half, 0, 0, -half, 0, 0, 0, -1}, 4);
    std::string samplers = std::format("{{\"input\": {0}, \"output\": {1}}}, {{\"input\": {0}, \"output\": {2}}}", seconds, left, right);
    for (const std::vector<float>& height : {std::vector<float>{0, low, 0, 0, mean, 0, 0, high, 0, 0, mean, 0, 0, low, 0},
                                             std::vector<float>{0, mean, 0, 0, high, 0, 0, mean, 0, 0, low, 0, 0, mean, 0},
                                             std::vector<float>{0, high, 0, 0, mean, 0, 0, low, 0, 0, mean, 0, 0, high, 0}}) {
        samplers += std::format(", {{\"input\": {}, \"output\": {}}}", seconds, add_floats(height, 3));
    }
    json += "  \"animations\": [{\n    \"samplers\": [" + samplers + "],\n    \"channels\": [\n" + channels + "    ]\n  }],\n";
    return finish_scene(dir, "crowd", json);
}

}   // namespace

int main(int argc, char** argv)
{
    const bool still = argc == 5 && std::strcmp(argv[4], "--still") == 0;
    const bool crowd = (argc == 4 || still) && std::strcmp(argv[2], "--crowd") == 0;
    const int count = crowd ? std::atoi(argv[3]) : 0;
    if (argc != 2 && (count < 1 || count > 100000)) {
        std::printf("usage: make_motion_scene <dir> [--crowd <count, up to 100000> [--still]]\n");
        return 2;
    }
    const std::filesystem::path dir = argv[1];
    if (crowd) return write_crowd(dir, count, still) ? 0 : 1;
    if (!write_moving_scene(dir) || !write_moving_lamps(dir)) return 1;

    begin_scene();
    add_mesh(box({0.16f, 3.0f, 0.16f}), 2);
    add_mesh(box({3.0f, 0.03f, 0.03f}), 3);

    const std::string images = add_pictures();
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
    json += images;
    return finish_scene(dir, "motion_scene", json) ? 0 : 1;
}
