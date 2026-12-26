// The steam on the CPU: the shaders of base/steam.cpp, translated to C++, in
// the same order. Change both together. Used by test_steam and the model
// scene's realtime_on_cpu.
#pragma once

#include "base/steam.h"
#include "base/tests/cpu_shader.h"
#include "base/tests/denoiser_on_cpu.h"   // CpuGBuffer

extern "C" void cs_steam_light(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_steam_remember(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_steam(CpuGroups* groups, void* entry_parameters, void* globals);

class CpuSteam {
public:
    // world: what the stand-in for raytrace.slang follows its rays through.
    explicit CpuSteam(const void* world) : world_(world), cells_(size_t{kSteamStored}, glm::vec4(777)) {}   // must never be used

    void draw(CpuGBuffer& gbuffer, CpuImage& hdr, CpuImage* fog_light, const PathScene& scene, const ViewRays& view, const PathLight& light,
              uint32_t frame, double clock, const std::vector<Plume>& plumes, const SteamSettings& settings, const FogSettings& fog)
    {
        if (plumes.empty() || !(settings.amount > 0)) return;
        FogSettings air = fog;
        if (!fog_light) air.density = 0;
        SteamFrame data = steam_frame(settings, plumes, air, view, light, scene, frame, !fresh_ && frame > 0 ? &past_ : nullptr, clock);
        data.cells = reinterpret_cast<VkDeviceAddress>(cells_.data());
        struct {
            const void* frame;
            CpuImage *depth, *hdr;
            void* tlas;
            CpuImage* fog_light;
            CpuGBufferImages gbuffer;
            const void* world;
        } globals = {&data, &gbuffer.depth, &hdr, nullptr, fog_light ? fog_light : &hdr, CpuGBufferImages(gbuffer), world_};
        CpuGroups shares = {{0, 0, 0}, {steam_turns(data) * kSteamCells * kSteamShares / 64, 1, 1}}, cells = {{0, 0, 0}, {steam_turns(data) * kSteamCells / 64, 1, 1}};
        if (steam_turns(data) > 0) {
            cs_steam_light(&shares, nullptr, &globals);
            cs_steam_remember(&cells, nullptr, &globals);
        }
        if (data.options.z > 0) cpu_dispatch(cs_steam, {hdr.width, hdr.height}, [&](const auto& go) { go(&globals); });
        hdr.store();
        if (fresh_ || frame == 0) past_ = {};
        fresh_ = false;
        steam_remember(past_, data, air_lit(fog_settings_checked(fog), light, scene));
    }

    const std::vector<glm::vec4>& cells() const { return cells_; }

private:
    const void* world_;
    std::vector<glm::vec4> cells_;
    bool fresh_ = true;
    SteamPast past_;
};
