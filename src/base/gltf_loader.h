// book-begin: loader-files
// How model_load (model_data.h) is divided up. For its own files only; whoever wants a model includes model_data.h.
//
//   gltf_guards.cpp      opens a file that nobody has reason to trust, and reads numbers out of it
//   gltf_materials.cpp   surfaces, and which pictures they need
//   gltf_pictures.cpp    makes textures of those pictures, on threads of its own while the others go on
//   gltf_geometry.cpp    triangles, and what a file leaves out of them
//   gltf_movement.cpp    keys, and what they move
//   gltf_objects.cpp     the tree of objects, which places the meshes in the world
//   gltf_skins.cpp       meshes that hang on joints
//   model_data.cpp       the order of all this
//
// Whoever returns words here says why the file cannot be loaded; no words: all is well. What can be shown with
// something left out is a warning instead.
// book-end: loader-files
#pragma once

#include "base/load_warnings.h"
#include "base/model_data.h"

#include <cgltf.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <vector>

// A small file can ask for any amount: by naming the same data again and again, or data that is not there.
constexpr float kMaxNumber = 1e9f;                 // larger coordinates leave no precision for anything
constexpr size_t kMaxVertices = 1u << 25;          // 33 million, 1.6 GB
constexpr size_t kMaxInstances = 1u << 20;

// What everybody here works on: the file, and the model it becomes.
struct GltfReading {
    std::filesystem::path path;
    ModelData& out;
    LoadWarnings warnings;
    std::vector<uint8_t> bytes;                                                    // the file; `data` points into it
    std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data{nullptr, cgltf_free};
};

// ---- gltf_guards.cpp -------------------------------------------------------------------

// Fills in `bytes` and `data`. Afterwards every range lies inside its data, every number of something leads to
// something, and the tree of objects is one that can be followed.
std::string gltf_open(GltfReading& in);

// All numbers of an accessor, whatever they are stored as. Without an accessor there are none, which is fine.
// `thing`: what they are, for the words.
std::string gltf_numbers(const cgltf_accessor* accessor, cgltf_type type, std::vector<float>& numbers, std::string_view thing);

// glTF has no words for what rain and wind do to things, so our own files use "extras", which anybody may fill with
// anything. The name comes with its quotes: "\"porosity\"".
float gltf_extra(const char* extras, const char* quoted_name, float otherwise);
// The same for a list of numbers, up to whatever is none, and at most as many as `out` has room for. Returns how many.
size_t gltf_extra_list(const char* extras, const char* quoted_name, std::span<float> out);

// ---- gltf_pictures.cpp -----------------------------------------------------------------

// First materials ask for textures, then threads make them of the pictures in the file.
class GltfPictures {
public:
    GltfPictures(const std::filesystem::path& gltf_file, const PictureSettings& settings, ModelData& out);
    ~GltfPictures();      // whatever has not been begun by now is left

    // The number of a texture in ModelData::textures, -1 without a picture.
    int texture(const cgltf_texture_view& view, bool srgb, TextureUse use);

    void begin();         // when all textures are known, and what they are used for
    bool end();           // helps, and waits. False: one is missing or damaged, and the log has said which
    size_t made_anew() const { return baked_new; }      // not taken from the cache

private:
    struct Picture {
        const cgltf_image* image = nullptr;
        std::vector<int> textures;                    // made of it
    };
    size_t pieces() const { return settings.bake ? out.textures.size() : pictures.size(); }
    void work();
    bool unpack(const Picture& picture);
    bool bake(size_t number, uint32_t cores);

    std::filesystem::path file;
    PictureSettings settings;
    ModelData& out;

    std::vector<Picture> pictures;
    std::vector<const cgltf_image*> image_of;         // of each texture
    std::map<std::tuple<const cgltf_image*, bool, int, int, bool>, int> texture_index;      // image, srgb, wrap u, wrap v, nearest
    std::map<const cgltf_image*, size_t> picture_index;
    std::map<std::string_view, const cgltf_image*> image_files;       // the first image that names a file

    std::atomic<size_t> next = 0;                     // piece of work: a texture to bake, or a picture to unpack
    std::atomic<bool> all_well = true;
    std::atomic<size_t> baked_new = 0;
    std::atomic<uint64_t> uncompressed_bytes = 0;
    std::mutex uncompressed_mutex;                    // guards out.uncompressed
    std::vector<std::jthread> threads;                // last, so that they end before what they use
};

// ---- gltf_materials.cpp ----------------------------------------------------------------

// Which texture coordinates a texture uses, and how it moves them
// (KHR_texture_transform). Our vertices carry one pair of coordinates, so
// one mapping per material is applied to them while loading.
struct UvMapping {
    int set = 0;
    glm::mat3x2 transform = glm::mat3x2(1.0f);
    bool operator==(const UvMapping&) const = default;
};

// What triangles need to know of their material, apart from what the renderer sees.
struct MaterialUse {
    UvMapping uv;
    bool textured = false;
    bool unlit = false;
};

// uses: of each material in the file, then of the default one.
std::string gltf_materials(GltfReading& in, GltfPictures& pictures, std::vector<MaterialUse>& uses);

// ---- gltf_geometry.cpp -----------------------------------------------------------------

constexpr uint32_t kNoMesh = UINT32_MAX;
struct GltfMeshes {
    // A mesh of the file becomes up to three of ours, which any object with it places together: what is
    // neither pane nor clear body, the panes, the clear bodies.
    std::vector<std::array<uint32_t, 3>> numbers;
    std::vector<SkinWeights> weights;                 // of each vertex in the model, if any mesh hangs on joints
};
std::string gltf_meshes(GltfReading& in, const std::vector<MaterialUse>& uses, GltfMeshes& meshes);

// ---- The nodes of the file: what moves, stands somewhere, or hangs on something ------------------

// What becomes of each of them. Every vector is filled by the function behind it, in this order.
struct GltfNodes {
    std::vector<bool> is_joint;                       // gltf_joints: something hangs on it
    std::vector<uint32_t> pose_of;                    // gltf_animations: its number in AnimationData::rest, kNoNode if no key moves it
    std::vector<uint32_t> moving_of;                  // gltf_objects: its number in AnimationData::nodes, kNoNode for what can never move
};
std::string gltf_joints(const cgltf_data& data, GltfNodes& nodes);
void gltf_animations(GltfReading& in, uint32_t wanted, GltfNodes& nodes);      // wanted: as model_load has it
std::string gltf_objects(GltfReading& in, const GltfMeshes& meshes, GltfNodes& nodes);
std::string gltf_skins(GltfReading& in, const GltfMeshes& meshes, const GltfNodes& nodes);

// Two more of gltf_movement.cpp, when all objects are there.
void gltf_keep_what_shows(ModelData& data);
void gltf_find_travellers(ModelData& data);
