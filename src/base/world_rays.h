// Questions of the program to the scene, answered by the graphics card: rays into the same structures from which
// the picture is made, so whatever one sees is there, also what moves. The price is that the answers are there only
// when the frame is done, kFramesInFlight frames later.
#pragma once

#include "base/buffer.h"
#include "base/gpu_timers.h"
#include "base/path_scene.h"
#include "base/world_ray.h"

#include <span>
#include <vector>

constexpr uint32_t kMostWorldRays = 512;       // in one frame

struct WorldRays {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    GpuBuffer soft;                            // a bit per material (MaterialData::soft)
    GpuBuffer rays[kFramesInFlight], hits[kFramesInFlight];
    uint32_t asked[kFramesInFlight] = {};      // how many rays the last frame in this slot had
};

// more: so many materials may arrive later (ModelData::room); whatever wears them is a wall.
bool world_rays_create(Gpu& gpu, VkDescriptorSetLayout textures, std::span<const MaterialData> materials, uint32_t more, WorldRays& out);
void world_rays_destroy(Gpu& gpu, WorldRays& rays);

// What the last frame in this slot has found out, one answer per ray; empty if it was not asked. That frame must be
// done, and the next one in the slot not begun.
std::span<const WorldHit> world_rays_answers(Gpu& gpu, WorldRays& rays, uint32_t slot);

// Asks. `scene.tlas` and its tables must be ready for compute shaders. No rays: nothing is recorded.
void world_rays_trace(Gpu& gpu, WorldRays& rays, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const PathScene& scene,
                      std::span<const WorldRay> asked, uint32_t first_mover, uint32_t mistake);
