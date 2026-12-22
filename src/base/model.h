// A loaded scene on the GPU: a few large buffers that shaders read through
// their addresses, and the textures in the texture table.
#pragma once

#include "base/buffer.h"
#include "base/image.h"
#include "base/model_data.h"
#include "base/texture_table.h"

#include <vector>

// Must match Material in shaders/scene_data.slang.
struct GpuMaterial {
    glm::vec4 base_color;
    glm::vec4 emissive_metallic;       // rgb emissive, a metallic
    glm::vec4 params;                  // roughness, normal scale, occlusion strength, alpha cutoff (0 = opaque)
    glm::uvec4 textures;               // base colour, metal-rough, normal, occlusion; 0 = none
    glm::uvec4 more;                   // emissive texture, sizes of the textures (compact_triangles.h)
};

// Must match Instance in shaders/scene_data.slang.
struct GpuInstance {
    glm::mat4 world;
    glm::mat4 normal;                  // turns normals (inverse transpose of world, unscaled), also under uneven scaling
    glm::uvec4 geometry;               // first index, first vertex, material, flags (InstanceFlags)
};

enum InstanceFlags : uint32_t {
    kInstanceMasked = 1,
    kInstanceDoubleSided = 2,
    kInstanceMirrored = 4,             // the transform turns the winding around
};

// Whether a transform turns the winding of triangles around.
bool is_mirrored(const glm::mat4& world);

// One draw call.
struct ModelDraw {
    uint32_t first_index = 0, index_count = 0;
    uint32_t first_vertex = 0;
    uint32_t instance = 0, material = 0;
    bool masked = false, double_sided = false;
    bool mirrored = false;
    glm::vec3 min = {}, max = {};      // bounds in the world
};

struct Model {
    GpuBuffer vertices, indices, materials, instances;
    std::vector<GpuImage> textures;
    std::vector<VkSampler> samplers;
    std::vector<ModelDraw> draws;      // opaque ones first
    glm::vec3 min = {}, max = {};
};

// The data as the shaders read it. `numbers`: where each of the model's
// textures is in the texture table.
std::vector<GpuMaterial> gpu_materials(const ModelData& data, const std::vector<uint32_t>& numbers);
GpuInstance gpu_instance(const ModelData& data, const Instance& instance);

// Uploads everything and adds the textures to the table. Entry 0 of the
// table must be a white texture already. Blocks until done.
bool model_upload(Gpu& gpu, const ModelData& data, TextureTable& table, Model& out);
void model_destroy(Gpu& gpu, Model& model);
