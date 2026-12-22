// Opacity micromaps: where a masked triangle is solid and where it has holes,
// worked out beforehand for small pieces of it, so that the ray tracing
// hardware can decide alone and the shader is asked only along the edges.
// Everything here works on the CPU and on plain numbers.
#pragma once

#include "base/accel_plan.h"

#include <string>
#include <vector>

constexpr uint32_t kMaxOpacityLevel = 6;      // 4^6 = 4096 pieces a triangle, 1 KiB

// What Vulkan calls the four states, two bits each.
enum OpacityState : uint32_t { kHole = 0, kSolid = 1, kAskHole = 2, kAskSolid = 3 };

// One masked primitive: `count` entries of OpacityMaps::indices.
struct OpacityPart {
    uint32_t first = 0, count = 0;            // count 0: not masked
    std::vector<VkMicromapUsageEXT> usage;    // maps its triangles refer to, by level
};
struct OpacityMaps {
    std::vector<uint8_t> data;                // all maps, one after the other
    std::vector<VkMicromapTriangleEXT> maps;  // where each is; equal ones are kept once
    std::vector<VkMicromapUsageEXT> usage;    // maps by level
    std::vector<int32_t> indices;             // one per triangle: a map, or one of Vulkan's special values
    std::vector<OpacityPart> parts;           // one per primitive of the model
    uint64_t triangles = 0;                   // masked ones
    double known = 0;                         // share of their area that needs no shader
};

// Safe side only: a piece is called solid or a hole if every texel that
// filtering can reach from it says so.
OpacityMaps opacity_maps(const ModelData& data, uint32_t max_level);

// Number of the small triangle at a point, in the order Vulkan lays them out.
uint32_t opacity_piece(float u, float v, uint32_t level);
uint32_t opacity_state(const OpacityMaps& maps, uint32_t index_of_triangle, float u, float v);

// Why the GPU must not be given this; empty = nothing found.
std::string opacity_problem(const ModelData& data, const OpacityMaps& maps, uint32_t max_level);

// Tells every masked part of the structures about its maps. `maps` must live
// until they are built: Vulkan is given pointers into it.
void accel_attach_opacity(const AccelPlan& plan, const OpacityMaps& maps, VkDeviceAddress indices, VkMicromapEXT micromap,
                          std::vector<AccelBlas>& blas);
std::string accel_opacity_problem(const AccelPlan& plan, const OpacityMaps& maps, AccelMemory indices, VkMicromapEXT micromap,
                                  const std::vector<AccelBlas>& blas);
