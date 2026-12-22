// Path-traced light in real time: from every surface in the G-buffer one ray
// to the sun and one path of a few bounces. The result is noisy light in
// three images, made to be filtered: by base/denoiser.h, or by anything else
// that wants the same (NVIDIA's Ray Reconstruction). realtime_compose then
// puts the picture together. Shaders: realtime_paths.slang,
// realtime_compose.slang. How right it is, pathtracer.h can tell.
#pragma once

#include "base/buffer.h"
#include "base/gbuffer.h"
#include "base/image.h"
#include "base/pathtracer.h"   // PathScene, PathLight, PathFrame

#include <cstdint>
#include <map>
#include <vector>

// book-begin: signals
// One frame's light, at the size of the G-buffer.
//
// All three are in the layout GENERAL between passes, usable as sampled and as
// storage images, and are written by compute shaders. Undefined before the
// first realtime_paths_draw after a resize, complete after each. Linear
// light, no exposure, no limit on brightness but that of the format; never
// NaN, infinite or negative. Pixels with nothing but sky hold 0 everywhere.
// The noise is different in every frame, and the picture is shifted by the
// frame's jitter like the G-buffer.
//
// The pixel's colour is, with material_shares from material_split.slang,
//     emission + diffuse_light.rgb * shares.diffuse + specular_light.rgb * shares.specular
//              + sun_visibility * brdf * cosine * sunlight
// and the mean of that over many frames is what the reference path tracer
// shows, for the same number of bounces and without a limit on light.
struct LightSignals {
    // R16G16B16A16_SFLOAT. rgb: light from the sky, from other surfaces and
    // from glowing things, scattered by the visible surface, divided by its
    // diffuse share. Direct sunlight is not in it.
    // a: metres to the first thing the path met; kSkyDistance: it met
    // nothing; 0: not known.
    GpuImage diffuse_light;
    // R16G16B16A16_SFLOAT. The same for the mirrored part, divided by the
    // specular share. a: as above, but 0 if the path did not go where the
    // surface mirrors to: then this frame says nothing about the distance.
    GpuImage specular_light;
    // R32_SFLOAT. 1 if the ray to a random point of the sun met nothing, else
    // 0. With a sun of size 0 there is no noise in it.
    GpuImage sun_visibility;
};
constexpr float kSkyDistance = 60000.0f;   // SKY_DISTANCE in realtime_paths.slang
// book-end: signals

enum class NoisePattern : uint32_t { Independent, Even };   // Even: see noise_pattern.slang

struct RealtimeSettings {
    uint32_t bounces = 3;           // surfaces a path touches at most, the visible one included
    NoisePattern noise = NoisePattern::Even;
    bool sky_ray = true;            // from the visible surface, one ray to a bright part of the sky
    uint32_t light_rays = 1;        // from later surfaces. 0: to the sun, 1: one to the sun or the sky, 2: one to each
    float most_light = 0.0f;        // limit for the light a path brings; 0: none. Darkens, but spares the filter bright dots
    uint32_t seed = 0;
    uint32_t mistake = 0;           // a deliberate one, see realtime_frame.slang
    uint32_t features = 0;          // FastFeature; what concerns hits is used here, see fast_paths.h
};

// book-begin: plan
// Limits that hold whatever the settings say, see pathtracer.h.
constexpr uint32_t kMaxRealtimeBounces = 16;   // MAX_REALTIME_BOUNCES in realtime_paths.slang
// Rays per pixel at most: to the sun and the sky from the visible surface;
// then per bounce one onwards and `light_rays` (at least one) to lights,
// where the last bounce only looks for the sky.
constexpr uint32_t realtime_rays(uint32_t bounces, uint32_t light_rays)
{
    return 2 + bounces + (bounces - 1) * (light_rays > 1 ? 2 : 1);
}
// Within the limits, and with fewer bounces if the picture is so large that
// one frame would trace more than kMaxPathRaysPerFrame.
RealtimeSettings realtime_settings_checked(RealtimeSettings settings, VkExtent2D extent);
// The rows of one frame in portions of at most kMaxPathSegmentsPerDispatch.
std::vector<PathBand> realtime_bands(VkExtent2D extent, const RealtimeSettings& settings);
// book-end: plan

// Must match RealtimeFrame in shaders/realtime_frame.slang.
struct RealtimeFrame {
    PathFrame paths;
    glm::uvec4 options = {};        // frame, noise pattern, sky ray, light rays
    glm::uvec4 show = {};           // debug view, pictures in the sum
};

struct RealtimePaths {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    std::map<uint32_t, VkPipeline> trace;  // by what is on of FastFeature; created when first asked for, 0 at once
    VkPipeline compose = VK_NULL_HANDLE;
    GpuBuffer frames[kFramesInFlight];     // RealtimeFrame
    GpuBuffer counters[kFramesInFlight];   // PathCounters
    LightSignals signals;
    GpuImage sum;                          // 32-bit float; exists once it was asked for
    bool fresh = true;                     // the images have no layout yet
    uint32_t in_sum = 0;                   // pictures added up
    uint64_t dropped = 0, gave_up = 0;     // as in PathTracer
};

bool realtime_paths_create(Gpu& gpu, VkDescriptorSetLayout textures, RealtimePaths& out);
// The GPU must be idle. 0x0: only frees the images, while nothing is drawn.
bool realtime_paths_resize(Gpu& gpu, VkExtent2D extent, RealtimePaths& paths);
void realtime_paths_destroy(Gpu& gpu, RealtimePaths& paths);

// Fills `signals`. The G-buffer must be readable (gbuffer_end). `hdr` is only
// bound, not used. frame: counts up; restarts after a cut.
void realtime_paths_draw(Gpu& gpu, RealtimePaths& paths, VkCommandBuffer cmd, uint32_t slot, const PathScene& scene,
                         const GBuffer& gbuffer, const GpuImage& hdr, const ViewRays& view, const PathLight& light,
                         uint32_t frame, const RealtimeSettings& settings);

// The light that realtime_compose uses: the signals as they are, or what a
// filter made of them. history: frames in alpha, for debug view 15.
struct FilteredLight {
    const GpuImage *diffuse = nullptr, *specular = nullptr, *sun = nullptr, *history = nullptr;
};
FilteredLight unfiltered(const RealtimePaths& paths);

// Adds light and sky to the emission in `hdr` (layout GENERAL, and it stays
// that). In the same frame, after realtime_paths_draw. view: 0, or a debug
// view from 9 on (realtime_compose.slang). add_up: show the mean of all
// frames since the last resize, for tests with a still camera; not to be
// switched without a resize.
bool realtime_compose(Gpu& gpu, RealtimePaths& paths, VkCommandBuffer cmd, uint32_t slot, const GBuffer& gbuffer,
                      const GpuImage& hdr, const FilteredLight& light, uint32_t view, bool add_up);
