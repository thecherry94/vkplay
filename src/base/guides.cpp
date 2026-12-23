#include "base/guides.h"

#include "base/compute.h"
#include "base/log.h"
#include "base/vk_util.h"

#include <array>
#include <iterator>

namespace {

// Must match Push in shaders/guides.slang.
struct Push {
    VkDeviceAddress view;
    VkDeviceAddress vertices, indices, instances, materials;   // SceneRef in raytrace.slang
    int32_t first[2] = {};
    uint32_t size[2] = {};
};

constexpr uint32_t kSceneBinding = kGBufferFirstFreeBinding, kFirstImageBinding = kSceneBinding + 1, kPaneBinding = kFirstImageBinding + 4;

std::array<const GpuImage*, 4> images_of(const Guides& g)
{
    return {&g.diffuse_albedo, &g.specular_albedo, &g.normal_roughness, &g.reflection_distance};
}

}   // namespace

bool guides_create(Gpu& gpu, VkDescriptorSetLayout textures, Guides& out)
{
    VkDescriptorSetLayoutBinding more[6];
    for (uint32_t i = 0; i < std::size(more); ++i) {
        more[i] = {
            .binding = kSceneBinding + i,
            .descriptorType = i == 0 ? VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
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
           compute_pipeline_create(gpu, "guides.spv", "cs_guides_panes", out.layout, out.panes);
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
    return image_create(gpu, {.extent = render_size, .format = VK_FORMAT_R32_SFLOAT, .usage = usage},
                        guides.reflection_distance);
}

void guides_free_images(Gpu& gpu, Guides& guides)
{
    for (GpuImage* image : {&guides.diffuse_albedo, &guides.specular_albedo, &guides.normal_roughness,
                            &guides.reflection_distance}) {
        image_destroy(gpu, *image);
    }
}

void guides_destroy(Gpu& gpu, Guides& guides)
{
    for (VkPipeline pipeline : {guides.surfaces, guides.reflections, guides.panes}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (guides.layout) vkDestroyPipelineLayout(gpu.device, guides.layout, nullptr);
    if (guides.set_layout) vkDestroyDescriptorSetLayout(gpu.device, guides.set_layout, nullptr);
    guides_free_images(gpu, guides);
    guides = {};
}

// book-begin: draw
void guides_draw(const Guides& guides, VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr,
                 VkDeviceAddress view, const PathScene& scene, bool reflections)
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
    VkDescriptorImageInfo infos[4];
    VkWriteDescriptorSet writes[5] = {{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = &world,
        .dstBinding = kSceneBinding,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
    }};
    for (uint32_t i = 0; i < 4; ++i) {
        infos[i] = {.imageView = images_of(guides)[i]->view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
        writes[i + 1] = {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstBinding = kFirstImageBinding + i,
            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
            .pImageInfo = &infos[i],
        };
    }
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, guides.layout, 0, 1, &scene.textures, 0, nullptr);
    gbuffer_push(cmd, guides.layout, 1, gbuffer, hdr, writes);
    const Push push = {view, scene.vertices, scene.indices, scene.instances, scene.materials};
    vkCmdPushConstants(cmd, guides.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);

    // Both read the G-buffer and write different images: no barrier between.
    const VkExtent2D size = guides.diffuse_albedo.extent;
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, guides.surfaces);
    vkCmdDispatch(cmd, (size.width + 7) / 8, (size.height + 7) / 8, 1);
    if (reflections) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, guides.reflections);
        vkCmdDispatch(cmd, (size.width + 7) / 8, (size.height + 7) / 8, 1);
    }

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
    const uint32_t bindings[] = {kFirstImageBinding, kFirstImageBinding + 1, kPaneBinding};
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
