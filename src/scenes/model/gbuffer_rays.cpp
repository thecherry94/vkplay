#include "scenes/model/gbuffer_rays.h"

#include "base/accel_plan.h"   // kSolidThings
#include "base/gbuffer.h"
#include "base/layouts.h"
#include "base/log.h"
#include "base/pipeline.h"
#include "base/vk_util.h"

namespace {

// Must match Push in traced.slang.
struct Push {
    VkDeviceAddress frame;
    VkDeviceAddress vertices, indices, instances, materials;   // SceneRef in raytrace.slang
    WaysRef ways;
    uint32_t kinds, unused;
};
static_assert(sizeof(Push) == 88);

}   // namespace

bool gbuffer_rays_create(Gpu& gpu, VkDescriptorSetLayout textures, bool moves, bool old, GBufferRays& out)
{
    constexpr VkDescriptorType kTypes[] = {VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR};
    if (!push_set_layout_create(gpu, kTypes, VK_SHADER_STAGE_FRAGMENT_BIT, out.set_layout)) return false;
    const VkDescriptorSetLayout sets[] = {textures, out.set_layout};
    if (!pipeline_layout_create(gpu, sets, VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(Push), out.layout)) return false;
    GraphicsPipelineDesc desc = {
        .shader_file = "traced.spv",
        .vertex_entry = "vs_whole",
        .fragment_entry = moves ? "fs_traced_moving" : "fs_traced",
        .color_formats = gbuffer_color_formats(moves),
        .depth_format = kGBufferDepthFormat,
        .cull = VK_CULL_MODE_NONE,
        .fragment_constant = old ? 1u : 0u,
        .layout = out.layout,
    };
    if (!graphics_pipeline_create(gpu, desc, out.dry)) return false;
    desc.fragment_entry = moves ? "fs_traced_moving_wet" : "fs_traced_wet";
    return graphics_pipeline_create(gpu, desc, out.wet);
}

void gbuffer_rays_destroy(Gpu& gpu, GBufferRays& rays)
{
    if (rays.dry) vkDestroyPipeline(gpu.device, rays.dry, nullptr);
    if (rays.wet) vkDestroyPipeline(gpu.device, rays.wet, nullptr);
    if (rays.layout) vkDestroyPipelineLayout(gpu.device, rays.layout, nullptr);
    if (rays.set_layout) vkDestroyDescriptorSetLayout(gpu.device, rays.set_layout, nullptr);
    rays = {};
}

// book-begin: wait
// Whoever draws triangles need not wait for the top level, and does not. View rays
// search it: for them it must be built, and what a hit looks up must be there.
void gbuffer_rays_wait(VkCommandBuffer cmd)
{
    memory_barrier(cmd, VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR | VK_PIPELINE_STAGE_2_COPY_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR | VK_ACCESS_2_TRANSFER_WRITE_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                   VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR | VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
}
// book-end: wait

void gbuffer_rays_draw(const GBufferRays& rays, VkCommandBuffer cmd, VkDeviceAddress frame, const PathScene& scene, bool panes)
{
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, scene.rain.wet > 0.0f || scene.rain.amount > 0.0f ? rays.wet : rays.dry);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, rays.layout, 0, 1, &scene.textures, 0, nullptr);
    const WorldEntry world(0, scene.tlas);
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, rays.layout, 1, 1, &world.entry);
    const Push push = {frame, scene.vertices, scene.indices, scene.instances, scene.materials, scene.ways, kClearThings | (panes ? kSolidThings | kPanes : kSolidThings), 0};
    vkCmdPushConstants(cmd, rays.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), &push);
    vkCmdDraw(cmd, 3, 1, 0, 0);
}
