// Our own denoiser: makes a calm picture of the noisy light that
// base/realtime_paths.h produces, from earlier frames and from neighbouring
// pixels. Works on every GPU; shaders/denoise.slang explains the steps.
#pragma once

#include "base/buffer.h"
#include "base/gbuffer.h"
#include "base/gpu_timers.h"
#include "base/image.h"
#include "base/realtime_paths.h"   // LightSignals, FilteredLight

#include <glm/glm.hpp>

#include <cstdint>

// What it does beyond adding up frames; to be combined. The numbers are those
// of --set denoise_steps=N and of denoise.slang.
enum DenoiseStage : uint32_t {
    kFilterNeighbours = 1,
    kRepairShort = 2,       // places that have just come into view borrow from around them
    kAntiLag = 4,           // light that has changed replaces the old light sooner
    kMirrorMotion = 8,      // mirrored things are followed as what they are, not with their mirror
    kByPixel = 16,          // history belongs to a pixel, not to the place in it that the jitter chose
    kSharpPast = 32,        // earlier frames are read with curves instead of straight lines
    kAllDenoiseStages = 63,
};

struct DenoiserSettings {
    uint32_t stages = kAllDenoiseStages;
    uint32_t most_frames = 32;      // in the mean. More: calmer and slower to react
    uint32_t passes = 4;            // of the filter, each reaching twice as far
    float difference = 3.0f;        // how unlike a neighbour may be, in standard deviations
    float old_light = 3.0f;         // how far old light may be off, in standard errors, before it counts as changed
    uint32_t mistake = 0;           // a deliberate one, see denoise.slang
};
constexpr uint32_t kMaxDenoiserFrames = 1024, kMaxFilterPasses = 6;
DenoiserSettings denoiser_settings_checked(DenoiserSettings settings);

// Must match DenoiseFrame in shaders/denoise.slang.
struct DenoiseFrame {
    ViewRays view = {}, previous = {};
    glm::vec4 moved = {}, jitter = {};
    glm::uvec4 options = {};
    glm::vec4 strength = {};
};

// What a frame leaves behind besides images.
struct DenoiserPast {
    bool exists = false;
    uint64_t frame = 0;
    ViewRays view = {};
    glm::vec2 jitter = {};
    bool mirrors = false;
};
// The frame to be denoised.
struct DenoiserNow {
    uint64_t frame = 0;                    // counts all frames that are drawn, also those without a denoiser
    ViewRays view = {};
    glm::vec2 jitter = {};                 // of the projection, in pixels
    bool mirrors = false;                  // the signals hold what smooth surfaces show
    bool panes = false;                    // and what thin glass does
    float sun_radius = 0;                  // tangent of the angle; 0: its shadows are exact and stay as they are
    bool reset = false;                    // nothing of the frames before may be used
};
// The past counts if it is that of the frame just before this one, and if its
// light was split between mirrors and what they show in the same way.
bool denoiser_remembers(const DenoiserPast& past, const DenoiserNow& now);
DenoiseFrame denoise_frame(const DenoiserSettings& checked, const DenoiserPast& past, const DenoiserNow& now, bool things_move);

struct Denoiser {
    VkDescriptorSetLayout empty_layout = VK_NULL_HANDLE, set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline accumulate = VK_NULL_HANDLE, repair = VK_NULL_HANDLE, filter = VK_NULL_HANDLE, sun = VK_NULL_HANDLE;
    GpuBuffer frames[kFramesInFlight];     // DenoiseFrame

    // What a frame leaves for the next one. Two of each, used in turn in the
    // order of the frames, not of the frame slots. 40 bytes per pixel each.
    struct Memory {
        GpuImage guide, diffuse, specular, spread, quick;
    } memory[2];
    GpuImage diffuse[2], specular[2];      // the filter goes back and forth between these
    GpuImage sun_visibility;
    uint32_t newest = 0;
    DenoiserPast past;                     // `exists`: something was written since the images were made
};

bool denoiser_create(Gpu& gpu, Denoiser& out);
// Also forgets everything. The GPU must be idle. 0x0: only frees the images.
bool denoiser_resize(Gpu& gpu, VkExtent2D extent, Denoiser& denoiser);
void denoiser_destroy(Gpu& gpu, Denoiser& denoiser);

struct DenoiserInputs {
    const LightSignals* signals = nullptr;
    const GBuffer* gbuffer = nullptr;      // with motion; readable by compute shaders
    const GpuImage* hdr = nullptr;         // bound with the G-buffer, not used
    DenoiserNow now;
};

// The result is in images of the denoiser, or, for the sun, possibly of
// `signals`, valid until the next call. In alpha of `history`: how many
// frames are in the mean.
FilteredLight denoise(Gpu& gpu, Denoiser& denoiser, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers,
                      const DenoiserInputs& inputs, const DenoiserSettings& settings);
