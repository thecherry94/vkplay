// From one frame to the next: where the point seen in a pixel was in the
// previous picture (motion vectors), and the small shifts of the picture
// (jitter) through which many frames together see more than one. Pure maths,
// except for the pass that writes the sky's motion. The shader side is
// shaders/motion.slang.
#pragma once

#include "base/camera.h"
#include "base/gbuffer.h"
#include "base/gpu.h"

#include <glm/glm.hpp>

#include <cstdint>

// ---- Jitter ----------------------------------------------------------------
// The number `index` (from 1 on) of the Halton sequence to this base, 0 to 1:
// however many are taken, they are spread evenly.
float halton(uint32_t index, uint32_t base);

// How many different shifts are used before they repeat, when `scale` is
// render width / output width: 8 for each pixel of the output.
uint32_t jitter_count(float scale);

// The shift of frame `frame` after a cut, in render pixels, each way from
// -0.5 to 0.5, x to the right and y down. `least`: use at least so many.
glm::vec2 jitter_at(uint64_t frame, float scale, uint32_t least = 1);

// A projection that shows everything moved by `jitter` pixels.
glm::mat4 jittered_projection(glm::mat4 proj, glm::vec2 jitter, VkExtent2D render_size);

// Added to the texture level: a small picture that is going to be enlarged
// needs the detail of the large one.
float upscaling_mip_bias(uint32_t render_width, uint32_t output_width);

// ---- Motion ----------------------------------------------------------------
// Must match MotionCamera in shaders/motion.slang.
struct MotionCamera {
    glm::mat4 view_proj;            // for points relative to this frame's camera; no jitter
    glm::mat4 previous_view_proj;   // for points relative to the previous frame's camera; no jitter
    glm::vec4 moved;                // xyz: camera position now minus before
    glm::uvec4 size;                // xy: the picture in pixels
};
// Both cameras without jitter.
MotionCamera motion_camera(const CameraState& now, const CameraState& before, VkExtent2D render_size);

// What tells an upscaler that a surface was hidden a frame ago. The depth
// that a point at (x, y) (-1 to 1, y down) with this `depth` had before is
//   depth / (r.x + r.y * x + r.z * y + r.w * depth),
// if nothing but the camera has moved. `view` is the one the depth was drawn
// with, jitter included.
glm::vec4 previous_depth_terms(const MotionCamera& motion, const ViewRays& view);
// If the point itself has come `m` metres since then, the divisor above is
// smaller by dot(this, m) * depth.
glm::vec3 previous_depth_of_moved(const MotionCamera& motion, const ViewRays& view);

// ---- The sky ---------------------------------------------------------------
// Nothing is drawn where the sky is, so nothing writes its motion either.
// This does, between gbuffer_begin and gbuffer_end, after everything else,
// for the pixels still empty.
struct SkyMotion {
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
};
// `moves`: as the G-buffer was created with.
bool sky_motion_create(Gpu& gpu, SkyMotion& out, bool moves = false);
void sky_motion_destroy(Gpu& gpu, SkyMotion& sky);
// The addresses of this frame's ViewRays and MotionCamera.
void sky_motion_draw(const SkyMotion& sky, VkCommandBuffer cmd, VkDeviceAddress view, VkDeviceAddress motion);
