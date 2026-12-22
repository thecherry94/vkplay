#include "base/compute.h"

#include "base/log.h"
#include "base/shader.h"

bool compute_pipeline_create(Gpu& gpu, const char* shader_file, const char* entry, VkPipelineLayout layout,
                             VkPipeline& out)
{
    VkShaderModule module = VK_NULL_HANDLE;
    if (!shader_load(gpu, shader_file, module)) return false;
    const VkComputePipelineCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage =
            {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage = VK_SHADER_STAGE_COMPUTE_BIT,
                .module = module,
                .pName = entry,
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
    return true;
}
