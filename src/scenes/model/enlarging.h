// Everything up to the light is drawn at a smaller size, and shifted by a fraction of a pixel in every frame. Here the finished light becomes a picture
// of the full size: by our own anti-aliasing, by NVIDIA's DLSS, or by its Ray Reconstruction, which takes the noise away as well.
#pragma once

#include "scenes/model/model_frame.h"
#include "scenes/model/this_frame.h"

#include "base/dlss_rr.h"
#include "base/guides.h"
#include "base/taa.h"
#include "base/upscaler.h"

#include <memory>
#include <string>

struct ModelSettings;

// What is asked for, as far as the images depend on it.
struct EnlargingWish {
    UpscalerKind kind = UpscalerKind::None;
    int quality = 0;
    uint32_t lines = 0;                     // to render, instead of what `quality` says; 0: as it says
    float scale = 1.0f;
    bool paths = false;                     // Ray Reconstruction of path-traced light: without it there is no upscaling at all
    bool operator==(const EnlargingWish&) const = default;
};

struct Enlarging {
    UpscalerKind kind = UpscalerKind::None;          // what is really used
    Taa taa;
    std::unique_ptr<Upscaler> dlss;                  // started when first asked for
    bool no_dlss = false;                            // then our own takes its place
    std::unique_ptr<RayReconstruction> reconstruction;    // the same
    bool no_reconstruction = false;                  // then DLSS does, or for path-traced light nothing
    const GpuImage* laid_over = nullptr;             // light of this frame that Ray Reconstruction only enlarges (realtime_lay_over), in GENERAL; or null
    Guides guides;                                   // its images exist while Ray Reconstruction is used
    GpuImage picture;                                // HDR, of the full size; exists while there is an upscaler
    VkExtent2D output = {};
    glm::vec2 jitter = {}, previous_jitter = {};     // pixels
    glm::vec4 depth_terms = {};                      // of this frame, see previous_depth_terms
    glm::vec3 depth_of_moved = {};
};
bool enlarging_create(Gpu& gpu, VkDescriptorSetLayout textures, Enlarging& out);
void enlarging_destroy(Gpu& gpu, Enlarging& e);

// adding_up: the exact mean of many frames, for which nothing is enlarged.
EnlargingWish enlarging_wanted(const Enlarging& e, const ModelSettings& settings, bool adding_up);
// If somebody has started it already; or if that has failed, and why.
void enlarging_take(Enlarging& e, std::unique_ptr<RayReconstruction> started, const std::string& why_not);
// For a new size, or another wish, with an idle GPU. drawn_into: the picture is a target for the rasterizer, too. Says at which size to render.
bool enlarging_resize(Gpu& gpu, Enlarging& e, const EnlargingWish& wish, VkExtent2D output, bool drawn_into, VkExtent2D& render);

// The frame as the passes before the upscaler see it. number: frames since the last cut.
SceneFrame at_render_size(Enlarging& e, const SceneFrame& output, VkExtent2D render, uint64_t number, bool adding_up);
// How everything moves between two frames, and which level of the textures is sharp enough.
void add_motion(Enlarging& e, const SceneFrame& frame, const ModelSettings& settings, FrameData& data);

// From `hdr` at render size (GENERAL) to `picture`, which it returns: in GENERAL, written by compute shaders or cleared. moves: the G-buffer has `moved`.
const GpuImage& enlarge(Enlarging& e, const ThisFrame& now, GpuImage& hdr, GBuffer& gbuffer, bool moves, const ModelSettings& settings);
