// Rain on window panes: drops that sit there, grow, run down in jerks and leave
// a clear track, drawn over the finished picture after the upscaler
// (shaders/pane_drops.slang, pane_water.slang). A drop is a lens: what one sees in it is fetched
// from the picture. Which parts of a pane rain reaches is found out once, from the
// map of the rain (rain_map.h).
//
// What it leaves out: panes that lie flatter than 20 degrees stay dry, as do
// those that light does not know either (panes.h); no drops in the reference, in
// mirrors, or in what rays see.
#pragma once

#include "base/gbuffer.h"
#include "base/gpu_timers.h"
#include "base/panes.h"
#include "base/rain_data.h"
#include "base/rain_map.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

constexpr float kDropsSeenTo = 3.2f;        // metres; farther away a drop is finer than a pixel. SEEN_TO in the shader
constexpr size_t kMostWetPanes = 4;         // in one picture, the closest ones
constexpr uint32_t kPaneLanes = 128, kPaneRows = 256;       // lanes in which drops run down a pane, and heights in each: LANES, ROWS there
constexpr float kPaneLane = 0.04f;          // metres; LANE there
constexpr uint32_t kPaneParts = 32;         // along each edge of a pane: PARTS in pane_water.slang

// Deliberate mistakes (--set break=N) of these files; those of the shaders are listed there.
constexpr uint32_t kBreakPanesNoLedges = 305;   // rain gets everywhere on a pane

// book-begin: rained-pane
// One pane and where rain reaches it.
struct RainedPane {
    PaneShape shape;
    glm::vec2 right = {}, down = {};        // two unit vectors along the pane, in terms of its two edges: down is where water runs
    float outside = 1.0f;                   // the side rain comes from: that of cross(edge1, edge2), or -1: the other one
    std::vector<float> reached;             // kPaneParts x kPaneParts numbers from 0 to 1, rows along edge1
};
// `moving`: the parts that can move, where they are when nothing has moved yet.
// Only panes that rain reaches at all are in the list.
std::vector<RainedPane> rained_panes(std::span<const PaneShape> shapes, std::span<const GpuInstance> moving, const RainMap& map, uint32_t mistake = 0);
// book-end: rained-pane

// Must match WetPane in shaders/pane_water.slang.
struct WetPane {
    glm::vec4 corner, edge1, edge2;         // in the world; w of corner: 1 if it is only the triangle between the two edges
    glm::vec4 right, down, out;             // unit vectors: along the pane, and towards the rain
    glm::vec4 to_edges;                     // turns metres along right and down into shares of the two edges
    glm::vec4 reach;                        // from where to where the pane goes: along right in xy, along down in zw
    glm::uvec4 numbers = {};                // x: its first number in the table of what rain reaches, y: its own number, z: its place among those of this frame
};
// Must match PaneRain there.
struct PaneRain {
    float amount = 0.0f, clock = 0.0f;      // as in RainData
    uint32_t mistake = 0, unused = 0;
    VkDeviceAddress reached = 0;            // the tables of all panes, one after the other
    VkDeviceAddress lanes = 0, tracks = 0;  // what runs, for the panes of this frame; see PaneTracks
    glm::uvec2 also_unused = {};
};
// Must match PaneDropsFrame in shaders/pane_drops.slang.
struct PaneDropsFrame {
    ViewRays view;                          // at output size, without jitter
    PaneRain rain;
    glm::uvec2 depths = {};                 // size of the depth picture
    VkDeviceAddress kept = 0;               // for each pixel of the output what the drop there shows
    WetPane panes[kMostWetPanes];
};
// The panes that are close enough in this frame, the farthest first, and the
// rectangle of the picture that each of them may cover.
struct PaneTurns {
    uint32_t count = 0;
    WetPane panes[kMostWetPanes];
    VkRect2D areas[kMostWetPanes];
};
PaneTurns pane_turns(std::span<const RainedPane> panes, std::span<const GpuInstance> moving, const glm::mat4& view_proj, glm::vec3 eye, VkExtent2D output);

// What cs_pane_tracks writes down, in one buffer.
struct PaneTracks {
    static constexpr VkDeviceSize kLanes = VkDeviceSize{32} * kPaneLanes * kMostWetPanes, kSize = kLanes + VkDeviceSize{16} * kPaneLanes * kPaneRows * kMostWetPanes;
};
// Threads across for that shader: only lanes that the pane has.
inline uint32_t lane_groups(const WetPane& pane)
{
    const float lanes = std::floor(pane.reach.y / kPaneLane) - std::floor(pane.reach.x / kPaneLane) + 1;
    return (static_cast<uint32_t>(std::clamp(lanes, 1.0f, static_cast<float>(kPaneLanes))) + 7) / 8;
}

struct PaneDropsPush {
    uint32_t pane = 0, first = 0;           // first: the first tile of 8 x 8 pixels, x, and in the upper 16 bits y
};

struct PaneDrops {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline tracks = VK_NULL_HANDLE, look = VK_NULL_HANDLE, put = VK_NULL_HANDLE;
    std::vector<RainedPane> panes;          // empty: nothing here costs anything
    GpuBuffer reached;
    GpuBuffer frames[kFramesInFlight];      // PaneDropsFrame, uniform buffers
    GpuBuffer running;                      // PaneTracks
    GpuBuffer kept;                         // 4 bytes for each pixel; made when it is first needed
};
// False: no memory, and no drops on panes. Without panes in the rain it makes nothing.
bool pane_drops_create(Gpu& gpu, VkDescriptorSetLayout textures, std::vector<RainedPane> panes, PaneDrops& out);
void pane_drops_destroy(Gpu& gpu, PaneDrops& drops);
// For a new size of the output, with an idle GPU.
void pane_drops_forget_size(Gpu& gpu, PaneDrops& drops);
// Into `picture`, of the output's size, in GENERAL and written by compute
// shaders, before and after. view_proj: of the output, without jitter. False: no memory.
bool pane_drops_draw(Gpu& gpu, PaneDrops& drops, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& picture,
                     const ViewRays& output, const glm::mat4& view_proj, std::span<const GpuInstance> moving, const RainData& rain);
