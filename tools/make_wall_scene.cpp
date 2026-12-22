// Writes the scene that shows whether light leaks through thin walls:
// <dir>/wall_scene.gltf + wall_scene.bin.
//   make_wall_scene <dir>
// Two rooms side by side, each 3 m wide, 2.5 m high and 4 m deep, open towards
// +Z, where the camera stands. Between them a wall 10 cm thick; floor, ceiling
// and back wall go through behind it in one piece. In the left room a panel
// glows under the ceiling, in the right one there is nothing. Without sun and
// sky no light can get there: whatever is seen in it has come through the wall.
#include "base/mesh.h"

#include <algorithm>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <vector>

namespace {

std::vector<char> g_bin;
std::string g_views, g_accessors, g_meshes, g_nodes, g_materials, g_children;
int g_objects = 0;

void add_accessor(const void* data, size_t count, size_t size, const char* type, int component, const std::string& extra = "")
{
    const size_t offset = g_bin.size();
    g_bin.resize(offset + count * size);
    std::memcpy(g_bin.data() + offset, data, count * size);
    const char* comma = offset ? "," : "";
    const auto number = std::count(g_views.begin(), g_views.end(), '{');
    g_views += std::format("{}\n    {{\"buffer\": 0, \"byteOffset\": {}, \"byteLength\": {}}}", comma, offset, count * size);
    g_accessors += std::format("{}\n    {{\"bufferView\": {}, \"componentType\": {}, \"count\": {}, \"type\": \"{}\"{}}}", comma, number, component,
                               count, type, extra);
}

// A box from `lo` to `hi` in one colour, visible from both sides.
void add_box(const char* name, glm::vec3 lo, glm::vec3 hi, glm::vec3 color, float glow = 0.0f)
{
    const MeshData mesh = mesh_cube(1.0f);
    std::vector<glm::vec3> positions, normals;
    for (const Vertex& v : mesh.vertices) {
        positions.push_back(lo + (v.position + 0.5f) * (hi - lo));
        normals.push_back(v.normal);
    }
    add_accessor(positions.data(), positions.size(), 12, "VEC3", 5126,
                 std::format(", \"min\": [{}, {}, {}], \"max\": [{}, {}, {}]", lo.x, lo.y, lo.z, hi.x, hi.y, hi.z));
    add_accessor(normals.data(), normals.size(), 12, "VEC3", 5126);
    add_accessor(mesh.indices.data(), mesh.indices.size(), 4, "SCALAR", 5125);
    const char* comma = g_objects ? "," : "";
    const int first = 3 * g_objects;
    g_meshes += std::format("{}\n    {{\"primitives\": [{{\"attributes\": {{\"POSITION\": {}, \"NORMAL\": {}}}, \"indices\": {}, \"material\": {}}}]}}",
                            comma, first, first + 1, first + 2, g_objects);
    g_nodes += std::format("{}\n    {{\"name\": \"{}\", \"mesh\": {}}}", comma, name, g_objects);
    g_materials += std::format("{}\n    {{\"name\": \"{}\", \"doubleSided\": true, \"emissiveFactor\": [{}, {}, {}], \"pbrMetallicRoughness\": "
                               "{{\"baseColorFactor\": [{}, {}, {}, 1], \"metallicFactor\": 0, \"roughnessFactor\": 1}}}}",
                               comma, name, glow, glow, glow, color.r, color.g, color.b);
    g_children += std::format("{}{}", g_objects ? ", " : "", g_objects);
    ++g_objects;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::printf("usage: make_wall_scene <dir>\n");
        return 2;
    }
    const glm::vec3 white(0.8f);
    add_box("floor", {-3.15f, -0.1f, -4.1f}, {3.15f, 0, 0}, white);
    add_box("ceiling", {-3.15f, 2.5f, -4.1f}, {3.15f, 2.6f, 0}, white);
    add_box("back wall", {-3.15f, 0, -4.1f}, {3.15f, 2.5f, -4}, white);
    add_box("left wall", {-3.15f, 0, -4}, {-3.05f, 2.5f, 0}, white);
    add_box("right wall", {3.05f, 0, -4}, {3.15f, 2.5f, 0}, white);
    add_box("thin wall", {-0.05f, 0, -4}, {0.05f, 2.5f, 0}, white);
    add_box("glowing panel", {-2.3f, 2.4f, -2.8f}, {-0.8f, 2.45f, -1.3f}, glm::vec3(0), 1);

    const std::string json = std::format(
        "{{\n  \"asset\": {{\"version\": \"2.0\", \"generator\": \"vkplay tools/make_wall_scene\"}},\n  \"scene\": 0,\n"
        "  \"scenes\": [{{\"nodes\": [{}]}}],\n  \"nodes\": [{}\n  ],\n  \"meshes\": [{}\n  ],\n  \"materials\": [{}\n  ],\n"
        "  \"accessors\": [{}\n  ],\n  \"bufferViews\": [{}\n  ],\n  \"buffers\": [{{\"uri\": \"wall_scene.bin\", \"byteLength\": {}}}]\n}}\n",
        g_children, g_nodes, g_meshes, g_materials, g_accessors, g_views, g_bin.size());
    const std::filesystem::path dir = argv[1];
    std::ofstream text(dir / "wall_scene.gltf", std::ios::binary), bin(dir / "wall_scene.bin", std::ios::binary);
    text << json;
    bin.write(g_bin.data(), static_cast<std::streamsize>(g_bin.size()));
    text.close();
    bin.close();
    if (!text || !bin) {
        std::printf("cannot write to %s\n", argv[1]);
        return 1;
    }
    return 0;
}
