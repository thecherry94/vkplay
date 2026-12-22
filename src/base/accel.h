// Acceleration structures: the search trees the GPU's ray tracing hardware
// walks to find what a ray hits. Built once from a loaded model; shaders
// trace through them with shaders/raytrace.slang.
#pragma once

#include "base/accel_plan.h"
#include "base/buffer.h"
#include "base/model.h"

#include <vector>

struct SceneAccel {
    VkAccelerationStructureKHR tlas = VK_NULL_HANDLE;       // the scene: every node, placed
    std::vector<VkAccelerationStructureKHR> blas;           // one per mesh, and per node flattened to a plane
    GpuBuffer tlas_memory, blas_memory;
    VkMicromapEXT micromap = VK_NULL_HANDLE;                // holes, worked out beforehand (base/opacity.h); part of `blas`
    GpuBuffer micromap_memory;
};

struct AccelOptions {
    AccelLayout layout = AccelLayout::PerMesh;
    bool micromaps = false;                                 // only used if the GPU has them (Gpu::micromaps)
};

// `model` must be the upload of `data`. A hit's custom index plus geometry
// index is the number of the GpuInstance that was hit. Ready for compute
// shaders on return. Blocks until done. On failure logs the reason, cleans
// up and returns false.
bool accel_build(Gpu& gpu, const ModelData& data, const Model& model, SceneAccel& out, AccelOptions options = {});
void accel_destroy(Gpu& gpu, SceneAccel& accel);
