// Water that one looks into: a pool whose surface moves because something falls into it.
// The body of water itself is part of the model (a clear body, KHR_materials_volume); a file
// water.txt beside the model says where its surface is and what makes it move. Shaders:
// shaders/water.slang (the surface, and the sun below it) and shaders/water_light.slang (the
// pattern that the waves make of the sun).
#pragma once

#include "base/buffer.h"
#include "base/gpu.h"
#include "base/gpu_timers.h"
#include "base/image.h"
#include "base/model_data.h"
#include "base/texture_table.h"
#include "base/wind_waves.h"

#include <filesystem>
#include <optional>
#include <span>
#include <string_view>

// book-begin: pool
struct Pool {
    glm::vec4 rect = {};            // x, z of one corner and of the other: the inside of its walls
    float level = 0, bottom = 0;    // heights of the surface and of the ground
    // Where something falls in: the place, how much (1: a thin stream), and how wide the foam is.
    glm::vec2 fall = {};
    float strength = 0, foam = 0.05f, from = 0;     // from: the height at which it begins to fall
    float swell = 0;                // how steep the gentle waves are that are always there
    // With a wind it is a lake (base/lake.h).
    LakeWind wind;
    glm::vec3 body = {};            // share of daylight that deep water gives back
    glm::vec4 depths = {};          // where depths.png beside the model lies: x and z of its corner, its size, metres; brightness 0 to 1 for 0 to 12.75 m
    glm::vec4 edge = {};            // likewise shore.png, a finer map where people come to the water: red: height of the ground, 0 to 1 for -0.51 to 0.1275 m; green and blue: which way it rises
};
// Lines `pool x0 z0 x1 z1 level bottom`, `fall x z strength foam from` and `swell slope`; for a lake `wind speed from fetch`, `body r g b` `depths x z width height` and `edge x z width height`. # starts a comment.
// On false, `line` is the one that is wrong (0: the file as a whole), and `pool` stays as it was.
bool parse_pool(std::string_view text, Pool& pool, uint32_t& line);
// That of a model: from water.txt in its folder. None if there is no such file, or (with a warning) if it is damaged.
std::optional<Pool> pool_of_model(const std::filesystem::path& model);
// What it is filled with: the clear body in which the middle of the pool lies, just below its surface. Null: there is none.
const MaterialData* water_in_pool(const ModelData& data, const Pool& pool);
// book-end: pool

struct ModelDraw;
// Marks the draws that are the pool's water. Returns the number of its material plus 1, by which shaders know its pixels, and marks no
// draw and returns 0 if something else that is clear is made of the same material.
uint32_t mark_pool(const Pool& pool, std::span<ModelDraw> draws);

constexpr uint32_t kRings = 12, kSwell = 6;     // RINGS and SWELL in water.slang
// Must match Water in shaders/water.slang.
struct WaterData {
    glm::vec4 rect = {};
    glm::vec4 level = {0, 0, -1, 0};            // surface, bottom, 1: waves, 0: none, -1: no pool; texture number of the pattern
    glm::vec4 fall = {};
    glm::vec4 clearness = {1, 1, 1, 1.333f};    // what a centimetre leaves, index of refraction
    glm::vec4 rings[kRings] = {};               // 2 pi / length, slope, phase, 1 / reach
    glm::vec4 swell[kSwell] = {};               // 2 pi / length along x and z, slope, phase
    glm::vec4 churn = {};                       // x: seconds, for foam and stream; starts again after 45 minutes; y: from which height the stream falls; z: what mark_pool returns
    glm::vec4 lake = {}, wind = {}, body = {};  // what each number is: water.slang
    VkDeviceAddress slopes = 0;
    glm::vec2 surf = {};
};
// clock: seconds. The same clock, the same water. waves: false: it lies still.
WaterData water_at(const Pool& pool, const MaterialData& material, double clock, bool waves);
// How high the surface stands over its level, in metres, and how it leans, as water_slope in water.slang.
struct WaterPoint {
    float height;
    glm::vec2 slope;
};
// Of waves shorter than twice `size` only a part: a leaf lies across them.
WaterPoint water_point(const WaterData& water, glm::vec2 at, float size = 0);
// Where a thing is that lies on the water, or just above it: it rises, sinks and leans with the surface. Others stay where they are.
glm::mat4 afloat(const WaterData& water, const glm::mat4& world);
constexpr float kFloats = 0.05f;                // metres above the level; a thing that comes down is taken over by the waves on this last bit
constexpr uint32_t kBreakSinks = 513;           // a deliberate mistake: things are a third of a second behind the waves that carry them
// How many turns of a full circle a wave of this length makes in a second: gravity pulls long waves flat, the tension of the surface short ones.
double wave_speed(double per_metre, double depth);       // radians per second

// The pattern of the sun on the bottom: 1 where as much light arrives as below still water.
// Beside it, times that light: how far from where still water would let it in it has really come in, in metres along x and z.
constexpr VkExtent2D kPatternSize = {512, 288};
constexpr glm::uvec2 kPatternCells = {320, 176};         // of the net on the surface; each carries its light down
struct Water {
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline corners = VK_NULL_HANDLE, draw = VK_NULL_HANDLE;
    GpuBuffer net;
    GpuImage pattern;
    VkSampler sampler = VK_NULL_HANDLE;
    uint32_t number = 0;                                // of the pattern in the texture table
    GpuBuffer frames[kFramesInFlight];                  // WaterData
    bool fresh = true;
};
bool water_create(Gpu& gpu, TextureTable& table, Water& out);
void water_destroy(Gpu& gpu, Water& water);
// Writes the data of this frame, and draws the pattern if there is a sun. Outside of rendering. Returns the address of the data.
VkDeviceAddress water_draw(Gpu& gpu, Water& water, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, WaterData data, glm::vec4 to_sun, bool sun, uint32_t mistake);
