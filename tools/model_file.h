// Writes a glTF file: materials, meshes, objects, one .bin beside it. For the
// programs that generate our scenes.
#pragma once

#include "mesh_builder.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

struct Material {
    const char* name;
    glm::vec3 color = glm::vec3(1);
    float roughness = 1, metallic = 0;
    const char *base = nullptr, *normal = nullptr, *orm = nullptr;
    float normal_scale = 1;
    glm::vec3 emissive = glm::vec3(0);  // factor times strength
    const char* light = nullptr;        // emissive picture
    bool both_sides = false, holes = false;
};

struct Part {
    std::string material;
    MeshData mesh;
};

struct ModelFile {
    std::vector<uint8_t> bin;
    std::string views, accessors, meshes, nodes, materials, images, textures;
    int view_count = 0, accessor_count = 0, mesh_count = 0, node_count = 0, material_count = 0, image_count = 0;
    std::map<std::string, int> material_index, image_index;
    size_t triangles_stored = 0, triangles_shown = 0;
    std::vector<size_t> mesh_triangles;
    std::set<std::string> smooth_materials;

    void material(const Material& m);
    // Parts of the same material become one. Returns the mesh's number.
    int mesh(const std::string& name, const std::vector<Part>& parts);
    void node(const std::string& name, int mesh_number, const glm::mat4& at = glm::mat4(1));
    void object(const std::string& name, const std::vector<Part>& parts, const glm::mat4& at = glm::mat4(1));
    // <dir>/<name>.gltf and <name>.bin; `generator`: the program, for the file's header.
    bool write(const std::filesystem::path& dir, const std::string& name, const std::string& generator) const;

private:
    int view(const void* data, size_t size, int stride = 0);
    int accessor(int v, size_t count, const char* type, int component, const std::string& extra = "");
    int texture(const char* name);
};
