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

// Gran Turismo 7 for a normal screen, step by step as its authors wrote it down (gt7_tone_mapping.cpp, MIT License, Copyright (c) 2025
// Polyphony Digital Inc.; the whole licence is in gt7_tone.slang).
inline glm::dvec3 gran_turismo(const glm::dvec3& ours)
{
    const double white = 2.5, middle = 0.538, straight_to = 0.444, toe_power = 1.28;
    const auto rows = [](glm::dvec3 a, glm::dvec3 b, glm::dvec3 c) { return glm::transpose(glm::dmat3(a, b, c)); };
    const glm::dmat3 to_wide = rows({0.627404, 0.329283, 0.043313}, {0.069097, 0.919540, 0.011362}, {0.016391, 0.088013, 0.895595});
    const glm::dmat3 to_cones = rows({1688 / 4096.0, 2146 / 4096.0, 262 / 4096.0}, {683 / 4096.0, 2951 / 4096.0, 462 / 4096.0}, {99 / 4096.0, 309 / 4096.0, 3688 / 4096.0});
    const auto to_steps = [](double light) {
        const double ym = std::pow(light * 100 / 10000, 0.1593017578125);
        return std::pow((0.8359375 + 18.8515625 * ym) / (1 + 18.6875 * ym), 78.84375);
    };
    const auto from_steps = [](double n) {
        const double np = std::pow(std::clamp(n, 0.0, 1.0), 1 / 78.84375);
        return std::pow(std::max(np - 0.8359375, 0.0) / (18.8515625 - 18.6875 * np), 1 / 0.1593017578125) * 10000 / 100;
    };
    const auto ictcp = [&](const glm::dvec3& rgb) {
        const glm::dvec3 lms = to_cones * rgb, s = {to_steps(lms.x), to_steps(lms.y), to_steps(lms.z)};
        return glm::dvec3((s.x + s.y) / 2, (6610 * s.x - 13613 * s.y + 7003 * s.z) / 4096, (17933 * s.x - 17390 * s.y - 543 * s.z) / 4096);
    };
    const auto smooth = [](double x, double from, double to) {
        const double t = std::clamp((x - from) / (to - from), 0.0, 1.0);
        return t * t * (3 - 2 * t);
    };
    const auto curve = [&](double x) {
        const double k = (straight_to - 1) / (0.25 - 1);
        if (x >= straight_to * white) return white * straight_to + white * k - white * k * std::exp(straight_to / k) * std::exp(-x / (k * white));
        const double weight = smooth(x, 0, middle);
        return (1 - weight) * middle * std::pow(x / middle, toe_power) + weight * x;
    };
    const glm::dvec3 rgb = glm::max(to_wide * (glm::min(ours, glm::dvec3(1000)) * white), glm::dvec3(0));
    const glm::dvec3 skewed = {curve(rgb.r), curve(rgb.g), curve(rgb.b)}, seen = ictcp(rgb);
    const double fade = 1 - smooth(seen.x / ictcp(glm::dvec3(white)).x, 0.98, 1.16), i = ictcp(skewed).x, t = seen.y * fade, p = seen.z * fade;
    const double l = from_steps(i + 0.00860904 * t + 0.11103 * p), m = from_steps(i - 0.00860904 * t - 0.11103 * p), s = from_steps(i + 0.560031 * t - 0.320627 * p);
    const glm::dvec3 scaled = glm::max(glm::dvec3(3.43661 * l - 2.50645 * m + 0.0698454 * s, -0.79133 * l + 1.9836 * m - 0.192271 * s, -0.0259499 * l - 0.0989137 * m + 1.12486 * s), glm::dvec3(0));
    return glm::inverse(to_wide) * glm::min(0.4 * skewed + 0.6 * scaled, glm::dvec3(white)) / white;
}

// Which one --set tonemapper=N takes.
inline glm::dvec3 tone_curve(int mapper, const glm::dvec3& c) { return mapper == 0 ? neutral(c) : mapper == 1 ? aces(c) : mapper == 3 ? warm(c) : mapper == 4 ? gran_turismo(c) : c; }

inline int encode(double linear)
{
    const double c = std::clamp(linear, 0.0, 1.0);
    const double s = c <= 0.0031308 ? c * 12.92 : 1.055 * std::pow(c, 1 / 2.4) - 0.055;
    return static_cast<int>(std::lround(s * 255));
}
