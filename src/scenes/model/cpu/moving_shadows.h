// Not finished, and only in realtime_on_cpu: shadows of moving things remembered
// apart from all other light, and what a perfect detector of changed light would
// bring. Why, what came out and what is missing for the renderer:
// docs/superpowers/research/changed-light.md
#pragma once

#include "base/tests/denoiser_on_cpu.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

inline float brightness(glm::vec4 c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; }

// The surfaces that a picture shows.
struct SeenSurfaces {
    VkExtent2D extent = {};
    std::vector<glm::vec3> points, normals;     // points: relative to the camera; 0: there is none
    float pixel = 0;                            // how large one is at a distance of 1
    bool any(size_t i) const { return points[i] != glm::vec3(0); }

    SeenSurfaces(const CpuGBuffer& g, const ViewRays& view, VkExtent2D e) : extent(e), points(g.depth.pixels.size()), normals(points.size()), pixel(2 * glm::length(glm::vec3(view.down)) / float(e.height))
    {
        for (size_t i = 0; i < points.size(); ++i) {
            const float depth = g.depth.pixels[i].r;
            if (depth <= 0) continue;
            const glm::vec2 at = (glm::vec2(i % e.width, i / e.width) + 0.5f) * 2.0f / glm::vec2(e.width, e.height) - 1.0f;
            points[i] = (glm::vec3(view.forward) + at.x * glm::vec3(view.right) + at.y * glm::vec3(view.down)) * (0.1f / depth);
            const glm::vec2 f = glm::vec2(g.geometric_normal.pixels[i]);        // oct_decode
            glm::vec3 n(f.x, f.y, 1 - std::abs(f.x) - std::abs(f.y));
            const float t = std::max(-n.z, 0.0f);
            n.x += n.x >= 0 ? -t : t, n.y += n.y >= 0 ? -t : t;
            normals[i] = glm::normalize(n);
        }
    }
    float alike(size_t i, size_t at) const      // the same plane, facing the same way
    {
        const float off = std::abs(glm::dot(normals[i], points[at] - points[i])) / (0.01f * glm::length(points[i]));
        return std::exp(-off - 20 * (1 - glm::clamp(glm::dot(normals[i], normals[at]), 0.0f, 1.0f)));
    }
};

// Averages with like neighbours, `passes` times with twice the distance each
// time, as cs_filter does, but without asking how different the light is.
inline void average_once(std::vector<glm::vec3>& light, const SeenSurfaces& s, int pass)
{
    const int w = int(s.extent.width), h = int(s.extent.height);
    std::vector<glm::vec3> next = light;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            if (!s.any(i)) continue;
            glm::vec3 sum(0);
            float total = 0;
            for (int k = 0; k < 9; ++k) {
                const int px = x + (k % 3 - 1) * (1 << pass), py = y + (k / 3 - 1) * (1 << pass);
                if (px < 0 || py < 0 || px >= w || py >= h) continue;
                const size_t at = size_t(py) * size_t(w) + size_t(px);
                if (!s.any(at)) continue;
                const float weight = s.alike(i, at) * float(k == 4 ? 4 : k % 2 ? 2 : 1);
                sum += weight * light[at];
                total += weight;
            }
            next[i] = sum / total;
        }
    }
    light = std::move(next);
}
inline void average_widely(std::vector<glm::vec3>& light, const SeenSurfaces& s, int passes)
{
    for (int pass = 0; pass < passes; ++pass) average_once(light, s, pass);
}

// The share of the light that moving things take away, pixel by pixel.
class MovingShadows {
public:
    struct Frame {
        const CpuImage *diffuse, *specular;                 // what would arrive without moving things, one path per pixel
        const CpuImage *lost_diffuse, *lost_specular;       // what of it does not; a: how far the shadow has come
        const CpuImage* reach;                              // metres to the thing in the way
        CpuDenoiser::Kept past;                             // the denoiser's means of such light
        const SeenSurfaces* seen;
        bool reset;
    };

    // limit: how many times brighter than usual here a path may be and still count
    // in full; 0: no limit. One makes it calmer, but the share too small where
    // moving things stand in front of a bright lamp.
    // softness: a shadow is averaged over so many metres for each metre between it and
    // the thing that casts it, but no wider than `passes` do; 0: always as wide as that.
    std::vector<glm::vec3> share(const Frame& f, float frames, int passes, float limit, float softness)
    {
        const size_t count = f.diffuse->pixels.size();
        std::vector<glm::vec3> gone(count, glm::vec3(0)), all(gone), way(gone), reach(gone);
        for (size_t i = 0; i < count; ++i) {
            for (int part = 0; part < 2; ++part) {
                const glm::vec4 lost = (part ? f.lost_specular : f.lost_diffuse)->pixels[i], would = (part ? f.specular : f.diffuse)->pixels[i];
                const float usual = part ? f.past.quick->pixels[i].w : f.past.spread->pixels[i].w, now = brightness(would);
                const float weight = limit > 0 && now > 0 ? std::min(1.0f, limit * std::max(usual, 1e-4f) / now) : 1;
                gone[i] += weight * glm::vec3(lost);
                all[i] += weight * glm::vec3(would);
            }
            const glm::vec2 come(f.lost_diffuse->pixels[i].a, f.lost_specular->pixels[i].a);
            const float weight = come != glm::vec2(0) ? brightness(glm::vec4(gone[i], 0)) : 0;
            way[i] = {weight * come, weight};
            reach[i] = {weight * f.reach->pixels[i].r, weight, 0};
        }
        average_widely(way, *f.seen, passes + 1);
        since_ = f.reset ? 0 : since_ + 1;
        if (softness > 0) {
            average_widely(reach, *f.seen, 3);
            if (reach_.size() != count || since_ == 0) reach_ = reach;
            for (size_t i = 0; i < count; ++i) reach_[i] = glm::mix(reach_[i], reach[i], 1 / std::min(float(since_) + 1, frames));
            // After k passes a bright dot has spread to sqrt(4^k / 6) pixels. Each pixel takes the
            // pictures after the two numbers of passes that enclose what it wants.
            std::vector<glm::vec3> gone_so_far = gone, all_so_far = all, gone_chosen(count, glm::vec3(0)), all_chosen(gone_chosen);
            for (int k = 0; k <= passes; ++k) {
                for (size_t i = 0; i < count; ++i) {
                    if (!f.seen->any(i)) continue;
                    float wanted = float(passes);
                    if (reach_[i].y > 0) {
                        const float pixels = softness * reach_[i].x / reach_[i].y / (f.seen->pixel * glm::length(f.seen->points[i]));
                        wanted = glm::clamp(0.5f * std::log2(std::max(6 * pixels * pixels, 1.0f)), std::min(2.0f, float(passes)), float(passes));
                    }
                    const float part = std::max(1 - std::abs(wanted - float(k)), 0.0f);
                    gone_chosen[i] += part * gone_so_far[i];
                    all_chosen[i] += part * all_so_far[i];
                }
                if (k == passes) break;
                average_once(gone_so_far, *f.seen, k);
                average_once(all_so_far, *f.seen, k);
            }
            gone = gone_chosen, all = all_chosen;
        } else {
            average_widely(gone, *f.seen, passes);
            average_widely(all, *f.seen, passes);
        }

        if (gone_.size() != count) gone_ = gone, all_ = all;
        std::vector<glm::vec3> old[2] = {gone_, all_}, share(count);
        const int w = int(f.seen->extent.width), h = int(f.seen->extent.height);
        for (size_t i = 0; i < count; ++i) {
            glm::vec3 before[2] = {gone[i], all[i]};
            if (since_ > 0 && f.seen->any(i)) {
                // The memory goes with the shadow and not with the ground. (The camera stands still here.)
                const glm::vec2 come = way[i].z > 0 ? glm::vec2(way[i]) / way[i].z : glm::vec2(0);
                const float x = std::clamp(float(int(i) % w) + come.x, 0.0f, float(w - 1)), y = std::clamp(float(int(i) / w) + come.y, 0.0f, float(h - 1));
                const int x0 = int(x), y0 = int(y);
                glm::vec3 sum[2] = {glm::vec3(0), glm::vec3(0)};
                float total = 0;
                for (int c = 0; c < 4; ++c) {
                    const size_t at = size_t(std::min(y0 + (c >> 1), h - 1)) * size_t(w) + size_t(std::min(x0 + (c & 1), w - 1));
                    if (!f.seen->any(at) || f.seen->alike(i, at) < 0.02f) continue;
                    const float part = ((c & 1) ? x - float(x0) : 1 - x + float(x0)) * ((c >> 1) ? y - float(y0) : 1 - y + float(y0));
                    for (int k = 0; k < 2; ++k) sum[k] += part * old[k][at];
                    total += part;
                }
                for (int k = 0; k < 2; ++k) before[k] = total > 0.05f ? sum[k] / total : old[k][i];     // its place is hidden: what was here
            }
            const float part = 1 / std::min(float(since_) + 1, frames);
            gone_[i] = glm::mix(before[0], gone[i], part);
            all_[i] = glm::mix(before[1], all[i], part);
            share[i] = glm::clamp(gone_[i] / glm::max(all_[i], 1e-6f), 0.0f, 1.0f);
        }
        return share;
    }

private:
    std::vector<glm::vec3> gone_, all_, reach_;
    uint32_t since_ = 0;
};

// The same from many paths of one frame: as good as it can be.
inline std::vector<glm::vec3> known_share(const CpuImage& arrived, const CpuImage& lost, const SeenSurfaces& seen)
{
    std::vector<glm::vec3> gone, all;
    for (size_t i = 0; i < lost.pixels.size(); ++i) {
        gone.push_back(glm::vec3(lost.pixels[i]));
        all.push_back(glm::vec3(lost.pixels[i]) + glm::vec3(arrived.pixels[i]));
    }
    average_widely(gone, seen, 1);
    average_widely(all, seen, 1);
    for (size_t i = 0; i < gone.size(); ++i) gone[i] = glm::clamp(gone[i] / glm::max(all[i], 1e-6f), 0.0f, 1.0f);
    return gone;
}

// A perfect detector of changes, to find out what one could bring: pictures of
// two frames with many paths and the same random numbers differ by change alone.
enum class Detector : uint32_t {
    None,
    Cut,        // the memory is as short as the change is large, as in A-SVGF (Schied et al. 2018)
    CutMore,    // so short that it lags by 3 per cent
    Carry,      // the memory stays, and is multiplied by the change
    Share,      // the share that moving things take away is known
};
inline void tell_denoiser(CpuDenoiser::Kept past, Detector detector, const std::vector<glm::vec2>& before, const std::vector<glm::vec2>& now)
{
    for (size_t i = 0; i < now.size(); ++i) {
        for (int part = 0; part < 2; ++part) {
            const float a = before[i][part], b = now[i][part];
            if (a == b) continue;
            glm::vec4& mean = (part ? past.specular : past.diffuse)->pixels[i];       // a: number of frames in it
            const float change = std::abs(b - a) / std::max(std::max(a, b), 1e-6f);
            if (detector == Detector::Cut) mean.a = std::min(mean.a, 1 / change - 1);
            if (detector == Detector::CutMore) mean.a = std::min(mean.a, 0.06f / change);
            if (detector == Detector::Carry && a > 0) {
                const float ratio = std::min(b / a, 8.0f);
                mean = glm::vec4(glm::vec3(mean) * ratio, mean.a);
                past.spread->pixels[i][part] *= ratio * ratio;
                past.quick->pixels[i][part] *= ratio;
                (part ? past.quick : past.spread)->pixels[i].w *= ratio;
            }
        }
    }
}
// Diffuse and specular brightness, means of 3 x 3 pixels at the same distance.
inline std::vector<glm::vec2> brightness_around(const CpuImage& diffuse, const CpuImage& specular, const CpuImage& depth, VkExtent2D e)
{
    std::vector<glm::vec2> out(diffuse.pixels.size(), glm::vec2(0));
    for (size_t i = 0; i < out.size(); ++i) {
        for (int k = 0; k < 9; ++k) {
            const int x = int(i % e.width) + k % 3 - 1, y = int(i / e.width) + k / 3 - 1;
            if (x < 0 || y < 0 || x >= int(e.width) || y >= int(e.height)) continue;
            const size_t at = size_t(y) * e.width + size_t(x);
            if (std::abs(depth.pixels[at].r - depth.pixels[i].r) <= 0.05f * depth.pixels[i].r) out[i] += glm::vec2(brightness(diffuse.pixels[at]), brightness(specular.pixels[at]));
        }
    }
    return out;
}

// How much of a change of light is missing in a picture? Judged where nothing
// has moved, but the light has changed by more than 5 % in 15 frames.
struct LateLight {
    std::vector<double> then;       // the light 15 frames ago, means of 5 x 5 pixels
    std::vector<glm::vec4> depth;   // and what was there

    static std::vector<double> means(const std::vector<glm::dvec3>& light, VkExtent2D e)
    {
        std::vector<double> out(light.size(), 0);
        for (size_t y = 2; y + 2 < e.height; ++y) {
            for (size_t x = 2; x + 2 < e.width; ++x) {
                for (size_t k = 0; k < 25; ++k) out[y * e.width + x] += brightness(glm::vec4(glm::vec3(light[(y + k / 5 - 2) * e.width + x + k % 5 - 2]), 0)) / 25;
            }
        }
        return out;
    }
    // now: the light as it is; mirrors: they show something else, and are left out.
    void judge(const std::vector<glm::dvec3>& shown, const std::vector<glm::dvec3>& now, const CpuImage& depth_now, const CpuImage& mirrors, VkExtent2D e) const
    {
        const std::vector<double> is = means(now, e);
        for (const int kind : {1, -1}) {
            double before = 0, right = 0, seen = 0;
            int count = 0;
            for (size_t y = 2; y + 2 < e.height; ++y) {
                for (size_t x = 2; x + 2 < e.width; ++x) {
                    const size_t i = y * e.width + x;
                    bool judged = mirrors.pixels[i].w <= 0 && (is[i] - then[i]) * kind > 0.05 * std::max(then[i], is[i]);
                    for (size_t k = 0; judged && k < 25; ++k) {
                        const size_t at = (y + k / 5 - 2) * e.width + x + k % 5 - 2;
                        judged = depth[at].r == depth_now.pixels[at].r;
                    }
                    if (!judged) continue;
                    ++count;
                    before += then[i], right += is[i];
                    seen += brightness(glm::vec4(glm::vec3(shown[i]), 0));
                }
            }
            if (count > 0) {
                std::printf("light %s: %d pixels, changed by %+.1f %% in 15 frames, %.0f %% of that is missing\n", kind > 0 ? "comes" : "goes", count,
                            100 * (right / before - 1), 100 * (right - seen) / (right - before));
            }
        }
    }
};
