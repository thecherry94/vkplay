// Tone by area on the CPU: local_tone.slang translated to C++, run by the renderer's own plan (local_tone_passes).
// Used by test_local_tone and camera_on_cpu.
#pragma once

#include "base/local_tone.h"
#include "base/tests/auto_exposure_on_cpu.h"
#include "base/tests/cpu_shader.h"

#include <algorithm>
#include <cmath>
#include <vector>

extern "C" void cs_tone_measure(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_tone_shrink(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_tone_grow(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_tone_fit(CpuGroups* groups, void* entry_parameters, void* globals);

struct CpuLocalTone {
    CpuImage answer;       // at a quarter of the size: brightness in stops above middle grey, stops to add
    CpuImage lines;        // what the tone mapping reads
};

// `eye`: what auto_exposure has found in this picture.
inline CpuLocalTone local_tone_on_cpu(CpuImage& picture, const ExposureMemory& eye, const LocalToneSettings& settings, LocalToneLight light = {}, CpuImage* glow = nullptr,
                                      CpuFormat kept = CpuFormat::Half)
{
    const VkExtent2D output = {picture.width, picture.height};
    light.eye = reinterpret_cast<uint64_t>(&eye.stops);      // addresses are ordinary pointers here
    struct Level {
        CpuImage a, b, done;
    };
    const std::vector<VkExtent2D> sizes = local_tone_sizes(output);
    std::vector<Level> levels;
    for (const VkExtent2D size : sizes) levels.push_back({CpuImage(size, kept), CpuImage(size, kept), CpuImage(size, kept)});
    CpuImage brightness(sizes.front(), kept);
    CpuLocalTone result = {CpuImage(sizes.front(), kept), CpuImage(sizes.front(), kept)};
    for (const LocalTonePass& pass : local_tone_passes(output, settings, light, glow ? VkExtent2D{glow->width, glow->height} : VkExtent2D{1, 1})) {
        const uint32_t i = pass.level;
        struct {
            const LocalTonePush* push;
            CpuImage *here_a, *here_b, *smaller_a, *smaller_b, *smaller_done;
            void* between;
            CpuImage *to_a, *to_b, *to_one, *to_two;
        } globals = {.push = &pass.push};
        CpuEntry entry = nullptr;
        switch (pass.step) {
        case ToneStep::Measure:
            entry = cs_tone_measure;
            globals.here_a = &picture, globals.here_b = glow, globals.to_one = &brightness;
            break;
        case ToneStep::Shrink:
            entry = cs_tone_shrink;
            globals.here_a = i == 0 ? &brightness : &levels[i].a, globals.here_b = &levels[i].b;
            globals.to_a = &levels[i + 1].a, globals.to_b = &levels[i + 1].b;
            break;
        case ToneStep::Grow:
            entry = cs_tone_grow;
            globals.here_a = i == 0 ? &brightness : &levels[i].a, globals.here_b = &levels[i].b;
            globals.smaller_a = &levels[i + 1].a, globals.smaller_b = &levels[i + 1].b, globals.smaller_done = &levels[i + 1].done;
            globals.to_two = i == 0 ? &result.answer : &levels[i].done;
            break;
        case ToneStep::Fit:
            entry = cs_tone_fit;
            globals.here_a = &result.answer, globals.to_two = &result.lines;
            break;
        }
        cpu_dispatch(entry, {pass.push.to_size.x, pass.push.to_size.y}, [&](const auto& go) { go(&globals); });
        for (CpuImage* image : {globals.to_a, globals.to_b, globals.to_one, globals.to_two}) {
            if (image) image->store();
        }
    }
    return result;
}

// What the tone-map pass adds to this pixel, in stops (region `by-area` of tonemap.slang). `exposed`: its light after exposure.
inline double stops_by_area(CpuImage& lines, const glm::dvec3& exposed, uint32_t x, uint32_t y)
{
    const float at[2] = {0.25f * (static_cast<float>(x) + 0.5f) / static_cast<float>(lines.width), 0.25f * (static_cast<float>(y) + 0.5f) / static_cast<float>(lines.height)};
    glm::vec4 line;
    lines.sample_level(nullptr, at, 0, &line, sizeof(line));
    const double stops = std::clamp(std::log2(std::max(glm::dot(exposed, glm::dvec3(0.2126, 0.7152, 0.0722)), 1e-10) / 0.18), -14.0, 14.0);
    return std::clamp(static_cast<double>(line.x) * stops + static_cast<double>(line.y), -14.0, 14.0);
}
