// The reference path tracer: light that bounces, computed slowly and right.
// Every frame adds samples to a sum that lives as long as nothing changes,
// so the picture gets cleaner the longer the camera stands still. The
// shader is shaders/pathtrace.slang.
#pragma once

#include "base/buffer.h"
#include "base/gbuffer.h"     // ViewRays
#include "base/image.h"
#include "base/environment.h"
#include "base/fast_paths.h"
#include "base/light_list.h"
#include "base/panes.h"
#include "base/day_sky.h"     // AirNearData
#include "base/moving.h"      // WaysRef
#include "base/presenter.h"   // kFramesInFlight
#include "base/rain_data.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

// EnvironmentRef of shaders/environment.slang as it lies behind an address:
// packed, unlike the one in base/environment.h for push constants.
struct PathEnvironment {
    VkDeviceAddress texels = 0, rows = 0, columns = 0;
    glm::uvec4 size = {};
    glm::vec4 params = {};
};
PathEnvironment path_environment(Gpu& gpu, const Environment& environment);

struct PathSettings {
    uint32_t bounces = 8;            // surfaces that scatter a path at most, 1 to kMaxBounces
    uint32_t samples = 0;            // per pixel, then the picture is finished; 0: go on
    uint32_t samples_per_frame = 1;
    uint32_t seed = 0;               // another seed, other random numbers
    float most_light = 0.0f;         // limit for one path's light; 0: none. Darkens the picture: not for references
    uint32_t mistake = 0;            // a deliberate one, see pathtrace.slang
    uint32_t features = 0;           // FastFeature; 0: the reference, pathtrace.slang
    uint32_t light_candidates = 0;   // points on lamps looked at per surface, see light_list.h; 0: lamps are found by chance
    bool panes = false;              // there is thin glass, or a clear body; pathtracer_draw looks for itself
    bool furnace = false;            // white metal everywhere in uniform light: all should look alike
    bool sun_by_chance = false;      // behind clear bodies the sun is found by chance only, bent as it should be, and very noisy unless it is large
    bool centred = false;            // every path through its pixel's centre: `view` is jittered, for an upscaler
    bool one_frame = false;          // a whole picture in every frame; set by path_settings_one_frame
};

// book-begin: plan
// How much is traced at once. The operating system resets the graphics
// driver when one piece of work keeps the GPU busy for about two seconds, so
// these limits hold whatever the settings say: a number typed into a slider
// arrives unchecked.
constexpr uint32_t kMaxBounces = 16;                     // MAX_BOUNCES in pathtrace.slang
constexpr uint32_t kMaxSamplesPerFrame = 64;
constexpr uint32_t kMaxPathSamples = 1u << 20;           // the sum is a 32-bit float
constexpr uint64_t kMaxPathRaysPerFrame = 100'000'000;   // while a picture grows over many frames
// Where every frame is a picture of its own it cannot wait for the next one,
// so what is too much would be missing. 28 rays for each pixel of 3840x2160:
// the usual settings fit in, and only the unusual ones are cut. The driver is
// protected by the limit for one dispatch, not by this one.
constexpr uint64_t kMaxPictureRays = 240'000'000;
constexpr uint64_t kMaxPathSegmentsPerDispatch = 1'000'000;

// One path is at most `bounces` + 1 segments, and from each surface two more
// rays go to the sun and to the surroundings. Where lamps are chosen, one more
// goes to a lamp, and looking at eight of them counts as much as a ray; a
// path's segments then count for more, in the same proportion.
constexpr uint32_t lamp_rays(uint32_t candidates) { return candidates > 0 ? 1 + (candidates + 7) / 8 : 0; }
constexpr uint32_t path_rays(uint32_t bounces, uint32_t light_candidates = 0)
{
    return 3 * bounces + 1 + bounces * lamp_rays(light_candidates);
}
// At each pane and each face of a clear body that it passes, a ray is traced anew. So many in a row are allowed
// for in every dispatch; MAX_PANES + 1 of them, as rare as they are, take three times as long.
constexpr uint32_t kPanesInARow = 3;
constexpr uint32_t path_segments(uint32_t bounces, uint32_t light_candidates = 0)
{
    const uint32_t usual = path_rays(bounces);
    return ((bounces + 1) * path_rays(bounces, light_candidates) + usual - 1) / usual;
}

// Where the sum stands: `sample` samples in every pixel, one more in the
// first `row` rows.
struct PathProgress {
    uint32_t sample = 0, row = 0;
};
// One dispatch: these rows, one sample per pixel.
struct PathBand {
    uint32_t first_row = 0, row_count = 0, sample = 0;
};
PathSettings path_settings_checked(PathSettings settings);

// For a picture that is begun and finished in one frame: samples_per_frame
// samples, but where kMaxPictureRays demands it fewer of them, then lamps
// found by chance, and fewer bounces only at last: those lose light.
PathSettings path_settings_one_frame(PathSettings settings, VkExtent2D extent);
// What was left out of that, in words for the log and the panel. Empty: nothing.
std::string path_settings_less(const PathSettings& wanted, const PathSettings& traced);

// The dispatches of the next frame; moves `progress` on.
std::vector<PathBand> path_bands(PathProgress& progress, VkExtent2D extent, const PathSettings& settings);

// Frames until every pixel has this many samples.
uint32_t path_frames(VkExtent2D extent, const PathSettings& settings, uint32_t samples);
// book-end: plan

// Deliberate mistakes on this side; the shader's are listed in pathtrace.slang.
constexpr uint32_t kBreakUnbent = 165;      // triangles in one piece: those of deformed objects are taken as they were loaded
constexpr uint32_t kBreakNotPlaced = 104;   // triangles in one piece: those of moving objects, and of repeated ones, stay where the file has them
constexpr uint32_t kBreakOldSum = 107;      // something has moved, and the sum goes on
constexpr uint32_t kBreakRowsMissing = 240; // groups of half the height, but no more of them: half of each band stays empty

// Everything that a path meets.
struct PathScene {
    VkAccelerationStructureKHR tlas = VK_NULL_HANDLE;
    VkDescriptorSet textures = VK_NULL_HANDLE;           // of the TextureTable
    VkDeviceAddress vertices = 0, indices = 0, instances = 0, materials = 0;
    PathEnvironment environment;
    VkDeviceAddress triangles = 0, first_triangles = 0;  // FastTriangles; 0: not there
    bool shared_triangles = false;                       // FastTriangles::placed
    LightListRef lights;                                 // may be empty
    RainData rain;                                       // for the rings on puddles
    bool deforms = false;                                // something in it has a skin that moves
    bool clear = false;                                  // there are clear bodies: solid glass, water
    std::vector<VkRect2D> clear_areas, pool_areas;       //   in this frame at most here on the screen, those in the pool's own water apart; for real-time paths
    VkDeviceAddress water = 0;                           // the pool among them, if one is known (water.h),
    uint32_t water_moment = 0;                           //   and this number changes whenever its surface has
    bool leaves = false;                                 // there are leaves that light goes through, or things without a skin
    bool panes = false;                                  // there is thin glass,
    std::vector<VkRect2D> pane_areas;                    //   and in this frame at most here (panes.h),
    PaneSheets pane_sheets;                              //   on the screen and in the world; for real-time paths
    bool moves = false;                                  // something in it does,
    uint32_t version = 0;                                //   and this number changes whenever it has
    WaysRef ways;                                        // how far things have come that rays meet
    AirNearData air;                                     // between the things, only with a time of day
    CloudShade shade;                                    // where clouds take the sun away
};
struct PathLight {
    glm::vec4 to_sun = {};           // xyz: unit vector, w: the sun's apparent radius, as a tangent; 0: a point
    glm::vec4 sun_light = {};        // rgb: light arriving from the sun, w: strength of the environment
};

// Must match PathFrame in shaders/pathtrace.slang.
struct PathFrame {
    ViewRays view = {};
    PathLight light;
    glm::uvec4 options = {};         // bounces, seed, mistake, furnace
    glm::vec4 limits = {};           // most light, features, 1 = through the pixel's centre, PathScene::version
    VkDeviceAddress vertices = 0, indices = 0, instances = 0, materials = 0;
    VkDeviceAddress counters = 0;
    PathEnvironment environment;
    VkDeviceAddress triangles = 0, first_triangles = 0;
    LightListRef lights;
    RainData rain;
    VkDeviceAddress water = 0;       // WaterData of this frame; 0: no pool
    uint32_t behind_glass = 0, water_moment = 0;     // 1: the sun is found there by chance only; 2: there is a pool
    AirNearData air;
    CloudShade shade;
};
// What pathfast.slang and realtime_paths.slang are told besides FastFeature:
// lamps are chosen on purpose.
constexpr uint32_t kLampsInShader = 256;
constexpr uint32_t kWetInShader = 8192;     // if rain has made something wet (RainData::wet); dry scenes keep their shader
constexpr uint32_t kPanesInShader = 16384;  // there is thin glass (shaders/glass.slang)
constexpr uint32_t kClearInShader = 131072; // there are clear bodies (shaders/clear.slang)
constexpr uint32_t kLeavesInShader = 524288;    // there are leaves that light goes through, or things without a skin (shaders/leaves.slang)
constexpr uint32_t kPoolAlone = 262144;     // clear_paths.slang for the pixels of the pool, and for no others

struct PathTracer {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline trace = VK_NULL_HANDLE, show = VK_NULL_HANDLE;
    std::map<uint32_t, VkPipeline> fast;                 // pathfast.slang by features, created when first asked for
    GpuBuffer frames[kFramesInFlight];                   // PathFrame
    GpuBuffer counters[kFramesInFlight];                 // read back by the CPU
    GpuImage sum;                                        // light and number of samples, 32-bit float
    bool sum_ready = false;                              // the image has its layout
    PathFrame last;                                      // what the sum was made with
    PathProgress progress;
    uint64_t dropped = 0, gave_up = 0;                   // paths that came to no plain number; rays cut off
    bool used = false;
};

bool pathtracer_create(Gpu& gpu, VkDescriptorSetLayout textures, PathTracer& out);
// For a new picture size; starts anew. The GPU must be idle.
bool pathtracer_resize(Gpu& gpu, VkExtent2D extent, PathTracer& tracer);
// Brings `dropped` and `gave_up` up to date with the last frames too. The GPU
// must be idle.
void pathtracer_collect(Gpu& gpu, PathTracer& tracer);
void pathtracer_destroy(Gpu& gpu, PathTracer& tracer);

// Adds this frame's samples, or starts anew if anything but the number of
// samples has changed since the last call, and writes the mean to `hdr`
// (of the size given to pathtracer_resize, contents undefined before, left
// in GENERAL as written by a compute shader).
void pathtracer_draw(Gpu& gpu, PathTracer& tracer, VkCommandBuffer cmd, uint32_t slot, const PathScene& scene,
                     const ViewRays& view, const PathLight& light, const PathSettings& settings, const GpuImage& hdr);
