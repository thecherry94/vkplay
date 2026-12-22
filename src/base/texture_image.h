// A texture in ordinary memory exactly as the GPU wants it: every mip level,
// block-compressed or not. No GPU involved.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Block-compressed formats store 4x4 texels in 8 or 16 bytes, always the same
// number, so the GPU can go straight to any texel. BC7: up to four channels.
// BC5: two, BC4: one, each of them better than BC7 would.
enum class TextureFormat : uint8_t { Rgba8, Bc4, Bc5, Bc7 };

struct BlockSize {
    uint32_t edge = 1, bytes = 4;        // texels along a side, bytes for the block
};
BlockSize block_size(TextureFormat format);
const char* format_name(TextureFormat format);

struct TextureLevel {
    uint32_t width = 0, height = 0;
    size_t offset = 0, size = 0;         // in TextureImage::bytes
};

struct TextureImage {
    TextureFormat format = TextureFormat::Rgba8;
    bool srgb = false;
    std::vector<TextureLevel> levels;    // largest first
    std::vector<uint8_t> bytes;
};

constexpr uint32_t kMaxTextureSize = 16384;

// The bytes a level needs; partly used blocks at the edges count whole.
size_t level_bytes(TextureFormat format, uint32_t width, uint32_t height);

// All levels down to 1x1 with room for their contents.
TextureImage texture_image_layout(TextureFormat format, bool srgb, uint32_t width, uint32_t height);

// Says why this must not be given to the GPU; empty = nothing found. A chain
// of levels that each halve the one before, inside the bytes there are.
std::string texture_image_problem(const TextureImage& image);

// Splits `count` pieces of work among `threads` threads (this one included).
// `work` must not throw.
template <typename Work>
void share_work(uint32_t count, uint32_t threads, const Work& work);

#include <algorithm>
#include <atomic>
#include <thread>

template <typename Work>
void share_work(uint32_t count, uint32_t threads, const Work& work)
{
    std::atomic<uint32_t> next = 0;
    const auto take = [&] {
        for (uint32_t i = next++; i < count; i = next++) work(i);
    };
    std::vector<std::jthread> others;
    for (uint32_t i = 1; i < std::min(threads, count); ++i) others.emplace_back(take);
    take();
}
