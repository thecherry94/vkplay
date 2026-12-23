// Rain: streaks in front of the finished picture, and rings on puddles. This
// file has the streaks, a pass of its own after the upscaler (shaders/
// rain.slang), and what shaders are told about the rain (shaders/
// rain_data.slang). Where it falls: rain_map.h. The rings are a matter of the
// surfaces: shaders/rain_rings.slang.
//
// What it leaves out: nothing gets wet or dry, drops do not splash or run
// down walls, and what moves keeps the roof it had when the clock was at 0.
#pragma once

#include "base/fog.h"
#include "base/rain_map.h"

// Must match Rain in shaders/rain_data.slang.
struct RainData {
    float amount = 0.0f;                    // 0: none, 1: heavy
    float clock = 0.0f;                     // seconds; starts again after 256
    uint32_t mistake = 0;
    uint32_t unused = 0;
    glm::vec2 corner = {};                  // as in RainMap
    float per_metre = 0.0f, more = 0.0f;
    glm::uvec2 size = {};
    VkDeviceAddress heights = 0;
};
static_assert(sizeof(RainData) == 48);
RainData rain_data(const RainMap& map, VkDeviceAddress heights, float amount, double clock, uint32_t mistake);

constexpr uint32_t kMaxRainCells = 16384;   // of light
constexpr uint32_t kRainCellsPerFrame = 2048, kRainTries = 2;   // TRIES in rain.slang; up to three rays each
constexpr uint32_t kRainMemory = 64;        // turns of a cell in the mean of its light

// Must match RainFrame in shaders/rain.slang.
struct RainFrame {
    ViewRays view;                          // at output size
    PathLight light;
    glm::vec4 grid = {};
    glm::uvec4 cells = {}, options = {};
    VkDeviceAddress vertices = 0, indices = 0, instances = 0, materials = 0;
    VkDeviceAddress stored = 0;             // the cells
    PathEnvironment environment;
    LightListRef lights;
    RainData rain;
};

// The grid of light over the ground that the map knows: cubes, as small as
// their number allows. top: up to here somebody may see rain.
struct RainGrid {
    glm::vec4 corner = {};                  // w: cells per metre
    glm::uvec3 cells = {};
};
RainGrid rain_grid(const RainMap& map);

struct RainPast {
    uint32_t next = 0;                      // the cell whose turn is next
    uint32_t turns = 0;                     // frames since the cells were empty
    AirLit lit;
};
// The next frame, and how many cells have their turn in it: all of them at
// first, then as many as are due. depth: size of the G-buffer.
RainFrame rain_frame(const RainGrid& grid, const RainData& rain, const ViewRays& output, VkExtent2D depth, const PathLight& light,
                     const PathScene& scene, uint32_t lamps, RainPast& past, uint32_t& turns);

struct RainPass {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline shine = VK_NULL_HANDLE, fall = VK_NULL_HANDLE;
    GpuBuffer frames[kFramesInFlight];      // RainFrame
    GpuBuffer heights, cells;
    RainMap map;                            // without its heights, which the GPU has
    RainGrid grid;
    RainPast past;
};
bool rain_create(Gpu& gpu, VkDescriptorSetLayout textures, RainPass& out);
// For a model; before the first frame with rain. False: no memory, and no rain.
bool rain_upload(Gpu& gpu, const RainMap& map, RainPass& rain);
void rain_destroy(Gpu& gpu, RainPass& rain);
// For whoever else wants to know where it rains.
RainData rain_data(Gpu& gpu, const RainPass& rain, float amount, double clock, uint32_t mistake);

// Into `picture`, of the output's size, in GENERAL and written by compute
// shaders, before and after. output: the view at that size, without jitter.
void rain_draw(Gpu& gpu, RainPass& pass, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const PathScene& scene, const GBuffer& gbuffer,
               const GpuImage& picture, const ViewRays& output, const PathLight& light, uint32_t lamps, const RainData& rain);
