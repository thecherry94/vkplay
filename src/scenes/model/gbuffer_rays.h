// The other way to fill the G-buffer: one ray per pixel (traced.slang) instead of
// drawing every triangle in view. What it costs depends on the picture, not on how
// much stands behind the walls.
#pragma once

#include "base/gbuffer.h"
#include "base/path_scene.h"

// Up to so many triangles in a scene, all copies counted, drawing them is quicker.
// RTX 3080, 1280 x 720 pixels of the night lane: 0.18 ms for one lane with 0.46 million,
// 0.38 for 4 of them, 2.6 for 64. The rays need 0.28 ms, however many there are, and the
// processor no longer names every object in every frame.
constexpr uint64_t kMostTrianglesDrawn = 1u << 20;

struct GBufferRays {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline dry = VK_NULL_HANDLE, wet = VK_NULL_HANDLE;
};
// textures: the layout of the table of all textures. moves: the G-buffer has the image `moved`. old: some things look used.
bool gbuffer_rays_create(Gpu& gpu, VkDescriptorSetLayout textures, bool moves, bool old, GBufferRays& out);
void gbuffer_rays_destroy(Gpu& gpu, GBufferRays& rays);

// Before gbuffer_rays_fill, if anything moves: the top level and the tables of this frame must be ready.
void gbuffer_rays_wait(VkCommandBuffer cmd);
// Instead of gbuffer_begin, everything that draws, and gbuffer_end. frame: FrameData. panes: they count as
// plates; otherwise rays go through, as light does. scene.rain: FrameData has the same. gbuffer: made to be `stored`.
void gbuffer_rays_fill(const GBufferRays& rays, VkCommandBuffer cmd, GBuffer& gbuffer, const GpuImage& hdr, VkDeviceAddress frame, const PathScene& scene, bool panes);
