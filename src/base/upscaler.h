// Rendering fewer pixels than are shown: an upscaler builds the full-size
// picture from the current small one and what it kept of the frames before.
// The interface every upscaler has, and the numbers that go with it.
#pragma once

#include "base/image.h"

#include "base/log.h"

#include <glm/glm.hpp>

#include <algorithm>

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

// So many lines, whatever the modes offer, as wide as the output is; never more than are shown.
VkExtent2D upscaler_size_of_lines(VkExtent2D output, uint32_t lines);

// book-begin: set-up
// Sets an Upscaler or a RayReconstruction up, and says at which size to render. lines: 0 for the size of the mode `quality`; otherwise so many, but
// never fewer than the smallest mode has, since below that nobody has judged the pictures. NVIDIA names five sizes and promises no others. Its library
// takes those in between all the same, but the next one may not. Whatever it refuses, the smallest mode takes over that has at least as many lines.
// False: not even that.
template <typename T>
bool upscaler_set_up(T& upscaler, const char* name, VkExtent2D output, UpscalerQuality quality, uint32_t lines, VkExtent2D& render)
{
    const VkExtent2D wanted = upscaler_size_of_lines(output, lines > 0 ? std::max(lines, upscaler.render_size(output, UpscalerQuality::UltraPerformance).height) : 0);
    if (lines > 0) {
        for (uint32_t mode = kUpscalerQualityCount; mode-- > 0;) {
            quality = static_cast<UpscalerQuality>(mode);
            if (upscaler.render_size(output, quality).height >= wanted.height) break;
        }
        if (upscaler.resize(wanted, output, quality)) {
            render = wanted;
            return true;
        }
    }
    const VkExtent2D size = upscaler.render_size(output, quality);
    if (lines > 0) log_warn("{} refuses to make {}x{} out of {}x{}; the mode '{}' takes over with {}x{}", name, output.width, output.height, wanted.width, wanted.height, upscaler_quality_name(quality), size.width, size.height);
    if (size.width == 0 || !upscaler.resize(size, output, quality)) return false;
    render = size;
    return true;
}
// book-end: set-up

// How many different jitter positions to go through before starting over:
// 8 per output pixel.
uint32_t upscaler_jitter_phases(VkExtent2D render, VkExtent2D output);

// What to add to the texture level of detail, so that textures are as sharp
// as at output size.
float upscaler_mip_bias(VkExtent2D render, VkExtent2D output);
