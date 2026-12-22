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

class CpuFog {
public:
    // world: what the stand-in for raytrace.slang follows its rays through.
    CpuFog(VkExtent2D picture, const void* world) : picture_(picture), size_(fog_size(picture)), world_(world)
    {
        CpuImage rubbish(size_, CpuFormat::Half);          // must never be used
        for (glm::vec4& p : rubbish.pixels) p = glm::vec4(777);
        for (int i = 0; i < 2; ++i) found_[i] = mean_[i] = blurred_[i] = rubbish;
    }

    void draw(CpuGBuffer& gbuffer, CpuImage& hdr, const PathScene& scene, const ViewRays& view, const PathLight& light, uint32_t frame,
              const FogSettings& settings)
    {
        const FogSettings s = fog_settings_checked(settings);
        const uint32_t past = newest_, now = 1 - newest_;
        const bool remembers = !fresh_ && (frame > 0 || s.mistake == kBreakFogIgnoresCut);
        const FogFrame data = fog_frame(s, view, remembers ? &past_ : nullptr, light, scene, frame);
        const auto pass = [&](CpuEntry entry, VkExtent2D extent, int32_t spacing, CpuImage* from, CpuImage* to) {
            const struct {
                const FogFrame* frame;
                uint32_t first_row, row_count;
                int32_t spacing;
                uint32_t unused;
            } push = {&data, 0, extent.height, spacing, 0};
            struct {
                const void* push;
                CpuImage *depth, *hdr;
                void* tlas;
                CpuImage *found, *past_found, *past_mean, *from, *to;
                CpuGBufferImages gbuffer;
                const void* world;
            } globals = {&push, &gbuffer.depth, &hdr, nullptr, &found_[now], &found_[past], &mean_[past], from, to, CpuGBufferImages(gbuffer), world_};
            cpu_dispatch(entry, extent, [&](const auto& go) { go(&globals); });
            to->store();
        };
        pass(cs_scatter, size_, 0, nullptr, &found_[now]);
        pass(cs_remember, size_, 0, nullptr, &mean_[now]);
        CpuImage* light_found = &mean_[now];
        for (uint32_t i = 0; i < s.passes; ++i) {
            pass(cs_blur, size_, 1 << i, light_found, &blurred_[i % 2]);
            light_found = &blurred_[i % 2];
        }
        pass(cs_apply, picture_, 0, light_found, &hdr);
        light_ = light_found;
        newest_ = now;
        fresh_ = false;
        past_ = {view, air_lit(s, light, scene)};
    }

    const CpuImage& mean() const { return mean_[newest_]; }
    CpuImage* light() const { return light_; }      // the finished one of the last picture, or null

private:
    VkExtent2D picture_, size_;
    const void* world_;
    CpuImage found_[2], mean_[2], blurred_[2];
    CpuImage* light_ = nullptr;
    uint32_t newest_ = 0;
    bool fresh_ = true;
    FogPast past_;
};
