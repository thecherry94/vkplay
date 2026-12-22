// Running compute shaders on the CPU, after slangc has translated them to C++
// (vkplay_shader_on_cpu in cmake/Shaders.cmake).
#pragma once

#include "base/vk_util.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstring>
#include <functional>
#include <thread>
#include <vector>

// What slangc generates for an entry point.
struct CpuGroups {
    uint32_t first[3], end[3];
};
using CpuEntry = void (*)(CpuGroups* groups, void* entry_parameters, void* globals);

// What a format keeps of a number that a shader writes.
enum class CpuFormat { Full, Half, Srgb8, Unorm8, Snorm16 };

// book-begin: cut-off
// To a 16-bit float the way NVIDIA's GPUs do it: what does not fit is cut
// off, not rounded. (Vulkan allows both.) A shader that works with a GPU like
// this one works with one that rounds.
inline float cut_to_half(float x)
{
    if (!(std::abs(x) < 65536.0f)) return std::isnan(x) ? x : std::copysign(INFINITY, x);
    if (std::abs(x) < 1.0f / 16384.0f) return std::trunc(x * 16777216.0f) / 16777216.0f;    // steps of 2^-24 near zero
    return std::bit_cast<float>(std::bit_cast<uint32_t>(x) & ~0x1fffu);                     // 10 of 23 bits stay
}
// book-end: cut-off

inline float as_stored(float x, CpuFormat format)
{
    switch (format) {
    case CpuFormat::Half: return cut_to_half(x);
    case CpuFormat::Unorm8: return std::floor(glm::clamp(x, 0.0f, 1.0f) * 255.0f + 0.5f) / 255.0f;
    case CpuFormat::Snorm16: return std::round(glm::clamp(x, -1.0f, 1.0f) * 32767.0f) / 32767.0f;
    case CpuFormat::Srgb8: {
        x = glm::clamp(x, 0.0f, 1.0f);
        const float s = as_stored(x <= 0.0031308f ? x * 12.92f : 1.055f * std::pow(x, 1 / 2.4f) - 0.055f, CpuFormat::Unorm8);
        return s <= 0.04045f ? s / 12.92f : std::pow((s + 0.055f) / 1.055f, 2.4f);
    }
    default: return x;
    }
}

// Any image of a shader; of a format with fewer numbers the first ones count.
// Generated code reaches it through this table of functions, in this order
// (IRWTexture in slangc's C++ prelude).
struct CpuImage {
    CpuImage() = default;
    explicit CpuImage(VkExtent2D extent, CpuFormat kept = CpuFormat::Full)
        : width(extent.width), height(extent.height), format(kept), pixels(size_t{extent.width} * extent.height) {}
    CpuImage(const CpuImage&) = default;
    CpuImage& operator=(const CpuImage&) = default;

    virtual void get_dimensions() {}
    virtual void load(const int32_t* at, void* out, size_t size)
    {
        const bool inside = at[0] >= 0 && at[1] >= 0 && at[0] < static_cast<int32_t>(width) && at[1] < static_cast<int32_t>(height);
        const glm::vec4 value = inside ? pixels[static_cast<size_t>(at[1]) * width + static_cast<size_t>(at[0])] : glm::vec4(0);
        if (!inside) ++faults;
        std::memcpy(out, &value, size);
    }
    virtual void sample() {}
    // As a sampler that interpolates and stops at the edge; `at` from 0 to 1.
    virtual void sample_level(void*, const float* at, float, void* out, size_t size)
    {
        const float x = at[0] * static_cast<float>(width) - 0.5f, y = at[1] * static_cast<float>(height) - 0.5f;
        glm::vec4 value(0);
        if (!std::isfinite(x + y)) {
            ++faults;
        } else {
            const auto pixel = [&](float px, float py) {
                const auto within = [](float p, uint32_t n) { return static_cast<size_t>(std::clamp(p, 0.0f, static_cast<float>(n - 1))); };
                return pixels[within(py, height) * width + within(px, width)];
            };
            const float left = std::floor(x), top = std::floor(y);
            value = glm::mix(glm::mix(pixel(left, top), pixel(left + 1, top), x - left),
                             glm::mix(pixel(left, top + 1), pixel(left + 1, top + 1), x - left), y - top);
        }
        std::memcpy(out, &value, size);
    }
    virtual void* ref_at(const uint32_t* at)
    {
        if (at[0] < width && at[1] < height) return &pixels[static_cast<size_t>(at[1]) * width + at[0]];
        ++faults;
        static thread_local glm::vec4 nowhere;
        return &nowhere;
    }
    virtual ~CpuImage() = default;

    // After a pass has written it: what the format keeps. (Alpha is never a colour.)
    void store()
    {
        if (format == CpuFormat::Full) return;
        const CpuFormat alpha = format == CpuFormat::Srgb8 ? CpuFormat::Unorm8 : format;
        for (glm::vec4& p : pixels) {
            for (int c = 0; c < 4; ++c) p[c] = as_stored(p[c], c < 3 ? format : alpha);
        }
    }

    uint32_t width = 0, height = 0;
    CpuFormat format = CpuFormat::Full;
    std::vector<glm::vec4> pixels;
    static inline std::atomic<uint32_t> faults = 0; // accesses outside a picture, of all images together
};

// A picture's worth of 8x8 groups, rows of them to whichever thread is free.
// `thread` runs on each thread and calls the function it is given with the
// address of the shader's globals.
inline void cpu_dispatch(CpuEntry entry, VkExtent2D extent, const std::function<void(const std::function<void(void*)>&)>& thread)
{
    std::atomic<uint32_t> next = 0;
    const auto work = [&] {
        thread([&](void* globals) {
            for (uint32_t row = next++; row * 8 < extent.height; row = next++) {
                CpuGroups groups = {{0, row, 0}, {(extent.width + 7) / 8, row + 1, 1}};
                entry(&groups, nullptr, globals);
            }
        });
    };
    // Starting a thread takes longer than a small picture, and much longer
    // while other programs are busy.
    const bool small = uint64_t{extent.width} * extent.height <= 4096;
    const uint32_t most = small ? 1 : std::clamp(std::thread::hardware_concurrency(), 1u, 8u);
    std::vector<std::thread> threads;
    for (uint32_t i = 1; i < most; ++i) threads.emplace_back(work);
    work();
    for (std::thread& t : threads) t.join();
}
