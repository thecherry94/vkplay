// What the driver knows about a compute shader once it has compiled it: how
// many registers a thread needs, how large the program is. Asked for with
// --shader-stats, for whoever wonders why a shader is slow (the book:
// docs/book/05-real-time/02-faster-paths.md). Each driver has numbers and names of its own.
#pragma once

#include "base/gpu.h"

#include <string>

// All numbers of one pipeline in one line, "Register Count 63, Binary Size
// 48128"; empty if there are none. The pipeline must have been made with
// VK_PIPELINE_CREATE_CAPTURE_STATISTICS_BIT_KHR.
std::string shader_stats(Gpu& gpu, VkPipeline pipeline);
