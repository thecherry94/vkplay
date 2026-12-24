#include "base/guides.h"

#include "base/compute.h"
#include "base/log.h"
#include "base/realtime_paths.h"
#include "base/vk_util.h"

#include <array>
#include <cstddef>
#include <iterator>

namespace {

// Must match Push in shaders/guides.slang.
struct Push {
    VkDeviceAddress view;
    VkDeviceAddress vertices, indices, instances, materials;   // SceneRef in raytrace.slang
    VkDeviceAddress motion = 0;
    WaysRef ways = {};
    uint32_t mistake = 0, unused = 0;
    int32_t first[2] = {};
    uint32_t size[2] = {};
};
static_assert(offsetof(Push, first) == 96 && sizeof(Push) == 112);
// Must match ClearPush in shaders/guides_clear.slang.
struct ClearPush {
    VkDeviceAddress view, motion, water;
    uint32_t pool, mistake;
    int32_t first[2];
    uint32_t size[2];
};
static_assert(offsetof(ClearPush, water) == 16 && offsetof(ClearPush, pool) == 24 && offsetof(ClearPush, mistake) == 28 && offsetof(ClearPush, first) == 32 &&
              offsetof(ClearPush, size) == 40 && sizeof(ClearPush) == 48 && sizeof(ClearPush) <= sizeof(Push));

constexpr uint32_t kSceneBinding = kGBufferFirstFreeBinding, kFirstImageBinding = kSceneBinding + 1;

std::array<const GpuImage*, 6> images_of(const Guides& g)
{
    return {&g.diffuse_albedo, &g.specular_albedo, &g.normal_roughness, &g.reflection_distance, &g.motion, &g.depth};
}
// Behind them what is only read: how far the surfaces have moved, and come.
constexpr uint32_t kSurfaceMotion = kFirstImageBinding + 6, kMoved = kSurfaceMotion + 1;
constexpr uint32_t kPane = kMoved + 1;     // LightSignals::pane, for guides_panes alone
constexpr uint32_t kLastSignal = kPane + 5;       // from kPane on, for guides_clear: six of the LightSignals

}   // namespace

bool guides_create(Gpu& gpu, VkDescriptorSetLayout textures, Guides& out)
{
    VkDescriptorSetLayoutBinding more[1 + kLastSignal - kSceneBinding];
    for (uint32_t i = 0; i < std::size(more); ++i) {
        more[i] = {
            .binding = kSceneBinding + i,
            .descriptorType = i == 0 ? VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR
                              : kSceneBinding + i == kSurfaceMotion || kSceneBinding + i == kMoved ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE
                                                                                                   : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        };
    }
    if (!gbuffer_set_layout_create(gpu, out.set_layout, more)) return false;
    const VkDescriptorSetLayout sets[] = {textures, out.set_layout};
    const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Push)};
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2,
        .pSetLayouts = sets,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &out.layout) != VK_SUCCESS) {
        log_error("cannot create the pipeline layout of the guide images");
        return false;
    }
    return compute_pipeline_create(gpu, "guides.spv", "cs_guides", out.layout, out.surfaces) &&
           compute_pipeline_create(gpu, "guides.spv", "cs_reflection_distance", out.layout, out.reflections) &&
           compute_pipeline_create(gpu, "guides.spv", "cs_guides_panes", out.layout, out.panes) &&
           compute_pipeline_create(gpu, "guides_clear.spv", "cs_guides_clear", out.layout, out.clear) &&
           compute_pipeline_create(gpu, "guides.spv", "cs_through_mirrors", out.layout, out.through_mirrors) &&
           compute_pipeline_create(gpu, "guides.spv", "cs_through_mirrors_moving", out.layout, out.through_mirrors_moving);
}

bool guides_resize(Gpu& gpu, VkExtent2D render_size, Guides& guides)
{
    guides_free_images(gpu, guides);
    const VkImageUsageFlags usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT;
    // Eight bytes each. An 8-bit albedo would be coarse in the dark (it must
    // be linear, not sRGB), and the guide wants 16-bit normals.
    for (GpuImage* image : {&guides.diffuse_albedo, &guides.specular_albedo, &guides.normal_roughness}) {
        if (!image_create(gpu, {.extent = render_size, .format = VK_FORMAT_R16G16B16A16_SFLOAT, .usage = usage}, *image)) {
            return false;
        }
    }
    for (GpuImage* image : {&guides.reflection_distance, &guides.depth}) {
        if (!image_create(gpu, {.extent = render_size, .format = VK_FORMAT_R32_SFLOAT, .usage = usage}, *image)) return false;
    }
    return image_create(gpu, {.extent = render_size, .format = VK_FORMAT_R16G16_SFLOAT, .usage = usage}, guides.motion);
}

void guides_free_images(Gpu& gpu, Guides& guides)
{
    for (GpuImage* image : {&guides.diffuse_albedo, &guides.specular_albedo, &guides.normal_roughness, &guides.reflection_distance,
                            &guides.motion, &guides.depth}) {
        image_destroy(gpu, *image);
    }
}

void guides_destroy(Gpu& gpu, Guides& guides)
{
    for (VkPipeline pipeline : {guides.surfaces, guides.reflections, guides.through_mirrors, guides.through_mirrors_moving, guides.panes, guides.clear}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (guides.layout) vkDestroyPipelineLayout(gpu.device, guides.layout, nullptr);
    if (guides.set_layout) vkDestroyDescriptorSetLayout(gpu.device, guides.set_layout, nullptr);
    guides_free_images(gpu, guides);
    guides = {};
}

// book-begin: draw
void guides_draw(const Guides& guides, VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr, VkDeviceAddress view,
                 VkDeviceAddress motion, const PathScene& scene, ReflectionGuide reflections, uint32_t mistake)
{
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    // Last read by the previous frame's Ray Reconstruction, which may still
    // be running; it let everything after it wait for all it does.
    for (const GpuImage* image : images_of(guides)) {
        image_barrier(cmd, image->image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, compute, 0, compute,
                      VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    }

    const VkWriteDescriptorSetAccelerationStructureKHR world = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
        .accelerationStructureCount = 1,
        .pAccelerationStructures = &scene.tlas,
    };
    constexpr uint32_t kWritten = kSurfaceMotion - kFirstImageBinding, kImages = kWritten + 2;
    VkDescriptorImageInfo infos[kImages];
    VkWriteDescriptorSet writes[1 + kImages] = {{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = &world,
        .dstBinding = kSceneBinding,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
    }};
    // Where nothing can move there is no image of it, and no shader that asks.
    const uint32_t images = gbuffer.moved.image ? kImages : kImages - 1;
    for (uint32_t i = 0; i < images; ++i) {
        const bool written = i < kWritten;
        const GpuImage& image = written ? *images_of(guides)[i] : i == kWritten ? gbuffer.motion : gbuffer.moved;
        infos[i] = {.imageView = image.view, .imageLayout = written ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        writes[i + 1] = {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstBinding = kFirstImageBinding + i,
            .descriptorCount = 1,
            .descriptorType = written ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
            .pImageInfo = &infos[i],
        };
    }
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, guides.layout, 0, 1, &scene.textures, 0, nullptr);
    gbuffer_push(cmd, guides.layout, 1, gbuffer, hdr, {writes, 1 + images});
    const Push push = {view, scene.vertices, scene.indices, scene.instances, scene.materials, motion, scene.ways, mistake};
    vkCmdPushConstants(cmd, guides.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);

    const auto run = [&, size = guides.diffuse_albedo.extent](VkPipeline pipeline) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdDispatch(cmd, (size.width + 7) / 8, (size.height + 7) / 8, 1);
    };
    // Both read the G-buffer and write different images: no barrier between.
    run(guides.surfaces);
    if (reflections == ReflectionGuide::Distance) run(guides.reflections);
    if (reflections == ReflectionGuide::ThroughMirrors) run(scene.moves ? guides.through_mirrors_moving : guides.through_mirrors);

    // What comes next writes light into the image the glow was read from.
    image_barrier(cmd, hdr.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL, compute, 0, compute,
                  VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    for (const GpuImage* image : images_of(guides)) {
        image_barrier(cmd, image->image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, compute,
                      VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, compute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }
}
// book-end: draw

void guides_panes(const Guides& guides, VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr, const GpuImage& pane, const PathScene& scene)
{
    if (!pane.image || scene.pane_areas.empty()) return;
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    const VkAccessFlags2 both = VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    const GpuImage* const albedos[] = {&guides.diffuse_albedo, &guides.specular_albedo};
    for (const GpuImage* image : albedos) {
        image_barrier(cmd, image->image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, compute,
                      VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, compute, both);
    }
    const GpuImage* const images[] = {albedos[0], albedos[1], &pane};
    const uint32_t bindings[] = {kFirstImageBinding, kFirstImageBinding + 1, kPane};
    VkDescriptorImageInfo infos[3];
    VkWriteDescriptorSet writes[3];
    for (uint32_t i = 0; i < 3; ++i) {
        infos[i] = {.imageView = images[i]->view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
        writes[i] = {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstBinding = bindings[i],
            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
            .pImageInfo = &infos[i],
        };
    }
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, guides.panes);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, guides.layout, 0, 1, &scene.textures, 0, nullptr);
    gbuffer_push(cmd, guides.layout, 1, gbuffer, hdr, writes);
    for (const VkRect2D& area : scene.pane_areas) {
        const Push push = {.first = {area.offset.x, area.offset.y}, .size = {area.extent.width, area.extent.height}};
        vkCmdPushConstants(cmd, guides.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
        vkCmdDispatch(cmd, (area.extent.width + 7) / 8, (area.extent.height + 7) / 8, 1);
    }
    for (const GpuImage* image : albedos) {
        image_barrier(cmd, image->image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, compute,
                      VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, compute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }
}

void guides_clear(const Guides& guides, VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr, const LightSignals& signals, const PathScene& scene, VkDeviceAddress view,
                  VkDeviceAddress motion, uint32_t mistake)
{
    if (scene.clear_areas.empty() && scene.pool_areas.empty()) return;
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    const VkAccessFlags2 both = VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    struct Bound {
        uint32_t binding;
        const GpuImage* image;
    };
    const Bound written[] = {{kFirstImageBinding, &guides.diffuse_albedo}, {kFirstImageBinding + 1, &guides.specular_albedo}, {kFirstImageBinding + 2, &guides.normal_roughness},
                             {kFirstImageBinding + 4, &guides.motion}, {kFirstImageBinding + 5, &guides.depth}};
    const GpuImage* const read[] = {&signals.mirror_color, &signals.mirror_normals, &signals.specular_light, &signals.diffuse_light, &signals.mirror_place, &signals.mirror_direct};
    constexpr size_t kAll = std::size(written) + std::size(read);
    for (const Bound& b : written) {
        image_barrier(cmd, b.image->image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, compute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, compute, both);
    }
    VkDescriptorImageInfo infos[kAll];
    VkWriteDescriptorSet writes[kAll];
    for (uint32_t i = 0; i < kAll; ++i) {
        const uint32_t k = i - static_cast<uint32_t>(std::size(written));
        const Bound b = i < std::size(written) ? written[i] : Bound{kPane + k, read[k]};
        infos[i] = {.imageView = b.image->view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
        writes[i] = {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstBinding = b.binding,
            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
            .pImageInfo = &infos[i],
        };
    }
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, guides.clear);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, guides.layout, 0, 1, &scene.textures, 0, nullptr);
    gbuffer_push(cmd, guides.layout, 1, gbuffer, hdr, writes);
    std::vector<VkRect2D> areas = scene.clear_areas;
    areas.insert(areas.end(), scene.pool_areas.begin(), scene.pool_areas.end());
    for (const VkRect2D& area : areas) {
        const ClearPush push = {view, motion, scene.water, scene.water ? 1u : 0u, mistake, {area.offset.x, area.offset.y}, {area.extent.width, area.extent.height}};
        vkCmdPushConstants(cmd, guides.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
        vkCmdDispatch(cmd, (area.extent.width + 7) / 8, (area.extent.height + 7) / 8, 1);
    }
    for (const Bound& b : written) {
        image_barrier(cmd, b.image->image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, compute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, compute,
                      VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }
}
