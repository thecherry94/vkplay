// Rings over a finished picture on the CPU: rings_draw of base/rain.cpp with
// the shaders translated to C++. Change both together. Picture and G-buffer
// are of one size here.
#pragma once

#include "base/rain.h"
#include "base/tests/cpu_shader.h"
#include "base/tests/denoiser_on_cpu.h"   // CpuGBuffer

extern "C" void cs_rings_look(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_rings_put(CpuGroups* groups, void* entry_parameters, void* globals);

// distance: as MirrorDistance, in w.
inline void cpu_rings_draw(CpuGBuffer& gbuffer, CpuImage& picture, CpuImage& distance, const ViewRays& view, const RainData& rain)
{
    if (!(rain.amount > 0)) return;
    std::vector<glm::uvec2> kept(picture.pixels.size(), glm::uvec2(0x7e007e00, 0x17e00));    // not a number, and a ring
    const RingsFrame data = {.view = view, .drawn = view, .rain = rain, .kept = reinterpret_cast<VkDeviceAddress>(kept.data())};
    const RingsFrame* push = &data;
    struct {
        const void* push;
        CpuImage *picture, *distance;
        CpuGBufferImages gbuffer;
    } globals = {&push, &picture, &distance, CpuGBufferImages(gbuffer)};
    for (const CpuEntry entry : {cs_rings_look, cs_rings_put}) cpu_dispatch(entry, {picture.width, picture.height}, [&](const auto& go) { go(&globals); });
    picture.store();
}
