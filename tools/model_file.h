// Writes a glTF file: materials, meshes, objects, one .bin beside it. For the
// programs that generate our scenes.
#pragma once

#include "mesh_builder.h"

#include <glm/gtc/quaternion.hpp>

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

// How one object turns: at each key of its animation a rotation, and how fast
// it changes there (per second). In between a cubic spline.
struct Turning {
    int node;
    std::vector<glm::quat> values, slopes;
};

struct ModelFile {
    // An object in both files, or, without `still`, a point that only the moving one has.
    struct Node {
        std::string still, moving;       // its members in the two files
        int above = -1;                  // in the moving one: what it hangs from
        glm::mat4 at = glm::mat4(1);
    };
    std::vector<Node> nodes;
    std::vector<uint8_t> bin;
    std::string views, accessors, meshes, materials, images, textures;
    int view_count = 0, accessor_count = 0, mesh_count = 0, node_count = 0, material_count = 0, image_count = 0;
    std::map<std::string, int> material_index, image_index;
    size_t triangles_stored = 0, triangles_shown = 0;
    std::vector<size_t> mesh_triangles;
    std::set<std::string> smooth_materials;

    void material(const Material& m);
    // Parts of the same material become one. Returns the mesh's number.
    int mesh(const std::string& name, const std::vector<Part>& parts);
    // `at` is its place in the world, also if it hangs from another node, `above`.
    void node(const std::string& name, int mesh_number, const glm::mat4& at = glm::mat4(1), int above = -1);
    // The same for something that an animation may turn; `at` must not stretch it. Returns its number.
    int node_that_moves(const std::string& name, int mesh_number, const glm::mat4& at, int above = -1);
    // Only a point to hang others from, which an animation may turn. The still file does not have it.
    int pivot(const std::string& name, const glm::mat4& at);
    // Starts again after the last of `times` (seconds). All animations play at once.
    void animation(const std::string& name, const std::vector<float>& times, const std::vector<Turning>& things);
    void object(const std::string& name, const std::vector<Part>& parts, const glm::mat4& at = glm::mat4(1));
    // <dir>/<name>.gltf and <name>.bin; `generator`: the program, for the file's header.
    // If anything moves, also <name>_moving.gltf, the same scene with the keys
    // in <name>_moving.bin. It shares all else with the first, which stands still.
    bool write(const std::filesystem::path& dir, const std::string& name, const std::string& generator) const;

private:
    std::vector<uint8_t> keys;          // what <name>_moving.bin holds
    std::string key_views, key_accessors, animations;
    int key_view_count = 0;             // each has one accessor
    int keys_accessor(const std::vector<float>& numbers, const char* type, size_t count, const std::string& extra = "");
    std::string json(const std::string& name, const std::string& generator, bool moving) const;
    glm::mat4 below(int above, const glm::mat4& at) const;   // a place in the world, seen from `above`
    int view(const void* data, size_t size, int stride = 0);
    int accessor(int v, size_t count, const char* type, int component, const std::string& extra = "");
    int texture(const char* name);
};
