// NVIDIA DLSS on the real GPU: a moving picture known at every point goes in
// at 640x360 and must come out at 1280x720 close to the truth, better than
// plain enlarging, and worse when it is told the wrong motion or jitter.
//
//     test_dlss [part of the GPU's name]
//
// Exit codes: 0 passed, 1 failed, 77 no DLSS here (the reason is printed).
// Stops at the first error; no wait is longer than 10 seconds.
#include "base/buffer.h"
#include "base/dlss.h"
#include "base/image.h"
#include "base/log.h"
#include "base/tests/test_upscaler_pattern.h"
#include "base/tonemap.h"   // kHdrFormat
#include "base/vk_util.h"

#include <glm/gtc/packing.hpp>

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {

constexpr int kSkipped = 77;
constexpr VkExtent2D kRender = {640, 360}, kOutput = {1280, 720};
constexpr VkFormat kMotionFormat = VK_FORMAT_R16G16_SFLOAT;
const glm::vec2 kVelocity = {5.0f, -3.0f};   // output pixels per frame, to the right and up

// The images of one upscaler setting, and the way there and back.
struct Rig {
    GpuImage color, depth, motion, output;
    GpuBuffer color_data, depth_data, motion_data, result;

    bool create(Gpu& gpu, VkExtent2D render, VkExtent2D out)
    {
        const VkImageUsageFlags input = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        const VkDeviceSize pixels = VkDeviceSize{render.width} * render.height;
        return image_create(gpu, {.extent = render, .format = kHdrFormat, .usage = input}, color) &&
               image_create(gpu, {.extent = render, .format = kMotionFormat, .usage = input}, motion) &&
               image_create(gpu, {.extent = render, .format = VK_FORMAT_D32_SFLOAT,
                                  .usage = input | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                                  .aspect = VK_IMAGE_ASPECT_DEPTH_BIT}, depth) &&
               image_create(gpu, {.extent = out, .format = kHdrFormat,
                                  .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                                           VK_IMAGE_USAGE_TRANSFER_SRC_BIT}, output) &&
               buffer_create(gpu, pixels * 8, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, color_data) &&
               buffer_create(gpu, pixels * 4, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, depth_data) &&
               buffer_create(gpu, pixels * 4, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, motion_data) &&
               buffer_create(gpu, VkDeviceSize{out.width} * out.height * 8,
                             VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, result);
    }

    void destroy(Gpu& gpu)
    {
        for (GpuImage* image : {&color, &depth, &motion, &output}) image_destroy(gpu, *image);
        for (GpuBuffer* buffer : {&color_data, &depth_data, &motion_data, &result}) buffer_destroy(gpu, *buffer);
    }
};

void upload(VkCommandBuffer cmd, const GpuBuffer& from, const GpuImage& to, VkImageAspectFlags aspect)
{
    image_barrier(cmd, to.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                  VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0, VK_PIPELINE_STAGE_2_COPY_BIT,
                  VK_ACCESS_2_TRANSFER_WRITE_BIT, aspect);
    const VkBufferImageCopy region = {.imageSubresource = {aspect, 0, 0, 1},
                                      .imageExtent = {to.extent.width, to.extent.height, 1}};
    vkCmdCopyBufferToImage(cmd, from.buffer, to.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    image_barrier(cmd, to.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                  VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                  VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, aspect);
}

// Shows `frames` frames to the upscaler and reads back the last result.
// False = give up: something failed or validation complained.
bool run(Gpu& gpu, Upscaler& upscaler, Rig& rig, int frames, glm::vec2 velocity, glm::vec2 motion_sign,
         glm::vec2 jitter_sign, pattern::Image& out)
{
    const VkExtent2D render = rig.color.extent;
    const size_t pixels = size_t{render.width} * render.height;
    const std::vector<uint32_t> motion(pixels, glm::packHalf2x16(pattern::motion(velocity) * motion_sign));
    const std::vector<float> depth(pixels, 0.1f / 5.0f);   // a wall, 5 m away
    if (!buffer_write(gpu, rig.motion_data, motion.data(), motion.size() * 4) ||
        !buffer_write(gpu, rig.depth_data, depth.data(), depth.size() * 4)) {
        return false;
    }
    for (int frame = 0; frame < frames; ++frame) {
        const pattern::Image image =
            pattern::render(static_cast<int>(render.width), static_cast<int>(render.height), frame, velocity, pattern::jitter(frame));
        std::vector<uint64_t> halves(pixels);
        for (size_t i = 0; i < pixels; ++i) halves[i] = glm::packHalf4x16(glm::vec4(image.pixels[i], 1.0f));
        if (!buffer_write(gpu, rig.color_data, halves.data(), halves.size() * 8)) return false;

        bool evaluated = false;
        const bool submitted = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
            upload(cmd, rig.color_data, rig.color, VK_IMAGE_ASPECT_COLOR_BIT);
            upload(cmd, rig.motion_data, rig.motion, VK_IMAGE_ASPECT_COLOR_BIT);
            upload(cmd, rig.depth_data, rig.depth, VK_IMAGE_ASPECT_DEPTH_BIT);
            image_barrier(cmd, rig.output.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL,
                          VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                          VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
            evaluated = upscaler.evaluate({
                .cmd = cmd,
                .color = &rig.color,
                .depth = &rig.depth,
                .motion = &rig.motion,
                .output = &rig.output,
                .jitter = pattern::jitter(frame) * jitter_sign,
                .reset = frame == 0,
                .dt = 1.0f / 60.0f,
            });
            if (frame + 1 < frames) return;
            image_barrier(cmd, rig.output.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                          VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT,
                          VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
            const VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                                              .imageExtent = {rig.output.extent.width, rig.output.extent.height, 1}};
            vkCmdCopyImageToBuffer(cmd, rig.output.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rig.result.buffer, 1, &region);
            const VkMemoryBarrier2 barrier = {
                .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
                .srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
                .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                .dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
                .dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT,
            };
            const VkDependencyInfo dependency = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                                                 .memoryBarrierCount = 1,
                                                 .pMemoryBarriers = &barrier};
            vkCmdPipelineBarrier2(cmd, &dependency);
        });
        if (!evaluated || !submitted || validation_error_count() > 0) {
            std::printf("FAIL frame %d (see the messages above)\n", frame);
            return false;
        }
    }

    std::vector<uint64_t> halves(out.pixels.size());
    if (!buffer_read(gpu, rig.result, halves.data(), halves.size() * 8)) return false;
    for (size_t i = 0; i < halves.size(); ++i) {
        const glm::vec3 c = glm::vec3(glm::unpackHalf4x16(halves[i]));
        if (!std::isfinite(c.x) || !std::isfinite(c.y) || !std::isfinite(c.z)) {
            std::printf("FAIL pixel %zu is not a finite number\n", i);
            return false;
        }
        out.pixels[i] = c;
    }
    return true;
}

bool pictures(Gpu& gpu, Upscaler& upscaler)
{
    const VkExtent2D offered = upscaler.render_size(kOutput, UpscalerQuality::Performance);
    for (uint32_t q = 0; q < kUpscalerQualityCount; ++q) {
        const UpscalerQuality quality = static_cast<UpscalerQuality>(q);
        const VkExtent2D size = upscaler.render_size(kOutput, quality);
        std::printf("  %-18s %4ux%u\n", upscaler_quality_name(quality), size.width, size.height);
    }
    if (offered.width != kRender.width || offered.height != kRender.height) {
        std::printf("FAIL performance mode wants %ux%u for %ux%u, expected half the size\n", offered.width,
                    offered.height, kOutput.width, kOutput.height);
        return false;
    }

    const int width = static_cast<int>(kOutput.width), height = static_cast<int>(kOutput.height), last = pattern::kFrames - 1;
    constexpr int kBorder = 64;
    const pattern::Image truth = pattern::truth(width, height, last, kVelocity);
    const double plain = pattern::error(
        pattern::bilinear(pattern::render(static_cast<int>(kRender.width), static_cast<int>(kRender.height), last, kVelocity,
                                          pattern::jitter(last)), width, height, pattern::jitter(last)), truth, kBorder);
    std::printf("error against the true picture (0 = the same):\n  %-24s %.4f\n", "bilinear", plain);

    struct Case {
        const char* name;
        glm::vec2 motion_sign, jitter_sign;
    };
    const Case cases[] = {
        {"DLSS", {1, 1}, {1, 1}},
        {"DLSS, motion x wrong", {-1, 1}, {1, 1}},
        {"DLSS, motion y wrong", {1, -1}, {1, 1}},
        {"DLSS, motion both wrong", {-1, -1}, {1, 1}},
        {"DLSS, jitter x wrong", {1, 1}, {-1, 1}},
        {"DLSS, jitter y wrong", {1, 1}, {1, -1}},
        {"DLSS, jitter both wrong", {1, 1}, {-1, -1}},
    };
    Rig rig;
    bool ok = rig.create(gpu, kRender, kOutput) && upscaler.resize(kRender, kOutput, UpscalerQuality::Performance);
    double right = 0.0;
    int failures = 0;
    for (const Case& test : cases) {
        pattern::Image got(width, height);
        ok = ok && run(gpu, upscaler, rig, pattern::kFrames, kVelocity, test.motion_sign, test.jitter_sign, got);
        if (!ok) break;
        const double error = pattern::error(got, truth, kBorder);
        std::printf("  %-24s %.4f\n", test.name, error);
        if (&test == cases) {
            right = error;
            if (!(error < 0.15 && error < 0.9 * plain)) {
                std::printf("FAIL DLSS should be close to the truth and clearly better than bilinear\n");
                ++failures;
            }
        } else if (!(error > 1.05 * right)) {
            std::printf("FAIL a wrong sign should make it worse: is the right one really right?\n");
            ++failures;
        }
    }
    rig.destroy(gpu);
    if (!ok || failures > 0) return false;

    // The feature made anew: another mode, another size, one frame.
    Rig small;
    pattern::Image got(static_cast<int>(kRender.width), static_cast<int>(kRender.height));
    ok = small.create(gpu, kRender, kRender) && upscaler.resize(kRender, kRender, UpscalerQuality::Dlaa) &&
         run(gpu, upscaler, small, 1, {0, 0}, {1, 1}, {1, 1}, got);
    small.destroy(gpu);
    if (ok) std::printf("  set up again as DLAA: fine\n");
    return ok;
}

}   // namespace

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);   // keep what was said if the driver ends the program
    Gpu gpu;
    if (!gpu_create({.validate = true, .validate_required = true, .present = false,
                     .selector = argc > 1 ? argv[1] : "", .dlss = true}, gpu)) {
        return 1;
    }
    gpu.wait_limit_seconds = 10;

    int code = 1;
    std::string why_not;
    if (validation_error_count() > 0) {
        std::printf("FAIL validation errors while creating the device with DLSS's extensions\n");
    } else if (std::unique_ptr<Upscaler> dlss = dlss_create(gpu, why_not, true); !dlss) {
        std::printf("DLSS is not available: %s\n", why_not.c_str());
        code = kSkipped;
    } else if (validation_error_count() > 0) {
        std::printf("FAIL validation errors while starting NGX\n");
    } else if (pictures(gpu, *dlss)) {
        code = 0;
    }
    // (DLSS is gone here, before the device.)
    gpu_destroy(gpu);
    if (validation_error_count() > 0) code = 1;
    if (code == 0) std::printf("all DLSS tests passed\n");
    return code;
}
