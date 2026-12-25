// Lights the G-buffer without paths: sun with shadows by rays, sky, and what the surfaces send out themselves (lighting.slang).
#pragma once

#include "base/gbuffer.h"
#include "base/path_scene.h"

struct Lighting {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
};
// textures: the layout of the table of all textures.
bool lighting_create(Gpu& gpu, VkDescriptorSetLayout textures, Lighting& out);
void lighting_destroy(Gpu& gpu, Lighting& lighting);

// Shadow rays that each pixel really gets. The one place that decides it: a number typed
// into a slider arrives unchecked, and an absurd one would keep the GPU busy
// until the system resets it.
uint32_t rays_per_pixel(float sun_size, int wanted, VkExtent2D extent);

// Fills the HDR image: light added to what surfaces emit, sky elsewhere. frame: FrameData, whose options have the same `rays`.
// night: what lights the scene instead of the sky's formula; empty by day.
void lighting_draw(const Lighting& lighting, VkCommandBuffer cmd, VkDeviceAddress frame, const PathScene& scene, const GBuffer& gbuffer, const GpuImage& hdr,
                   const EnvironmentRef& night, uint32_t rays);
