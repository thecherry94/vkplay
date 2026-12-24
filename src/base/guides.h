// The images that tell DLSS Ray Reconstruction what the surfaces are like
// (RayReconstructionInputs in base/dlss_rr.h), made from the G-buffer by
// shaders/guides.slang. They know nothing about where the light comes from.
#pragma once

#include "base/gbuffer.h"
#include "base/gpu.h"
#include "base/image.h"
#include "base/pathtracer.h"   // PathScene

struct LightSignals;             // base/realtime_paths.h

struct Guides {
    // All at render size.
    GpuImage diffuse_albedo, specular_albedo, normal_roughness;   // R16G16B16A16_SFLOAT
    GpuImage reflection_distance;                                 // R32_SFLOAT, metres from a surface to what it mirrors; kNoReflection: nothing, or nobody has looked
    // Only with ReflectionGuide::ThroughMirrors. In place of the G-buffer's own
    // where a surface is a mirror; everywhere else the same.
    GpuImage depth;                                               // R32_SFLOAT, as the depth buffer
    GpuImage motion;                                              // R16G16_SFLOAT, as GBuffer::motion

    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline surfaces = VK_NULL_HANDLE, reflections = VK_NULL_HANDLE, panes = VK_NULL_HANDLE;
    VkPipeline through_mirrors = VK_NULL_HANDLE, through_mirrors_moving = VK_NULL_HANDLE;
    VkPipeline clear = VK_NULL_HANDLE;
};

// What Ray Reconstruction is told about what is seen in mirrors.
enum class ReflectionGuide {
    None,              // nothing
    Distance,          // how far away it is; enough to find it again while only the camera moves
    ThroughMirrors,    // where its image stands and how that moves, as if one looked through a window; only for smooth mirrors
};

// `textures`: the layout of the TextureTable.
bool guides_create(Gpu& gpu, VkDescriptorSetLayout textures, Guides& out);
bool guides_resize(Gpu& gpu, VkExtent2D render_size, Guides& guides);   // the GPU must be idle
void guides_free_images(Gpu& gpu, Guides& guides);
void guides_destroy(Gpu& gpu, Guides& guides);

// Between gbuffer_end and the first pass that adds light: `hdr` still holds
// what the surfaces emit. `view` is the address of the ViewRays the G-buffer
// was drawn with, `motion` that of its MotionCamera. Leaves all images in
// SHADER_READ_ONLY_OPTIMAL for compute shaders. Traces one ray per pixel with Distance, and one for each
// pixel of a mirror with ThroughMirrors; with None reflection_distance must not be used.
// mistake: 250 and 251, see guides.slang.
void guides_draw(const Guides& guides, VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr, VkDeviceAddress view,
                 VkDeviceAddress motion, const PathScene& scene, ReflectionGuide reflections, uint32_t mistake = 0);
// Once cs_find_panes has found the panes (LightSignals::pane): their share in both
// albedos. Only in scene.pane_areas, and leaves the images as guides_draw does.
void guides_panes(const Guides& guides, VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr, const GpuImage& pane, const PathScene& scene);
// The same for clear bodies, once cs_clear has found what is seen in them: all guides, but only in scene.clear_areas.
void guides_clear(const Guides& guides, VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr, const LightSignals& signals, const PathScene& scene, VkDeviceAddress view,
                  VkDeviceAddress motion, uint32_t mistake = 0);
