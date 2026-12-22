#include "base/ray_pipeline.h"

#include "base/log.h"
#include "base/shader.h"

#include <iterator>

namespace {

bool create_table(Gpu& gpu, RayPipeline& out)
{
    VkPhysicalDeviceRayTracingPipelinePropertiesKHR able = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_PROPERTIES_KHR};
    VkPhysicalDeviceProperties2 props = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &able};
    vkGetPhysicalDeviceProperties2(gpu.physical, &props);
    const RayTableLimits limits = {able.shaderGroupHandleSize, able.shaderGroupHandleAlignment, able.shaderGroupBaseAlignment,
                                   able.maxShaderGroupStride};

    std::vector<uint8_t> handles(size_t{kRayTableRows} * limits.handle_size);
    if (vkGetRayTracingShaderGroupHandlesKHR(gpu.device, out.pipeline, 0, kRayTableRows, handles.size(), handles.data()) != VK_SUCCESS) {
        log_error("cannot read the shader group handles");
        return false;
    }
    const std::vector<uint8_t> bytes = ray_table_bytes(limits, handles);
    const VkBufferCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = bytes.size(),
        .usage = VK_BUFFER_USAGE_SHADER_BINDING_TABLE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
    };
    const VmaAllocationCreateInfo alloc = {
        .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT, .usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    if (vmaCreateBufferWithAlignment(gpu.allocator, &info, &alloc, limits.base_alignment, &out.table_memory.buffer,
                                     &out.table_memory.allocation, nullptr) != VK_SUCCESS) {
        log_error("cannot create the shader binding table");
        return false;
    }
    out.table_memory.size = bytes.size();
    if (!buffer_write(gpu, out.table_memory, bytes.data(), bytes.size())) return false;
    const VkDeviceAddress address = buffer_address(gpu, out.table_memory);
    out.table = ray_table_at(limits, address);
    const std::string problem = ray_table_problem(out.table, limits, address, bytes.size());
    if (!problem.empty()) log_error("{}", problem);
    return problem.empty();
}

}   // namespace

// book-begin: ray-pipeline
bool ray_pipeline_create(Gpu& gpu, const RayPipelineDesc& desc, RayPipeline& out)
{
    VkShaderModule module = VK_NULL_HANDLE;
    if (!shader_load(gpu, desc.shader_file, module)) return false;
    const VkSpecializationMapEntry entry = {.constantID = 0, .offset = 0, .size = sizeof(uint32_t)};
    const VkSpecializationInfo constant = {1, &entry, sizeof(uint32_t), &desc.constant};
    const auto stage = [&](VkShaderStageFlagBits kind, const char* name) {
        return VkPipelineShaderStageCreateInfo{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = kind,
            .module = module,
            .pName = name,
            .pSpecializationInfo = &constant,
        };
    };
    const VkPipelineShaderStageCreateInfo stages[] = {
        stage(VK_SHADER_STAGE_RAYGEN_BIT_KHR, desc.start_entry),
        stage(VK_SHADER_STAGE_MISS_BIT_KHR, desc.miss_entry),
        stage(VK_SHADER_STAGE_ANY_HIT_BIT_KHR, desc.any_hit_entry),
    };
    // The rows of the table: start, miss, triangles.
    VkRayTracingShaderGroupCreateInfoKHR groups[kRayTableRows];
    for (uint32_t i = 0; i < kRayTableRows; ++i) {
        const bool triangles = i == 2;
        groups[i] = {
            .sType = VK_STRUCTURE_TYPE_RAY_TRACING_SHADER_GROUP_CREATE_INFO_KHR,
            .type = triangles ? VK_RAY_TRACING_SHADER_GROUP_TYPE_TRIANGLES_HIT_GROUP_KHR : VK_RAY_TRACING_SHADER_GROUP_TYPE_GENERAL_KHR,
            .generalShader = triangles ? VK_SHADER_UNUSED_KHR : i,
            .closestHitShader = VK_SHADER_UNUSED_KHR,
            .anyHitShader = triangles ? i : VK_SHADER_UNUSED_KHR,
            .intersectionShader = VK_SHADER_UNUSED_KHR,
        };
    }
    const VkRayTracingPipelineCreateInfoKHR info = {
        .sType = VK_STRUCTURE_TYPE_RAY_TRACING_PIPELINE_CREATE_INFO_KHR,
        // Structures may have opacity micromaps; ray queries need no such word.
        .flags = gpu.micromaps ? VkPipelineCreateFlags{VK_PIPELINE_CREATE_RAY_TRACING_OPACITY_MICROMAP_BIT_EXT} : 0,
        .stageCount = static_cast<uint32_t>(std::size(stages)),
        .pStages = stages,
        .groupCount = kRayTableRows,
        .pGroups = groups,
        .maxPipelineRayRecursionDepth = 1,      // rays start in the first shader only
        .layout = desc.layout,
    };
    const VkResult result = vkCreateRayTracingPipelinesKHR(gpu.device, VK_NULL_HANDLE, VK_NULL_HANDLE, 1, &info, nullptr, &out.pipeline);
    vkDestroyShaderModule(gpu.device, module, nullptr);
    if (result != VK_SUCCESS) log_error("cannot create a ray tracing pipeline from '{}' (VkResult {})", desc.shader_file, static_cast<int>(result));
    if (result == VK_SUCCESS && create_table(gpu, out)) return true;
    ray_pipeline_destroy(gpu, out);
    return false;
}
// book-end: ray-pipeline

void ray_pipeline_destroy(Gpu& gpu, RayPipeline& pipeline)
{
    if (pipeline.pipeline) vkDestroyPipeline(gpu.device, pipeline.pipeline, nullptr);
    buffer_destroy(gpu, pipeline.table_memory);
    pipeline = {};
}

void ray_pipeline_trace(const RayPipeline& p, VkCommandBuffer cmd, uint32_t width, uint32_t height)
{
    vkCmdTraceRaysKHR(cmd, &p.table.start, &p.table.miss, &p.table.hit, &p.table.callable, width, height, 1);
}
