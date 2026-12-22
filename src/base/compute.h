#pragma once

#include "base/gpu.h"

// A compute pipeline from one entry point of a compiled shader (file name as
// for shader_load). The layout belongs to the caller. `constant` becomes
// specialization constant 0, if the shader has one.
bool compute_pipeline_create(Gpu& gpu, const char* shader_file, const char* entry, VkPipelineLayout layout,
                             VkPipeline& out, uint32_t constant = 0);
