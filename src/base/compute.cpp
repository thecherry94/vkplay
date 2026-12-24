#include "base/compute.h"

#include "base/log.h"
#include "base/pipeline_batch.h"
#include "base/shader.h"
#include "base/shader_stats.h"

static bool make(Gpu& gpu, const char* shader_file, const char* entry, VkPipelineLayout layout, VkPipeline& out, uint32_t constant)
{
    VkShaderModule module = VK_NULL_HANDLE;
    if (!shader_load(gpu, shader_file, module)) return false;
    const VkSpecializationMapEntry map = {.constantID = 0, .offset = 0, .size = sizeof(uint32_t)};
    const VkSpecializationInfo constants = {1, &map, sizeof(uint32_t), &constant};
    const VkComputePipelineCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .flags = gpu.shader_stats ? VkPipelineCreateFlags(VK_PIPELINE_CREATE_CAPTURE_STATISTICS_BIT_KHR) : 0,
        .stage =
            {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage = VK_SHADER_STAGE_COMPUTE_BIT,
                .module = module,
                .pName = entry,
                .pSpecializationInfo = &constants,
            },
        .layout = layout,
    };
    const VkResult result = vkCreateComputePipelines(gpu.device, VK_NULL_HANDLE, 1, &info, nullptr, &out);
    vkDestroyShaderModule(gpu.device, module, nullptr);
    if (result != VK_SUCCESS) {
        log_error("cannot create compute pipeline '{}' from '{}' (VkResult {})", entry, shader_file,
                  static_cast<int>(result));
        return false;
    }
    if (gpu.shader_stats) log_info("shader {} ({}): {}", entry, constant, shader_stats(gpu, out));
    return true;
}

bool compute_pipeline_create(Gpu& gpu, const char* shader_file, const char* entry, VkPipelineLayout layout,
                             VkPipeline& out, uint32_t constant)
{
    if (gpu.pipelines && !gpu.shader_stats) {   // the log tells of them in their order
        gpu.pipelines->add([=, &gpu, &out] { return make(gpu, shader_file, entry, layout, out, constant); }, constant != 0);
        return true;
    }
    return make(gpu, shader_file, entry, layout, out, constant);
}
