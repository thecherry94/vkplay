// A loaded scene on the GPU: a few large buffers that shaders read through
// their addresses, and the textures in the texture table.
#pragma once

#include "base/buffer.h"
#include "base/image.h"
#include "base/model_data.h"
#include "base/texture_table.h"
#include "base/vertex_pack.h"

#include <string>
#include <vector>

// book-begin: gpu-structs
// Must match StoredMaterial in shaders/scene_data.slang: 11 floats,
// the textures' numbers in 16 bits each (0 = none), and one of 32. The floats
// are whole ones: as halves they made pictures up to 0.06 % wrong.
struct GpuMaterial {
    float base_color[3];
    float alpha_cutoff;                // divided by the base colour's alpha; 0 = opaque
    float emissive[3];
    float normal_scale;
    float metallic, roughness, occlusion_strength;
    uint16_t tex_base_color, tex_metal_rough, tex_normal, tex_occlusion, tex_emissive;
    uint16_t pane;                     // thin glass: its index of refraction times kPaneSteps; 0: anything else
    uint32_t texture_sizes;            // compact_triangles.h
};
static_assert(sizeof(GpuMaterial) == 60);

constexpr float kPaneSteps = 16384.0f; // PANE_STEPS in shaders/scene_data.slang
static_assert(kMostRefraction * kPaneSteps < 65536.0f);

// Must match StoredInstance in shaders/scene_data.slang.
struct GpuInstance {
    glm::vec4 world[3];                // the matrix's upper three rows
    uint32_t first_index;
    uint32_t first_vertex;
    uint32_t first_attribute;          // word in the vertex buffer
    uint32_t material_flags;           // material: lower 24 bits; InstanceFlags: upper 8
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
    kInstancePane = 16,                // thin glass
};

// Whether a transform turns the winding of triangles around.
bool is_mirrored(const glm::mat4& world);

// The box around a box that was moved by `world`.
void world_box(const glm::mat4& world, glm::vec3 min, glm::vec3 max, glm::vec3& out_min, glm::vec3& out_max);

// Whether there is thin glass anywhere.
bool model_has_panes(const ModelData& data);

// One draw call.
struct ModelDraw {
    uint32_t first_index = 0, index_count = 0;
    uint32_t instance = 0, material = 0;
    bool masked = false, double_sided = false;
    bool mirrored = false;
    bool pane = false;                 // thin glass: not for the G-buffer, see panes.h
    bool hidden = false;               // not to be drawn at the moment
    glm::vec3 min = {}, max = {};      // bounds in the world
};

struct Model {
    GpuBuffer vertices;                // positions, then attributes (vertex_pack.h)
    VkDeviceSize position_bytes = 0;   // how much of it is positions
    GpuBuffer indices, materials, instances;
    std::vector<GpuImage> textures;
    std::vector<VkSampler> samplers;
    std::vector<ModelDraw> draws;      // what stands still, then what can move; of both, opaque ones first
    std::vector<GpuInstance> moving;   // the instances that can move, as uploaded; see base/moving.h
    GpuBuffer rest;                    // undeformed vertices of meshes with skins (skin.h); empty if there are none
    std::vector<SkinJob> skins;        // what bends them, checked
    glm::vec3 min = {}, max = {};
};

// The data as the shaders read it. `numbers`: where each of the model's
// textures is in the texture table.
std::vector<GpuMaterial> gpu_materials(const ModelData& data, const std::vector<uint32_t>& numbers);
GpuInstance gpu_instance(const ModelData& data, const PackedVertices& packed, const Instance& instance);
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
