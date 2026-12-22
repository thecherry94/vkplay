// A ray tracing pipeline whose rays all start in one shader and whose
// results come back to it: that shader, an unused miss shader, and an any-hit
// shader for triangles with holes. Only where Gpu::reorder says so.
#pragma once

#include "base/buffer.h"
#include "base/ray_table.h"

struct RayPipelineDesc {
    const char* shader_file = nullptr;
    const char* start_entry = nullptr;      // [shader("raygeneration")]
    const char* miss_entry = nullptr;
    const char* any_hit_entry = nullptr;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    uint32_t constant = 0;                  // specialization constant 0 of the start shader
};
struct RayPipeline {
    VkPipeline pipeline = VK_NULL_HANDLE;
    GpuBuffer table_memory;
    RayTable table;
};

// Nothing is created if the table does not pass ray_table_problem.
bool ray_pipeline_create(Gpu& gpu, const RayPipelineDesc& desc, RayPipeline& out);
void ray_pipeline_destroy(Gpu& gpu, RayPipeline& pipeline);
void ray_pipeline_trace(const RayPipeline& pipeline, VkCommandBuffer cmd, uint32_t width, uint32_t height);
