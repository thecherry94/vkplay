#include "scenes/model/lighting.h"

#include "scenes/model/model_settings.h"   // kMaxShadowRays

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/layouts.h"

#include <algorithm>

namespace {

// Must match Push in lighting.slang.
struct Push {
    VkDeviceAddress frame;
    VkDeviceAddress vertices, indices, instances, materials;   // SceneRef in raytrace.slang
    uint32_t first_row, row_count;
    EnvironmentRef night;   // empty by day
};
static_assert(sizeof(Push) == 112);

constexpr uint32_t kSceneBinding = kGBufferFirstFreeBinding;
constexpr uint64_t kMaxRaysPerFrame = 600'000'000;   // 64 per pixel at 3840x2160

}   // namespace

bool lighting_create(Gpu& gpu, VkDescriptorSetLayout textures, Lighting& out)
{
    const VkDescriptorSetLayoutBinding scene = set_binding(kSceneBinding, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR);
    return gbuffer_set_layout_create(gpu, out.set_layout, {&scene, 1}) &&
           pass_layout_create(gpu, textures, out.set_layout, sizeof(Push), out.layout) &&
           compute_pipeline_create(gpu, "lighting.spv", "cs_main", out.layout, out.pipeline);
}

void lighting_destroy(Gpu& gpu, Lighting& lighting)
{
    if (lighting.pipeline) vkDestroyPipeline(gpu.device, lighting.pipeline, nullptr);
    if (lighting.layout) vkDestroyPipelineLayout(gpu.device, lighting.layout, nullptr);
    if (lighting.set_layout) vkDestroyDescriptorSetLayout(gpu.device, lighting.set_layout, nullptr);
    lighting = {};
}

uint32_t rays_per_pixel(float sun_size, int wanted, VkExtent2D extent)
{
    if (!(sun_size > 0.0f)) return 1;
    const uint64_t pixels = std::max<uint64_t>(uint64_t{extent.width} * extent.height, 1);
    const uint64_t most = std::max<uint64_t>(kMaxRaysPerFrame / pixels, 1);
    return static_cast<uint32_t>(std::min<uint64_t>(static_cast<uint64_t>(std::clamp(wanted, 1, kMaxShadowRays)), most));
}

void lighting_draw(const Lighting& lighting, VkCommandBuffer cmd, VkDeviceAddress frame, const PathScene& scene, const GBuffer& gbuffer, const GpuImage& hdr,
                   const EnvironmentRef& night, uint32_t rays)
{
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lighting.pipeline);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lighting.layout, 0, 1, &scene.textures, 0, nullptr);
    const WorldEntry world(kSceneBinding, scene.tlas);
    gbuffer_push(cmd, lighting.layout, 1, gbuffer, hdr, {&world.entry, 1});

    // book-begin: bands
    // The operating system resets the graphics driver when one piece of work
    // keeps the GPU busy for about two seconds. With many rays per pixel the
    // image is therefore lit in bands, between which the GPU can be
    // interrupted: at most about 60 000 pixels times 64 rays each.
    const uint32_t pixels = 4'000'000u / rays;
    const uint32_t rows = std::max(pixels / std::max(hdr.extent.width, 1u) / 8 * 8, 8u);   // whole groups of 8x8
    for (uint32_t first = 0; first < hdr.extent.height; first += rows) {
        const Push push = {
            .frame = frame,
            .vertices = scene.vertices,
            .indices = scene.indices,
            .instances = scene.instances,
            .materials = scene.materials,
            .first_row = first,
            .row_count = std::min(rows, hdr.extent.height - first),
            .night = night,
        };
        vkCmdPushConstants(cmd, lighting.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
        vkCmdDispatch(cmd, (hdr.extent.width + 7) / 8, (push.row_count + 7) / 8, 1);
    }
    // book-end: bands
}
