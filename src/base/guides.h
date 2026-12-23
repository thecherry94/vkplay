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
    // Only where something can move:
    GpuImage reflection_motion;                                   // R16G16_SFLOAT, as GBuffer::motion
    GpuImage responsive;                                          // R16_SFLOAT; 1: a mirror shows something else here than a frame ago
    GpuImage past_distance;                                       // reflection_distance of the previous frame
    bool remembers = false;                                       // it is filled

    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline surfaces = VK_NULL_HANDLE, reflections = VK_NULL_HANDLE, reflections_move = VK_NULL_HANDLE;
};

// What Ray Reconstruction is told about how mirrored things move.
enum class ReflectionGuide {
    None,               // they move with the surface
    Distance,           // how far away they are; right while only the camera moves
    Motion,             // where they were, also if they move by themselves
    MotionByRoughness,  // the same, but the rougher the surface, the more they stick to it
    MotionUncovered,    // Motion, and where a mirror shows something new
    ByRoughnessUncovered,
};

// `textures`: the layout of the TextureTable.
bool guides_create(Gpu& gpu, VkDescriptorSetLayout textures, Guides& out);
bool guides_resize(Gpu& gpu, VkExtent2D render_size, Guides& guides, bool moves);   // the GPU must be idle
void guides_free_images(Gpu& gpu, Guides& guides);
void guides_destroy(Gpu& gpu, Guides& guides);

// Between gbuffer_end and the first pass that adds light: `hdr` still holds
// what the surfaces emit. `view` is the address of the ViewRays the G-buffer
// was drawn with, `motion` that of its MotionCamera. Leaves all images in
// SHADER_READ_ONLY_OPTIMAL for compute shaders. Unless `reflections` is None it
// traces one ray per pixel, for reflection_distance or reflection_motion; the
// other must not be used. Motion only in scenes in which something can move.
// reset: the previous frame has nothing to do with this one.
void guides_draw(Guides& guides, VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr,
                 VkDeviceAddress view, VkDeviceAddress motion, const PathScene& scene, ReflectionGuide reflections, bool reset);
