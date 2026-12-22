// The numbers and signs every upscaler depends on. No GPU.
#include "base/camera.h"
#include "base/dlss.h"
#include "base/tests/test_upscaler_pattern.h"
#include "base/upscaler.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

static int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

namespace {

bool near_to(glm::vec2 a, glm::vec2 b, float tolerance = 1e-2f)
{
    return glm::length(a - b) < tolerance;
}

// Where a point of the world is in the image: pixels, (0, 0) = upper left corner.
glm::vec2 pixel_of(const glm::mat4& view_proj, glm::vec3 point, glm::vec2 size)
{
    const glm::vec4 clip = view_proj * glm::vec4(point, 1.0f);
    return (glm::vec2(clip) / clip.w * 0.5f + 0.5f) * size;
}

void sizes()
{
    const VkExtent2D full = {1920, 1080};
    const auto is = [&](UpscalerQuality quality, uint32_t width, uint32_t height, uint32_t phases) {
        const VkExtent2D render = upscaler_render_size(full, quality);
        const uint32_t got = upscaler_jitter_phases(render, full);
        if (render.width == width && render.height == height && got == phases) return true;
        std::printf("  %s: %ux%u, %u phases\n", upscaler_quality_name(quality), render.width, render.height, got);
        return false;
    };
    // Sizes and phase counts of the guide's table (3.7.1.1).
    CHECK(is(UpscalerQuality::Dlaa, 1920, 1080, 8));
    CHECK(is(UpscalerQuality::Quality, 1280, 720, 18));
    CHECK(is(UpscalerQuality::Balanced, 1114, 626, 24));
    CHECK(is(UpscalerQuality::Performance, 960, 540, 32));
    CHECK(is(UpscalerQuality::UltraPerformance, 640, 360, 72));
    CHECK(upscaler_render_size({1, 1}, UpscalerQuality::UltraPerformance).width == 1);   // never nothing
    CHECK(upscaler_mip_bias({960, 540}, full) == -2.0f);   // the guide's example
    CHECK(upscaler_mip_bias(full, full) == -1.0f);
}

// The guide's definitions, applied to a real camera of ours.
void signs()
{
    const glm::vec2 size = {640, 360};
    const glm::mat4 proj = camera_projection(60.0f, size.x / size.y);
    const glm::vec3 point = {0.4f, 0.9f, -6.0f};
    CameraPose before, now;
    now.position = before.position + glm::vec3(0.3f, -0.2f, 0.1f);   // to the right, down
    const glm::vec2 was = pixel_of(proj * camera_view(before), point, size);
    const glm::vec2 is = pixel_of(proj * camera_view(now), point, size);
    CHECK(is.x < was.x - 5.0f && is.y < was.y - 5.0f);   // so the picture moves left and up

    // "when the motion vector for the pixel is added to the pixel's current
    // location, the result is the location the pixel occupied in the
    // previous frame"
    const DlssOffsets offsets = dlss_offsets({0.25f, -0.375f});
    const glm::vec2 our_motion = was - is;
    CHECK(near_to(is + our_motion * offsets.motion_scale, was));

    // Donut, View.cpp: ndc.x += 2 * o.x / width, ndc.y += -2 * o.y / height
    // with y up, which in Vulkan's y down is + as well. That offset o, which
    // it hands to DLSS, has to move our picture exactly as our jitter does.
    glm::mat4 donut(1.0f);
    donut[3][0] = 2.0f * offsets.jitter.x / size.x;
    donut[3][1] = 2.0f * offsets.jitter.y / size.y;
    const glm::vec2 jittered = pixel_of(donut * proj * camera_view(now), point, size);
    CHECK(near_to(jittered, is + glm::vec2(0.25f, -0.375f)));

    // The same in the projection matrix itself: our w is -z, so what is
    // added to the third column has the opposite sign.
    glm::mat4 ours = proj;
    ours[2][0] -= 2.0f * 0.25f / size.x;
    ours[2][1] -= 2.0f * -0.375f / size.y;
    CHECK(near_to(pixel_of(ours * camera_view(now), point, size), jittered, 1e-3f));
}

// The simplest possible temporal upscaler: every sample of every frame is
// carried to where the motion says it is now, and spread over the nearest
// output pixels. `sharpness`: how quickly its weight falls with distance.
pattern::Image accumulate(const std::vector<pattern::Image>& frames, glm::vec2 velocity, glm::vec2 motion_sign,
                          glm::vec2 jitter_sign, float sharpness)
{
    using namespace pattern;
    const int width = frames[0].width, height = frames[0].height;
    const int out_width = width * 2, out_height = height * 2, last = static_cast<int>(frames.size()) - 1;
    Image sum(out_width, out_height);
    std::vector<float> weights(sum.pixels.size(), 0.0f);
    for (int frame = 0; frame <= last; ++frame) {
        const DlssOffsets offsets = dlss_offsets(jitter(frame) * jitter_sign);
        // From one frame to the next, minus the motion vector.
        const glm::vec2 step = -motion(velocity) * motion_sign * offsets.motion_scale;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const glm::vec2 then = glm::vec2(x, y) + 0.5f - offsets.jitter;
                const glm::vec2 p = (then + step * static_cast<float>(last - frame)) * kScale;
                const glm::ivec2 pixel = glm::ivec2(glm::floor(p));
                for (int oy = pixel.y - 1; oy <= pixel.y + 1; ++oy) {
                    for (int ox = pixel.x - 1; ox <= pixel.x + 1; ++ox) {
                        if (ox < 0 || oy < 0 || ox >= out_width || oy >= out_height) continue;
                        const glm::vec2 d = glm::vec2(ox, oy) + 0.5f - p;
                        const float w = std::exp(-glm::dot(d, d) * sharpness);
                        sum.at(ox, oy) += frames[frame].at(x, y) * w;
                        weights[static_cast<size_t>(oy) * out_width + ox] += w;
                    }
                }
            }
        }
    }
    for (size_t i = 0; i < weights.size(); ++i) sum.pixels[i] /= std::max(weights[i], 1e-6f);
    return sum;
}

// The moving picture test_dlss uses, checked here: with the signs as
// derived it comes together, with any of them wrong it does not. Otherwise a
// failure there could be the test's.
void moving_picture()
{
    using namespace pattern;
    constexpr int kWidth = 160, kHeight = 112, kBorder = 48;
    const glm::vec2 velocity = {5.0f, -3.0f};
    std::vector<Image> frames;
    for (int i = 0; i < kFrames; ++i) frames.push_back(render(kWidth, kHeight, i, velocity, jitter(i)));
    const Image want = truth(kWidth * 2, kHeight * 2, kFrames - 1, velocity);
    const double plain =
        error(bilinear(frames.back(), kWidth * 2, kHeight * 2, jitter(kFrames - 1)), want, kBorder);
    const auto score = [&](glm::vec2 motion_sign, glm::vec2 jitter_sign) {
        return error(accumulate(frames, velocity, motion_sign, jitter_sign, 3.0f), want, kBorder);
    };
    const double right = score({1, 1}, {1, 1});
    const double motion_x = score({-1, 1}, {1, 1}), motion_y = score({1, -1}, {1, 1}), motion_xy = score({-1, -1}, {1, 1});
    const double jitter_x = score({1, 1}, {-1, 1}), jitter_y = score({1, 1}, {1, -1}), jitter_xy = score({1, 1}, {-1, -1});
    std::printf("error: bilinear %.4f, accumulated %.4f; motion x %.4f y %.4f both %.4f; jitter x %.4f y %.4f both %.4f\n",
                plain, right, motion_x, motion_y, motion_xy, jitter_x, jitter_y, jitter_xy);
    // Eight frames are two samples per output pixel: better than one frame,
    // not yet good.
    CHECK(right < 0.75 * plain);
    for (double wrong : {motion_x, motion_y, motion_xy, jitter_x, jitter_y, jitter_xy}) CHECK(wrong > 1.3 * right);

    // And it lies exactly where it should: shifted by a fifth of an output
    // pixel in any direction, the true picture fits less well.
    const Image sharp = accumulate(frames, velocity, {1, 1}, {1, 1}, 3.0f);
    for (glm::vec2 shift : {glm::vec2(0.2f, 0), glm::vec2(-0.2f, 0), glm::vec2(0, 0.2f), glm::vec2(0, -0.2f)}) {
        // truth() moves its picture by frame * velocity.
        const glm::vec2 moved = static_cast<float>(kFrames - 1) * velocity + shift;
        const double off = error(sharp, truth(kWidth * 2, kHeight * 2, 1, moved), kBorder);
        std::printf("error: true picture shifted by (%.1f, %.1f) %.4f\n", shift.x, shift.y, off);
        CHECK(off > right);
    }
}

}   // namespace

int main()
{
    sizes();
    signs();
    moving_picture();
    if (g_failures == 0) std::printf("all upscaler tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
