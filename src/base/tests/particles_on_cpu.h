// Fire and sparks on the CPU: particles_trace and particles_draw of base/particles.cpp with
// the shaders translated to C++, and without a rasterizer: every pixel asks for itself
// (cs_particles). Change both together. Used by the model scene's realtime_on_cpu.
#pragma once

#include "base/particles.h"
#include "base/tests/cpu_shader.h"
#include "base/tests/denoiser_on_cpu.h"   // CpuGBuffer

extern "C" void cs_sparks(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_particles(CpuGroups* groups, void* entry_parameters, void* globals);

class CpuParticles {
public:
    // world: what the stand-in for raytrace.slang follows its rays through.
    explicit CpuParticles(const void* world) : world_(world), states_(kMostSparks, SparkState{glm::vec3(NAN), 0xffffffff, glm::vec3(NAN), 0xffffffff}) {}

    // mirrored: how far away mirrored things are, in w; null: nothing is seen in water.
    void draw(const ParticleLines& lines, const ParticleSettings& settings, CpuGBuffer& gbuffer, CpuImage& picture, CpuImage* mirrored, const PathScene& scene,
              const ViewRays& view, const glm::mat4& view_proj, double clock)
    {
        const GpuImage some;
        ParticlesFrame data = particles_frame(lines, settings, view, view_proj, view, clock, {.image = mirrored ? &some : nullptr});
        data.vertices = scene.vertices;
        data.indices = scene.indices;
        data.instances = scene.instances;
        data.materials = scene.materials;
        data.sparks = reinterpret_cast<VkDeviceAddress>(states_.data());
        struct {
            const void* frame;
            void* tlas;
            CpuImage *mirrored, *picture;
            CpuGBufferImages gbuffer;
            const void* world;
        } globals = {&data, nullptr, mirrored ? mirrored : &gbuffer.base_metal, &picture, CpuGBufferImages(gbuffer), world_};
        CpuGroups sparks = {{0, 0, 0}, {(data.options.w + 63) / 64, 1, 1}};
        cs_sparks(&sparks, nullptr, &globals);
        cpu_dispatch(cs_particles, {picture.width, picture.height}, [&](const auto& go) { go(&globals); });
        picture.store();
    }

private:
    const void* world_;
    std::vector<SparkState> states_;
};
