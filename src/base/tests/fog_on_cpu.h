// The fog on the CPU: the shaders of base/fog.cpp, translated to C++, in the
// same order and with images of the same precision. Change both together.
// Used by test_fog and the model scene's realtime_on_cpu.
#pragma once

#include "base/fog.h"
#include "base/tests/cpu_shader.h"
#include "base/tests/denoiser_on_cpu.h"   // CpuGBuffer

extern "C" void cs_scatter(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_remember(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_blur(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_apply(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_beams(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_beams_seen(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_beams_mix(CpuGroups* groups, void* entry_parameters, void* globals);

class CpuFog {
public:
    // world: what the stand-in for raytrace.slang follows its rays through.
    CpuFog(VkExtent2D picture, const void* world) : picture_(picture), size_(fog_size(picture)), world_(world)
    {
        CpuImage rubbish(size_, CpuFormat::Half);          // must never be used
        for (glm::vec4& p : rubbish.pixels) p = glm::vec4(777);
        for (int i = 0; i < 2; ++i) found_[i] = mean_[i] = blurred_[i] = seen_[i] = rubbish;
        beams_ = rubbish;
    }

    void draw(CpuGBuffer& gbuffer, CpuImage& hdr, const PathScene& scene, const ViewRays& view, const PathLight& light, uint32_t frame,
              const FogSettings& settings)
    {
        const FogSettings s = fog_settings_checked(settings);
        const uint32_t past = newest_, now = 1 - newest_;
        const bool remembers = !fresh_ && (frame > 0 || s.mistake == kBreakFogIgnoresCut);
        FogFrame data = fog_frame(s, view, remembers ? &past_ : nullptr, light, scene, frame);
        const bool beams = data.lights.free.count > 0;
        data.beams = (beams && remembers && has_beams_ ? 1u : 0u) | (beams_apart ? 2u : 0u);
        has_beams_ = beams;
        const auto pass = [&](CpuEntry entry, VkExtent2D extent, int32_t spacing, CpuImage* from, CpuImage* to) {
            const struct {
                uint32_t first_row, row_count;
                int32_t spacing;
            } push = {0, extent.height, spacing};
            struct {
                const void* push;
                const FogFrame* fog;
                CpuImage *depth, *hdr;
                void* tlas;
                CpuImage *found, *past_found, *past_mean, *from, *to;
                CpuGBufferImages gbuffer;
                const void* world;
            } globals = {&push, &data, &gbuffer.depth, &hdr, nullptr, &found_[now], &found_[past], &mean_[past], from, to, CpuGBufferImages(gbuffer), world_};
            cpu_dispatch(entry, extent, [&](const auto& go) { go(&globals); });
            to->store();
        };
        // The passes for free lamps come from another file, whose own images stand before those of the fog.
        const auto beam_pass = [&](CpuEntry entry, VkExtent2D extent, CpuImage* to) {
            const struct {
                uint32_t first_row, row_count;
                int32_t spacing;
            } push = {0, extent.height, 0};
            struct {
                CpuImage *beams, *seen_now, *seen_before;
                const void* push;
                const FogFrame* fog;
                CpuImage *depth, *hdr;
                void* tlas;
                CpuImage *found, *past_found, *past_mean, *from, *to;
                CpuGBufferImages gbuffer;
                const void* world;
            } globals = {&beams_, &seen_[now], &seen_[past], &push, &data, &gbuffer.depth, &hdr, nullptr, &found_[now], &found_[past], &mean_[past], nullptr, nullptr, CpuGBufferImages(gbuffer), world_};
            cpu_dispatch(entry, extent, [&](const auto& go) { go(&globals); });
            to->store();
        };
        pass(cs_scatter, size_, 0, nullptr, &found_[now]);
        if (beams) beam_pass(cs_beams, size_, &beams_);
        pass(cs_remember, size_, 0, nullptr, &mean_[now]);
        if (beams) beam_pass(cs_beams_seen, size_, &seen_[now]);
        CpuImage* light_found = &mean_[now];
        for (uint32_t i = 0; i < fog_passes(s, data.lights); ++i) {
            pass(cs_blur, size_, 1 << i, light_found, &blurred_[i % 2]);
            light_found = &blurred_[i % 2];
        }
        pass(cs_apply, picture_, 0, light_found, &hdr);
        if (beams) beam_pass(cs_beams_mix, picture_, &hdr);
        light_ = light_found;
        newest_ = now;
        fresh_ = false;
        past_ = {view, air_lit(s, light, scene)};
    }

    bool beams_apart = false;                       // as Fog::beams_apart, but here they come into the same picture
    const CpuImage& mean() const { return mean_[newest_]; }
    CpuImage* light() const { return light_; }      // the finished one of the last picture, or null

private:
    VkExtent2D picture_, size_;
    const void* world_;
    CpuImage found_[2], mean_[2], blurred_[2], beams_, seen_[2];
    bool has_beams_ = false;
    CpuImage* light_ = nullptr;
    uint32_t newest_ = 0;
    bool fresh_ = true;
    FogPast past_;
};
