// The reference path tracer: light that bounces, computed slowly and right.
// Every frame adds samples to a sum that lives as long as nothing changes,
// so the picture gets cleaner the longer the camera stands still. The
// shader is shaders/pathtrace.slang.
#pragma once

#include "base/buffer.h"
#include "base/gbuffer.h"     // ViewRays
#include "base/image.h"
#include "base/environment.h"
#include "base/presenter.h"   // kFramesInFlight
#include "base/ray_pipeline.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <map>
#include <vector>

// EnvironmentRef of shaders/environment.slang as it lies behind an address:
// packed, unlike the one in base/environment.h for push constants.
struct PathEnvironment {
    VkDeviceAddress texels = 0, rows = 0, columns = 0;
    glm::uvec4 size = {};
    glm::vec4 params = {};
};
PathEnvironment path_environment(Gpu& gpu, const Environment& environment);

// book-begin: features
// Ways to trace the same light faster, to be added up (--set rays=N). 0 is
// the reference, pathtrace.slang; the others run pathfast.slang.
enum PathFeature : uint32_t {
    kSideBySide = 1,         // the bands of one sample at the same time
    kQuickCamera = 2,        // camera rays let the hardware pick the triangle first
    kCompactHits = 4,        // each triangle in one piece (compact_triangles.h)
    kLateLight = 8,          // the material's part of the light first, then the rays, then the sky's
    kTextureCones = 16,      // coarser textures after a bounce; needs kCompactHits. Slightly biased
    kOneLight = 32,          // sun or sky by chance, one shadow ray; needs kLateLight. More noise
    kEarlyRoulette = 64,     // paths may end from the second surface on. More noise
    kPipeline = 128,         // a ray tracing pipeline instead of ray queries; includes kLateLight
    kReorder = 256,          // which sorts its invocations after each hit; needs kPipeline
    kAllPathFeatures = 511,
};
// book-end: features
// With everything that some of them need, and without what the GPU cannot do.
uint32_t path_features_checked(uint32_t features, bool can_reorder, bool has_triangles);

struct PathSettings {
    uint32_t bounces = 8;            // surfaces a path touches at most, 1 to kMaxBounces
    uint32_t samples = 0;            // per pixel, then the picture is finished; 0: go on
    uint32_t samples_per_frame = 1;
    uint32_t seed = 0;               // another seed, other random numbers
    float most_light = 0.0f;         // limit for one path's light; 0: none. Darkens the picture: not for references
    uint32_t mistake = 0;            // a deliberate one, see pathtrace.slang
    uint32_t features = 0;           // PathFeature
    bool furnace = false;            // white metal everywhere in uniform light: all should look alike
    bool centred = false;            // every path through its pixel's centre: `view` is jittered, for an upscaler
};

// book-begin: plan
// How much is traced at once. The operating system resets the graphics
// driver when one piece of work keeps the GPU busy for about two seconds, so
// these limits hold whatever the settings say: a number typed into a slider
// arrives unchecked.
constexpr uint32_t kMaxBounces = 16;                     // MAX_BOUNCES in pathtrace.slang
constexpr uint32_t kMaxSamplesPerFrame = 64;
constexpr uint32_t kMaxPathSamples = 1u << 20;           // the sum is a 32-bit float
constexpr uint64_t kMaxPathRaysPerFrame = 100'000'000;
constexpr uint64_t kMaxPathSegmentsPerDispatch = 1'000'000;

// One path is at most `bounces` + 1 segments, and from each surface two more
// rays go to the sun and to the surroundings.
constexpr uint32_t path_segments(uint32_t bounces) { return bounces + 1; }
constexpr uint32_t path_rays(uint32_t bounces) { return 3 * bounces + 1; }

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
// samples, but fewer of them, and then fewer bounces, where the limits
// demand it.
PathSettings path_settings_one_frame(PathSettings settings, VkExtent2D extent);

// The dispatches of the next frame; moves `progress` on.
std::vector<PathBand> path_bands(PathProgress& progress, VkExtent2D extent, const PathSettings& settings);

// Frames until every pixel has this many samples.
uint32_t path_frames(VkExtent2D extent, const PathSettings& settings, uint32_t samples);
// book-end: plan

// Everything that a path meets.
struct PathScene {
    VkAccelerationStructureKHR tlas = VK_NULL_HANDLE;
    VkDescriptorSet textures = VK_NULL_HANDLE;           // of the TextureTable
    VkDeviceAddress vertices = 0, indices = 0, instances = 0, materials = 0;
    PathEnvironment environment;
    VkDeviceAddress triangles = 0, first_triangles = 0;  // compact_triangles.h; 0: not there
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
    glm::vec4 limits = {};           // most light, features, 1 = through the pixel's centre
    VkDeviceAddress vertices = 0, indices = 0, instances = 0, materials = 0;
    VkDeviceAddress counters = 0;
    PathEnvironment environment;
    VkDeviceAddress triangles = 0, first_triangles = 0;
};

// pathfast.slang for one choice of features.
struct FastPaths {
    VkPipeline compute = VK_NULL_HANDLE;
    RayPipeline rays;
    bool usable = false;
};

struct PathTracer {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline trace = VK_NULL_HANDLE, show = VK_NULL_HANDLE;
    std::map<uint32_t, FastPaths> fast;                  // created when first asked for
    GpuBuffer frames[kFramesInFlight];                   // PathFrame
    GpuBuffer counters[kFramesInFlight];                 // read back by the CPU
    GpuImage sum;                                        // light and number of samples, 32-bit float
    bool sum_ready = false;                              // the image has its layout
    PathFrame last;                                      // what the sum was made with
    PathProgress progress;
    uint64_t dropped = 0, gave_up = 0;                   // paths that came to no plain number; rays cut off
    uint32_t asked = 0;                                  // the features last asked for
    bool used = false;
};

bool pathtracer_create(Gpu& gpu, VkDescriptorSetLayout textures, PathTracer& out);
// For a new picture size; starts anew. The GPU must be idle.
bool pathtracer_resize(Gpu& gpu, VkExtent2D extent, PathTracer& tracer);
void pathtracer_destroy(Gpu& gpu, PathTracer& tracer);

// Adds this frame's samples, or starts anew if anything but the number of
// samples has changed since the last call, and writes the mean to `hdr`
// (of the size given to pathtracer_resize, contents undefined before, left
// in GENERAL as written by a compute shader).
void pathtracer_draw(Gpu& gpu, PathTracer& tracer, VkCommandBuffer cmd, uint32_t slot, const PathScene& scene,
                     const ViewRays& view, const PathLight& light, const PathSettings& settings, const GpuImage& hdr);
