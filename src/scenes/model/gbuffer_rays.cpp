#include "scenes/model/gbuffer_rays.h"

#include "base/accel_plan.h"   // kSolidThings
#include "base/gbuffer.h"
#include "base/log.h"
#include "base/pipeline.h"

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

bool gbuffer_rays_create(Gpu& gpu, VkDescriptorSetLayout textures, bool moves, GBufferRays& out)
{
    const VkDescriptorSetLayoutBinding world = {
        .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
    };
    const VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = 1,
        .pBindings = &world,
    };
    if (vkCreateDescriptorSetLayout(gpu.device, &set_info, nullptr, &out.set_layout) != VK_SUCCESS) {
        log_error("cannot create the descriptor layout for view rays");
        return false;
    }
    const VkDescriptorSetLayout sets[] = {textures, out.set_layout};
    const VkPushConstantRange range = {VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Push)};
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2,
        .pSetLayouts = sets,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &out.layout) != VK_SUCCESS) {
        log_error("cannot create the pipeline layout for view rays");
        return false;
    }
    GraphicsPipelineDesc desc = {
        .shader_file = "traced.spv",
        .vertex_entry = "vs_whole",
        .fragment_entry = moves ? "fs_traced_moving" : "fs_traced",
        .color_formats = gbuffer_color_formats(moves),
        .depth_format = kGBufferDepthFormat,
        .cull = VK_CULL_MODE_NONE,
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
    const VkMemoryBarrier2 ready = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR | VK_PIPELINE_STAGE_2_COPY_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
        .srcAccessMask = VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR | VK_ACCESS_2_TRANSFER_WRITE_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
        .dstAccessMask = VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR | VK_ACCESS_2_SHADER_STORAGE_READ_BIT,
    };
    const VkDependencyInfo info = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &ready};
    vkCmdPipelineBarrier2(cmd, &info);
}
// book-end: wait

void gbuffer_rays_draw(const GBufferRays& rays, VkCommandBuffer cmd, VkDeviceAddress frame, const PathScene& scene, bool panes)
{
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, scene.rain.wet > 0.0f || scene.rain.amount > 0.0f ? rays.wet : rays.dry);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, rays.layout, 0, 1, &scene.textures, 0, nullptr);
    const VkWriteDescriptorSetAccelerationStructureKHR world = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
        .accelerationStructureCount = 1,
        .pAccelerationStructures = &scene.tlas,
    };
    const VkWriteDescriptorSet write = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = &world,
        .dstBinding = 0,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
    };
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, rays.layout, 1, 1, &write);
    const Push push = {frame, scene.vertices, scene.indices, scene.instances, scene.materials, scene.ways, kClearThings | (panes ? kSolidThings | kPanes : kSolidThings), 0};
    vkCmdPushConstants(cmd, rays.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), &push);
    vkCmdDraw(cmd, 3, 1, 0, 0);
}
