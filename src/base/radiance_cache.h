// A memory for light in the world: small pieces of surface keep the light they
// send back, a few paths per frame refresh it, and all other paths may end
// where they find it instead of going on. Fast and slightly wrong: light is
// smeared over a cell and a few frames old. The reference never uses it.
//
// How to use it, with any path tracer:
//   radiance_cache_create once, radiance_cache_destroy at the end;
//   radiance_cache_update every frame, before the paths. It returns the
//   address to put into PathScene::cache; 0 there means: no cache.
//   In the shader `import radiance_cache` and ask cache_ends_path at every
//   surface but the first (see pathfast.slang).
// The shaders are shaders/radiance_cache.slang (the table) and
// shaders/cachefill.slang (the paths that fill it).
#pragma once

#include "base/buffer.h"
#include "base/gpu_timers.h"
#include "base/image.h"
#include "base/pathtracer.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <map>
#include <string>
#include <string_view>

// book-begin: settings
struct CacheSettings {
    uint32_t cells = 1u << 20;      // a power of two; 36 bytes each
    uint32_t every = 5;             // one path per block of so many pixels squared fills the cache
    float cell = 0.03f;             // side of a cell at a distance of 1 m; between half of that and all
    float smallest = 0.02f;         // metres
    float frames = 16.0f;           // how long light is remembered while nothing changes
    float samples = 4.0f;           // a cell needs so many before it is read
    float roughness = 0.4f;         // smoother surfaces are neither stored nor read
};
// book-end: settings
constexpr uint32_t kCacheBucket = 8;                                   // CACHE_BUCKET in radiance_cache.slang
constexpr uint32_t kMinCacheCells = 1u << 10, kMaxCacheCells = 1u << 22;
constexpr uint32_t kMaxCacheEvery = 16;
constexpr uint32_t kCacheMostStops = 7;                                // MOST_STOPS in cachefill.slang: a path meets one surface before and one after

// Whatever was typed in, to what can be done. cells: rounded up to a power of two.
CacheSettings cache_settings_checked(CacheSettings settings);
// Sets one of them by its name (cache_cells, cache_every, cache_size,
// cache_smallest, cache_frames, cache_samples, cache_roughness); false: none of these.
bool cache_set(CacheSettings& settings, std::string_view name, float value);

// The share of its older samples that a cell keeps for the next frame. The
// CPU knows when the light changes, and by how much; the cache then forgets
// faster, down to 0 after a jump.
float cache_kept(const PathLight& before, const PathLight& now, float frames);

// One path per block: the picture of these paths, traced in bands as any other.
VkExtent2D cache_fill_extent(VkExtent2D extent, const CacheSettings& settings);
std::vector<PathBand> cache_fill_bands(VkExtent2D extent, const CacheSettings& settings, uint32_t light_candidates = 0);

// Must match CacheFrame in shaders/radiance_cache.slang.
struct CacheFrame {
    VkDeviceAddress keys = 0, sums = 0, light = 0, counters = 0;
    glm::vec4 camera = {};          // xyz: where it stands, w: side of a cell per metre
    glm::vec4 rules = {};           // smallest cell, share kept, samples needed, roughness needed
    glm::uvec4 options = {};        // buckets - 1, deliberate mistake, number of the frame, pixels per block side
};
// Everything but the addresses.
CacheFrame cache_frame(const CacheSettings& settings, glm::vec3 camera, float kept, uint32_t mistake, uint32_t frame);

enum class CacheView { None = 0, Cells = 1, Light = 2 };

struct RadianceCache {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline resolve = VK_NULL_HANDLE, show = VK_NULL_HANDLE;
    std::map<uint32_t, VkPipeline> fill; // by features, as PathTracer::fast
    CacheSettings settings;              // those of the buffers below
    GpuBuffer keys, sums, light;
    GpuBuffer frames[kFramesInFlight];   // PathFrame, then CacheFrame
    GpuBuffer counters[kFramesInFlight]; // read back by the CPU
    bool empty = false;                  // must be cleared before it is used
    PathLight last_light;
    uint32_t last_mistake = 0;
    uint32_t frame = 0;                  // updates so far
    uint32_t filled = 0;                 // cells in use, a few frames ago
    uint32_t most_filled = 0;
    uint64_t refused = 0;                // samples for which no cell was free
};

bool radiance_cache_create(Gpu& gpu, VkDescriptorSetLayout textures, const CacheSettings& settings, RadianceCache& out);
void radiance_cache_destroy(Gpu& gpu, RadianceCache& cache);

// Traces the paths that fill the cache and works their light in. Call it once
// per frame, outside a render pass, before any shader that reads the cache in
// this frame; those have to be compute shaders. Returns the cache's address.
// paths: those that will read it; of their settings, samples and limits do not count.
VkDeviceAddress radiance_cache_update(Gpu& gpu, RadianceCache& cache, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers,
                                      const PathScene& scene, const ViewRays& view, const PathLight& light,
                                      const PathSettings& paths);

// Instead of a picture, after radiance_cache_update in the same frame: the
// cells seen from the camera. `hdr` as for pathtracer_draw.
void radiance_cache_show(Gpu& gpu, RadianceCache& cache, VkCommandBuffer cmd, uint32_t slot, const PathScene& scene,
                         CacheView view, const GpuImage& hdr);

// "12.3 % of 1048576 cells in use, 0 samples refused"
std::string radiance_cache_text(const RadianceCache& cache);
