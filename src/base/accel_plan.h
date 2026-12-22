// The part of building acceleration structures that needs no GPU: what to
// build, and whether that is safe to hand to a GPU. Everything here works on
// plain numbers, so tests can call it with made-up addresses.
#pragma once

#include "base/model.h"

#include <string>
#include <vector>

struct AccelPart {
    uint32_t first_index = 0, index_count = 0;
    uint32_t first_vertex = 0, vertex_count = 0;
    bool opaque = true;                   // false: has holes, the shader decides
    uint32_t primitive = 0;               // its number in the model
};
struct AccelMesh {
    std::vector<AccelPart> parts;
    bool baked = false;                   // vertices are in AccelPlan::baked, not in the model
};
struct AccelPlan {
    std::vector<AccelMesh> meshes;        // one bottom-level structure each
    std::vector<glm::vec3> baked;         // world-space vertices of flattened objects
    std::vector<VkAccelerationStructureInstanceKHR> instances;   // one per node; refers to a number in `meshes`
};
// book-begin: layouts
// What shares a bottom-level structure. Tracing is fastest when a ray has to
// enter few structures, so boxes should not overlap; but only a structure of
// its own can be placed many times or moved.
enum class AccelLayout {
    PerMesh,                              // as the model is made
    Merged,                               // neighbouring objects together, in world space; costs memory
    PerPart,                              // every part alone: for comparison
};
// book-end: layouts
// Logs the reason and returns false if the scene is more than can be numbered.
bool accel_plan(const ModelData& data, AccelPlan& out, AccelLayout layout = AccelLayout::PerMesh);

// A buffer as the GPU sees it.
struct AccelMemory {
    VkDeviceAddress address = 0;
    VkDeviceSize size = 0;
};
struct AccelInputs {
    AccelMemory vertices, indices, baked;   // vertices: positions only, kPositionBytes each
};
// One bottom-level structure as Vulkan wants it described.
struct AccelBlas {
    std::vector<VkAccelerationStructureGeometryKHR> geometries;
    std::vector<VkAccelerationStructureBuildRangeInfoKHR> ranges;
    std::vector<VkAccelerationStructureTrianglesOpacityMicromapEXT> opacity;   // see base/opacity.h; may be empty
    VkDeviceSize size = 0, scratch = 0;   // known once the GPU was asked
};
std::vector<AccelBlas> accel_describe(const AccelPlan& plan, const AccelInputs& inputs);

// Builds `first` to `end` - 1 run side by side.
struct AccelBatch {
    size_t first = 0, end = 0;
};
struct AccelScratch {
    std::vector<AccelBatch> batches;
    std::vector<VkDeviceSize> offsets;    // of each build's working memory
    VkDeviceSize size = 0;
};
AccelScratch accel_place_scratch(const std::vector<AccelBlas>& blas, VkDeviceSize alignment, VkDeviceSize budget);

// Each says why the GPU must not be given this; empty = nothing found.
std::string accel_inputs_problem(const ModelData& data, const std::vector<AccelBlas>& blas, const AccelInputs& inputs);
std::string accel_scratch_problem(const std::vector<AccelBlas>& blas, const AccelScratch& scratch, AccelMemory memory,
                                  VkDeviceSize alignment);
// `addresses`: of the structures that will still exist when rays are traced,
// in the order of plan.meshes.
std::string accel_instances_problem(const AccelPlan& plan, const ModelData& data, const std::vector<VkDeviceAddress>& addresses);
