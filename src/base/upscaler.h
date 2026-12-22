#pragma once

#include "base/gpu.h"
#include "base/image.h"

#include <glm/glm.hpp>

#include <cstdint>

enum class UpscalerKind : uint32_t { None, Taa, Dlss };          // None: render size = output size
struct UpscalerInputs {                                           // all at render size, layouts SHADER_READ_ONLY / GENERAL as documented
    VkCommandBuffer cmd; GpuImage *color, *depth, *motion;        // HDR colour; our reversed infinite depth; R16G16_SFLOAT motion
    GpuImage* output;                                             // HDR, output size, GENERAL
    glm::vec2 jitter;                                             // pixels, -0.5..0.5, as applied to the projection
    float exposure; bool reset; float dt; };
struct Upscaler;                                                  // create/destroy/evaluate, optimal render size per quality mode
