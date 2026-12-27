// Shadows of moving things that are in the picture when they should be.
//
// Denoisers and upscalers average over many frames, and so a shadow that comes or
// goes is late by a quarter of a second. Here it is taken out of what they get:
// realtime_paths.h finds the light that would arrive without moving things, and
// apart from it what these take away (LightSignals::lost_light). The share of that,
// calm after a few frames and followed along the shadow's own way, is laid over the
// picture when all others are done. Works with every denoiser and upscaler;
// shaders/moving_shadows.slang explains the steps.
#pragma once

#include "base/buffer.h"
#include "base/gbuffer.h"
#include "base/gpu_timers.h"
#include "base/image.h"
#include "base/realtime_paths.h"   // LightSignals, FilteredLight

#include <glm/glm.hpp>

#include <cstdint>

struct MovingShadowSettings {
    uint32_t most_frames = 8;       // in the mean of the share. More: calmer and later
    uint32_t passes = 3;            // that average neighbouring tiles, each reaching twice as far
    float softness = 0.03f;         // metres to average over, per metre to the thing that casts the shadow
    bool show = false;              // what is left of the light, instead of the picture
    uint32_t mistake = 0;           // a deliberate one, see moving_shadows.slang
};
constexpr uint32_t kMaxShadowFrames = 64, kMaxShadowPasses = 5;
MovingShadowSettings moving_shadow_settings_checked(MovingShadowSettings settings);

// Tiles of so many pixels squared; kTile in moving_shadows.slang.
constexpr uint32_t kShadowTile = 4;
constexpr VkExtent2D shadow_tiles(VkExtent2D e) { return {(e.width + kShadowTile - 1) / kShadowTile, (e.height + kShadowTile - 1) / kShadowTile}; }

// Must match ShadowFrame in shaders/moving_shadows.slang.
struct MovingShadowFrame {
    ViewRays view = {}, previous = {};
    glm::vec4 moved = {}, jitter = {};
    glm::uvec4 options = {};
};
// What a frame leaves behind besides images, and the frame that follows.
struct MovingShadowPast {
    bool exists = false;
    uint64_t frame = 0;
    ViewRays view = {};
};
struct MovingShadowNow {
    uint64_t frame = 0;             // counts all frames that are drawn, also those without this
    ViewRays view = {};
    glm::vec2 jitter = {};          // of the projection, in pixels
    VkExtent2D output = {};         // the finished picture
    bool reset = false;             // nothing of the frames before may be used
    bool panes = false;             // LightSignals::pane says where one is
};
MovingShadowFrame moving_shadow_frame(const MovingShadowSettings& checked, const MovingShadowPast& past, const MovingShadowNow& now);

struct MovingShadows {
    VkDescriptorSetLayout empty_layout = VK_NULL_HANDLE, set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline to_tiles = VK_NULL_HANDLE, average_ways = VK_NULL_HANDLE, widen = VK_NULL_HANDLE, remember = VK_NULL_HANDLE,
               find_left = VK_NULL_HANDLE, even = VK_NULL_HANDLE, lay = VK_NULL_HANDLE;
    VkSampler between = VK_NULL_HANDLE;
    GpuBuffer frames[kFramesInFlight];      // MovingShadowFrame

    // Of tiles. `memory` is what a frame leaves for the next one, used in turn.
    struct Memory {
        GpuImage guide, lost, whole;
    } memory[2];
    GpuImage lost[2], whole[2], ways[2];    // the averages go back and forth between these
    // Of pixels: how much of the light is left.
    GpuImage left[2];
    uint32_t newest = 0;
    bool found = false;                     // moving_shadows_find has written this frame's data for moving_shadows_lay
    MovingShadowPast past;                  // `exists`: something was written since the images were made
};

bool moving_shadows_create(Gpu& gpu, MovingShadows& out);
// Also forgets everything. The GPU must be idle. 0x0: only frees the images.
bool moving_shadows_resize(Gpu& gpu, VkExtent2D extent, MovingShadows& shadows);
void moving_shadows_destroy(Gpu& gpu, MovingShadows& shadows);

// Finds what is left of the light in each pixel. After realtime_compose, fog and
// steam (whose share of `hdr` is in its alpha), before the upscaler: `hdr`, in
// GENERAL, gets the sharp edges. light: what realtime_compose was given.
void moving_shadows_find(Gpu& gpu, MovingShadows& shadows, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer,
                         const LightSignals& signals, const FilteredLight& light, const GpuImage& hdr, const MovingShadowNow& now,
                         const MovingShadowSettings& settings);
// And lays it over the finished picture, in GENERAL. In the same frame.
void moving_shadows_lay(MovingShadows& shadows, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer,
                        const GpuImage& picture);
