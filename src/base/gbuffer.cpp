#include "base/gbuffer.h"

#include "base/layouts.h"
#include "base/log.h"
#include "base/vk_util.h"

#include <utility>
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

bool target_create(Gpu& gpu, VkExtent2D extent, VkFormat format, bool depth, bool stored, GpuImage& out)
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
    } else if (stored && format == VK_FORMAT_R8G8B8A8_SRGB) {
        desc.raw = VK_FORMAT_R8G8B8A8_UNORM;
    } else if (stored) {
        desc.usage |= VK_IMAGE_USAGE_STORAGE_BIT;
    }
    return image_create(gpu, desc, out);
}

constexpr VkFormat kStoredDepthFormat = VK_FORMAT_R32_SFLOAT;
void use_depth(GBuffer& gbuffer, VkFormat format)
{
    if (gbuffer.depth.format != format) std::swap(gbuffer.depth, gbuffer.other_depth);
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

bool gbuffer_create(Gpu& gpu, VkExtent2D extent, GBuffer& out, bool moves, bool stored)
{
    const auto create = [&](VkFormat format, GpuImage& image) { return target_create(gpu, extent, format, format == kGBufferDepthFormat, stored, image); };
    return create(kGBufferDepthFormat, out.depth) && create(kGBufferColorFormats[1], out.base_metal) && create(kGBufferColorFormats[2], out.normal) &&
           create(kGBufferColorFormats[3], out.geometric_normal) && create(kGBufferColorFormats[4], out.rough_occlusion) && create(kGBufferColorFormats[5], out.motion) &&
           (!moves || create(kGBufferColorFormats[6], out.moved)) && (!stored || create(kStoredDepthFormat, out.other_depth));
}

void gbuffer_destroy(Gpu& gpu, GBuffer& gbuffer)
{
    for (GpuImage* image : {&gbuffer.depth, &gbuffer.base_metal, &gbuffer.normal, &gbuffer.geometric_normal,
                            &gbuffer.rough_occlusion, &gbuffer.motion, &gbuffer.moved, &gbuffer.other_depth}) {
        image_destroy(gpu, *image);
    }
}

// book-begin: begin
void gbuffer_begin(VkCommandBuffer cmd, GBuffer& gbuffer, const GpuImage& hdr)
{
    use_depth(gbuffer, kGBufferDepthFormat);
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

// book-begin: stored
void gbuffer_open(VkCommandBuffer cmd, GBuffer& gbuffer, const GpuImage& hdr)
{
    use_depth(gbuffer, kStoredDepthFormat);
    // As in gbuffer_begin: whoever read them in the last frame must be done. What was in them is forgotten.
    constexpr VkPipelineStageFlags2 kReaders = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    const auto open = [&](const GpuImage& image) {
        image_barrier(cmd, image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, kReaders, 0, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    };
    open(gbuffer.depth), open(hdr);
    for (const GpuImage* image : color_images(gbuffer)) open(*image);
}

void gbuffer_close(VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr)
{
    constexpr VkPipelineStageFlags2 kCompute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    const auto close = [&](const GpuImage& image) {
        image_barrier(cmd, image.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, kCompute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, kCompute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    };
    close(gbuffer.depth);
    for (const GpuImage* image : color_images(gbuffer)) close(*image);
    image_barrier(cmd, hdr.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL, kCompute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, kCompute, VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    // book-begin: front-wait
    // Nothing that follows reads its orders from a buffer, so this wait is not needed. But without it the paths, two passes later, take 1.93 instead of 1.75 ms in the open land, on an RTX 3080 with
    // driver 620.70.06, and most of what a compute shader saves here is lost again. Why, the driver does not say. A wait for shaders alone changes nothing, one for everything does the same as this.
    memory_barrier(cmd, kCompute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT, VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT);
    // book-end: front-wait
}

void gbuffer_push_stored(VkCommandBuffer cmd, VkPipelineLayout layout, uint32_t set, const GBuffer& gbuffer, const GpuImage& hdr, uint32_t first, std::span<const VkWriteDescriptorSet> more)
{
    std::vector<const GpuImage*> images = color_images(gbuffer);
    images.insert(images.begin(), {&gbuffer.depth, &hdr});
    std::vector<VkDescriptorImageInfo> infos;
    for (const GpuImage* image : images) infos.push_back({.imageView = image->raw ? image->raw : image->view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL});
    std::vector<VkWriteDescriptorSet> writes(more.begin(), more.end());
    for (uint32_t i = 0; i < infos.size(); ++i) writes.push_back(image_entry(first + i, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, infos[i]));
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, set, static_cast<uint32_t>(writes.size()), writes.data());
}
// book-end: stored

bool gbuffer_set_layout_create(Gpu& gpu, VkDescriptorSetLayout& out,
                               std::span<const VkDescriptorSetLayoutBinding> more)
{
    std::vector<VkDescriptorSetLayoutBinding> bindings;
    for (uint32_t i = 0; i <= kGBufferHdrBinding; ++i) {
        bindings.push_back(set_binding(i, i == kGBufferHdrBinding ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE));
    }
    bindings.insert(bindings.end(), more.begin(), more.end());
    if (bindings.size() > kMostPushDescriptors) {
        log_error("{} images and buffers for one pass, but only {} can be relied on", bindings.size(), kMostPushDescriptors);
        return false;
    }
    return push_set_layout_create(gpu, bindings, out);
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
        writes.push_back(image_entry(i, i == kGBufferHdrBinding ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, images[i]));
    }
    writes.insert(writes.end(), more.begin(), more.end());
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, set, static_cast<uint32_t>(writes.size()),
                           writes.data());
}
