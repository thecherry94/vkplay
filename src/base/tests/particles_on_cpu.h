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
    // coarse: what stands there is only known for one pixel in four, as before an upscaler that makes the picture twice as wide.
    void draw(const ParticleLines& lines, const ParticleSettings& settings, CpuGBuffer& gbuffer, CpuImage& picture, CpuImage* mirrored, const PathScene& scene,
              const ViewRays& view, const glm::mat4& view_proj, double clock, bool coarse = false)
    {
        if (coarse) {
            const VkExtent2D half = {picture.width / 2, picture.height / 2};
            CpuGBuffer fewer(half);
            for (const auto& [from, to] : {std::pair(&gbuffer.depth, &fewer.depth), {&gbuffer.base_metal, &fewer.base_metal}, {&gbuffer.normal, &fewer.normal},
                                           {&gbuffer.geometric_normal, &fewer.geometric_normal}, {&gbuffer.rough_occlusion, &fewer.rough_occlusion}}) thin_out(*from, *to);
            CpuImage distances(half, mirrored ? mirrored->format : CpuFormat::Full);
            if (mirrored) thin_out(*mirrored, distances);
            // The camera of every second pixel: a quarter of its own pixels further up and to the left.
            ViewRays drawn = view;
            drawn.forward -= view.right / float(picture.width) + view.down / float(picture.height);
            drawn.size = {half.width, half.height, view.size.z, view.size.w};
            return draw_from(lines, settings, fewer, picture, mirrored ? &distances : nullptr, scene, view, drawn, view_proj, clock);
        }
        draw_from(lines, settings, gbuffer, picture, mirrored, scene, view, view, view_proj, clock);
    }

private:
    static void thin_out(const CpuImage& from, CpuImage& to)
    {
        for (uint32_t y = 0; y < to.height; ++y) {
            for (uint32_t x = 0; x < to.width; ++x) to.pixels[size_t{y} * to.width + x] = from.pixels[size_t{2 * y} * from.width + 2 * x];
        }
    }
    void draw_from(const ParticleLines& lines, const ParticleSettings& settings, CpuGBuffer& gbuffer, CpuImage& picture, CpuImage* mirrored, const PathScene& scene,
                   const ViewRays& view, const ViewRays& drawn, const glm::mat4& view_proj, double clock)
    {
        const GpuImage some;
        ParticlesFrame data = particles_frame(lines, settings, view, view_proj, drawn, clock, {.image = mirrored ? &some : nullptr});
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

    const void* world_;
    std::vector<SparkState> states_;
};
