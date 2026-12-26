// Free lamps without a GPU (base/free_lamps.h): their list as the card would have it, and the cells, filled by shaders/free_cells.slang translated to
// C++. Link with vkplay_shader_on_cpu(... free_cells.slang cs_free_least cs_free_blocks cs_free_cells).
#pragma once

#include "base/free_lamps.h"
#include "base/tests/cpu_shader.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <span>
#include <vector>

extern "C" void cs_free_least(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_free_blocks(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_free_cells(CpuGroups* groups, void* entry_parameters, void* globals);

struct CpuFreeLamps {
    std::vector<FreeLampData> data;
    std::vector<FreeSlot> table;
    std::vector<FreeBlock> blocks;
    std::vector<FreeCell> cells;

    // As free_lamps_draw. What it returns holds until the next call.
    FreeLampsRef draw(std::span<const FreeLamp> lamps, glm::vec3 eye, uint32_t mistake = 0)
    {
        FreeLampsRef ref;
        data.clear();
        for (const FreeLamp& l : lamps) data.push_back(free_lamp_data(l));
        if (lamps.empty()) return ref;
        table = free_lamp_table(lamps, ref.whole);
        ref.lamps = reinterpret_cast<VkDeviceAddress>(data.data());
        ref.table = reinterpret_cast<VkDeviceAddress>(table.data());
        ref.count = static_cast<uint32_t>(lamps.size());
        if (ref.count <= kFewLamps) return ref;
        blocks.resize(kFreeBlocks);
        cells.resize(kAllFreeCells);
        ref.grid = glm::vec4(eye, kFinestCell);
        ref.cells = reinterpret_cast<VkDeviceAddress>(cells.data());
        const struct {
            FreeLampsRef lamps;
            FreeBlock* blocks;
            uint32_t mistake, words;
        } push = {ref, blocks.data(), mistake, (ref.count + 31) / 32};
        const void* globals = &push;
        CpuGroups parts = {{0, 0, 0}, {kFreeBlocks * kFreeBest / 64, 1, 1}}, all_blocks = {{0, 0, 0}, {(kFreeBlocks * push.words + 63) / 64, 1, 1}}, all_cells = {{0, 0, 0}, {kFreeBlocks, 1, 1}};
        cs_free_least(&parts, nullptr, &globals);
        cs_free_blocks(&all_blocks, nullptr, &globals);
        cs_free_cells(&all_cells, nullptr, &globals);
        return ref;
    }
};
