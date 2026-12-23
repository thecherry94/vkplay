// Our own temporal anti-aliasing with upscaling. Each frame samples the scene
// at slightly shifted places (base/motion.h); this pass adds them to what
// earlier frames have collected, following the motion vectors, and gives a
// picture of the output size. Works on every GPU; shaders/taa_core.slang.
#pragma once

#include "base/gpu.h"
#include "base/image.h"
#include "base/upscaler.h"

#include <glm/glm.hpp>

struct Taa {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline compare = VK_NULL_HANDLE, resolve = VK_NULL_HANDLE, keep_depth = VK_NULL_HANDLE;
    VkSampler sampler = VK_NULL_HANDLE;

    // Two of each, used in turn: one is read while the other is written. They
    // follow the order of the frames, not the frame slot: every frame needs
    // what the one before it wrote.
    GpuImage history[2];      // output size: colour, and in alpha how many samples are in it
    GpuImage depth[2];        // render size
    GpuImage change[2];       // half of that: where the past still holds and how restless the light is, if anything moves
    uint32_t newest = 0;
    bool fresh = true;        // nothing was ever written
    glm::vec2 jitter = {};    // of the previous frame
    uint32_t mistake = 0;     // for tests, see taa_core.slang
};

bool taa_create(Gpu& gpu, Taa& out);
// Also forgets everything collected. The GPU must be idle.
bool taa_resize(Gpu& gpu, VkExtent2D render_size, VkExtent2D output_size, Taa& taa);
void taa_destroy(Gpu& gpu, Taa& taa);

// Layouts: colour, depth and motion SHADER_READ_ONLY_OPTIMAL and readable by
// compute shaders, output GENERAL and writable by them; they stay that way.
// After `reset` the result depends on this frame's inputs alone.
// previous_depth_terms: base/motion.h.
// For things that move by themselves: GBuffer::moved, in the same layout as
// the motion, and previous_depth_of_moved.
struct TaaMoved {
    const GpuImage* image = nullptr;       // null: nothing does
    glm::vec3 previous_ahead = {};
};
void taa_evaluate(Taa& taa, const UpscalerInputs& inputs, glm::vec4 previous_depth_terms, const TaaMoved& moved = {});
