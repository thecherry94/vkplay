// Acceleration structures: the search trees the GPU's ray tracing hardware
// walks to find what a ray hits. Built once from a loaded model; shaders
// trace through them with shaders/raytrace.slang.
#pragma once

#include "base/accel_plan.h"
#include "base/buffer.h"
#include "base/model.h"
#include "base/moving.h"

#include <vector>

// A top level that is refitted or built anew whenever its turn comes, and all that needs.
struct AccelTurn {
    VkAccelerationStructureKHR tlas = VK_NULL_HANDLE;
    GpuBuffer memory, list, scratch;                        // `list`: every object, in the card's memory; the CPU writes those that move,
    GpuBuffer fresh;                                        //   by way of this one, and sway.h changes those that sway
    GpuBuffer comers;                                       // the same way for what comes and goes (accel_put); none if nothing can
    std::vector<AccelPlaced> placed;                        // those that move, as they were at its last turn
    uint32_t age = kNeverBuilt;                             // refits since it was built
    uint32_t strangers = 0;                                 // things that have come from afar since then (comes_as_stranger in comings_plan.h)
};

// book-begin: accel-bent
// The structures of meshes that bend, and what every build of them needs. The
// descriptions never change: the vertices are always at the same addresses.
struct AccelBent {
    std::vector<AccelBlas> blas;                            // `scratch`: enough for a build and for a refit
    std::vector<uint32_t> triangles, ages;                  // ages: frames since it was built, kNeverBuilt at first
    std::vector<uint8_t> hands;                             // AccelMesh::hand
    AccelScratch places;
    GpuBuffer memory, scratch;
};
// book-end: accel-bent

struct SceneAccel {
    VkAccelerationStructureKHR tlas = VK_NULL_HANDLE;       // the scene: every node, placed. None if something moves:
    AccelTurn turns[kFramesInFlight];                       //   then one per frame slot, empty until accel_move
    std::vector<VkAccelerationStructureInstanceKHR> moving; // the last entries of the lists, as they were checked
    uint32_t objects = 0;                                   // entries in a list
    std::vector<VkAccelerationStructureInstanceKHR> reserved;   // of the empty places (NodeData::reserved), in their order: checked. In the lists they are parked: no ray sees them (mask 0)
    uint32_t built_for_strangers = 0;                       // so often accel_put has asked for a build
    std::vector<VkAccelerationStructureKHR> blas;           // one per mesh, and per node flattened to a plane; last those that bend
    AccelBent bent;                                         // empty if nothing bends
    GpuBuffer tlas_memory, blas_memory;
    VkMicromapEXT micromap = VK_NULL_HANDLE;                // holes, worked out beforehand (base/opacity.h); part of `blas`
    GpuBuffer micromap_memory;
};

// `model` must be the upload of `data`. A hit's custom index plus geometry
// index is the number of the GpuInstance that was hit. Ready for compute
// shaders on return. Blocks until done. On failure logs the reason, cleans
// up and returns false. micromaps: build them too, if the GPU has them.
bool accel_build(Gpu& gpu, const ModelData& data, const Model& model, SceneAccel& out, bool micromaps = false);

// For scenes in which something bends, after its vertices were written in `cmd`
// and before accel_move: records a build or a refit of each of its structures.
// `every`: see accel_choose_builds. bending: which of those with a skin have other vertices now; none said: all. turns: of what the wind bends, which
// hands it has bent (Sway::turns). False, and the reason in the log, if that would not be safe: then nothing may be traced in this frame.
bool accel_bend(SceneAccel& accel, VkCommandBuffer cmd, uint32_t every = kRefits, std::span<const Bending> bending = {}, uint32_t turns = UINT32_MAX);

// Puts these entries into the list of this slot, before anybody else changes it in this frame. The top level is refitted, and built anew only if more than `most_strangers` have come
// since it was built last. A refit is possible because every place has a
// structure at all times, also those where nothing is, which have mask 0. That a refit may exchange the structure of an entry: Vulkan's chapter "Acceleration Structures", "Update
// Rules", allows an update to change "instance definitions", without a VUID; only their number is fixed (VUID-vkCmdBuildAccelerationStructuresKHR-pInfos-03769). DirectX, on the
// same hardware, says of them "can be completely redefined" (Raytracing specification, "Acceleration structure update constraints").
// The structure must live for as long as any list names it. False, and the reason in the log: nothing was recorded.
struct AccelRow {
    uint32_t entry = 0;                                     // in the list
    VkAccelerationStructureInstanceKHR row = {};
    bool stranger = false;                                  // it was far from here before
};
bool accel_put(Gpu& gpu, SceneAccel& accel, VkCommandBuffer cmd, uint32_t slot, std::span<const AccelRow> rows, uint32_t most_strangers);

// For scenes in which something moves, in every frame before the first ray:
// records the build or the refit of this slot's top level, with the moving objects
// at these places. `every`: refits between two builds, 0 = never again. Returns it, ready for compute shaders that come later in `cmd`; or
// nothing, and the reason in the log, if that would not be safe: then no ray
// may be traced in this frame. The slot's last frame must have finished.
VkAccelerationStructureKHR accel_move(Gpu& gpu, SceneAccel& accel, VkCommandBuffer cmd, uint32_t slot,
                                      std::span<const glm::mat4> worlds, std::span<const uint8_t> shown, uint32_t every = kRefits);
void accel_destroy(Gpu& gpu, SceneAccel& accel);
