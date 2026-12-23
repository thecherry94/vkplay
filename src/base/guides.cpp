#include "base/guides.h"

#include "base/compute.h"
#include "base/log.h"
#include "base/vk_util.h"

#include <iterator>
#include <vector>

namespace {

// Must match Push in shaders/guides.slang.
struct Push {
    VkDeviceAddress view;
    VkDeviceAddress vertices, indices, instances, materials;   // SceneRef in raytrace.slang
    VkDeviceAddress motion;
    WaysRef ways;
    uint32_t blended, unused;
};
static_assert(sizeof(Push) == 88);

constexpr uint32_t kSceneBinding = kGBufferFirstFreeBinding, kFirstImageBinding = kSceneBinding + 1;
constexpr uint32_t kWritten = 5, kRead = 2;     // images: these guides, then `motion` and `moved` of the G-buffer

std::vector<const GpuImage*> images_of(const Guides& g)
{
    std::vector<const GpuImage*> images = {&g.diffuse_albedo, &g.specular_albedo, &g.normal_roughness, &g.reflection_distance};
    if (g.reflection_motion.image) images.push_back(&g.reflection_motion);
    return images;
}

}   // namespace

bool guides_create(Gpu& gpu, VkDescriptorSetLayout textures, Guides& out)
{
    VkDescriptorSetLayoutBinding more[1 + kWritten + kRead];
    for (uint32_t i = 0; i < std::size(more); ++i) {
        more[i] = {
            .binding = kSceneBinding + i,
            .descriptorType = i == 0          ? VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR
                              : i <= kWritten ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE
                                              : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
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
           compute_pipeline_create(gpu, "guides.spv", "cs_reflection_motion", out.layout, out.reflections_move);
}

bool guides_resize(Gpu& gpu, VkExtent2D render_size, Guides& guides, bool moves)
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
    if (moves && !image_create(gpu, {.extent = render_size, .format = VK_FORMAT_R16G16_SFLOAT, .usage = usage}, guides.reflection_motion)) return false;
    return image_create(gpu, {.extent = render_size, .format = VK_FORMAT_R32_SFLOAT, .usage = usage},
                        guides.reflection_distance);
}

void guides_free_images(Gpu& gpu, Guides& guides)
{
    for (GpuImage* image : {&guides.diffuse_albedo, &guides.specular_albedo, &guides.normal_roughness,
                            &guides.reflection_distance, &guides.reflection_motion}) {
        image_destroy(gpu, *image);
    }
}

void guides_destroy(Gpu& gpu, Guides& guides)
{
    for (VkPipeline pipeline : {guides.surfaces, guides.reflections, guides.reflections_move}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (guides.layout) vkDestroyPipelineLayout(gpu.device, guides.layout, nullptr);
    if (guides.set_layout) vkDestroyDescriptorSetLayout(gpu.device, guides.set_layout, nullptr);
    guides_free_images(gpu, guides);
    guides = {};
}

// book-begin: draw
void guides_draw(const Guides& guides, VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr,
                 VkDeviceAddress view, VkDeviceAddress motion, const PathScene& scene, ReflectionGuide reflections)
{
    const bool moves = guides.reflection_motion.image && gbuffer.moved.image &&
                       (reflections == ReflectionGuide::Motion || reflections == ReflectionGuide::MotionByRoughness);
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
    VkDescriptorImageInfo infos[kWritten + kRead];
    VkWriteDescriptorSet writes[1 + kWritten + kRead] = {{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = &world,
        .dstBinding = kSceneBinding,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
    }};
    // Where nothing moves there are no such images, and nobody asks for them.
    const auto count = static_cast<uint32_t>(guides.reflection_motion.image && gbuffer.moved.image ? std::size(infos) : images_of(guides).size());
    for (uint32_t i = 0; i < count; ++i) {
        const GpuImage& image = i < kWritten ? *images_of(guides)[i] : i == kWritten ? gbuffer.motion : gbuffer.moved;
        infos[i] = {.imageView = image.view, .imageLayout = i < kWritten ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        writes[i + 1] = {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstBinding = kFirstImageBinding + i,
            .descriptorCount = 1,
            .descriptorType = i < kWritten ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
            .pImageInfo = &infos[i],
        };
    }
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, guides.layout, 0, 1, &scene.textures, 0, nullptr);
    gbuffer_push(cmd, guides.layout, 1, gbuffer, hdr, {writes, 1 + count});
    const Push push = {view, scene.vertices, scene.indices, scene.instances, scene.materials, motion, scene.ways,
                       reflections == ReflectionGuide::MotionByRoughness ? 1u : 0u, 0};
    vkCmdPushConstants(cmd, guides.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);

    // Both read the G-buffer and write different images: no barrier between.
    const VkExtent2D size = guides.diffuse_albedo.extent;
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, guides.surfaces);
    vkCmdDispatch(cmd, (size.width + 7) / 8, (size.height + 7) / 8, 1);
    if (reflections != ReflectionGuide::None) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, moves ? guides.reflections_move : guides.reflections);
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
