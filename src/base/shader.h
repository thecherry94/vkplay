#pragma once

#include "base/gpu.h"

// Loads a compiled shader from "<executable dir>/shaders/<file_name>", e.g.
// "triangle.spv". One module holds all entry points of its .slang file under
// their own names. Destroy it with vkDestroyShaderModule once the pipelines
// using it exist.
bool shader_load(Gpu& gpu, const char* file_name, VkShaderModule& out);
