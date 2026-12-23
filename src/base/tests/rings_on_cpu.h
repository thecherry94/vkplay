// Rings over a finished picture on the CPU: rings_draw of base/rain.cpp with
// the shaders translated to C++. Change both together. Picture and G-buffer
// are of one size here.
#pragma once

#include "base/rain.h"
#include "base/tests/cpu_shader.h"
#include "base/tests/denoiser_on_cpu.h"   // CpuGBuffer

extern "C" void cs_rings_tiles(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_rings_look(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_rings_put(CpuGroups* groups, void* entry_parameters, void* globals);

// distance: as MirrorDistance, in w. Returns the number of tiles with rings.
inline uint32_t cpu_rings_draw(CpuGBuffer& gbuffer, CpuImage& picture, CpuImage& distance, const ViewRays& view, const RainData& rain)
{
    if (!(rain.amount > 0)) return 0;
    const RingsMemory where = rings_memory({picture.width, picture.height});
    std::vector<glm::uvec4> memory(where.size / 16, glm::uvec4(0xffffffff));        // whoever reads what nobody has written shows it
    memory[0] = kNoRingsYet;
    const VkDeviceAddress start = reinterpret_cast<VkDeviceAddress>(memory.data());
    const RingsFrame data = {.view = view, .drawn = view, .rain = rain, .work = start, .tiles = start + where.tiles, .kept = start + where.kept};
    const RingsFrame* push = &data;
    struct {
        const void* push;
        CpuImage *picture, *distance;
        CpuGBufferImages gbuffer;
    } globals = {&push, &picture, &distance, CpuGBufferImages(gbuffer)};
    CpuGroups all = {{0, 0, 0}, {(picture.width + 63) / 64, (picture.height + 63) / 64, 1}};
    cs_rings_tiles(&all, nullptr, &globals);                                        // alone, for it counts
    for (const CpuEntry entry : {cs_rings_look, cs_rings_put}) {
        cpu_dispatch(entry, {memory[0].x * 8, memory[0].y * 8}, [&](const auto& go) { go(&globals); });     // it divides by 8
    }
    picture.store();
    return memory[0].w;
}
