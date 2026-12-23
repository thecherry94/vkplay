// Drops on window panes on the CPU: pane_drops_draw of base/pane_drops.cpp with
// the shaders translated to C++. Change both together.
#pragma once

#include "base/pane_drops.h"
#include "base/tests/cpu_shader.h"
#include "base/tests/denoiser_on_cpu.h"   // CpuGBuffer

extern "C" void cs_pane_tracks(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_pane_look(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_pane_put(CpuGroups* groups, void* entry_parameters, void* globals);

// Returns how many panes were close enough.
inline uint32_t cpu_pane_drops_draw(std::span<const RainedPane> panes, CpuGBuffer& gbuffer, CpuImage& picture, const ViewRays& output, const glm::mat4& view_proj,
                                    std::span<const GpuInstance> moving, const RainData& rain)
{
    const VkExtent2D size = {picture.width, picture.height};
    if (!(rain.amount > 0) || panes.empty()) return 0;
    const PaneTurns turns = pane_turns(panes, moving, view_proj, output.camera, size);
    if (turns.count == 0) return 0;
    std::vector<float> reached;
    for (const RainedPane& pane : panes) reached.insert(reached.end(), pane.reached.begin(), pane.reached.end());
    std::vector<uint32_t> kept(size_t{size.width} * size.height, 0xffffffff);     // whoever reads what nobody has written shows it
    std::vector<glm::vec4> running(PaneTracks::kSize / sizeof(glm::vec4), glm::vec4(777));
    PaneDropsFrame data = {.view = output,
                           .rain = {.amount = rain.amount, .clock = rain.clock, .mistake = rain.mistake, .reached = reinterpret_cast<VkDeviceAddress>(reached.data()),
                                    .lanes = reinterpret_cast<VkDeviceAddress>(running.data()), .tracks = reinterpret_cast<VkDeviceAddress>(running.data()) + PaneTracks::kLanes},
                           .depths = {gbuffer.depth.width, gbuffer.depth.height},
                           .kept = reinterpret_cast<VkDeviceAddress>(kept.data())};
    std::copy_n(turns.panes, turns.count, data.panes);
    for (uint32_t i = 0; i < turns.count; ++i) {
        const VkRect2D& area = turns.areas[i];
        const PaneDropsPush push = {.pane = i, .first = static_cast<uint32_t>(area.offset.x / 8) | static_cast<uint32_t>(area.offset.y / 8) << 16};
        struct {
            const void* push;
            CpuImage* picture;
            const PaneDropsFrame* frame;
            CpuGBufferImages gbuffer;
        } globals = {&push, &picture, &data, CpuGBufferImages(gbuffer)};
        CpuGroups lanes = {{0, 0, 0}, {lane_groups(turns.panes[i]), kPaneRows / 8, 1}};
        cs_pane_tracks(&lanes, nullptr, &globals);
        // cpu_dispatch divides by 8, and a group of the first shader has 16 x 16 pixels.
        cpu_dispatch(cs_pane_look, {(area.extent.width + 1) / 2, (area.extent.height + 1) / 2}, [&](const auto& go) { go(&globals); });
        cpu_dispatch(cs_pane_put, area.extent, [&](const auto& go) { go(&globals); });
        picture.store();
    }
    return turns.count;
}
