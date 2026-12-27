// A lake: the water of water.h, where wind blows over it. It is a level surface; its waves are maps of slopes (wind_waves.h). It has passes of its own, because it fills half of
// a view where a pool fills a corner:
//   lake_waves     the waves of this moment, for every renderer
//   lake_light     beside the paths, at render size: what the water mirrors, what lies in it, and what Ray Reconstruction is told of both (lake_paths.slang).
//                  And a few columns of the panorama of the far shore, which the next frames mirror without a ray
//   lake_after     over the finished picture, at full size: the finest waves, and the glitter of the sun (lake_after.slang)
// None of them runs in a frame in which no water can be in the picture.
#pragma once

#include "base/realtime_paths.h"
#include "base/water.h"
#include "base/wind_waves.h"

#include <filesystem>
#include <map>

struct Guides;

constexpr VkExtent2D kAroundSize = {512, 128};              // sky and shore together, for the fine waves
constexpr uint32_t kAroundLevels = 6;
constexpr VkExtent2D kFarShoreSize = {1024, 128};           // of the panorama: 360 degrees by 30
constexpr uint32_t kFarShoreTurns = 32;                     // frames in which it is made anew
constexpr float kFarShoreFrom = 120;                        // metres: what stands closer to the water that mirrors it is found by a ray

struct Lake {
    WindWaves waves;
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE, after_set_layout = VK_NULL_HANDLE, around_set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE, after_layout = VK_NULL_HANDLE, around_layout = VK_NULL_HANDLE;
    std::map<uint32_t, VkPipeline> light, panorama;         // by the features of the paths' shader
    VkPipeline after = VK_NULL_HANDLE, all_around = VK_NULL_HANDLE;
    VkSampler along = VK_NULL_HANDLE, between = VK_NULL_HANDLE, far_and_wide = VK_NULL_HANDLE;
    GpuImage around, daylight[2], calm;                                  // calm: at render size, the waves that the network is shown
    VkImageView around_levels[kAroundLevels] = {};
    GpuBuffer frames[kFramesInFlight], after_frames[kFramesInFlight];
    GpuImage shore[2], shore_away[2], nothing;              // `nothing`: stands where a guide is not wanted
    glm::vec3 taken[2] = {};                                // x, z of where each panorama was taken from; 1: it is complete
    uint32_t in_use = 0, turn = 0, day = 0, shown = 0;               // the one that is mirrored next, which columns come next, and the one that this frame mirrors
    GpuImage depths, edge;
    glm::vec4 depths_place = {}, edge_place = {};           // LakeFrame::depths and edge
    bool fresh = true, fresh_size = true;
};
// model: the file the scene comes from; beside it may lie depths.png, told of in water.txt.
bool lake_create(Gpu& gpu, VkDescriptorSetLayout textures, const Pool& pool, const std::filesystem::path& model, Lake& out);
void lake_destroy(Gpu& gpu, Lake& lake);
bool lake_resize(Gpu& gpu, VkExtent2D drawn, Lake& lake);     // while the GPU is idle

struct LakeNow {
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    uint32_t slot = 0;
    GpuTimers* timers = nullptr;
    double clock = 0;
    uint32_t number = 0, mistake = 0;       // of the frame, since the last cut; a deliberate one
};
// Before anything reads the water of this frame.
void lake_waves(Lake& lake, const LakeNow& now);
// The images that lake_light writes for Ray Reconstruction, before it and before the paths, and once both are done. guides: null without it.
void lake_guides_wanted(const LakeNow& now, const Guides* guides);
void lake_guides_ready(const LakeNow& now, const Guides* guides);
// Right after realtime_paths_draw, of which it reads the frame. features: those of realtime_features. area: where in the picture there may be water.
void lake_light(Gpu& gpu, Lake& lake, const LakeNow& now, const RealtimePaths& paths, uint32_t features, const PathScene& scene, const GBuffer& gbuffer, const GpuImage& hdr, const ViewRays& view,
                VkDeviceAddress motion, const Guides* guides, const VkRect2D& area);
// picture: layout GENERAL, at full size, seen with `whole`; the G-buffer was drawn with `drawn`.
void lake_after(Gpu& gpu, Lake& lake, const LakeNow& now, const RealtimePaths& paths, const GBuffer& gbuffer, const GpuImage& picture, const ViewRays& whole, const ViewRays& drawn,
                const PathScene& scene, const PathLight& light, const VkRect2D& area);
