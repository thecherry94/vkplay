// Shadows of moving things on the CPU: the shaders of base/moving_shadows.cpp,
// translated to C++, in the same order and with images of the same precision.
// Change both together. There is no upscaler here: the picture stays as large.
#pragma once

#include "base/moving_shadows.h"
#include "base/tests/cpu_shader.h"
#include "base/tests/denoiser_on_cpu.h"   // CpuGBuffer

extern "C" void cs_shadow_tiles(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_shadow_ways(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_shadow_widen(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_shadow_remember(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_shadow_left(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_shadow_even(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_shadow_lay(CpuGroups* groups, void* entry_parameters, void* globals);

class CpuMovingShadows {
public:
    struct Inputs {
        CpuGBuffer* gbuffer = nullptr;
        CpuImage *lost = nullptr, *whole = nullptr, *way = nullptr, *pane = nullptr;     // of LightSignals
        CpuImage *diffuse = nullptr, *specular = nullptr;               // what the picture was made of
        MovingShadowNow now;
    };

    explicit CpuMovingShadows(VkExtent2D extent) : pixels_(extent), tiles_(shadow_tiles(extent))
    {
        CpuImage rubbish(tiles_, CpuFormat::Half);          // must never be used
        for (glm::vec4& p : rubbish.pixels) p = glm::vec4(777);
        for (Memory& m : memory_) m.guide = m.lost = m.whole = rubbish;
        for (int i = 0; i < 2; ++i) {
            lost_[i] = whole_[i] = ways_[i] = rubbish;
            left_[i] = CpuImage(extent, CpuFormat::Half);
        }
    }

    // picture: put together, with fog and steam. The shadows are in it afterwards.
    void draw(const Inputs& in, CpuImage& picture, const MovingShadowSettings& settings)
    {
        const MovingShadowSettings s = moving_shadow_settings_checked(settings);
        Memory &past = memory_[newest_], &kept = memory_[1 - newest_];
        const MovingShadowFrame data = moving_shadow_frame(s, past_, in.now);
        const auto pass = [&](CpuEntry entry, VkExtent2D extent, uint32_t number, int from, CpuImage& ways, CpuImage& now_lost, CpuImage& now_whole, CpuImage& out_lost, CpuImage& out_whole) {
            const struct {
                const MovingShadowFrame* frame;
                int32_t spacing;
                uint32_t number;
            } push = {&data, 1 << number, number};
            struct {
                const void* push;
                CpuImage *picture, *motion, *moved, *diffuse, *specular, *lost, *whole, *way, *pane, *in[4], *past[3], *out[4], *in_left, *out_left;
                void* sampler;
                CpuGBufferImages gbuffer;
            } globals = {&push, &picture, &in.gbuffer->motion, &in.gbuffer->moved, in.diffuse, in.specular, in.lost, in.whole, in.way, in.pane,
                         {&kept.guide, &now_lost, &now_whole, &ways}, {&past.guide, &past.lost, &past.whole}, {&kept.guide, &out_lost, &out_whole, &ways_[1 - from]},
                         &left_[from], &left_[1 - from], nullptr, CpuGBufferImages(*in.gbuffer)};
            cpu_dispatch(entry, extent, [&](const auto& go) { go(&globals); });
            for (CpuImage* written : {&kept.guide, &out_lost, &out_whole, &ways_[1 - from], &left_[1 - from], &picture}) written->store();
        };
        const auto of_tiles = [&](CpuEntry entry, uint32_t number, int from, CpuImage& ways) {
            pass(entry, tiles_, number, from, ways, lost_[from], whole_[from], lost_[1 - from], whole_[1 - from]);
        };
        of_tiles(cs_shadow_tiles, 0, 1, ways_[1]);
        int from = 0;
        for (uint32_t i = 0; i < s.passes; ++i, from = 1 - from) {
            // It writes nothing but ways.
            pass(cs_shadow_ways, tiles_, i, from, ways_[from], lost_[0], whole_[0], lost_[1], whole_[1]);
        }
        CpuImage ways = ways_[from];
        from = 0;
        for (uint32_t i = 0; i < s.passes; ++i, from = 1 - from) of_tiles(cs_shadow_widen, i, from, ways);
        pass(cs_shadow_remember, tiles_, 0, 0, ways, lost_[from], whole_[from], kept.lost, kept.whole);
        for (const auto& [entry, first] : {std::pair{cs_shadow_left, 1}, {cs_shadow_even, 0}, {cs_shadow_lay, 1}}) {
            pass(entry, pixels_, 0, first, ways, kept.lost, kept.whole, lost_[0], whole_[0]);
        }
        newest_ = 1 - newest_;
        past_ = {true, in.now.frame, in.now.view};
    }

private:
    struct Memory {
        CpuImage guide, lost, whole;
    };
    VkExtent2D pixels_, tiles_;
    Memory memory_[2];
    CpuImage lost_[2], whole_[2], ways_[2], left_[2];
    uint32_t newest_ = 0;
    MovingShadowPast past_;
};
