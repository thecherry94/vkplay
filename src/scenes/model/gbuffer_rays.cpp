#include "scenes/model/gbuffer_rays.h"

#include "base/accel_plan.h"   // kSolidThings
#include "base/compute.h"
#include "base/layouts.h"
#include "base/vk_util.h"

namespace {

// Must match Push in traced.slang.
struct Push {
    VkDeviceAddress frame;
    VkDeviceAddress vertices, indices, instances, materials;   // SceneRef in raytrace.slang
    WaysRef ways;
    uint32_t kinds, unused;
    VkDeviceAddress space;
};
static_assert(sizeof(Push) == 96);
constexpr uint32_t kWorld = kGBufferFirstFreeBinding, kFirstImage = kWorld + 1;
constexpr uint32_t kGroupWide = 8, kGroupHigh = 4;       // numthreads in traced.slang

}   // namespace

bool gbuffer_rays_create(Gpu& gpu, VkDescriptorSetLayout textures, bool moves, uint32_t places, GBufferRays& out)
{
    std::vector<VkDescriptorSetLayoutBinding> bindings = {set_binding(kWorld, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR)};
    for (uint32_t i = 0; i < kGBufferStored; ++i) bindings.push_back(set_binding(kFirstImage + i, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE));
    if (!push_set_layout_create(gpu, bindings, out.set_layout)) return false;
    const VkDescriptorSetLayout sets[] = {textures, out.set_layout};
    return pipeline_layout_create(gpu, sets, VK_SHADER_STAGE_COMPUTE_BIT, sizeof(Push), out.layout) &&
           compute_pipeline_create(gpu, "traced.spv", moves ? "cs_traced_moving" : "cs_traced", out.layout, out.dry, places) &&
           compute_pipeline_create(gpu, "traced.spv", moves ? "cs_traced_moving_wet" : "cs_traced_wet", out.layout, out.wet, places);
}

void gbuffer_rays_destroy(Gpu& gpu, GBufferRays& rays)
{
    if (rays.dry) vkDestroyPipeline(gpu.device, rays.dry, nullptr);
    if (rays.wet) vkDestroyPipeline(gpu.device, rays.wet, nullptr);
    if (rays.layout) vkDestroyPipelineLayout(gpu.device, rays.layout, nullptr);
    if (rays.set_layout) vkDestroyDescriptorSetLayout(gpu.device, rays.set_layout, nullptr);
    rays = {};
}

// book-begin: fill
void gbuffer_rays_fill(const GBufferRays& rays, VkCommandBuffer cmd, GBuffer& gbuffer, const GpuImage& hdr, VkDeviceAddress frame, const PathScene& scene, bool panes, VkDeviceAddress space)
{
    gbuffer_open(cmd, gbuffer, hdr);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, scene.rain.wet > 0.0f || scene.rain.amount > 0.0f ? rays.wet : rays.dry);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, rays.layout, 0, 1, &scene.textures, 0, nullptr);
    const WorldEntry world(kWorld, scene.tlas);
    gbuffer_push_stored(cmd, rays.layout, 1, gbuffer, hdr, kFirstImage, {&world.entry, 1});
    const Push push = {frame, scene.vertices, scene.indices, scene.instances, scene.materials, scene.ways, kClearThings | (panes ? kSolidThings | kPanes : kSolidThings), 0, space};
    vkCmdPushConstants(cmd, rays.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
    const VkExtent2D size = gbuffer.depth.extent;
    vkCmdDispatch(cmd, (size.width + kGroupWide - 1) / kGroupWide, (size.height + kGroupHigh - 1) / kGroupHigh, 1);
    gbuffer_close(cmd, gbuffer, hdr);
}
// book-end: fill
