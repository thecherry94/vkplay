// The images that tell DLSS Ray Reconstruction what the surfaces are like
// (RayReconstructionInputs in base/dlss_rr.h), made from the G-buffer by
// shaders/guides.slang. They know nothing about where the light comes from.
#pragma once

#include "base/gbuffer.h"
#include "base/gpu.h"
#include "base/image.h"
#include "base/pathtracer.h"   // PathScene

struct Guides {
    // All at render size.
    GpuImage diffuse_albedo, specular_albedo, normal_roughness;   // R16G16B16A16_SFLOAT
    GpuImage reflection_distance;                                 // R32_SFLOAT, metres

    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline surfaces = VK_NULL_HANDLE, reflections = VK_NULL_HANDLE, panes = VK_NULL_HANDLE;
};

// `textures`: the layout of the TextureTable.
bool guides_create(Gpu& gpu, VkDescriptorSetLayout textures, Guides& out);
bool guides_resize(Gpu& gpu, VkExtent2D render_size, Guides& guides);   // the GPU must be idle
void guides_free_images(Gpu& gpu, Guides& guides);
void guides_destroy(Gpu& gpu, Guides& guides);

// Between gbuffer_end and the first pass that adds light: `hdr` still holds
// what the surfaces emit. `view` is the address of the ViewRays the G-buffer
// was drawn with. Leaves all images in SHADER_READ_ONLY_OPTIMAL for compute
// shaders. With `reflections` it traces one ray per pixel for
// reflection_distance; without, that image must not be used.
void guides_draw(const Guides& guides, VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr,
                 VkDeviceAddress view, const PathScene& scene, bool reflections);
// Once cs_panes has found the panes (LightSignals::pane): their share in both
// albedos. Only in scene.pane_areas, and leaves the images as guides_draw does.
void guides_panes(const Guides& guides, VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr, const GpuImage& pane, const PathScene& scene);
