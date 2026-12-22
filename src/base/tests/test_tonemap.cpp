// Sends known HDR values through the tone-map pass on the GPU and compares
// the 8-bit result with formulas written independently here.
#include "base/buffer.h"
#include "base/display_image.h"
#include "base/image.h"
#include "base/tonemap.h"
#include "base/vk_util.h"

#include <glm/glm.hpp>
#include <glm/gtc/packing.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

namespace {

int g_failures = 0;

// Khronos PBR Neutral, from its specification.
glm::dvec3 neutral(glm::dvec3 c)
{
    const double start = 0.8 - 0.04, x = std::min({c.r, c.g, c.b});
    c -= x < 0.08 ? x - 6.25 * x * x : 0.04;
    const double peak = std::max({c.r, c.g, c.b});
    if (peak < start) return c;
    const double d = 1 - start, new_peak = 1 - d * d / (peak + d - start);
    c *= new_peak / peak;
    const double g = 1 - 1 / (0.15 * (peak - new_peak) + 1);
    return glm::mix(c, glm::dvec3(new_peak), g);
}

// Narkowicz' fit of the ACES film curve.
glm::dvec3 aces(glm::dvec3 x)
{
    return (x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14);
}

int encode(double linear)
{
    const double c = std::clamp(linear, 0.0, 1.0);
    const double s = c <= 0.0031308 ? c * 12.92 : 1.055 * std::pow(c, 1 / 2.4) - 0.055;
    return static_cast<int>(std::lround(s * 255));
}

}   // namespace

int main()
{
    Gpu gpu;
    if (!gpu_create({.validate = true, .validate_required = true, .present = false}, gpu)) return 1;

    const float inf = std::numeric_limits<float>::infinity();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const std::vector<glm::vec3> colors = {
        {0, 0, 0},       {0.01f, 0.01f, 0.01f}, {0.18f, 0.18f, 0.18f}, {0.5f, 0.2f, 0.05f}, {0.8f, 0.8f, 0.8f},
        {1, 1, 1},       {3, 0.5f, 0.1f},       {0.1f, 5, 40},         {1000, 900, 800},    {60000, 1, 0},
        {inf, inf, inf}, {nan, 0.5f, 0.5f},     {-1, 0.5f, 0.5f},
    };
    const uint32_t width = static_cast<uint32_t>(colors.size());
    std::vector<uint64_t> halves;
    for (const glm::vec3& c : colors) halves.push_back(glm::packHalf4x16(glm::vec4(c, 1)));

    GpuBuffer staging;
    GpuImage hdr;
    DisplayImage display;
    Tonemap tonemap;
    bool ok = buffer_create_with_data(gpu, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, halves.data(), halves.size() * 8, staging) &&
              image_create(gpu,
                           {.extent = {width, 1},
                            .format = kHdrFormat,
                            .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT},
                           hdr) &&
              display_image_create(gpu, {width, 1}, display) && tonemap_create(gpu, kDisplayFormat, tonemap);
    if (ok) {
        ok = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
            image_barrier(cmd, hdr.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                          VK_PIPELINE_STAGE_2_NONE, 0, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
            const VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                                              .imageExtent = {width, 1, 1}};
            vkCmdCopyBufferToImage(cmd, staging.buffer, hdr.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
            image_barrier(cmd, hdr.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT,
                          VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                          VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
        });
    }

    struct Case {
        const char* name;
        ToneMapper mapper;
        float stops;
    };
    for (const Case& test : {Case{"neutral", ToneMapper::Neutral, 0}, Case{"neutral +1", ToneMapper::Neutral, 1},
                             Case{"aces", ToneMapper::Aces, 0}, Case{"none", ToneMapper::None, 0},
                             Case{"none -2", ToneMapper::None, -2}}) {
        std::vector<uint8_t> pixels;
        ok = ok && gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
            display_image_begin_frame(display, cmd);
            tonemap_draw(tonemap, cmd, hdr.view, display.view, display.extent, test.stops, test.mapper);
            display_image_end_frame(display, cmd);
        }) && display_image_read_pixels(gpu, display, pixels);
        if (!ok) break;
        for (uint32_t i = 0; i < width; ++i) {
            // Broken input is made harmless first: NaN and negative count as
            // black, infinity as the largest half float.
            glm::dvec3 c;
            for (int k = 0; k < 3; ++k) c[k] = colors[i][k] > 0 ? std::min(double(colors[i][k]), 65504.0) : 0.0;
            c *= std::exp2(double(test.stops));
            const glm::dvec3 want = test.mapper == ToneMapper::Neutral ? neutral(c)
                                    : test.mapper == ToneMapper::Aces  ? aces(c)
                                                                       : c;
            for (int k = 0; k < 3; ++k) {
                const int got = pixels[i * 4 + k], expected = encode(want[k]);
                if (std::abs(got - expected) > 1) {
                    std::printf("FAIL %s, colour %u channel %d: got %d, want %d\n", test.name, i, k, got, expected);
                    ++g_failures;
                }
            }
        }
    }
    if (!ok) {
        std::printf("FAIL cannot run the tone-map pass\n");
        ++g_failures;
    }

    vkDeviceWaitIdle(gpu.device);
    tonemap_destroy(gpu, tonemap);
    display_image_destroy(gpu, display);
    image_destroy(gpu, hdr);
    buffer_destroy(gpu, staging);
    gpu_destroy(gpu);
    if (validation_error_count() > 0) ++g_failures;
    if (g_failures == 0) std::printf("all tone mapping tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
