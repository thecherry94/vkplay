// shaders/environment.slang in C++, line by line, for the tests: the CPU test
// proves this version right, the GPU test proves the shader equal to it.
// Reads outside a table are counted instead of done.
#pragma once

#include "base/environment.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace mirror {

using glm::uint;
using glm::vec2;
using glm::vec3;
using glm::vec4;

inline size_t g_outside = 0;

template <typename T>
T fetch(const std::vector<T>& table, size_t i)
{
    if (i < table.size()) return table[i];
    ++g_outside;
    return T(0.0f);
}

constexpr float PI = 3.14159265358979f;
constexpr float BELOW_ONE = 0.99999994f;

// A float as a whole number. On the GPU the result is unspecified where C++
// has undefined behaviour; the worst value is assumed here.
inline uint to_uint(float x) { return x >= 0 && x < 4294967296.0f ? static_cast<uint>(x) : 0xffffffffu; }

inline float unit(float x)
{
    const uint bits = std::bit_cast<uint>(x);
    if (bits < 0x3f800000) return x;
    return bits <= 0x7f800000 ? BELOW_ONE : 0;
}

inline vec2 image_position(vec3 d)
{
    const float around = std::sqrt(d.x * d.x + d.z * d.z);
    const float bearing = around > 0 ? std::atan2(d.x, -d.z) : 0;
    return {unit(0.5f + bearing / (2 * PI)), unit(std::atan2(around, d.y) / PI)};
}

inline vec3 environment_light(const EnvironmentData& e, vec3 direction)
{
    if (e.size.x == 0 || e.size.y == 0) return vec3(0);
    const uint width = e.size.x, height = e.size.y;
    const vec2 at = image_position(direction) * vec2(width, height) - 0.5f;
    const vec2 low = glm::floor(at), part = at - low;
    const uint x0 = low.x < 0 ? width - 1 : std::min(to_uint(low.x), width - 1);
    const uint x1 = x0 + 1 < width ? x0 + 1 : 0;
    const uint y0 = low.y < 0 ? 0 : std::min(to_uint(low.y), height - 1);
    const uint y1 = low.y < 0 ? 0 : std::min(y0 + 1, height - 1);
    const vec3 top = glm::mix(vec3(fetch(e.texels, y0 * width + x0)), vec3(fetch(e.texels, y0 * width + x1)), part.x);
    const vec3 bottom = glm::mix(vec3(fetch(e.texels, y1 * width + x0)), vec3(fetch(e.texels, y1 * width + x1)), part.x);
    return glm::mix(top, bottom, part.y);
}

inline uint alias_choose(const std::vector<vec2>& table, uint first, uint count, float& u)
{
    const float scaled = unit(u) * static_cast<float>(count);
    const uint slot = std::min(to_uint(scaled), count - 1);
    const float part = std::min(scaled - static_cast<float>(slot), BELOW_ONE);
    const vec2 entry = fetch(table, first + slot);
    if (part < entry.x) {
        u = part / entry.x;
        return slot;
    }
    u = (part - entry.x) / (1 - entry.x);
    return std::min(to_uint(entry.y), count - 1);
}

struct EnvironmentSample {
    vec3 direction = {0, 1, 0};
    vec3 light = {};
    float pdf = 0;
};

inline uint first_chance(const EnvironmentData& e) { return e.size.z == e.size.x ? 0 : e.size.x * e.size.y; }

inline EnvironmentSample environment_sample(const EnvironmentData& e, vec2 u)
{
    EnvironmentSample s;
    if (e.size.x == 0 || e.size.y == 0) return s;
    const uint width = e.size.z, height = e.size.w;
    const uint row = alias_choose(e.rows, 0, height, u.y);
    const uint column = alias_choose(e.columns, row * width, width, u.x);
    const vec2 half_angle = glm::mix(fetch(e.rows, height + row), fetch(e.rows, height + row + 1), unit(u.y));
    const float around = 2 * std::sqrt(half_angle.x * half_angle.y);
    const float bearing = 2 * PI * ((static_cast<float>(column) + unit(u.x)) / static_cast<float>(width) - 0.5f);
    s.direction = vec3(around * std::sin(bearing), half_angle.y - half_angle.x, -around * std::cos(bearing));
    s.light = environment_light(e, s.direction);
    s.pdf = fetch(e.texels, first_chance(e) + row * width + column).w;
    return s;
}

inline float environment_pdf(const EnvironmentData& e, vec3 direction)
{
    if (e.size.x == 0 || e.size.y == 0) return 0;
    const vec2 at = image_position(direction) * vec2(e.size.z, e.size.w);
    const uint x = std::min(to_uint(at.x), e.size.z - 1), y = std::min(to_uint(at.y), e.size.w - 1);
    return fetch(e.texels, first_chance(e) + y * e.size.z + x).w;
}

}   // namespace mirror
