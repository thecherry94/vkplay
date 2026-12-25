#include "base/gbuffer.h"

#include "base/log.h"
#include "base/vk_util.h"

#include <vector>

namespace {

constexpr VkPipelineStageFlags2 kDepthStages =
    VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;

// Everything but depth, in the order of kGBufferColorFormats after the HDR image.
std::vector<const GpuImage*> color_images(const GBuffer& g)
{
    std::vector<const GpuImage*> images = {&g.base_metal, &g.normal, &g.geometric_normal, &g.rough_occlusion, &g.motion};
    if (g.moved.image) images.push_back(&g.moved);
    return images;
}

bool target_create(Gpu& gpu, VkExtent2D extent, VkFormat format, bool depth, GpuImage& out)
{
    // Not every format we use must be drawable by the letter of the
    // specification; on desktop GPUs all of them are.
    const VkFormatFeatureFlags needed =
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
        (depth ? VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT : VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT);
    VkFormatProperties properties = {};
    vkGetPhysicalDeviceFormatProperties(gpu.physical, format, &properties);
    if ((properties.optimalTilingFeatures & needed) != needed) {
        log_error("this GPU cannot draw into the G-buffer format {}", static_cast<int>(format));
        return false;
    }
    ImageDesc desc = {
        .extent = extent,
        .format = format,
        .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
    };
    if (depth) {
        desc.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
        desc.aspect = VK_IMAGE_ASPECT_DEPTH_BIT;
    }
    return image_create(gpu, desc, out);
}

}   // namespace

// book-begin: view-rays
ViewRays view_rays(const glm::mat4& view, const glm::mat4& proj, glm::vec3 camera_position, VkExtent2D extent)
{
    // The camera's axes are the rows of the view matrix; the projection says
    // how far the image reaches along them, and where the near plane is.
    const glm::mat4 axes = glm::transpose(view);
    const glm::vec4 right = glm::vec4(glm::vec3(axes[0]) / proj[0][0], 0.0f);
    const glm::vec4 down = glm::vec4(glm::vec3(axes[1]) / proj[1][1], 0.0f);   // proj[1][1] is negative: the Y flip
    const glm::vec4 ahead = glm::vec4(-glm::vec3(axes[2]), 0.0f);
    return {
        .camera = glm::vec4(camera_position, proj[3][2]),
        .right = right,
        .down = down,
        // A jittered picture has its middle a little beside the viewing direction.
        .forward = ahead + right * proj[2][0] + down * proj[2][1],
        .size = {extent.width, extent.height, 0, 0},
        .ahead = ahead,
    };
}
// book-end: view-rays

Frustum frustum_from(const ViewRays& view)
{
    const glm::vec3 right = view.right, down = view.down, forward = view.forward, ahead = view.ahead, camera = view.camera;
    const auto plane = [&](glm::vec3 inwards, float behind = 0) { return glm::vec4(inwards, -glm::dot(inwards, camera) - behind); };
    // Each side holds the camera and two corners of the picture; a normal points to the middle.
    const auto side = [&](glm::vec3 along, glm::vec3 out) {
        const glm::vec3 normal = glm::cross(along, forward + out);
        return plane(glm::dot(normal, forward) < 0 ? -normal : normal);
    };
    return {{side(down, -right), side(down, right), side(right, -down), side(right, down), plane(ahead, view.camera.w)}};
}

bool gbuffer_create(Gpu& gpu, VkExtent2D extent, GBuffer& out, bool moves)
{
    return target_create(gpu, extent, kGBufferDepthFormat, true, out.depth) &&
           target_create(gpu, extent, kGBufferColorFormats[1], false, out.base_metal) &&
           target_create(gpu, extent, kGBufferColorFormats[2], false, out.normal) &&
           target_create(gpu, extent, kGBufferColorFormats[3], false, out.geometric_normal) &&
           target_create(gpu, extent, kGBufferColorFormats[4], false, out.rough_occlusion) &&
           target_create(gpu, extent, kGBufferColorFormats[5], false, out.motion) &&
           (!moves || target_create(gpu, extent, kGBufferColorFormats[6], false, out.moved));
}

void gbuffer_destroy(Gpu& gpu, GBuffer& gbuffer)
{
    for (GpuImage* image : {&gbuffer.depth, &gbuffer.base_metal, &gbuffer.normal, &gbuffer.geometric_normal,
                            &gbuffer.rough_occlusion, &gbuffer.motion, &gbuffer.moved}) {
        image_destroy(gpu, *image);
    }
}

// book-begin: begin
void gbuffer_begin(VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr)
{
    const VkPipelineStageFlags2 output = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    // The previous frame's compute passes must have finished reading.
    image_barrier(cmd, gbuffer.depth.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                  VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, 0, kDepthStages,
                  VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                  VK_IMAGE_ASPECT_DEPTH_BIT);
    for (const GpuImage* image : color_images(gbuffer)) {
        image_barrier(cmd, image->image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                      VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, 0, output, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    }
    // And its tone mapping, or whatever enlarged it.
    image_barrier(cmd, hdr.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                  VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, 0, output, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);

    // Only depth is cleared, and `moved`, which most of the scene does not
    // write. The rest is undefined where nothing was drawn, and nothing reads
    // it there.
    const auto color = [](const GpuImage& image) {
        return VkRenderingAttachmentInfo{
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = image.view,
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        };
    };
    std::vector<VkRenderingAttachmentInfo> colors = {color(hdr)};
    for (const GpuImage* image : color_images(gbuffer)) colors.push_back(color(*image));
    if (gbuffer.moved.image) colors.back().loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    const VkRenderingAttachmentInfo depth = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = gbuffer.depth.view,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.depthStencil = {.depth = 0.0f}},
    };
    const VkRenderingInfo rendering = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, gbuffer.depth.extent},
        .layerCount = 1,
        .colorAttachmentCount = static_cast<uint32_t>(colors.size()),
        .pColorAttachments = colors.data(),
        .pDepthAttachment = &depth,
    };
    vkCmdBeginRendering(cmd, &rendering);
    set_viewport_scissor(cmd, gbuffer.depth.extent);
}
// book-end: begin

// book-begin: end
void gbuffer_end(VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr)
{
    vkCmdEndRendering(cmd);
    const VkPipelineStageFlags2 output = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    image_barrier(cmd, gbuffer.depth.image, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                  VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, kDepthStages,
                  VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, compute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                  VK_IMAGE_ASPECT_DEPTH_BIT);
    for (const GpuImage* image : color_images(gbuffer)) {
        image_barrier(cmd, image->image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, output, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                      compute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }
    // Storage images are read and written in the layout GENERAL.
    image_barrier(cmd, hdr.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, output,
                  VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, compute,
                  VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
}
// book-end: end

bool gbuffer_set_layout_create(Gpu& gpu, VkDescriptorSetLayout& out,
                               std::span<const VkDescriptorSetLayoutBinding> more)
{
    std::vector<VkDescriptorSetLayoutBinding> bindings;
    for (uint32_t i = 0; i <= kGBufferHdrBinding; ++i) {
        bindings.push_back({
            .binding = i,
            .descriptorType = i == kGBufferHdrBinding ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        });
    }
    bindings.insert(bindings.end(), more.begin(), more.end());
    if (bindings.size() > kMostPushDescriptors) {
        log_error("{} images and buffers for one pass, but only {} can be relied on", bindings.size(), kMostPushDescriptors);
        return false;
    }
    const VkDescriptorSetLayoutCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = static_cast<uint32_t>(bindings.size()),
        .pBindings = bindings.data(),
    };
    if (vkCreateDescriptorSetLayout(gpu.device, &info, nullptr, &out) != VK_SUCCESS) {
        log_error("cannot create the G-buffer descriptor layout");
        return false;
    }
    return true;
}

void gbuffer_push(VkCommandBuffer cmd, VkPipelineLayout layout, uint32_t set, const GBuffer& gbuffer,
                  const GpuImage& hdr, std::span<const VkWriteDescriptorSet> more)
{
    const VkImageLayout readable = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    const VkDescriptorImageInfo images[] = {
        {.imageView = gbuffer.depth.view, .imageLayout = readable},
        {.imageView = gbuffer.base_metal.view, .imageLayout = readable},
        {.imageView = gbuffer.normal.view, .imageLayout = readable},
        {.imageView = gbuffer.geometric_normal.view, .imageLayout = readable},
        {.imageView = gbuffer.rough_occlusion.view, .imageLayout = readable},
        {.imageView = hdr.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL},
    };
    std::vector<VkWriteDescriptorSet> writes;
    for (uint32_t i = 0; i <= kGBufferHdrBinding; ++i) {
        writes.push_back({
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstBinding = i,
            .descriptorCount = 1,
            .descriptorType = i == kGBufferHdrBinding ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
            .pImageInfo = &images[i],
        });
    }
    writes.insert(writes.end(), more.begin(), more.end());
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, set, static_cast<uint32_t>(writes.size()),
                           writes.data());
}
