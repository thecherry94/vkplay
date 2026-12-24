// Rain: streaks in front of the finished picture, and rings on puddles. This
// file has the streaks, a pass of its own after the upscaler (shaders/
// rain.slang), and what shaders are told about the rain (shaders/
// rain_data.slang). Where it falls: rain_map.h. The rings are a matter of the
// surfaces: shaders/rain_rings.slang.
//
// Water that drips from edges is drawn with it (drips.h); drops on window panes
// are a pass of their own (pane_drops.h).
//
// What it leaves out: nothing gets wetter or drier, water does not run down walls,
// and what moves keeps the roof it had when the clock was at 0.
#pragma once

#include "base/drips.h"
#include "base/fog.h"
#include "base/rain_data.h"
#include "base/rain_map.h"

RainData rain_data(const RainMap& map, VkDeviceAddress squares, float amount, double clock, uint32_t mistake, float wet = 0);

constexpr uint32_t kMaxRainCells = 16384;   // of light
constexpr uint32_t kRainCellsPerFrame = 2048, kRainTries = 2;   // TRIES in rain.slang; up to three rays each
constexpr uint32_t kRainDirections = 4096, kRainRows = 60;      // DIRECTIONS and MOST_SQUARES in rain.slang; 16 bytes each
constexpr uint32_t kRainSplashes = 10;      // MOST_SPLASHES; likewise
constexpr uint32_t kDripRows = 4;           // MOST_DRIPS / 4: numbers of drips in each direction, 16 bytes for four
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
    VkDeviceAddress rows = 0, splashes = 0; // of all directions, one after the other
    VkDeviceAddress drips = 0, drip_sectors = 0;    // DripsNear of this frame
    VkDeviceAddress drip_rows = 0;          // which of them are in each direction
    glm::vec2 leans = {0.045f, -0.02f};     // with the wind: metres along x and z for each metre of height (rain_leans in wind.h)
    uint32_t first_direction = 0, unused = 0;       // RainDirections::first, times 64
    glm::uvec4 near_first = {}, near_count = {};    // RainTurns: xyz; w: every, turn
};

// Which directions of the compass are in the picture, in groups of 64 threads. Nobody asks for
// the drops in the others. `groups` beginning at `first`; behind the last comes the first.
struct RainDirections {
    uint32_t first = 0, groups = kRainDirections / 64;
};
RainDirections rain_directions(const ViewRays& output, glm::vec2 leans);
constexpr uint32_t kBreakNarrowCompass = 564;       // a deliberate mistake: only the middle half of them

// The grid of light over the ground that the map knows: cubes, as small as
// their number allows. top: up to here somebody may see rain.
struct RainGrid {
    glm::vec4 corner = {};                  // w: cells per metre
    glm::uvec3 cells = {};
};
RainGrid rain_grid(const RainMap& map);

// Which cells get new light in a frame. Nobody sees single drops further away than strings from an edge
// (kDripsSeenTo), so there it is left as it was. Of the cells around the camera each has a turn once in `every` frames.
struct RainTurns {
    glm::uvec3 first = {}, count = {};      // a box of cells
    uint32_t every = 1, turn = 0;
    // For each row along x so many threads: some of them may find nothing to do.
    uint32_t threads() const { return (count.x + every - 1) / every * count.y * count.z; }
};
constexpr float kRainLitWithin = kDripsSeenTo + 2;      // metres; two more, so that a cell has had a few turns when one gets there
constexpr uint32_t kBreakRainLitWhereItBegan = 565;     // a deliberate mistake: the box stays where the camera was at first
RainTurns rain_turns(const RainGrid& grid, glm::vec3 camera, uint32_t frame);

struct RainPast {
    uint32_t turns = 0;                     // frames since the cells were empty
    AirLit lit;
    glm::vec3 began = {};                   // where the camera was then
};
// The next frame, and how many threads give cells their turn in it: all of them at
// first, then those that are due. depth: size of the G-buffer.
RainFrame rain_frame(const RainGrid& grid, const RainData& rain, const ViewRays& output, VkExtent2D depth, const PathLight& light,
                     const PathScene& scene, uint32_t lamps, RainPast& past, uint32_t& turns, glm::vec2 leans = RainFrame().leans);

// Rings on puddles after denoiser and upscaler (shaders/rings_after.slang).
// Must match RingsFrame there.
struct RingsFrame {
    ViewRays view;                          // at output size, without jitter
    ViewRays drawn;                         // as the G-buffer was drawn
    RainData rain;
    VkDeviceAddress work = 0, tiles = 0, kept = 0;  // see RingsMemory
    uint32_t distance_in_x = 0;             // where the image of distances has them: in x, otherwise in w
    uint32_t unused = 0;
};

// What the passes for rings tell each other, in one buffer: how many tiles of
// 8 x 8 pixels have rings (also for vkCmdDispatchIndirect), which ones, and
// what their pixels will show.
struct RingsMemory {
    VkDeviceSize tiles = 16, kept = 0, size = 0;    // where it begins, in bytes
};
constexpr glm::uvec4 kNoRingsYet = {64, 0, 1, 0};
constexpr RingsMemory rings_memory(VkExtent2D output)
{
    const VkDeviceSize count = VkDeviceSize{(output.width + 7) / 8} * ((output.height + 7) / 8);
    return {.tiles = 16, .kept = 16 + 16 * count, .size = 16 + 16 * count + 512 * count};
}

struct RainPass {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline shine = VK_NULL_HANDLE, look = VK_NULL_HANDLE, fall = VK_NULL_HANDLE;
    GpuBuffer frames[kFramesInFlight];      // RainFrame
    GpuBuffer squares, cells, rows;
    RainMap map;                            // without its squares, which the GPU has
    RainGrid grid;
    RainPast past;
    bool traced = false;                    // rain_trace has found something for rain_draw
    VkDescriptorSetLayout rings_set_layout = VK_NULL_HANDLE;
    VkPipelineLayout rings_layout = VK_NULL_HANDLE;
    VkPipeline rings_tiles = VK_NULL_HANDLE, rings_look = VK_NULL_HANDLE, rings_put = VK_NULL_HANDLE;
    GpuBuffer ring_frames[kFramesInFlight]; // RingsFrame
    GpuBuffer rings;                        // RingsMemory; made when it is first needed
};
bool rain_create(Gpu& gpu, VkDescriptorSetLayout textures, RainPass& out);
// For a model; before the first frame with rain. False: no memory, and no rain.
bool rain_upload(Gpu& gpu, const RainMap& map, RainPass& rain);
void rain_destroy(Gpu& gpu, RainPass& rain);
// For whoever else wants to know where it rains.
RainData rain_data(Gpu& gpu, const RainPass& rain, float amount, double clock, uint32_t mistake, float wet = 0);

// In two parts, as the fog. rain_trace finds the light in the air, and which drops are where, beside
// others (see fog_trace). output: the view at the size of the finished picture, without jitter.
void rain_trace(Gpu& gpu, RainPass& pass, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const PathScene& scene, const GBuffer& gbuffer,
                const GpuImage& hdr, const ViewRays& output, const PathLight& light, uint32_t lamps, const RainData& rain, const DripsNear& drips = {},
                glm::vec2 leans = RainFrame().leans);
// Into `picture`, of that size, in GENERAL and written by compute shaders, before and after.
void rain_draw(RainPass& pass, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& picture);

// How far from a mirror the thing is that a pixel sees in it, at render size.
struct MirrorDistance {
    const GpuImage* image = nullptr;        // no image: rings cannot be drawn this way
    VkImageLayout layout = VK_IMAGE_LAYOUT_GENERAL;
    bool in_x = false;                      // otherwise in w; 0 or less: no mirror
};
// For a new size of the output, with an idle GPU: gives the memory back.
void rings_forget_size(Gpu& gpu, RainPass& pass);
// Rings on the level water of `picture` (as for rain_draw). drawn: the view of
// the G-buffer. False: no memory.
bool rings_draw(Gpu& gpu, RainPass& pass, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& picture,
                const MirrorDistance& distance, const ViewRays& output, const ViewRays& drawn, const RainData& rain);
