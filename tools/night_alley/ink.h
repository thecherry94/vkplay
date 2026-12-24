// Writing and drawing in pictures, for the programs that paint our signs: strokes, downloaded photographs, and
// many threads for one picture.
#pragma once

#include "../paint.h"
#include "alley.h"

#include "base/image_io.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>
#include <thread>
#include <vector>

namespace alley {

using glm::vec2, glm::vec3, glm::vec4;
namespace fs = std::filesystem;
using Strokes = std::vector<std::vector<vec2>>;

inline float to_segment(vec2 p, vec2 a, vec2 b)
{
    const vec2 d = b - a;
    return glm::length(p - a - d * saturate(glm::dot(p - a, d) / std::max(glm::dot(d, d), 1e-9f)));
}
// 1 on the strokes, 0 beside them. p in the strokes' square, x right, y up.
inline float ink(const Strokes& strokes, vec2 p, float width, float soft = 0.015f)
{
    if (std::max(std::abs(p.x), std::abs(p.y)) > 0.62f) return 0;
    float nearest = 1e9f;
    for (const auto& s : strokes) {
        for (size_t i = 0; i + 1 < s.size(); ++i) nearest = std::min(nearest, to_segment(p, s[i], s[i + 1]));
    }
    return 1 - ramp(width * 0.5f - soft, width * 0.5f + soft, nearest);
}
// Brushed letters: the ink thins out here and there.
inline float brushed(const Strokes& strokes, vec2 p, float width, uint32_t seed)
{
    const float uneven = 0.02f * noise2(p * 9.0f, 0, 0, seed);
    return ink(strokes, p + vec2(uneven, -uneven), width * (1 + 0.35f * noise2(p * 3.0f, 0, 0, seed + 1)));
}

// Splits the rows of a picture among a few threads.
inline void rows(int count, const std::function<void(int)>& work)
{
    constexpr int n = 6;
    std::vector<std::thread> threads;
    for (int t = 0; t < n; ++t) {
        threads.emplace_back([&, t] {
            for (int y = t; y < count; y += n) work(y);
        });
    }
    for (std::thread& t : threads) t.join();
}

// A downloaded picture as light, repeated in both directions.
struct Photo {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
    bool read(const fs::path& from)
    {
        uint32_t width = 0, height = 0;
        if (!read_image(from, width, height, rgba)) return false;
        w = static_cast<int>(width), h = static_cast<int>(height);
        return true;
    }
    vec4 texel(int x, int y) const
    {
        const uint8_t* p = &rgba[(static_cast<size_t>((y % h + h) % h) * w + (x % w + w) % w) * 4];
        return vec4(p[0], p[1], p[2], p[3]) / 255.0f;
    }
    vec4 at(vec2 uv) const   // stored values, interpolated
    {
        const vec2 p = uv * vec2(w, h) - 0.5f, low = glm::floor(p), f = p - low;
        const int x = static_cast<int>(low.x), y = static_cast<int>(low.y);
        return glm::mix(glm::mix(texel(x, y), texel(x + 1, y), f.x), glm::mix(texel(x, y + 1), texel(x + 1, y + 1), f.x), f.y);
    }
};

}   // namespace alley
