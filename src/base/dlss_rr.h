// NVIDIA DLSS Ray Reconstruction: removes the noise of ray-traced light and
// enlarges the picture, in one step and in place of DLSS Super Resolution.
// Besides the noisy picture it wants to know, free of noise, what the
// surfaces are like. As optional as DLSS itself (dlss.h): where it cannot be
// had, there is a reason and no error.
#pragma once

#include "base/gpu.h"
#include "base/upscaler.h"

#include <glm/glm.hpp>

#include <array>
#include <memory>
#include <string>
#include <vector>

// book-begin: inputs
// One frame. Everything but `frame.output` is at render size.
//
// Layouts, usage flags and waiting: as for UpscalerInputs, that is SAMPLED
// and SHADER_READ_ONLY_OPTIMAL for what is read, kUpscalerOutputUsage and
// GENERAL for the output.
//
// Whoever made the light does not matter. All that is asked of it: random
// numbers that are independent from pixel to pixel and from frame to frame,
// and rays through the middle of each pixel of the jittered picture.
struct RayReconstructionInputs {
    // `color` is the noisy light, linear, with the surfaces' colours in it and
    // with what glows and the sky. `exposure` is not used: Ray Reconstruction
    // has no such input (guide 3.7).
    UpscalerInputs frame;

    // The guides. Linear, not sRGB; any float or UNORM format.
    GpuImage* diffuse_albedo = nullptr;     // rgb: share of light scattered back; sky 0.5
    GpuImage* specular_albedo = nullptr;    // rgb: share of light mirrored towards the viewer; sky 0
    GpuImage* normal_roughness = nullptr;   // R16G16B16A16_SFLOAT; xyz: shading normal in the world, unit
                                            // length, no 0..1 packing; w: roughness as painted, not squared; sky 0

    // How what is seen *in* a surface moves. At most one of the two; without
    // either, reflections are taken to move with their surface.
    GpuImage* specular_distance = nullptr;  // R16_SFLOAT or R32_SFLOAT, metres in the world from the surface to what
                                            // it mirrors; nothing there: kNoReflection
    GpuImage* specular_motion = nullptr;    // R16G16_SFLOAT, as `motion`, for the mirrored thing
    // R16G16B16A16_SFLOAT, of the size of `color` and not part of it: light that is only enlarged and then added, without being denoised or remembered. The library calls it
    // a layer of transparent things: it covers what is behind it as far as its alpha says, which is 0 here. Or null.
    const GpuImage* laid_over = nullptr;

    // Needed with specular_distance only. As the renderer uses them, but
    // without jitter: world to view, and view to clip with reversed infinite
    // depth and y down.
    glm::mat4 view = glm::mat4(1.0f), proj = glm::mat4(1.0f);
};
// book-end: inputs

constexpr float kNoReflection = 65504.0f;   // the largest 16-bit float, as the guide asks (3.4.9)

// It advises at least 32 different jitters (guide 3.6), also where 8 would do
// for an upscaler.
constexpr uint32_t kRayReconstructionJitters = 32;

// Destroy it before the Gpu it was created with, and only while the GPU is
// idle. The functions are those of Upscaler.
struct RayReconstruction {
    virtual ~RayReconstruction() = default;
    virtual VkExtent2D render_size(VkExtent2D output, UpscalerQuality quality) = 0;
    virtual bool resize(VkExtent2D render, VkExtent2D output, UpscalerQuality quality) = 0;
    virtual bool evaluate(const RayReconstructionInputs& in) = 0;
    // GPU memory that NGX says it holds for this feature, in bytes; 0 if it does not say.
    virtual uint64_t memory() = 0;
};

// Like dlss_create, and may exist beside it.
std::unique_ptr<RayReconstruction> dlss_rr_create(Gpu& gpu, std::string& why_not, bool verbose = false);

// For gpu_create, like the one in dlss.h.
std::vector<std::string> dlss_rr_device_extensions(VkPhysicalDevice device);

// A matrix of ours in the order of numbers in which Ray Reconstruction reads
// one. The derivation is in dlss_rr.cpp.
std::array<float, 16> dlss_rr_matrix(const glm::mat4& m);
// The same for the projection, whose y Ray Reconstruction wants to point up.
std::array<float, 16> dlss_rr_projection(glm::mat4 proj);
