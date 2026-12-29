// A loaded scene on the GPU: a few large buffers that shaders read through
// their addresses, and the textures in the texture table.
#pragma once

#include "base/buffer.h"
#include "base/image.h"
#include "base/model_data.h"
#include "base/sway.h"
#include "base/texture_table.h"
#include "base/vertex_pack.h"

#include <string>
#include <vector>

// book-begin: gpu-structs
// Must match StoredMaterial in shaders/scene_data.slang: 11 floats,
// the textures' numbers in 16 bits each (0 = none), and one of 32. The floats
// are whole ones: as halves they made pictures up to 0.06 % wrong.
constexpr float kCoarsestGrain = 0.0255f;    // metres
constexpr uint8_t kSheltered = 255;          // instead of the size of stones: rain never gets to it
struct GpuMaterial {
    float base_color[3];
    float alpha_cutoff;                // divided by the base colour's alpha; 0 = opaque
    float emissive[3];
    float normal_scale;
    float metallic, roughness, occlusion_strength;     // metallic below 0: thin glass or a clear body, minus its index of refraction; or gpu_leaf
    uint16_t tex_base_color, tex_metal_rough, tex_normal, tex_occlusion, tex_emissive;
    uint8_t porosity, grain;           // 255: 1; 254: 254 / 255 of kCoarsestGrain, or kSheltered
    uint32_t texture_sizes;            // compact_triangles.h
};
static_assert(sizeof(GpuMaterial) == 60);
// Leaves and what is bare are no metals and do not glow. So what they are is kept in `metallic`, between -1 and 0, and the tint
// of a leaf in `emissive`. 0 for everything else.
float gpu_leaf(const MaterialData& material);

// Must match StoredInstance in shaders/scene_data.slang.
struct GpuInstance {
    glm::vec4 world[3];                // the matrix's upper three rows
    uint32_t first_index;
    uint32_t first_vertex;
    uint32_t first_attribute;          // word in the vertex buffer
    uint32_t material_flags;           // material: lower 23 bits; kCoarseMesh; InstanceFlags: upper 8
    glm::vec2 uv_offset, uv_step;
};
static_assert(sizeof(GpuInstance) == 80);

// Must match StoredMovement in shaders/scene_data.slang. How far each point of
// an object has come since the last frame: its matrix now minus the one
// then, the upper three rows. Only for instances that can move; the table lies
// behind that of the instances, in the same buffer.
struct GpuMovement {
    glm::vec4 rows[3];
};
static_assert(sizeof(GpuMovement) == 48);
// book-end: gpu-structs

enum InstanceFlags : uint32_t {
    kInstanceMasked = 1,
    kInstanceDoubleSided = 2,
    kInstanceMirrored = 4,             // the transform turns the winding around
    kInstanceWideUv = 8,               // texture coordinates are floats
    kInstanceMoves = 16,               // in one piece
    kInstanceBends = 32,               // by a skin
    kInstancePane = 64,                // thin glass
    kInstanceClear = 128,              // a closed body that bends light: solid glass, water
};
constexpr uint32_t kCoarseMesh = 1u << 23;      // in GpuInstance::material_flags: too few triangles for its roundness (is_coarse in roundness.h)

// Whether a transform turns the winding of triangles around.
bool is_mirrored(const glm::mat4& world);

// The box around a box that was moved by `world`.
void world_box(const glm::mat4& world, glm::vec3 min, glm::vec3 max, glm::vec3& out_min, glm::vec3& out_max);

// Whether there is thin glass anywhere, and whether there are clear bodies.
bool model_has_panes(const ModelData& data);
bool model_has_clear(const ModelData& data);
// Whether there are leaves that light goes through, or only things without a skin that mirrors: those cost far less.
enum Leafy : uint8_t { kNoLeaves, kOnlyBare, kLeaves };
Leafy model_leaves(const ModelData& data);

// One draw call.
struct ModelDraw {
    uint32_t first_index = 0, index_count = 0;
    uint32_t instance = 0, material = 0;
    bool masked = false, double_sided = false;
    bool mirrored = false;
    bool pane = false;                 // thin glass: not for the G-buffer, see panes.h
    bool clear = false;                // a clear body: in the G-buffer stands its front (shaders/clear_paths.slang)
    bool pool = false;                 // the water of the pool (water.h); not `clear` as well
    bool hidden = false;               // not to be drawn at the moment
    glm::vec3 min = {}, max = {};      // bounds in the world
};

struct Model {
    GpuBuffer vertices;                // positions, then attributes (vertex_pack.h)
    VkDeviceSize position_bytes = 0;   // how much of it is positions
    GpuBuffer indices, materials, instances;
    std::vector<GpuImage> textures;
    std::vector<VkSampler> samplers;
    struct TexturePlace {
        uint32_t number = 0;           // in the texture table
        VkSampler sampler = VK_NULL_HANDLE;
    };
    std::vector<TexturePlace> texture_places;    // of each texture
    ArrivalRoom first_free;            // where ModelData::room begins in each table; triangles: in FastTriangles::first_free
    std::vector<GpuInstance> reserved; // the rows of the empty places (comings.h), as uploaded
    std::vector<ModelDraw> draws;      // what stands still, then what can move; of both, opaque ones first
    std::vector<GpuInstance> moving;   // the instances that can move, as uploaded; see base/moving.h
    GpuBuffer rest;                    // undeformed vertices of meshes with skins (skin.h); empty if there are none
    std::vector<SkinJob> skins;        // what bends them, checked
    SwayTables sway;                   // what leans and bends in the wind, checked
    glm::vec3 min = {}, max = {};
};

// The data as the shaders read it. `numbers`: where each of the model's
// textures is in the texture table.
std::vector<GpuMaterial> gpu_materials(const ModelData& data, const std::vector<uint32_t>& numbers);
GpuInstance gpu_instance(const ModelData& data, const PackedVertices& packed, const Instance& instance, uint32_t more_flags = 0);
// Whether each instance moves or bends, as InstanceFlags.
std::vector<uint32_t> motion_flags(const ModelData& data);
std::vector<ModelDraw> model_draws(const ModelData& data);

// Says why shaders must not be given this; empty = nothing found. Whatever a
// shader reads through an address follows from these numbers, and an address
// outside a buffer can take the driver down. `texture_count`: textures in the
// table.
std::string scene_data_problem(const ModelData& data, const PackedVertices& packed, const std::vector<GpuMaterial>& materials,
                               const std::vector<GpuInstance>& instances, uint32_t texture_count);

// Uploads everything and adds the textures to the table. Entry 0 of the
// table must be a white texture already. Blocks until done. If it fails,
// model_destroy releases what was made.
bool model_upload(Gpu& gpu, const ModelData& data, TextureTable& table, Model& out);
void model_destroy(Gpu& gpu, Model& model);
// The model's textures by their names in the cache, for whoever arrives later with the same pictures.
KnownTextures textures_known(const ModelData& data, const Model& model);
