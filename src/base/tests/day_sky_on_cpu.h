// The sky of the day on the processor: day_sky.slang translated to C++.
#pragma once

#include "base/day_sky.h"
#include "base/share_work.h"
#include "base/tests/cpu_shader.h"

extern "C" void cs_air(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_paint(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_cells(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_columns(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_rows(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_chances(CpuGroups* groups, void* entry_parameters, void* globals);

class CpuDaySky {
public:
    CpuDaySky(const AirTables& tables, const std::vector<glm::vec4>& night) : air(tables), view(size_t{3} * kAirView.x * kAirView.y)
    {
        made.size = {kDayPicture, kDayCells};
        made.params = {0, 0, 1, 0};
        const size_t cells = size_t{kDayCells.x} * kDayCells.y;
        made.texels.resize(size_t{kDayPicture.x} * kDayPicture.y + cells + kDayCells.y + 1);
        made.columns.resize(cells);
        made.rows.resize(kDayCells.y);
        const std::vector<glm::vec2> edges = day_row_edges();
        made.rows.insert(made.rows.end(), edges.begin(), edges.end());
        dark = night;
        dark.resize(size_t{kDayPicture.x} * kDayPicture.y);
    }

    // The passes of day_sky_draw, in the same order.
    bool draw(const DaySettings& settings, const DayMoment& moment, uint32_t mistake = 0)
    {
        const DayWork work = day_work(progress, moment.to_sun);
        if (!work.any()) return false;
        if (work.count > 0 && work.first == 0) painted = moment;
        DayFrame frame = day_frame(air.air, settings, painted, mistake);
        const auto address = [](const auto& v) { return reinterpret_cast<VkDeviceAddress>(v.data()); };
        frame.work.x = work.first;
        frame.work.y = work.count;
        if (!clouds.empty()) {
            const CloudField still = cloud_field(settings.clouds, 0, settings.north);
            CloudTurns turns;
            turns.fields[turns.older] = turns.fields[turns.newer] = still;
            day_clouds(frame, turns, still, painted, mistake);
            frame.older = frame.newer = address(clouds);
        }
        frame.air.sunlight = address(air.sunlight);
        frame.air.around = address(air.around);
        frame.night = address(dark);
        frame.view = address(view);
        frame.picture = address(made.texels);
        frame.columns = address(made.columns);
        frame.rows = address(made.rows);
        const VkDeviceAddress push = reinterpret_cast<VkDeviceAddress>(&frame);
        const auto pass = [&](CpuEntry entry, uint32_t x, uint32_t y) {
            share_work(y, work_threads(), [&](uint32_t row) {
                const void* globals[] = {&push};
                CpuGroups groups = {{0, row, 0}, {x, row + 1, 1}};
                entry(&groups, nullptr, globals);
            });
        };
        if (work.air) pass(cs_air, kAirView.x / 8, kAirView.y / 8);
        if (work.count > 0) {
            pass(cs_paint, kDayPicture.x / 8, work.count);
            pass(cs_cells, kDayCells.x / 8, (work.count + 7) / 8);
        }
        if (work.tables) {
            pass(cs_columns, 1, kDayCells.y);
            pass(cs_rows, 1, 1);
            pass(cs_chances, kDayCells.x / 8, kDayCells.y / 8);
        }
        return true;
    }

    const AirTables& air;
    EnvironmentData made;       // as environment_light and the rest of environment.slang read it
    std::vector<glm::vec4> view, dark;
    std::vector<glm::uvec2> clouds;         // a map of kCloudMap as clouds.slang makes it; empty: none
    DayProgress progress;
    DayMoment painted;
};
