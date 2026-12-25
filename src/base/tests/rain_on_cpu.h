// The falling rain on the CPU: the shaders of base/rain.cpp, translated to
// C++, in the same order. Change both together. Used by test_rain and the
// model scene's realtime_on_cpu.
#pragma once

#include "base/rain.h"
#include "base/tests/cpu_shader.h"
#include "base/tests/denoiser_on_cpu.h"   // CpuGBuffer


extern "C" void cs_rain_light(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_rain_rows(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_rain(CpuGroups* groups, void* entry_parameters, void* globals);

class CpuRain {
public:
    // world: what the stand-in for raytrace.slang follows its rays through.
    CpuRain(RainMap map, const void* world) : map_(std::move(map)), world_(world), cells_(size_t{2} * kRainCellCount, glm::vec4(777)), rows_(size_t{kRainDirections} * (kRainRows + kRainSplashes + kDripRows), glm::vec4(777)) {}

    RainData data(float amount, double clock, uint32_t mistake, float wet = 0) const
    {
        return rain_data(map_, reinterpret_cast<VkDeviceAddress>(map_.squares.data()), amount, clock, mistake, wet);
    }
    void draw(CpuGBuffer& gbuffer, CpuImage& picture, const PathScene& scene, const ViewRays& output, const PathLight& light, uint32_t lamps, const RainData& rain, const DripsNear& drips = {},
              glm::vec2 leans = RainFrame().leans)
    {
        if (!(rain.amount > 0)) return;
        uint32_t turns = 0;
        RainFrame data = rain_frame(rain, output, {gbuffer.depth.width, gbuffer.depth.height}, light, scene, lamps, past_, turns, leans);
        data.stored = reinterpret_cast<VkDeviceAddress>(cells_.data());
        data.rows = reinterpret_cast<VkDeviceAddress>(rows_.data());
        data.splashes = reinterpret_cast<VkDeviceAddress>(rows_.data() + size_t{kRainDirections} * kRainRows);
        data.drip_rows = data.splashes + VkDeviceSize{16} * kRainDirections * kRainSplashes;
        data.drips = reinterpret_cast<VkDeviceAddress>(drips.drips.data());
        data.drip_sectors = reinterpret_cast<VkDeviceAddress>(drips.sectors.data());
        if (drips.drips.empty()) data.rain.parts &= ~kDrips;
        if (data.options.x == 0) std::fill(cells_.begin(), cells_.end(), glm::vec4(0));
        struct {
            const void* frame;
            CpuImage *depth, *picture;
            void* tlas;
            CpuGBufferImages gbuffer;
            const void* world;
        } globals = {&data, &gbuffer.depth, &picture, nullptr, CpuGBufferImages(gbuffer), world_};
        CpuGroups cells = {{0, 0, 0}, {(turns + 63) / 64, 1, 1}};
        cs_rain_light(&cells, nullptr, &globals);
        CpuGroups directions = {{0, 0, 0}, {kRainDirections / 64, 1, 1}};
        cs_rain_rows(&directions, nullptr, &globals);
        cpu_dispatch(cs_rain, {picture.width, picture.height}, [&](const auto& go) { go(&globals); });
        picture.store();
    }
    const RainMap& map() const { return map_; }
    // How many rows of drops are kept for a direction.
    uint32_t rows_in(uint32_t direction) const
    {
        uint32_t count = 0;
        while (count + 1 < kRainRows && glm::length(glm::vec2(rows_[size_t{direction} * kRainRows + count])) < 1e5f) ++count;
        return count;
    }

private:
    RainMap map_;
    const void* world_;
    std::vector<glm::vec4> cells_, rows_;
    RainPast past_;
};
