// The denoiser on the CPU: the shaders of base/denoiser.cpp, translated to
// C++, in the same order and with images of the same precision. Change both
// together. Used by test_denoiser and the model scene's realtime_on_cpu.
#pragma once

#include "base/denoiser.h"
#include "base/tests/cpu_shader.h"

#include <initializer_list>
#include <utility>

extern "C" void cs_accumulate(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_repair(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_filter(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_sun(CpuGroups* groups, void* entry_parameters, void* globals);

struct CpuGBuffer {
    CpuImage depth, base_metal, normal, geometric_normal, rough_occlusion, motion, moved;
    CpuGBuffer() = default;
    // The formats of kGBufferColorFormats (base/gbuffer.h).
    explicit CpuGBuffer(VkExtent2D extent)
        : depth(extent), base_metal(extent, CpuFormat::Srgb8), normal(extent, CpuFormat::Snorm16),
          geometric_normal(extent, CpuFormat::Snorm16), rough_occlusion(extent, CpuFormat::Unorm8), motion(extent, CpuFormat::Half), moved(extent, CpuFormat::Half) {}
};
// In the order in which generated code wants them.
struct CpuGBufferImages {
    CpuImage *depth, *base_metal, *normal, *geometric_normal, *rough_occlusion;
    explicit CpuGBufferImages(CpuGBuffer& g)
        : depth(&g.depth), base_metal(&g.base_metal), normal(&g.normal), geometric_normal(&g.geometric_normal), rough_occlusion(&g.rough_occlusion) {}
};

class CpuDenoiser {
public:
    struct Inputs {
        CpuGBuffer* gbuffer = nullptr;
        CpuImage *diffuse = nullptr, *specular = nullptr, *sun = nullptr;
        ViewRays view = {};
        glm::vec2 jitter = {};
        float sun_radius = 0;
        bool reset = false;
        bool things_move = false;               // then gbuffer->moved counts
        // What smooth surfaces show, now and in the previous frame; or none.
        CpuImage *mirror_place = nullptr, *mirror_normals = nullptr, *past_mirror_place = nullptr, *past_mirror_normals = nullptr;
    };
    struct Result {
        CpuImage *diffuse, *specular, *sun, *history;
    };

    explicit CpuDenoiser(VkExtent2D extent) : extent_(extent), sun_(extent), no_mirror_(extent)
    {
        CpuImage rubbish(extent, CpuFormat::Half);         // must never be used
        for (glm::vec4& p : rubbish.pixels) p = glm::vec4(777);
        for (Memory& m : memory_) m.guide = m.diffuse = m.specular = m.spread = m.quick = rubbish;
        for (int i = 0; i < 2; ++i) diffuse_[i] = specular_[i] = rubbish;
    }

    Result denoise(const Inputs& in, const DenoiserSettings& settings)
    {
        const DenoiserSettings s = denoiser_settings_checked(settings);
        Memory &past = memory_[newest_], &now = memory_[1 - newest_];
        const DenoiseFrame data = {
            .view = in.view,
            .previous = fresh_ ? in.view : view_,
            .moved = glm::vec4(fresh_ ? glm::vec3(0) : glm::vec3(in.view.camera) - glm::vec3(view_.camera), in.things_move ? 1.0f : 0.0f),
            .jitter = {in.jitter, jitter_},
            .options = {!fresh_ && !in.reset ? 1u : 0u, s.most_frames, s.mistake, s.stages},
            .strength = {s.difference, s.old_light, in.sun_radius, in.mirror_place ? 1.0f : 0.0f},
        };
        const auto pass = [&](CpuEntry entry, int32_t spacing, int from, int to) {
            const struct {
                const DenoiseFrame* frame;
                int32_t spacing;
                uint32_t unused;
            } push = {&data, spacing, 0};
            struct {
                const void* push;
                CpuImage *plane, *motion, *noisy[3], *in[5], *past[5], *out[5], *keep[2], *out_sun, *mirrors[4], *moved;
                CpuGBufferImages gbuffer;
            } globals = {&push, &in.gbuffer->geometric_normal, &in.gbuffer->motion, {in.diffuse, in.specular, in.sun},
                         {&now.guide, &diffuse_[from], &specular_[from], &now.spread, &now.quick},
                         {&past.guide, &past.diffuse, &past.specular, &past.spread, &past.quick},
                         {&now.guide, &diffuse_[to], &specular_[to], &now.spread, &now.quick},
                         {&now.diffuse, &now.specular}, &sun_,
                         {or_none(in.mirror_place), or_none(in.mirror_normals), or_none(in.past_mirror_place), or_none(in.past_mirror_normals)},
                         &in.gbuffer->moved, CpuGBufferImages(*in.gbuffer)};
            cpu_dispatch(entry, extent_, [&](const auto& go) { go(&globals); });
            for (CpuImage* image : {&now.guide, &diffuse_[to], &specular_[to], &now.spread, &now.quick, &now.diffuse, &now.specular}) image->store();
        };
        pass(cs_accumulate, 0, 1, 0);
        pass(cs_repair, 0, 0, 1);
        int newest = 1;
        for (uint32_t i = 0; (s.stages & kFilterNeighbours) && i < s.passes; ++i, newest = 1 - newest) pass(cs_filter, 1 << i, newest, 1 - newest);
        if (in.sun_radius > 0) pass(cs_sun, 0, newest, 1 - newest);
        newest_ = 1 - newest_;
        fresh_ = false;
        view_ = in.view;
        jitter_ = in.jitter;
        return {&diffuse_[newest], &specular_[newest], in.sun_radius > 0 ? &sun_ : in.sun, &now.diffuse};
    }

private:
    CpuImage* or_none(CpuImage* image) { return image ? image : &no_mirror_; }

    struct Memory {
        CpuImage guide, diffuse, specular, spread, quick;
    };
    VkExtent2D extent_;
    Memory memory_[2];
    CpuImage diffuse_[2], specular_[2], sun_, no_mirror_;
    uint32_t newest_ = 0;
    bool fresh_ = true;
    ViewRays view_ = {};
    glm::vec2 jitter_ = {};
};
