// Automatic exposure: how much the light of a picture has to be multiplied to
// be shown well, as a camera or an eye finds out, and how fast it follows.
// Measured on the GPU and used there in the same frame, so nobody waits.
// The same passes find the colour of the light, for whoever wants a white balance.
// shaders/auto_exposure.slang.
#pragma once

#include "base/buffer.h"
#include "base/image.h"

#include <glm/glm.hpp>

#include <cstddef>

struct ExposureSettings {
    // 1: a night comes out as light as a day. 0.8 leaves a fifth of the
    // difference, in stops, so that night stays night.
    float strength = 0.8f;
    float darkest = 0.3f, brightest = 0.05f;   // shares of the pixels that do not count
    float least = -8.0f, most = 6.0f;          // stops
    float lighter = 3.0f, darker = 1.0f;       // speed towards a lighter and a darker scene; per second
    float white = 0.0f;                        // white balance: how much of the way from the colour of lamps to white is gone; 0: it is not looked for
    uint32_t mistake = 0;                      // for tests, see auto_exposure.slang
};
// Every number within its limits, whatever it was.
ExposureSettings exposure_settings_checked(ExposureSettings settings);

// Deliberate mistake: a cut does not end the slow way from the old picture.
constexpr uint32_t kBreakSlowCut = 115;

// Must match Memory in shaders/auto_exposure.slang.
constexpr uint32_t kExposureBins = 128, kExposureCopies = 8;
struct ExposureMemory {
    uint32_t counted[kExposureBins * kExposureCopies];
    uint32_t histogram[kExposureBins];
    // What local_tone.slang calls Eye:
    float stops, factor;
    float seen, low;    // brightness of the scene and of its darker part, log2 of the light, before exposure; followed as slowly as the stops
    float warm;                  // how much warmer than white its light is, in stops along the line of lamps
    float red, green, blue;      // factors that take away a part of that; only with a white balance
    int32_t greyness[kExposureBins * kExposureCopies], warmth[kExposureBins * kExposureCopies];
    int32_t grey[kExposureBins], warm_grey[kExposureBins];
};
// Must match Push there.
struct ExposurePush {
    VkDeviceAddress memory, report;
    glm::uvec2 picture;
    float darkest, brightest;
    float strength;
    float least, most;
    float to_lighter, to_darker;
    float white;
    uint32_t mistake;
    uint32_t unused;
};
// at_once: first frame or cut. The addresses are left to the caller.
ExposurePush exposure_push(VkExtent2D picture, const ExposureSettings& settings, float dt, bool at_once);

struct AutoExposure {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline measure = VK_NULL_HANDLE, gather = VK_NULL_HANDLE, adapt = VK_NULL_HANDLE;
    VkSampler sampler = VK_NULL_HANDLE;
    GpuBuffer memory;                        // one, not one per frame slot: every frame goes on from the one before
    GpuBuffer reports[kFramesInFlight];      // for the CPU
    bool fresh = true;                       // was not used in the frame before
    // Of the newest frame that has finished; for the panel, and for upscalers,
    // which only need to know about how bright the picture will be.
    float stops = 0.0f, brightness = 0.0f;
};

bool auto_exposure_create(Gpu& gpu, AutoExposure& out);
void auto_exposure_destroy(Gpu& gpu, AutoExposure& exposure);

// Records the passes. `hdr`: SHADER_READ_ONLY_OPTIMAL and readable by compute
// shaders. Returns the address of a float, readable by fragment shaders: the
// factor for this very picture. In a frame without it, set `fresh`. With a strength of 0 it only looks: what it has seen lies at
// exposure_eye, readable by compute shaders behind a barrier, and the factors of the white balance at exposure_white, as the exposure is.
VkDeviceAddress auto_exposure_draw(Gpu& gpu, AutoExposure& exposure, VkCommandBuffer cmd, uint32_t slot, const GpuImage& hdr,
                                   const ExposureSettings& settings, float dt, bool cut);
inline VkDeviceAddress exposure_eye(const AutoExposure& exposure) { return exposure.memory.address + offsetof(ExposureMemory, stops); }
inline VkDeviceAddress exposure_white(const AutoExposure& exposure) { return exposure.memory.address + offsetof(ExposureMemory, red); }
