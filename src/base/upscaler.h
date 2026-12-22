// Rendering fewer pixels than are shown: an upscaler builds the full-size
// picture from the current small one and what it kept of the frames before.
// The interface every upscaler has, and the numbers that go with it.
#pragma once

#include "base/image.h"

#include <glm/glm.hpp>

// DLSS writes its output from a compute shader and, at full resolution,
// clears it first.
constexpr VkImageUsageFlags kUpscalerOutputUsage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;

// None: render size = output size. RayReconstruction also removes noise (dlss_rr.h).
enum class UpscalerKind : uint32_t { None, Taa, Dlss, RayReconstruction };

// How many pixels are rendered, as a factor per axis: 1, 1/1.5, 1/1.724, 1/2, 1/3.
enum class UpscalerQuality : uint32_t { Dlaa, Quality, Balanced, Performance, UltraPerformance };
constexpr uint32_t kUpscalerQualityCount = 5;
const char* upscaler_quality_name(UpscalerQuality quality);

// book-begin: inputs
// One frame. Everything but `output` is at render size.
//
// Layouts: color, depth and motion SHADER_READ_ONLY_OPTIMAL, output GENERAL,
// before and after. The upscaler itself waits for whatever wrote its inputs
// and makes its output visible to everything after it; the caller does the
// layout changes only.
//
// Usage flags: SAMPLED for the inputs, kUpscalerOutputUsage for the output.
struct UpscalerInputs {
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    GpuImage* color = nullptr;    // HDR, linear light, before exposure and tone mapping
    GpuImage* depth = nullptr;    // near / distance: 1 at the near plane, 0 infinitely far
    GpuImage* motion = nullptr;   // R16G16_SFLOAT: where the surface was in the previous frame minus where it
                                  // is now, in render pixels, x right, y down, without jitter
    GpuImage* output = nullptr;   // HDR, output size
    glm::vec2 jitter = {};        // how far the whole picture is moved by the jitter in the projection: render
                                  // pixels, x right, y down, -0.5..0.5
    float exposure = 0.0f;        // stops, as for tonemap_draw
    bool reset = false;           // nothing of the frames before may be used: camera cut, first frame
    float dt = 0.0f;              // seconds since the previous frame
};
// book-end: inputs

// Implemented by each kind (see dlss.h). Destroy it before the Gpu it was
// created with, and only while the GPU is idle.
struct Upscaler {
    virtual ~Upscaler() = default;

    // The size to render at for this output size; 0x0 when the mode is not offered.
    virtual VkExtent2D render_size(VkExtent2D output, UpscalerQuality quality) = 0;

    // Before the first evaluate and whenever a size or the mode changes.
    // The GPU must be idle. Does nothing when nothing changed. Forgets the
    // frames before.
    virtual bool resize(VkExtent2D render, VkExtent2D output, UpscalerQuality quality) = 0;

    // Records the upscaling. Afterwards all state of the command buffer
    // (pipelines, descriptor sets, push constants, dynamic state) is lost.
    // On false, `output` holds nothing usable.
    virtual bool evaluate(const UpscalerInputs& in) = 0;
};

// The render size by the factors above, for upscalers without an opinion of
// their own.
VkExtent2D upscaler_render_size(VkExtent2D output, UpscalerQuality quality);

// How many different jitter positions to go through before starting over:
// 8 per output pixel.
uint32_t upscaler_jitter_phases(VkExtent2D render, VkExtent2D output);

// What to add to the texture level of detail, so that textures are as sharp
// as at output size.
float upscaler_mip_bias(VkExtent2D render, VkExtent2D output);
