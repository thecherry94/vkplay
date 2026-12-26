// Light from infinitely far away: an environment photograph (.hdr file) or
// the computed sky, with tables for choosing directions by brightness. The
// shader side is shaders/environment.slang.
//
// The image is equirectangular: all directions, columns by compass bearing,
// rows by height. +Y is up.
//   centre of the image       -Z  (where a camera with yaw 0 looks)
//   right quarter (u = 0.75)  +X  (to that camera's right: not mirrored)
//   left and right edge       +Z
//   top edge                  +Y
// u = 1/2 + atan2(x, -z) / (2 pi), v = acos(y) / pi, texel centres at
// halves. Between texel centres the light is interpolated linearly, across
// the left and right edge too; above the first and below the last row of
// centres the outermost row is repeated.
#pragma once

#include "base/buffer.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <filesystem>
#include <vector>

// The tables, in ordinary memory.
struct EnvironmentData {
    std::vector<glm::vec4> texels;    // rgb: light; w: chance of being chosen, per solid angle
    // Alias tables. x: below this share of the slot, the slot itself is
    // chosen; y: otherwise this one.
    std::vector<glm::vec2> rows;      // one slot per row; then height + 1 row edges as
                                      // (sin^2, cos^2) of half the angle from +Y
    std::vector<glm::vec2> columns;   // one table per row, each `width` slots
    // Width and height of the picture, then of the grid of cells one chooses from. Here each
    // texel is a cell; the sky of day_sky.h has larger cells, whose chances lie behind the texels.
    glm::uvec4 size = {};
    // x: all light summed over the sphere, as luminance (the average is
    // x / 4 pi; of the sky of day_sky.h: what falls on level ground); y: luminance of the brightest texel; z: 1 if an eye sees the sun's disc in
    // this sky (sun_disc in environment.slang); w: 0, but for a sky with clouds (day_sky.cpp).
    glm::vec4 params = {};
};

// Larger light values are taken for damage. The sun is about a million times
// as bright as the sky around it, so a photograph of it stays far below.
constexpr float kMaxEnvironmentLight = 1e9f;
constexpr uint32_t kMaxEnvironmentWidth = 8192;   // 0.5 GB of texels

// Builds the tables from an image, top row first. Refuses, with a message,
// images that are not twice as wide as high, too large, or contain values that are not
// finite, negative or above kMaxEnvironmentLight. `name` is for messages.
// Bright texels are kept as they are: see environment.cpp.
bool environment_build(const char* name, uint32_t width, uint32_t height, const std::vector<glm::vec3>& light,
                       EnvironmentData& out);

// Reads a Radiance .hdr file. Untrusted input: false and a message if it is
// missing, damaged, cut off, or refused by environment_build.
bool environment_read(const std::filesystem::path& hdr, EnvironmentData& out);

// shaders/sky.slang's sky_light(direction, 0). Change both together.
glm::vec3 environment_sky(glm::vec3 direction);
bool environment_build_sky(EnvironmentData& out);   // 1024 x 512

// The same on the GPU, all in one buffer.
struct Environment {
    GpuBuffer buffer;
    VkDeviceSize columns_offset = 0, rows_offset = 0;   // the texels come first
    glm::uvec4 size = {};
    glm::vec4 params = {};   // as in EnvironmentData
};

// As EnvironmentRef in environment.slang lies in PUSH CONSTANTS and UNIFORM
// BUFFERS: 64 bytes, starting at a multiple of 16. Read through a pointer,
// Slang packs the same struct into 56 bytes (`size` at 24, not 32), so do not
// put this one into a buffer that is read through its address.
struct alignas(16) EnvironmentRef {
    VkDeviceAddress texels = 0, rows = 0, columns = 0;
    uint64_t pad = 0;
    glm::uvec4 size = {};
    glm::vec4 params = {};
};
static_assert(sizeof(EnvironmentRef) == 64);

bool environment_upload(Gpu& gpu, const EnvironmentData& data, Environment& out);
EnvironmentRef environment_ref(const Environment& environment);
void environment_destroy(Gpu& gpu, Environment& environment);
