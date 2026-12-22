// Writes the test scenes for moving pictures, <dir>/motion_scene.gltf,
// <dir>/moving_scene.gltf, <dir>/moving_lamps.gltf, <dir>/skin_scene.gltf and
// <dir>/skin_scene_posed.gltf, each with its .bin.
//   make_motion_scene <dir>
//   make_motion_scene <dir> --crowd <count> [--still]
//                                  only crowd.*: so many turning things in rows that rise and
//                                  sink, or the same without animation; for measuring, not committed
//   make_motion_scene <dir> --figures <count> [--still]
//                                  only figures.*: so many columns of 4900 triangles, about what a
//                                  simple figure has, each bent by joints of its own, or none bent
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
//           of the slider's way and, seen from the left, of the grower. Its material may have holes but has none, so its
//           outline is the same for rays and rasterizer
// In moving_lamps two lamps are the only light, for paths that choose lamps:
//   still   0.3 x 0.05 x 0.3 at (-0.8, 1.2, -2), warm
//   slider  the same, bluish, from x = 0 to 1.6 and back in 4 seconds
//   ball    radius 0.3 at (0.3, 0.3, -2.2), smooth metal, on a grey floor
// In skin_scene meshes are bent by joints, again and again in 4 seconds, in
// front of the same wall. Columns are 1.6 m high and 0.2 m in radius, with one
// joint at the foot and one half way up:
//   bender  plain orange, at x = -1.1: bends by 60 degrees to either side
//   mirror  the same with squares, at x = 0.2; its foot has a scale of -1
//   twister plain blue, at x = 1.5: its foot is stretched by 1.4, 1 and 0.6, and
//           its upper half turns about itself by 90 degrees
//   flag    1.2 x 0.8 m with holes, on three joints in a row, above the mirror
// skin_scene_posed is what that looks like after kPosedAt seconds, worked out
// here with double precision and without any joints: the exact answer.
#include "base/mesh.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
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

void add_mesh(const MeshData& mesh, int material, const std::string& more = "")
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
    g_meshes += std::format("{}\n    {{\"primitives\": [{{\"attributes\": {{\"POSITION\": {}, \"NORMAL\": {}, \"TEXCOORD_0\": {}{}}}, "
                            "\"indices\": {}, \"material\": {}}}]}}",
                            g_mesh_count++ ? "," : "", p, n, t, more, i, material);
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

// ---- Skins ------------------------------------------------------------------------

constexpr double kPosedAt = 1.3;

// A joint: where it is when nothing is bent, below its parent, and what the
// keys at 0, 1, 2, 3 and 4 seconds turn it by, in degrees about an axis.
struct Joint {
    int parent = -1;
    glm::dvec3 place = {}, scale = glm::dvec3(1), axis = {0, 0, 1};
    std::array<double, 5> degrees = {};
};
struct SkinMesh {
    MeshData mesh;
    std::vector<glm::dvec4> weights;       // of joints 0 to 3
};

glm::dmat4 joint_place(const std::vector<Joint>& joints, int number, double seconds, bool at_rest)
{
    const Joint& j = joints[static_cast<size_t>(number)];
    glm::dmat4 local = glm::translate(glm::dmat4(1), j.place);
    if (!at_rest) {
        const size_t key = std::min(static_cast<size_t>(seconds), size_t{3});
        const double angle = glm::mix(j.degrees[key], j.degrees[key + 1], seconds - static_cast<double>(key));
        local = glm::scale(glm::rotate(local, glm::radians(angle), j.axis), j.scale);
    }
    return j.parent < 0 ? local : joint_place(joints, j.parent, seconds, at_rest) * local;
}

// The mesh is made around joints that are neither turned nor scaled, with the
// first one at the origin.
MeshData posed(const SkinMesh& skin, const std::vector<Joint>& joints, double seconds)
{
    std::vector<glm::dmat4> matrices;
    const glm::dmat4 to_origin = glm::translate(glm::dmat4(1), -joints[0].place);
    for (int i = 0; i < static_cast<int>(joints.size()); ++i) {
        matrices.push_back(joint_place(joints, i, seconds, false) * glm::inverse(to_origin * joint_place(joints, i, 0, true)));
    }
    MeshData out = skin.mesh;
    double side = glm::determinant(glm::dmat3(matrices[0])) < 0 ? -1 : 1;
    for (size_t v = 0; v < out.vertices.size(); ++v) {
        glm::dmat4 m(0);
        for (int i = 0; i < static_cast<int>(joints.size()); ++i) m += skin.weights[v][i] * matrices[static_cast<size_t>(i)];
        out.vertices[v].position = m * glm::dvec4(skin.mesh.vertices[v].position, 1);
        out.vertices[v].normal = glm::normalize(glm::transpose(glm::inverse(glm::dmat3(m))) * glm::dvec3(skin.mesh.vertices[v].normal));
    }
    if (side < 0) {
        for (size_t i = 0; i < out.indices.size(); i += 3) std::swap(out.indices[i + 1], out.indices[i + 2]);
    }
    return out;
}

// A sheet of `across` x `up` cells; `at` gives each point its vertex and weights.
template <typename At>
void add_sheet(SkinMesh& out, int across, int up, const At& at)
{
    const uint32_t first = static_cast<uint32_t>(out.mesh.vertices.size()), row = static_cast<uint32_t>(across) + 1;
    for (int y = 0; y <= up; ++y) {
        for (int x = 0; x <= across; ++x) at(static_cast<double>(x) / across, static_cast<double>(y) / up);
    }
    for (uint32_t y = 0; y < static_cast<uint32_t>(up); ++y) {
        for (uint32_t x = 0; x < static_cast<uint32_t>(across); ++x) {
            const uint32_t a = first + y * row + x;
            for (const uint32_t i : {a, a + 1, a + row + 1, a, a + row + 1, a + row}) out.mesh.indices.push_back(i);
        }
    }
}

SkinMesh column(int around = 24, int up = 32)
{
    constexpr double kHeight = 1.6, kRadius = 0.2, kPi = 3.14159265358979;
    SkinMesh out;
    // Hangs on the foot up to 0.6 m, on the upper joint from 1 m on, in between on both.
    const auto weights = [](double y) {
        const double upper = glm::clamp((y - 0.6) / 0.4, 0.0, 1.0);
        return glm::dvec4(1 - upper, upper, 0, 0);
    };
    add_sheet(out, around, up, [&](double u, double v) {
        const double angle = 2 * kPi * u;        // seen from outside, u grows to the right
        const glm::dvec3 n(std::cos(angle), 0, -std::sin(angle));
        out.mesh.vertices.push_back({.position = glm::dvec3(n.x * kRadius, v * kHeight, n.z * kRadius), .normal = n, .uv = {u * 2, (1 - v) * 2.6}});
        out.weights.push_back(weights(v * kHeight));
    });
    add_sheet(out, around, 1, [&](double u, double v) {  // the lid
        const double angle = 2 * kPi * u, r = kRadius * (1 - v);
        out.mesh.vertices.push_back({.position = glm::dvec3(std::cos(angle) * r, kHeight, -std::sin(angle) * r), .normal = {0, 1, 0}, .uv = {u * 2, v * 0.3}});
        out.weights.push_back(weights(kHeight));
    });
    return out;
}

SkinMesh flag()
{
    SkinMesh out;
    add_sheet(out, 24, 16, [&](double u, double v) {
        out.mesh.vertices.push_back({.position = glm::dvec3(u * 1.2, v * 0.8 - 0.4, 0), .normal = {0, 0, 1}, .uv = {u * 3, (1 - v) * 2}});
        const double at = std::min(u * 3, 2.0);         // joints at 0, 0.4 and 0.8 m
        glm::dvec4 w(0);
        const int left = std::min(static_cast<int>(at), 1);
        w[left] = 1 - (at - left);
        w[left + 1] = at - left;
        out.weights.push_back(w);
    });
    return out;
}

bool write_skin_scenes(const std::filesystem::path& dir)
{
    struct Thing {
        const char* name;
        SkinMesh mesh;
        int material;
        std::vector<Joint> joints;
    };
    const std::array<double, 5> bends = {0, 60, 0, -60, 0}, turns = {0, 90, 0, -90, 0}, waves = {25, -20, -25, 20, 25}, later = {-10, 30, 10, -30, -10};
    const std::vector<Thing> things = {
        {"bender", column(), 2, {{-1, {-1.1, 0, -3}}, {0, {0, 0.8, 0}, glm::dvec3(1), {0, 0, 1}, bends}}},
        {"mirror", column(), 1, {{-1, {0.2, 0, -3}, {-1, 1, 1}}, {0, {0, 0.8, 0}, glm::dvec3(1), {0, 0, 1}, bends}}},
        {"twister", column(), 3, {{-1, {1.5, 0, -3}, {1.4, 1, 0.6}}, {0, {0, 0.8, 0}, glm::dvec3(1), {0, 1, 0}, turns}}},
        {"flag", flag(), 4, {{-1, {-0.4, 2.1, -3.6}, glm::dvec3(1), {0, 1, 0}, waves}, {0, {0.4, 0, 0}, glm::dvec3(1), {0, 1, 0}, later}, {1, {0.4, 0, 0}, glm::dvec3(1), {0, 1, 0}, waves}}},
    };
    // Round holes in a green sheet.
    constexpr int kHoles = 64;
    std::vector<uint8_t> holes;
    for (int y = 0; y < kHoles; ++y) {
        for (int x = 0; x < kHoles; ++x) {
            const double r = std::hypot(x + 0.5 - kHoles / 2, y + 0.5 - kHoles / 2) / kHoles;
            holes.insert(holes.end(), {90, 150, 70, static_cast<uint8_t>(r < 0.3 ? 0 : 255)});
        }
    }
    const std::string materials = R"(  "materials": [
    {"name": "ground", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "squares", "pbrMetallicRoughness": {"baseColorTexture": {"index": 1}, "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "bender", "pbrMetallicRoughness": {"baseColorFactor": [0.9, 0.35, 0.05, 1], "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "twister", "pbrMetallicRoughness": {"baseColorFactor": [0.05, 0.2, 0.8, 1], "metallicFactor": 0, "roughnessFactor": 0.4}},
    {"name": "flag", "alphaMode": "MASK", "doubleSided": true, "pbrMetallicRoughness": {"baseColorTexture": {"index": 2}, "metallicFactor": 0, "roughnessFactor": 1}}
  ],
  "textures": [{"source": 0}, {"source": 1}, {"source": 2}],
)";
    for (const bool with_skins : {true, false}) {
        begin_scene();
        std::string nodes = "    {\"name\": \"ground\", \"mesh\": 0},\n    {\"name\": \"wall\", \"mesh\": 1, \"translation\": [0, 1.25, -6.05]}";
        std::string roots = "0, 1", skins, samplers, channels;
        int node = 2, keys = 0;
        const int seconds = with_skins ? add_floats({0, 1, 2, 3, 4}, 1) : 0;
        for (const Thing& thing : things) {
            if (!with_skins) {
                add_mesh(posed(thing.mesh, thing.joints, kPosedAt), thing.material);
                nodes += std::format(",\n    {{\"name\": \"{}\", \"mesh\": {}}}", thing.name, g_mesh_count - 1);
                roots += std::format(", {}", node++);
                continue;
            }
            std::vector<uint8_t> numbers;
            std::vector<float> weights, matrices;
            for (const glm::dvec4& w : thing.mesh.weights) {
                for (int i = 0; i < 4; ++i) {
                    numbers.push_back(static_cast<uint8_t>(w[i] > 0 ? i : 0));
                    weights.push_back(static_cast<float>(w[i]));
                }
            }
            const int j = add_accessor(add_view(numbers.data(), numbers.size()), numbers.size() / 4, "VEC4", 5121);
            add_mesh(thing.mesh.mesh, thing.material, std::format(", \"JOINTS_0\": {}, \"WEIGHTS_0\": {}", j, add_floats(weights, 4)));
            const int count = static_cast<int>(thing.joints.size()), first = node + 1;
            const glm::dmat4 to_origin = glm::translate(glm::dmat4(1), -thing.joints[0].place);
            // The place of a node with a skin does not count; this one says so loudly.
            nodes += std::format(",\n    {{\"name\": \"{0}\", \"mesh\": {1}, \"skin\": {2}, \"translation\": [9, 9, 9]}}", thing.name, g_mesh_count - 1, (&thing - things.data()));
            std::string joints;
            for (int i = 0; i < count; ++i) {
                const Joint& joint = thing.joints[static_cast<size_t>(i)];
                const glm::mat4 inverse(glm::inverse(to_origin * joint_place(thing.joints, i, 0, true)));
                matrices.insert(matrices.end(), &inverse[0][0], &inverse[0][0] + 16);
                nodes += std::format(",\n    {{\"name\": \"{} {}\", \"translation\": [{}, {}, {}], \"scale\": [{}, {}, {}]{}}}", thing.name, i, joint.place.x, joint.place.y,
                                     joint.place.z, joint.scale.x, joint.scale.y, joint.scale.z, i + 1 < count ? std::format(", \"children\": [{}]", first + i + 1) : "");
                joints += std::format("{}{}", i ? ", " : "", first + i);
                if (joint.degrees == std::array<double, 5>{}) continue;
                std::vector<float> turned;
                for (const double degrees : joint.degrees) {
                    const glm::dvec3 xyz = joint.axis * std::sin(glm::radians(degrees) / 2);
                    for (const double v : {xyz.x, xyz.y, xyz.z, std::cos(glm::radians(degrees) / 2)}) turned.push_back(static_cast<float>(v));
                }
                samplers += std::format("{}\n      {{\"input\": {}, \"output\": {}}}", keys ? "," : "", seconds, add_floats(turned, 4));
                channels += std::format("{}\n      {{\"sampler\": {}, \"target\": {{\"node\": {}, \"path\": \"rotation\"}}}}", keys ? "," : "", keys, first + i);
                ++keys;
            }
            skins += std::format("{}\n    {{\"joints\": [{}], \"inverseBindMatrices\": {}}}", skins.empty() ? "" : ",", joints,
                                 add_accessor(add_view(matrices.data(), matrices.size() * 4), matrices.size() / 16, "MAT4", 5126));
            roots += std::format(", {}, {}", node, first);
            node = first + count;
        }
        std::string json = "{\n  \"asset\": {\"version\": \"2.0\", \"generator\": \"vkplay tools/make_motion_scene\"},\n  \"scene\": 0,\n";
        json += "  \"scenes\": [{\"nodes\": [" + roots + "]}],\n  \"nodes\": [\n" + nodes + "\n  ],\n" + materials;
        std::string pictures = add_pictures();
        pictures.insert(pictures.rfind("]"), std::format(", {{\"bufferView\": {}, \"mimeType\": \"image/png\"}}", add_png(kHoles, holes)));
        json += pictures;
        if (with_skins) {
            json += "  \"skins\": [" + skins + "\n  ],\n  \"animations\": [{\n    \"name\": \"bend\",\n    \"samplers\": [" + samplers + "\n    ],\n    \"channels\": [" +
                    channels + "\n    ]\n  }],\n";
        }
        if (!finish_scene(dir, with_skins ? "skin_scene" : "skin_scene_posed", json)) return false;
    }
    return true;
}

// A crowd of columns in a square, 10 x 10. One mesh, but each has a skin, joints
// and so vertices of its own.
bool write_figures(const std::filesystem::path& dir, int count, bool still)
{
    begin_scene();
    const SkinMesh figure = column(48, 50);
    std::vector<uint8_t> numbers;
    std::vector<float> weights;
    for (const glm::dvec4& w : figure.weights) {
        numbers.insert(numbers.end(), {0, 1, 0, 0});
        weights.insert(weights.end(), {static_cast<float>(w.x), static_cast<float>(w.y), 0, 0});
    }
    const int j = add_accessor(add_view(numbers.data(), numbers.size()), numbers.size() / 4, "VEC4", 5121);
    add_mesh(figure.mesh, 2, std::format(", \"JOINTS_0\": {}, \"WEIGHTS_0\": {}", j, add_floats(weights, 4)));
    std::vector<float> matrices = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, -0.8f, 0, 1};
    const int inverse = add_accessor(add_view(matrices.data(), matrices.size() * 4), 2, "MAT4", 5126);

    const int side = static_cast<int>(std::ceil(std::sqrt(static_cast<float>(count))));
    const double space = 10.0 / side;
    std::string roots = "0", nodes = "    {\"name\": \"ground\", \"mesh\": 0}", skins, samplers, channels;
    for (int i = 0; i < count; ++i) {
        const int node = 1 + 3 * i;
        nodes += std::format(",\n    {{\"mesh\": 2, \"skin\": {}}}, {{\"translation\": [{}, 0, {}], \"children\": [{}]}}, {{\"translation\": [0, 0.8, 0]}}", i,
                             (i % side + 0.5) * space - 5, (i / side + 0.5) * space - 5, node + 2);
        roots += std::format(", {}, {}", node, node + 1);
        skins += std::format("{}\n    {{\"joints\": [{}, {}], \"inverseBindMatrices\": {}}}", i ? "," : "", node + 1, node + 2, inverse);
        channels += std::format("{}\n      {{\"sampler\": {}, \"target\": {{\"node\": {}, \"path\": \"rotation\"}}}}", i ? "," : "", i % 4, node + 2);
    }
    std::string json = "{\n  \"asset\": {\"version\": \"2.0\", \"generator\": \"vkplay tools/make_motion_scene\"},\n  \"scene\": 0,\n";
    json += "  \"scenes\": [{\"nodes\": [" + roots + "]}],\n  \"nodes\": [\n" + nodes + "\n  ],\n  \"skins\": [" + skins + "\n  ],\n";
    json += R"(  "materials": [
    {"name": "ground", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "wall", "pbrMetallicRoughness": {"baseColorTexture": {"index": 1}, "metallicFactor": 0, "roughnessFactor": 1}},
    {"name": "figure", "pbrMetallicRoughness": {"baseColorFactor": [0.9, 0.35, 0.05, 1], "metallicFactor": 0, "roughnessFactor": 0.6}}
  ],
  "textures": [{"source": 0}, {"source": 1}],
)" + add_pictures();
    if (!still) {
        const int seconds = add_floats({0, 1, 2, 3, 4}, 1);
        for (int k = 0; k < 4; ++k) {          // the same swing, begun at another moment or towards another side
            std::vector<float> turned;
            for (int key = 0; key < 5; ++key) {
                constexpr double kBends[4] = {0, 60, 0, -60};
                const double half = glm::radians(kBends[(key + k) % 4]) / 2;
                turned.insert(turned.end(), {k % 2 ? static_cast<float>(std::sin(half)) : 0.0f, 0, k % 2 ? 0.0f : static_cast<float>(std::sin(half)), static_cast<float>(std::cos(half))});
            }
            samplers += std::format("{}{{\"input\": {}, \"output\": {}}}", k ? ", " : "", seconds, add_floats(turned, 4));
        }
        json += "  \"animations\": [{\n    \"samplers\": [" + samplers + "],\n    \"channels\": [" + channels + "\n    ]\n  }],\n";
    }
    return finish_scene(dir, "figures", json);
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
    const bool figures = (argc == 4 || still) && std::strcmp(argv[2], "--figures") == 0;
    const int count = crowd || figures ? std::atoi(argv[3]) : 0;
    if (argc != 2 && (count < 1 || count > 100000)) {
        std::printf("usage: make_motion_scene <dir> [--crowd|--figures <count, up to 100000> [--still]]\n");
        return 2;
    }
    const std::filesystem::path dir = argv[1];
    if (crowd) return write_crowd(dir, count, still) ? 0 : 1;
    if (figures) return write_figures(dir, count, still) ? 0 : 1;
    if (!write_moving_scene(dir) || !write_moving_lamps(dir) || !write_skin_scenes(dir)) return 1;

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
