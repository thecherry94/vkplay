// A moving picture that is known at every point, for testing upscalers:
// what a renderer would draw of it at low resolution with jitter, and what
// the perfect full-size picture is. No GPU.
//
// All positions are in output pixels, x right, y down, pixel centres at .5.
// kScale output pixels are one render pixel per axis.
#pragma once

#include <glm/glm.hpp>

#include <cmath>
#include <cstdint>
#include <vector>

namespace pattern {

constexpr float kScale = 2.0f;
constexpr int kFrames = 8;

inline uint32_t hash(int32_t x, int32_t y, uint32_t salt)
{
    uint32_t h = static_cast<uint32_t>(x) * 0x9E3779B1u ^ static_cast<uint32_t>(y) * 0x85EBCA77u ^ salt * 0xC2B2AE3Du;
    h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
    h = (h ^ (h >> 12)) * 0x297A2D39u;
    return h ^ (h >> 15);
}

inline float random(int32_t x, int32_t y, uint32_t salt)
{
    return static_cast<float>(hash(x, y, salt) >> 8) / 16777216.0f;
}

// Tiles with hard edges, each with stripes in a direction of its own: 5 to 8
// output pixels apart, so 2.5 to 4 render pixels. One small frame can only
// just hint at them; several with different jitter can show them.
inline glm::vec3 content(glm::vec2 p)
{
    const int32_t x = static_cast<int32_t>(std::floor(p.x / 32.0f)), y = static_cast<int32_t>(std::floor(p.y / 32.0f));
    const float angle = random(x, y, 1) * 3.14159265f, period = 5.0f + 3.0f * random(x, y, 2);
    const float along = (p.x * std::cos(angle) + p.y * std::sin(angle)) / period + random(x, y, 3);
    const float distance = (std::abs(along - std::floor(along) - 0.5f) - 0.25f) * period;   // to the stripe's edge
    const float t = glm::smoothstep(-0.4f, 0.4f, distance);
    const glm::vec3 a = {random(x, y, 4), random(x, y, 5), random(x, y, 6)};
    const glm::vec3 b = {random(x, y, 7), random(x, y, 8), random(x, y, 9)};
    return glm::mix(0.05f + 0.4f * a, 0.5f + 0.45f * b, t);
}

// Halton sequence, bases 2 and 3, centred: -0.5..0.5 render pixels.
inline float halton(uint32_t index, uint32_t base)
{
    float f = 1.0f, r = 0.0f;
    for (; index > 0; index /= base) {
        f /= static_cast<float>(base);
        r += f * static_cast<float>(index % base);
    }
    return r;
}
inline glm::vec2 jitter(int frame)
{
    const uint32_t i = static_cast<uint32_t>(frame) + 1;
    return {halton(i, 2) - 0.5f, halton(i, 3) - 0.5f};
}

struct Image {
    int width = 0, height = 0;
    std::vector<glm::vec3> pixels;
    Image(int w, int h) : width(w), height(h), pixels(static_cast<size_t>(w) * h) {}
    glm::vec3& at(int x, int y) { return pixels[static_cast<size_t>(y) * width + x]; }
    const glm::vec3& at(int x, int y) const { return pixels[static_cast<size_t>(y) * width + x]; }
};

// The renderer: one sample in the middle of each pixel. The content has
// moved by frame * velocity (output pixels), the whole picture by the jitter
// (render pixels) on top.
inline Image render(int width, int height, int frame, glm::vec2 velocity, glm::vec2 jitter)
{
    Image image(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const glm::vec2 centre = glm::vec2(x, y) + 0.5f;
            image.at(x, y) = content((centre - jitter) * kScale - static_cast<float>(frame) * velocity);
        }
    }
    return image;
}

// The motion a renderer reports for it, in our convention: previous minus
// current position, render pixels, y down, no jitter.
inline glm::vec2 motion(glm::vec2 velocity)
{
    return -velocity / kScale;
}

// The same in light that was sampled with one random ray per pixel: right on
// average (the mean of -log(1 - u) is 1), and in a single frame off by about
// as much as the light itself. Other random numbers in every frame.
inline Image noisy(Image image, int frame)
{
    for (int y = 0; y < image.height; ++y) {
        for (int x = 0; x < image.width; ++x) {
            image.at(x, y) *= -std::log(1.0f - random(x, y, 1000u + static_cast<uint32_t>(frame)));
        }
    }
    return image;
}

// How far a camera that looks along -z goes per frame, in metres, for a wall
// at this distance to move by `velocity`. proj: base/camera.h.
inline glm::vec3 camera_step(glm::vec2 velocity, float distance, const glm::mat4& proj, int height)
{
    const float focal = -proj[1][1] * 0.5f * static_cast<float>(height);   // render pixels per (metre / metre)
    const glm::vec2 v = velocity / kScale * distance / focal;
    return {-v.x, v.y, 0.0f};   // the other way than the picture, and y up
}

// What is seen in a flat mirror stands as far behind it as it really is in
// front, so it moves more slowly than the mirror, as anything further away.
inline glm::vec2 mirrored_velocity(glm::vec2 velocity, float distance, float mirrored)
{
    return velocity * (distance / (distance + mirrored));
}

// The answer: each output pixel the mean over its area.
inline Image truth(int width, int height, int frame, glm::vec2 velocity)
{
    constexpr int kSamples = 4;
    Image image(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            glm::vec3 sum(0.0f);
            for (int s = 0; s < kSamples * kSamples; ++s) {
                const glm::vec2 inside = (glm::vec2(s % kSamples, s / kSamples) + 0.5f) / static_cast<float>(kSamples);
                sum += content(glm::vec2(x, y) + inside - static_cast<float>(frame) * velocity);
            }
            image.at(x, y) = sum / static_cast<float>(kSamples * kSamples);
        }
    }
    return image;
}

// What any upscaler has to beat: the last frame enlarged, with its jitter undone.
inline Image bilinear(const Image& small, int width, int height, glm::vec2 jitter)
{
    Image image(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const glm::vec2 p = (glm::vec2(x, y) + 0.5f) / kScale + jitter - 0.5f;
            const glm::ivec2 i = glm::ivec2(glm::floor(p));
            const glm::vec2 f = p - glm::vec2(i);
            const auto fetch = [&](int dx, int dy) {
                return small.at(glm::clamp(i.x + dx, 0, small.width - 1), glm::clamp(i.y + dy, 0, small.height - 1));
            };
            image.at(x, y) = glm::mix(glm::mix(fetch(0, 0), fetch(1, 0), f.x), glm::mix(fetch(0, 1), fetch(1, 1), f.x), f.y);
        }
    }
    return image;
}

// Root mean square difference, away from the border, where nothing is known
// of what has just come into view.
inline double error(const Image& a, const Image& b, int border)
{
    double sum = 0.0;
    int64_t count = 0;
    for (int y = border; y < a.height - border; ++y) {
        for (int x = border; x < a.width - border; ++x) {
            const glm::dvec3 d = glm::dvec3(a.at(x, y)) - glm::dvec3(b.at(x, y));
            sum += glm::dot(d, d);
            count += 3;
        }
    }
    return count ? std::sqrt(sum / static_cast<double>(count)) : 0.0;
}

}   // namespace pattern
