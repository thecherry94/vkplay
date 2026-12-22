#include "base/motion.h"

#include "base/log.h"
#include "base/pipeline.h"

#include <algorithm>
#include <cmath>

// book-begin: jitter
float halton(uint32_t index, uint32_t base)
{
    // The digits of the index, mirrored at the decimal point: in base 2,
    // 1, 10, 11, 100 become 0.1, 0.01, 0.11, 0.001.
    double result = 0, digit = 1;
    for (; index > 0; index /= base) {
        digit /= base;
        result += digit * (index % base);
    }
    return static_cast<float>(result);
}

uint32_t jitter_count(float scale)
{
    scale = std::clamp(scale, 0.25f, 1.0f);
    return static_cast<uint32_t>(std::ceil(8.0f / (scale * scale) - 1e-3f));
}

glm::vec2 jitter_at(uint64_t frame, float scale, uint32_t least)
{
    const uint32_t index = static_cast<uint32_t>(frame % std::max(jitter_count(scale), least)) + 1;   // number 0 would be the corner
    return {halton(index, 2) - 0.5f, halton(index, 3) - 0.5f};
}

glm::mat4 jittered_projection(glm::mat4 proj, glm::vec2 jitter, VkExtent2D render_size)
{
    // Added to x and y after the division by w = -z: so it goes, times -1,
    // into the column that is multiplied by z. The image is 2 units wide.
    proj[2][0] -= 2.0f * jitter.x / static_cast<float>(render_size.width);
    proj[2][1] -= 2.0f * jitter.y / static_cast<float>(render_size.height);
    return proj;
}
// book-end: jitter

float upscaling_mip_bias(uint32_t render_width, uint32_t output_width)
{
    if (render_width >= output_width || render_width == 0) return 0.0f;
    return std::log2(static_cast<float>(render_width) / static_cast<float>(output_width));
}

// book-begin: motion-camera
MotionCamera motion_camera(const CameraState& now, const CameraState& before, VkExtent2D render_size)
{
    // Without its last column the view matrix only turns: it takes points
    // given relative to the camera. Large world coordinates, and the digits
    // they lose, never enter.
    const auto turn_only = [](const CameraState& c) { return c.proj * glm::mat4(glm::mat3(c.view)); };
    return {
        .view_proj = turn_only(now),
        .previous_view_proj = turn_only(before),
        .moved = glm::vec4(now.position - before.position, 0.0f),
        .size = {render_size.width, render_size.height, 0, 0},
    };
}
// book-end: motion-camera

namespace {

// The previous camera's viewing direction is the row of its matrix that
// yields w.
glm::vec3 previous_ahead(const MotionCamera& motion)
{
    const glm::mat4& m = motion.previous_view_proj;
    return {m[0][3], m[1][3], m[2][3]};
}

}   // namespace

glm::vec3 previous_depth_of_moved(const MotionCamera& motion, const ViewRays& view)
{
    return previous_ahead(motion) / view.camera.w;
}

glm::vec4 previous_depth_terms(const MotionCamera& motion, const ViewRays& view)
{
    // The point is ray * near / depth away from this camera, and `moved`
    // further from the previous one.
    const glm::vec3 ahead = previous_ahead(motion);
    return {glm::dot(ahead, glm::vec3(view.forward)), glm::dot(ahead, glm::vec3(view.right)),
            glm::dot(ahead, glm::vec3(view.down)), glm::dot(ahead, glm::vec3(motion.moved)) / view.camera.w};
}

bool sky_motion_create(Gpu& gpu, SkyMotion& out, bool moves)
{
    const VkPushConstantRange range = {VK_SHADER_STAGE_FRAGMENT_BIT, 0, 2 * sizeof(VkDeviceAddress)};
    const VkPipelineLayoutCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &info, nullptr, &out.layout) != VK_SUCCESS) {
        log_error("cannot create the pipeline layout for the sky's motion");
        return false;
    }
    return graphics_pipeline_create(gpu,
                                    {
                                        .shader_file = "sky_motion.spv",
                                        .color_formats = gbuffer_color_formats(moves),
                                        .depth_format = kGBufferDepthFormat,
                                        .cull = VK_CULL_MODE_NONE,
                                        .written_colors = kGBufferStillColors,
                                        .layout = out.layout,
                                    },
                                    out.pipeline);
}

void sky_motion_destroy(Gpu& gpu, SkyMotion& sky)
{
    if (sky.pipeline) vkDestroyPipeline(gpu.device, sky.pipeline, nullptr);
    if (sky.layout) vkDestroyPipelineLayout(gpu.device, sky.layout, nullptr);
    sky = {};
}

void sky_motion_draw(const SkyMotion& sky, VkCommandBuffer cmd, VkDeviceAddress view, VkDeviceAddress motion)
{
    const VkDeviceAddress push[] = {view, motion};
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, sky.pipeline);
    vkCmdPushConstants(cmd, sky.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), push);
    vkCmdDraw(cmd, 3, 1, 0, 0);
}
