// For realtime_on_cpu --late: is light that has changed in the picture yet?
#pragma once

#include "base/tests/cpu_shader.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstdio>
#include <vector>

inline float brightness(glm::vec4 c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; }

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
    // Returns the share of all changes together that is missing.
    double judge(const std::vector<glm::dvec3>& shown, const std::vector<glm::dvec3>& now, const CpuImage& depth_now, const CpuImage& mirrors, VkExtent2D e) const
    {
        const std::vector<double> is = means(now, e);
        double change = 0, missing = 0;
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
            change += kind * (right - before);
            missing += kind * (right - seen);
            if (count > 0) {
                std::printf("light %s: %d pixels, changed by %+.1f %% in 15 frames, %.0f %% of that is missing\n", kind > 0 ? "comes" : "goes", count,
                            100 * (right / before - 1), 100 * (right - seen) / (right - before));
            }
        }
        return change > 0 ? missing / change : 1;
    }
};
