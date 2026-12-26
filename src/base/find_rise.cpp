#include "base/find_rise.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/layouts.h"

namespace {

// Must match Push in find_rise.slang.
struct Push {
    VkDeviceAddress view;
    VkDeviceAddress vertices, indices, instances, materials;
    glm::vec3 to_sun;
    uint32_t mistake;
};
static_assert(sizeof(Push) == 56);

constexpr uint32_t kSceneBinding = kGBufferFirstFreeBinding;

}   // namespace

bool find_rise_create(Gpu& gpu, VkDescriptorSetLayout textures, FindRise& out)
{
    const VkDescriptorSetLayoutBinding scene = set_binding(kSceneBinding, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR);
    return gbuffer_set_layout_create(gpu, out.set_layout, {&scene, 1}) && pass_layout_create(gpu, textures, out.set_layout, sizeof(Push), out.layout) &&
           compute_pipeline_create(gpu, "find_rise.spv", "cs_find_rise", out.layout, out.pipeline);
}

void find_rise_destroy(Gpu& gpu, FindRise& pass)
{
    if (pass.pipeline) vkDestroyPipeline(gpu.device, pass.pipeline, nullptr);
    if (pass.layout) vkDestroyPipelineLayout(gpu.device, pass.layout, nullptr);
    if (pass.set_layout) vkDestroyDescriptorSetLayout(gpu.device, pass.set_layout, nullptr);
    pass = {};
}

void find_rise_draw(const FindRise& pass, VkCommandBuffer cmd, VkDeviceAddress view, const PathScene& scene, const GBuffer& gbuffer, const GpuImage& hdr,
                    glm::vec3 to_sun, uint32_t mistake)
{
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pass.pipeline);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pass.layout, 0, 1, &scene.textures, 0, nullptr);
    const WorldEntry world(kSceneBinding, scene.tlas);
    gbuffer_push(cmd, pass.layout, 1, gbuffer, hdr, {&world.entry, 1});
    const Push push = {view, scene.vertices, scene.indices, scene.instances, scene.materials, to_sun, mistake};
    vkCmdPushConstants(cmd, pass.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
    vkCmdDispatch(cmd, (hdr.extent.width + 7) / 8, (hdr.extent.height + 3) / 4, 1);     // groups of 8 x 4
}
