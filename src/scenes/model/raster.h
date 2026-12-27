// Fills the G-buffer by drawing the triangles of the model (model.slang). The other way, by a ray for each pixel, is gbuffer_rays.h.
#pragma once

#include "base/model.h"
#include "base/moving.h"
#include "base/skinning.h"
#include "base/sway.h"

struct Raster {
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline depth = VK_NULL_HANDLE, opaque = VK_NULL_HANDLE, masked = VK_NULL_HANDLE;
    VkPipeline moving_opaque = VK_NULL_HANDLE, moving_masked = VK_NULL_HANDLE;   // only in scenes that have use for them
    VkPipeline bent_opaque = VK_NULL_HANDLE, bent_masked = VK_NULL_HANDLE;       // likewise: for what bends, by joints or in the wind
};
// textures: the layout of the table of all textures. moves: the G-buffer has the image `moved`. old: some things look used.
bool raster_create(Gpu& gpu, VkDescriptorSetLayout textures, bool moves, bool bends, uint32_t places, Raster& out);
void raster_destroy(Gpu& gpu, Raster& raster);

struct RasterScene {
    const Model& model;
    const MovingScene& moving;
    const Skinning& skinning;           // how far each vertex of what bends has come
    const Sway& sway;
    bool moves = false;
    VkDescriptorSet textures = VK_NULL_HANDLE;
};
struct RasterChoice {
    bool culling = true;                // leave out what is not in view
    bool depth_first = true;
    bool panes = true;                  // thin glass is drawn, as plates; not where light is traced through it
    uint32_t mistake = 0;
};
// Between gbuffer_begin and sky_motion_draw. frame: FrameData. Returns how many objects were drawn.
uint32_t raster_draw(const Raster& raster, VkCommandBuffer cmd, VkDeviceAddress frame, const glm::mat4& view_proj, const RasterScene& scene, const RasterChoice& choice);
