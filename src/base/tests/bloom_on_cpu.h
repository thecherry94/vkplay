// The bloom on the CPU: bloom.slang translated to C++, run by the renderer's
// own plan (bloom_passes). Used by test_bloom and camera_on_cpu.
#pragma once

#include "base/bloom.h"
#include "base/tests/cpu_shader.h"

#include <glm/gtc/packing.hpp>

extern "C" void cs_bloom_down(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_bloom_up(CpuGroups* groups, void* entry_parameters, void* globals);

// What an image keeps of the numbers written to it.
enum class Keep {
    Exact,            // 32 bits
    Half,             // R16G16B16A16
    Small,            // B10G11R11, to the nearest number
    SmallCutOff,      // the same, always downwards: Vulkan allows both
};

// 5 bits of exponent, `mantissa` bits of the rest, no sign.
inline float kept_small(float x, int mantissa, bool cut_off)
{
    if (!(x > 0)) return 0;
    const float step = std::ldexp(1.0f, std::max(std::ilogb(x), -14) - mantissa);
    const float whole = cut_off ? std::floor(x / step) : std::nearbyint(x / step);
    return std::min(whole * step, 65536.0f - std::ldexp(1.0f, 15 - mantissa));
}

inline void keep(CpuImage& image, Keep how)
{
    if (how == Keep::Exact) return;
    for (glm::vec4& p : image.pixels) {
        if (how == Keep::Half) p = glm::unpackHalf4x16(glm::packHalf4x16(p));
        else p = {kept_small(p.r, 6, how == Keep::SmallCutOff), kept_small(p.g, 6, how == Keep::SmallCutOff), kept_small(p.b, 5, how == Keep::SmallCutOff), 1};
    }
}

inline CpuImage bloom_on_cpu(CpuImage& picture, BloomSettings settings, Keep how = Keep::SmallCutOff)
{
    if (how == Keep::Exact || how == Keep::Half) settings.small_format = false;
    const VkExtent2D output = {picture.width, picture.height};
    std::vector<CpuImage> levels;
    for (const VkExtent2D size : bloom_sizes(output)) levels.emplace_back(size);
    for (const BloomPass& pass : bloom_passes(output, settings)) {
        struct {
            const BloomPush* push;
            CpuImage* from;
            void* between;
            CpuImage* to;
        } globals = {&pass.push, pass.from == 0 ? &picture : &levels[pass.from - 1], nullptr, &levels[pass.to - 1]};
        cpu_dispatch(pass.up ? cs_bloom_up : cs_bloom_down, {pass.push.to_size.x, pass.push.to_size.y}, [&](const auto& go) { go(&globals); });
        keep(levels[pass.to - 1], how);
    }
    return levels.front();
}

// What the tone-map pass makes of picture and glow (region `lens` of
// tonemap.slang), before exposure.
inline glm::vec3 with_glow(CpuImage& picture, CpuImage& glow, float share, uint32_t x, uint32_t y, uint32_t mistake = 0)
{
    const float at[2] = {(static_cast<float>(x) + 0.5f) / (2.0f * static_cast<float>(glow.width)),
                         (static_cast<float>(y) + 0.5f) / (2.0f * static_cast<float>(glow.height))};
    glm::vec4 g;
    glow.sample_level(nullptr, at, 0, &g, sizeof(g));
    glm::vec3 c = picture.pixels[size_t{y} * picture.width + x];
    for (int i = 0; i < 3; ++i) c[i] = c[i] > 0 ? std::min(c[i], 65504.0f) : 0.0f;
    return mistake == kBreakBloomAdds ? c + share * glm::vec3(g) : glm::mix(c, glm::vec3(g), share);
}
