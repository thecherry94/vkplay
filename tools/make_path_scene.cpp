// Writes the scene for the path tracer's tests: <dir>/path_scene.gltf + path_scene.bin.
//   make_path_scene <dir>
// A room, 4 m wide, 3 m high and 4 m deep, open towards +Z, where the camera
// stands. Bright walls keep light in for many bounces, so that mistakes that
// show only after some bounces show here.
//   left wall red, right wall green: their colour must travel to the rest
//   back wall with a glowing panel 1 m wide
//   a sphere of rough white metal and one of smooth red paint, radius 0.5, on the floor
// All walls have two sides. No textures.
#include "base/mesh.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <vector>

namespace {

std::vector<char> g_bin;
std::string g_views, g_accessors, g_meshes, g_nodes, g_materials;
int g_accessor_count = 0, g_mesh_count = 0;

int add(const void* data, size_t count, size_t size, const char* type, int component, const std::string& extra = "")
{
    const size_t offset = g_bin.size();
    g_bin.resize(offset + count * size);
    std::memcpy(g_bin.data() + offset, data, count * size);
    const char* comma = g_accessor_count ? "," : "";
    g_views += std::format("{}\n    {{\"buffer\": 0, \"byteOffset\": {}, \"byteLength\": {}}}", comma, offset, count * size);
    g_accessors += std::format("{}\n    {{\"bufferView\": {}, \"componentType\": {}, \"count\": {}, \"type\": \"{}\"{}}}", comma,
                               g_accessor_count, component, count, type, extra);
    return g_accessor_count++;
}

// One object with a material of its own.
void add_object(const char* name, const MeshData& mesh, glm::vec3 color, float metallic, float roughness, float glow = 0.0f)
{
    std::vector<glm::vec3> positions, normals;
    glm::vec3 lo(1e9f), hi(-1e9f);
    for (const Vertex& v : mesh.vertices) {
        positions.push_back(v.position);
        normals.push_back(v.normal);
        lo = glm::min(lo, v.position);
        hi = glm::max(hi, v.position);
    }
    const int p = add(positions.data(), positions.size(), 12, "VEC3", 5126,
                      std::format(", \"min\": [{}, {}, {}], \"max\": [{}, {}, {}]", lo.x, lo.y, lo.z, hi.x, hi.y, hi.z));
    const int n = add(normals.data(), normals.size(), 12, "VEC3", 5126);
    const int i = add(mesh.indices.data(), mesh.indices.size(), 4, "SCALAR", 5125);
    const char* comma = g_mesh_count ? "," : "";
    g_meshes += std::format("{}\n    {{\"primitives\": [{{\"attributes\": {{\"POSITION\": {}, \"NORMAL\": {}}}, \"indices\": {}, \"material\": {}}}]}}",
                            comma, p, n, i, g_mesh_count);
    g_nodes += std::format("{}\n    {{\"name\": \"{}\", \"mesh\": {}}}", comma, name, g_mesh_count);
    g_materials += std::format("{}\n    {{\"name\": \"{}\", \"doubleSided\": true, \"emissiveFactor\": [{}, {}, {}], \"pbrMetallicRoughness\": "
                               "{{\"baseColorFactor\": [{}, {}, {}, 1], \"metallicFactor\": {}, \"roughnessFactor\": {}}}}}",
                               comma, name, glow, glow, glow, color.r, color.g, color.b, metallic, roughness);
    ++g_mesh_count;
}

// A rectangle around `centre`, spanned by two half edges; its normal is
// their cross product.
MeshData rectangle(glm::vec3 centre, glm::vec3 a, glm::vec3 b)
{
    const glm::vec3 n = glm::normalize(glm::cross(a, b));
    return {{{centre - a - b, n, {}}, {centre + a - b, n, {}}, {centre + a + b, n, {}}, {centre - a + b, n, {}}}, {0, 1, 2, 0, 2, 3}};
}

MeshData sphere(glm::vec3 centre)
{
    MeshData mesh = mesh_sphere(0.5f, 48, 24);
    for (Vertex& v : mesh.vertices) v.position += centre;
    return mesh;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::printf("usage: make_path_scene <dir>\n");
        return 2;
    }
    const glm::vec3 x = {2, 0, 0}, y = {0, 1.5f, 0}, z = {0, 0, 2}, white(0.85f);
    add_object("floor", rectangle({0, 0, -2}, z, x), white, 0, 1);
    add_object("ceiling", rectangle({0, 3, -2}, x, z), white, 0, 1);
    add_object("back wall", rectangle({0, 1.5f, -4}, x, y), white, 0, 1);
    add_object("left wall", rectangle({-2, 1.5f, -2}, y, z), {0.8f, 0.1f, 0.1f}, 0, 1);
    add_object("right wall", rectangle({2, 1.5f, -2}, z, y), {0.1f, 0.7f, 0.1f}, 0, 1);
    add_object("glowing panel", rectangle({0, 2.2f, -3.99f}, x * 0.25f, y * 0.2f), glm::vec3(0), 0, 1, 1.0f);
    add_object("rough metal", sphere({-0.8f, 0.5f, -2.4f}), glm::vec3(0.95f), 1, 0.7f);
    add_object("smooth paint", sphere({0.8f, 0.5f, -1.6f}), {0.7f, 0.05f, 0.03f}, 0, 0.3f);

    std::string scene_nodes;
    for (int i = 0; i < g_mesh_count; ++i) scene_nodes += std::format("{}{}", i ? ", " : "", i);
    const std::string json = std::format(
        "{{\n  \"asset\": {{\"version\": \"2.0\", \"generator\": \"vkplay tools/make_path_scene\"}},\n  \"scene\": 0,\n"
        "  \"scenes\": [{{\"nodes\": [{}]}}],\n  \"nodes\": [{}\n  ],\n  \"meshes\": [{}\n  ],\n  \"materials\": [{}\n  ],\n"
        "  \"accessors\": [{}\n  ],\n  \"bufferViews\": [{}\n  ],\n  \"buffers\": [{{\"uri\": \"path_scene.bin\", \"byteLength\": {}}}]\n}}\n",
        scene_nodes, g_nodes, g_meshes, g_materials, g_accessors, g_views, g_bin.size());
    const std::filesystem::path dir = argv[1];
    std::ofstream text(dir / "path_scene.gltf", std::ios::binary), bin(dir / "path_scene.bin", std::ios::binary);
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
