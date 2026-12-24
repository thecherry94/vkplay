// From the pixels of a picture to the texture the GPU gets: mip levels that
// are filtered according to what the numbers mean, then block compression.
// Plain CPU code.
#pragma once

#include "base/texture_image.h"

#include <atomic>
#include <cstdint>

// What shaders read from a texture. One texture can serve several uses.
enum TextureUse : uint8_t {
    kUseColor = 1,        // red, green, blue
    kUseMask = 2,         // alpha decides where holes are
    kUseMetalRough = 4,   // green: roughness, blue: metalness
    kUseNormal = 8,       // red, green: x and y of a direction
    kUseOcclusion = 16,   // red
};

struct TextureRole {
    uint8_t uses = 0;                    // TextureUse
    float alpha_cutoff = 0.5f;           // kUseMask: texels with less alpha are holes
    // kUseMetalRough: the normal map on the same materials (a number in
    // ModelData::textures, or -1), its strength, and the factor on roughness.
    int normal_map = -1;
    float normal_scale = 1.0f, roughness = 1.0f;
    bool operator==(const TextureRole&) const = default;
};

struct Pixels {
    const uint8_t* rgba = nullptr;       // top row first
    uint32_t width = 0, height = 0;
};

// Textures of up to this many texels are not compressed: they need next to
// no memory, and are often drawn so large that every flaw would show.
constexpr uint32_t kMaxPlainTexels = 64 * 64;

TextureFormat texture_format(const TextureRole& role, uint32_t width, uint32_t height, bool compress);

// `normals`: the picture of role.normal_map, or empty. Uses up to `threads`
// threads.
TextureImage texture_bake(Pixels pixels, bool srgb, const TextureRole& role, Pixels normals, bool compress,
                          uint32_t threads = 1);

// The second half of texture_bake by itself: `plain` is what it makes without `compress`, and the result
// is what it makes with it. This half takes ten times as long. If `stop` becomes true meanwhile, it
// ends soon, with an image without levels.
TextureImage texture_compress(const TextureImage& plain, TextureFormat format, uint32_t threads = 1, const std::atomic<bool>* stop = nullptr);

// The way back, as the GPU does it: 8-bit RGBA, for measuring what
// compression costs. Channels the format does not have are 0, alpha 255.
std::vector<uint8_t> texture_decode(const TextureImage& image, size_t level);
