// The numbers and signs every upscaler depends on. No GPU.
#include "base/camera.h"
#include "base/dlss.h"
#include "base/dlss_rr.h"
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

// An upscaler that takes some sizes and not others.
struct Picky {
    bool refuses_others = false, refuses_all = false;
    VkExtent2D made = {};
    UpscalerQuality mode = UpscalerQuality::Dlaa;
    int asked = 0;
    VkExtent2D render_size(VkExtent2D output, UpscalerQuality quality) { return upscaler_render_size(output, quality); }
    bool resize(VkExtent2D render, VkExtent2D output, UpscalerQuality quality)
    {
        ++asked;
        const VkExtent2D named = upscaler_render_size(output, quality);
        if (refuses_all || (refuses_others && (render.width != named.width || render.height != named.height))) return false;
        made = render, mode = quality;
        return true;
    }
};

// So many lines, whatever the modes offer; and what happens if that is refused.
void lines()
{
    const VkExtent2D full = {2560, 1440};
    const auto same = [](VkExtent2D a, uint32_t width, uint32_t height) { return a.width == width && a.height == height; };
    CHECK(same(upscaler_size_of_lines(full, 540), 960, 540) && same(upscaler_size_of_lines(full, 480), 853, 480) && same(upscaler_size_of_lines({1920, 1080}, 540), 960, 540));
    CHECK(same(upscaler_size_of_lines(full, 1440), 2560, 1440) && same(upscaler_size_of_lines(full, 5000), 2560, 1440) && same(upscaler_size_of_lines({3440, 1440}, 540), 1290, 540));
    CHECK(same(upscaler_size_of_lines({3, 1000}, 1), 1, 1));
    CHECK(upscaler_jitter_phases({960, 540}, full) == 57 && std::abs(upscaler_mip_bias({960, 540}, full) - (std::log2(0.375f) - 1)) < 1e-6f);

    VkExtent2D render = {};
    Picky takes_all;
    CHECK(upscaler_set_up(takes_all, "a test", full, UpscalerQuality::Quality, 0, render) && same(render, 1707, 960) && takes_all.mode == UpscalerQuality::Quality && takes_all.asked == 1);
    CHECK(upscaler_set_up(takes_all, "a test", full, UpscalerQuality::Quality, 540, render) && same(render, 960, 540) && same(takes_all.made, 960, 540) && takes_all.mode == UpscalerQuality::Performance);
    CHECK(upscaler_set_up(takes_all, "a test", full, UpscalerQuality::Quality, 500, render) && same(render, 889, 500) && takes_all.mode == UpscalerQuality::Performance);
    // Never fewer than the smallest mode: 540 lines are a quarter of a 4K screen, a third of it are 720.
    CHECK(upscaler_set_up(takes_all, "a test", {3840, 2160}, UpscalerQuality::Quality, 540, render) && same(render, 1280, 720) && takes_all.mode == UpscalerQuality::UltraPerformance);
    // On a screen of 1080 lines it is what the mode "performance" has always been.
    CHECK(upscaler_set_up(takes_all, "a test", {1920, 1080}, UpscalerQuality::Quality, 540, render) && same(render, 960, 540) && takes_all.mode == UpscalerQuality::Performance);
    CHECK(upscaler_set_up(takes_all, "a test", full, UpscalerQuality::Quality, 1300, render) && same(render, 2311, 1300) && takes_all.mode == UpscalerQuality::Dlaa);
    Picky strict = {.refuses_others = true};
    CHECK(upscaler_set_up(strict, "a test", full, UpscalerQuality::Quality, 540, render) && same(render, 1280, 720) && strict.mode == UpscalerQuality::Performance && strict.asked == 2);
    CHECK(upscaler_set_up(strict, "a test", full, UpscalerQuality::Quality, 720, render) && same(render, 1280, 720));
    Picky none = {.refuses_all = true};
    render = {7, 7};
    CHECK(!upscaler_set_up(none, "a test", full, UpscalerQuality::Quality, 540, render) && same(render, 7, 7));
    CHECK(!upscaler_set_up(none, "a test", full, UpscalerQuality::Quality, 0, render) && same(render, 7, 7));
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

// The same picture in noisy light, as test_dlss_rr uses it: the noise averages
// out, and the signs still tell.
void noisy_picture()
{
    using namespace pattern;
    constexpr int kWidth = 160, kHeight = 112, kBorder = 48, kMany = 32;
    double mean = 0.0, square = 0.0;
    Image white(kWidth, kHeight);
    for (glm::vec3& p : white.pixels) p = glm::vec3(1.0f);
    for (int i = 0; i < kMany; ++i) {
        for (const glm::vec3& p : noisy(white, i).pixels) {
            mean += p.x;
            square += double(p.x) * p.x;
        }
    }
    mean /= double(kMany) * kWidth * kHeight;
    square /= double(kMany) * kWidth * kHeight;
    CHECK(std::abs(mean - 1.0) < 0.01 && std::abs(square - mean * mean - 1.0) < 0.03);

    const glm::vec2 velocity = {5.0f, -3.0f};
    std::vector<Image> frames;
    for (int i = 0; i < kMany; ++i) frames.push_back(noisy(render(kWidth, kHeight, i, velocity, jitter(i)), i));
    const Image want = truth(kWidth * 2, kHeight * 2, kMany - 1, velocity);
    const double plain = error(bilinear(frames.back(), kWidth * 2, kHeight * 2, jitter(kMany - 1)), want, kBorder);
    const auto score = [&](glm::vec2 motion_sign, glm::vec2 jitter_sign) {
        return error(accumulate(frames, velocity, motion_sign, jitter_sign, 3.0f), want, kBorder);
    };
    const double right = score({1, 1}, {1, 1});
    std::printf("noisy, error: bilinear %.4f, accumulated %.4f; wrong:", plain, right);
    CHECK(right < 0.5 * plain);
    for (glm::vec2 sign : {glm::vec2(-1, 1), glm::vec2(1, -1), glm::vec2(-1, -1)}) {
        const double motion = score(sign, {1, 1}), shift = score({1, 1}, sign);
        std::printf(" motion %.4f jitter %.4f", motion, shift);
        CHECK(motion > 1.1 * right && shift > 1.02 * right);
    }
    std::printf("\n");
}

// The matrices for Ray Reconstruction, used as its guide says: row after row,
// the point a row on the left. And the moving camera of test_dlss_rr.
void ray_reconstruction()
{
    const auto left = [](glm::vec4 p, const std::array<float, 16>& m) {
        glm::vec4 out(0.0f);
        for (int column = 0; column < 4; ++column) {
            for (int row = 0; row < 4; ++row) out[column] += p[row] * m[static_cast<size_t>(4 * row + column)];
        }
        return out;
    };
    const glm::vec2 size = {640, 360};
    const glm::mat4 proj = camera_projection(60.0f, size.x / size.y);
    CameraPose pose{.position = {0.3f, -0.2f, 0.1f}, .yaw = 20.0f, .pitch = -10.0f};
    const glm::vec3 point = {0.4f, 0.9f, -6.0f};
    const glm::vec4 clip = left(left(glm::vec4(point, 1.0f), dlss_rr_matrix(camera_view(pose))), dlss_rr_projection(proj));
    const glm::vec2 pixel = (glm::vec2(clip.x, -clip.y) / clip.w * 0.5f + 0.5f) * size;   // y up
    CHECK(near_to(pixel, pixel_of(proj * camera_view(pose), point, size), 1e-3f));
    CHECK(std::abs(clip.z / clip.w - 0.1f / clip.w) < 1e-6f && clip.w > 0.0f);   // depth = near / distance

    // A wall 5 m away that mirrors something 15 m in front of it.
    const glm::vec2 velocity = {16.0f, -12.0f};
    const glm::vec3 step = pattern::camera_step(velocity, 5.0f, proj, 360);
    const auto moved = [&](float depth) {
        const glm::vec3 p = {0.5f, 0.25f, -depth};
        const CameraPose before{.position = {}}, now{.position = step};
        return pixel_of(proj * camera_view(now), p, size) - pixel_of(proj * camera_view(before), p, size);
    };
    CHECK(near_to(moved(5.0f), velocity / pattern::kScale));
    CHECK(near_to(-moved(5.0f), pattern::motion(velocity)));
    CHECK(near_to(moved(20.0f), pattern::mirrored_velocity(velocity, 5.0f, 15.0f) / pattern::kScale));
}

}   // namespace

// ---- Whose mistake -----------------------------------------------------------

void whose_mistake()
{
    // As the layers write it (13:32 on 2026-12-22, driver 1.4.329).
    const char* hazard = "SYNC-HAZARD-WRITE-AFTER-WRITE";
    const std::string theirs = "vkCmdClearColorImage(): WRITE_AFTER_WRITE hazard detected. vkCmdClearColorImage writes to VkImage "
                               "0x1150000000115[nv.ngx.dlssd.resource], which was previously written during an image layout transition";
    CHECK(validation_is_vendors_own("NGX evaluate", hazard, theirs));
    CHECK(!validation_is_vendors_own("", hazard, theirs));                       // while we record
    CHECK(!validation_is_vendors_own("NGX create", hazard, theirs));
    CHECK(!validation_is_vendors_own("NGX evaluate", "VUID-vkCmdClearColorImage-image-00002", theirs));   // no matter of waiting
    CHECK(!validation_is_vendors_own("NGX evaluate", hazard, theirs + " by a write to VkImage 0x42[render light]"));
    CHECK(!validation_is_vendors_own("NGX evaluate", hazard, theirs + " by a write to VkImage 0x42"));    // without a name
    CHECK(!validation_is_vendors_own("NGX evaluate", hazard, theirs + " and VkBuffer 0x43[counters]"));
    CHECK(!validation_is_vendors_own("NGX evaluate", hazard, "vkCmdDispatch(): hazard detected"));         // names nothing

    // Side by side: two dispatches, and both write. As layer 1.4.370 says it.
    const std::string writes = "vkCmdDispatch(): WRITE_AFTER_WRITE hazard detected. Shader stage VK_SHADER_STAGE_COMPUTE_BIT writes to VkImageView 0x33b, "
                               "which was previously written by another vkCmdDispatch command. ";
    CHECK(validation_is_side_by_side(hazard, writes) && !validation_is_side_by_side(hazard, theirs));
    CHECK(!validation_is_side_by_side("SYNC-HAZARD-READ-AFTER-WRITE", writes));
    CHECK(!validation_is_side_by_side(hazard, "vkCmdDispatch(): WRITE_AFTER_WRITE hazard detected. It was previously written by vkCmdClearColorImage"));
}

int main()
{
    whose_mistake();
    sizes();
    lines();
    signs();
    moving_picture();
    noisy_picture();
    ray_reconstruction();
    if (g_failures == 0) std::printf("all upscaler tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
