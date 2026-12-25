// The curves of tonemap.slang, written independently of it.
#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>

// Khronos PBR Neutral, from its specification.
inline glm::dvec3 neutral(glm::dvec3 c)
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

// Half of Neutral, half of the same shoulder for each colour by itself.
inline glm::dvec3 warm(const glm::dvec3& c)
{
    const double lowest = std::min({c.r, c.g, c.b}), sheen = lowest < 0.08 ? lowest - 6.25 * lowest * lowest : 0.04;
    glm::dvec3 each;
    for (int k = 0; k < 3; ++k) {
        const double x = c[k] - sheen;
        each[k] = x < 0.76 ? x : 1 - 0.24 * 0.24 / (x - 0.52);
    }
    return 0.5 * (neutral(c) + each);
}

// Narkowicz' fit of the ACES film curve.
inline glm::dvec3 aces(glm::dvec3 x)
{
    return (x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14);
}

inline int encode(double linear)
{
    const double c = std::clamp(linear, 0.0, 1.0);
    const double s = c <= 0.0031308 ? c * 12.92 : 1.055 * std::pow(c, 1 / 2.4) - 0.055;
    return static_cast<int>(std::lround(s * 255));
}
