// Small environments that both environment tests use.
#pragma once

#include "base/environment.h"

#include <cmath>
#include <random>

// Noise over five orders of magnitude, with black rows and texels among it.
inline std::vector<glm::vec3> noisy_light(uint32_t width, uint32_t height)
{
    std::mt19937 random(7);
    const auto next = [&] { return static_cast<float>(random() >> 8) / 16777216.0f; };
    std::vector<glm::vec3> light(static_cast<size_t>(width) * height);
    for (size_t i = 0; i < light.size(); ++i) {
        const float level = std::pow(10.0f, 5 * next() - 2);
        light[i] = glm::vec3(level * next(), level * next(), level * next());
        const size_t row = i / width;
        if ((row >= height / 2 && row < height / 2 + 4) || random() % 8 == 0) light[i] = glm::vec3(0);
    }
    return light;
}

inline std::vector<glm::vec3> single_texel(uint32_t width, uint32_t height, uint32_t x, uint32_t y)
{
    std::vector<glm::vec3> light(static_cast<size_t>(width) * height, glm::vec3(0));
    light[static_cast<size_t>(y) * width + x] = {100000, 50000, 20000};
    return light;
}
