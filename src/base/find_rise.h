// The pass that finds out, for pixels of coarse meshes which the sun grazes, how far the smooth surface lies above the triangle
// (shaders/find_rise.slang, shaders/roundness.slang). 0.03 ms at 960x540 on the RTX 3080 (2026-12-26), nothing while no sun shines.
#pragma once

#include "base/gbuffer.h"
#include "base/path_scene.h"

struct FindRise {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
};
// textures: the layout of the table of all textures.
bool find_rise_create(Gpu& gpu, VkDescriptorSetLayout textures, FindRise& out);
void find_rise_destroy(Gpu& gpu, FindRise& pass);

// Writes the fourth number of the HDR image (shaders/surface_mark.slang), which must be in GENERAL. Whoever reads it next has to wait. view: ViewRays.
// Not before the guides of Ray Reconstruction but after them: the other way round the paths of the open land took 0.25 ms longer (measured
// 2026-12-26 with five variants; nobody knows why).
void find_rise_draw(const FindRise& pass, VkCommandBuffer cmd, VkDeviceAddress view, const PathScene& scene, const GBuffer& gbuffer, const GpuImage& hdr,
                    glm::vec3 to_sun, uint32_t mistake);
