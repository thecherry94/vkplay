// Running compute shaders on the CPU, after slangc has translated them to C++
// (vkplay_shader_on_cpu in cmake/Shaders.cmake).
#pragma once

#include "base/vk_util.h"

#include <glm/glm.hpp>
#include <glm/gtc/packing.hpp>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <functional>
#include <thread>
#include <vector>

// What slangc generates for an entry point.
struct CpuGroups {
    uint32_t first[3], end[3];
};
using CpuEntry = void (*)(CpuGroups* groups, void* entry_parameters, void* globals);

// Any image of a shader; of a format with fewer numbers the first ones count.
// Generated code reaches it through this table of functions, in this order
// (IRWTexture in slangc's C++ prelude).
struct CpuImage {
    CpuImage() = default;
    explicit CpuImage(VkExtent2D extent, bool half_floats = false)
        : width(extent.width), height(extent.height), half(half_floats), pixels(size_t{extent.width} * extent.height) {}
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
    virtual void sample_level() {}
    virtual void* ref_at(const uint32_t* at)
    {
        if (at[0] < width && at[1] < height) return &pixels[static_cast<size_t>(at[1]) * width + at[0]];
        ++faults;
        static thread_local glm::vec4 nowhere;
        return &nowhere;
    }
    virtual ~CpuImage() = default;

    // What the image's format keeps of what a shader has written.
    void store()
    {
        if (!half) return;
        for (glm::vec4& p : pixels) p = glm::unpackHalf4x16(glm::packHalf4x16(p));
    }

    uint32_t width = 0, height = 0;
    bool half = false;                              // 16-bit floats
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
    std::vector<std::thread> threads;
    for (uint32_t i = 0; i < std::clamp(std::thread::hardware_concurrency(), 1u, 8u); ++i) threads.emplace_back(work);
    for (std::thread& t : threads) t.join();
}
