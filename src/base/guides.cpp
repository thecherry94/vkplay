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
    uint32_t blended, tells_uncovered;
};
static_assert(sizeof(Push) == 88);

constexpr uint32_t kSceneBinding = kGBufferFirstFreeBinding;

// The guides that are written, in the order of their bindings. Then come
// `motion` and `moved` of the G-buffer, `responsive`, and what is read of the past.
std::vector<const GpuImage*> images_of(const Guides& g)
{
    std::vector<const GpuImage*> images = {&g.diffuse_albedo, &g.specular_albedo, &g.normal_roughness, &g.reflection_distance};
    if (g.reflection_motion.image) images.insert(images.end(), {&g.reflection_motion, &g.responsive});
    return images;
}
constexpr uint32_t kMotion = 12, kMoved = 13, kResponsive = 14, kPastDistance = 15;
constexpr bool is_read(uint32_t binding) { return binding == kMotion || binding == kMoved || binding == kPastDistance; }

}   // namespace

bool guides_create(Gpu& gpu, VkDescriptorSetLayout textures, Guides& out)
{
    VkDescriptorSetLayoutBinding more[1 + kPastDistance - kSceneBinding];
    for (uint32_t i = 0; i < std::size(more); ++i) {
        more[i] = {
            .binding = kSceneBinding + i,
            .descriptorType = i == 0                       ? VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR
                              : is_read(kSceneBinding + i) ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE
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
    if (moves && (!image_create(gpu, {.extent = render_size, .format = VK_FORMAT_R16G16_SFLOAT, .usage = usage}, guides.reflection_motion) ||
                  !image_create(gpu, {.extent = render_size, .format = VK_FORMAT_R16_SFLOAT, .usage = usage}, guides.responsive) ||
                  !image_create(gpu, {.extent = render_size, .format = VK_FORMAT_R32_SFLOAT, .usage = usage}, guides.past_distance))) {
        return false;
    }
    return image_create(gpu, {.extent = render_size, .format = VK_FORMAT_R32_SFLOAT, .usage = usage},
                        guides.reflection_distance);
}

void guides_free_images(Gpu& gpu, Guides& guides)
{
    for (GpuImage* image : {&guides.diffuse_albedo, &guides.specular_albedo, &guides.normal_roughness,
                            &guides.reflection_distance, &guides.reflection_motion, &guides.responsive, &guides.past_distance}) {
        image_destroy(gpu, *image);
    }
    guides.remembers = false;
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
void guides_draw(Guides& guides, VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr,
                 VkDeviceAddress view, VkDeviceAddress motion, const PathScene& scene, ReflectionGuide reflections, bool reset)
{
    const bool moves = guides.reflection_motion.image && gbuffer.moved.image && reflections >= ReflectionGuide::Motion;
    const bool uncovered = moves && reflections >= ReflectionGuide::MotionUncovered;
    // What was written a frame ago is in the layout for reading.
    if (moves) std::swap(guides.reflection_distance, guides.past_distance);
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    // Last read by the previous frame's Ray Reconstruction, which may still
    // be running; it let everything after it wait for all it does.
    for (const GpuImage* image : images_of(guides)) {
        image_barrier(cmd, image->image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, compute, 0, compute,
                      VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    }
    if (moves && !guides.remembers) {
        image_barrier(cmd, guides.past_distance.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, compute, 0, compute,
                      VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }

    const VkWriteDescriptorSetAccelerationStructureKHR world = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
        .accelerationStructureCount = 1,
        .pAccelerationStructures = &scene.tlas,
    };
    const struct {
        uint32_t binding;
        const GpuImage* image;
    } bound[] = {{7, &guides.diffuse_albedo}, {8, &guides.specular_albedo}, {9, &guides.normal_roughness}, {10, &guides.reflection_distance},
                 // From here on only where something can move; elsewhere nobody asks for them.
                 {11, &guides.reflection_motion}, {kMotion, &gbuffer.motion}, {kMoved, &gbuffer.moved}, {kResponsive, &guides.responsive},
                 {kPastDistance, &guides.past_distance}};
    VkDescriptorImageInfo infos[std::size(bound)];
    VkWriteDescriptorSet writes[1 + std::size(bound)] = {{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = &world,
        .dstBinding = kSceneBinding,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
    }};
    const uint32_t count = moves ? static_cast<uint32_t>(std::size(bound)) : 4;
    for (uint32_t i = 0; i < count; ++i) {
        const bool read = is_read(bound[i].binding);
        infos[i] = {.imageView = bound[i].image->view, .imageLayout = read ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_GENERAL};
        writes[i + 1] = {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstBinding = bound[i].binding,
            .descriptorCount = 1,
            .descriptorType = read ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
            .pImageInfo = &infos[i],
        };
    }
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, guides.layout, 0, 1, &scene.textures, 0, nullptr);
    gbuffer_push(cmd, guides.layout, 1, gbuffer, hdr, {writes, 1 + count});
    const Push push = {view, scene.vertices, scene.indices, scene.instances, scene.materials, motion, scene.ways,
                       reflections == ReflectionGuide::MotionByRoughness || reflections == ReflectionGuide::ByRoughnessUncovered ? 1u : 0u,
                       uncovered && guides.remembers && !reset ? 1u : 0u};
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
    guides.remembers = moves;
}
// book-end: draw
