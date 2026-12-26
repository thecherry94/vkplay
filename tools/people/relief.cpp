#include "relief.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>
#include <numeric>

using glm::vec2, glm::vec3;

namespace {

using Grey = std::vector<float>;

// The mean of what lies up to `reach` pixels away along both axes, three times: nearly the bell curve of Gauss.
Grey soft(Grey f, int side, int reach)
{
    Grey line(static_cast<size_t>(side));
    const float share = 1.0f / static_cast<float>(2 * reach + 1);
    for (int pass = 0; pass < 6; ++pass) {
        const bool down = pass % 2;
        for (int l = 0; l < side; ++l) {
            const auto at = [&](int i) -> float& { i = std::clamp(i, 0, side - 1); return f[static_cast<size_t>(down ? i * side + l : l * side + i)]; };
            double sum = 0;
            for (int i = -reach; i <= reach; ++i) sum += at(i);
            for (int i = 0; i < side; ++i) line[static_cast<size_t>(i)] = static_cast<float>(sum) * share, sum += at(i + reach + 1) - at(i - reach);
            for (int i = 0; i < side; ++i) at(i) = line[static_cast<size_t>(i)];
        }
    }
    return f;
}

// How much the cloth rises from a pixel to the next, to the right and upwards, per metre.
struct Slopes {
    Grey right, up;
};
Slopes slopes_of(const Pattern& p, std::span<const uint8_t> relief)
{
    Slopes s{Grey(p.of_pixel.size(), 0), Grey(p.of_pixel.size(), 0)};
    for (size_t i = 0; i < p.of_pixel.size(); ++i) {
        if (!p.of_pixel[i]) continue;
        const auto axis = [&](size_t k) { return static_cast<float>(relief[4 * i + k]) / 127.5f - 1; };
        const float z = std::max(axis(2), 0.3f);
        s.right[i] = -axis(0) / z, s.up[i] = -axis(1) / z;
    }
    return s;
}

// How many pixels the next one of another piece, or of none, is away. Counted in steps of 1 and 1.4.
Grey from_rim(const Pattern& p)
{
    const int side = static_cast<int>(p.side);
    Grey d(p.of_pixel.size(), 1e6f);
    const auto id = [&](int x, int y) { return static_cast<size_t>(y) * p.side + static_cast<size_t>(x); };
    const auto look = [&](int x, int y, int dx, int dy) {
        const size_t i = id(x, y);
        const int u = x + dx, v = y + dy;
        const bool same = u >= 0 && v >= 0 && u < side && v < side && p.of_pixel[id(u, v)] == p.of_pixel[i];
        d[i] = std::min(d[i], (same ? d[id(u, v)] : 0) + (dx && dy ? 1.414f : 1.0f));
    };
    for (int y = 0; y < side; ++y) for (int x = 0; x < side; ++x) look(x, y, -1, 0), look(x, y, 0, -1), look(x, y, -1, -1), look(x, y, 1, -1);
    for (int y = side - 1; y >= 0; --y) for (int x = side - 1; x >= 0; --x) look(x, y, 1, 0), look(x, y, 0, 1), look(x, y, 1, 1), look(x, y, -1, 1);
    for (size_t i = 0; i < d.size(); ++i) if (!p.of_pixel[i]) d[i] = 0;
    return d;
}

}   // namespace

Pattern pattern_of(std::span<const vec3> places, std::span<const vec2> uvs, std::span<const uint32_t> indices, uint32_t side)
{
    Pattern p{side, 0, std::vector<uint32_t>(places.size()), std::vector<uint16_t>(static_cast<size_t>(side) * side, 0), 0};
    std::vector<uint32_t> top(places.size());
    std::iota(top.begin(), top.end(), 0u);
    const auto find = [&](uint32_t i) { while (top[i] != i) i = top[i] = top[top[i]]; return i; };
    for (size_t t = 0; t + 2 < indices.size(); t += 3) for (const size_t k : {t + 1, t + 2}) top[find(indices[k])] = find(indices[t]);
    std::vector<uint32_t> number(places.size(), ~0u);
    for (const uint32_t i : indices) if (number[find(i)] == ~0u) number[find(i)] = p.pieces++;
    for (uint32_t i = 0; i < places.size(); ++i) p.of_corner[i] = number[find(i)] == ~0u ? 0 : number[find(i)];
    double cloth = 0, picture = 0;
    const float size = static_cast<float>(side);
    for (size_t t = 0; t + 2 < indices.size(); t += 3) {
        const uint32_t i = indices[t], j = indices[t + 1], k = indices[t + 2];
        const vec2 a = uvs[i] * size, u = uvs[j] * size - a, v = uvs[k] * size - a;
        const float whole = u.x * v.y - u.y * v.x;
        cloth += glm::length(glm::cross(places[j] - places[i], places[k] - places[i])), picture += std::abs(whole);
        if (std::abs(whole) < 1e-6f || !std::isfinite(whole)) continue;
        const vec2 low = glm::clamp(glm::min(a, glm::min(a + u, a + v)), vec2(0), vec2(size - 1)), high = glm::clamp(glm::max(a, glm::max(a + u, a + v)), vec2(0), vec2(size - 1));
        for (int y = static_cast<int>(low.y); y <= static_cast<int>(high.y); ++y) {
            for (int x = static_cast<int>(low.x); x <= static_cast<int>(high.x); ++x) {
                const vec2 d = vec2(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f) - a;
                const float s = (d.x * v.y - d.y * v.x) / whole, r = (u.x * d.y - u.y * d.x) / whole;
                if (s >= 0 && r >= 0 && s + r <= 1) p.of_pixel[static_cast<size_t>(y) * side + static_cast<size_t>(x)] = static_cast<uint16_t>(p.of_corner[i] + 1);
            }
        }
    }
    p.metre = picture > 0 ? static_cast<float>(std::sqrt(cloth / picture)) : 0;
    return p;
}

// book-begin: upright
// Walk a step to the right and a step up on a hill, or first up and then to the right: you are at the same height. So the slope to the right changes upwards as
// much as the slope upwards changes to the right. If the picture has up and down exchanged, one of the two has the wrong sign, everywhere.
std::vector<float> upright(const Pattern& p, std::span<const uint8_t> relief)
{
    constexpr int kFold = 3;                 // pixels: nothing finer than a fold counts
    constexpr float kRim = 8;
    constexpr size_t kEnough = 1500;         // pixels, half a hand
    const Slopes raw = slopes_of(p, relief);
    const Grey right = soft(raw.right, static_cast<int>(p.side), kFold), up = soft(raw.up, static_cast<int>(p.side), kFold), rim = from_rim(p);
    struct Sums {
        double both = 0, one = 0, other = 0;
        size_t pixels = 0;
    };
    std::vector<Sums> sums(p.pieces);
    for (size_t y = 1; y + 1 < p.side; ++y) {
        for (size_t x = 1; x + 1 < p.side; ++x) {
            const size_t i = y * p.side + x;
            if (!p.of_pixel[i] || rim[i] < kRim) continue;
            const double a = right[i - p.side] - right[i + p.side], b = up[i + 1] - up[i - 1];     // the first row of a picture is its top
            Sums& s = sums[p.of_pixel[i] - 1u];
            s.both += a * b, s.one += a * a, s.other += b * b, ++s.pixels;
        }
    }
    std::vector<float> out;
    for (const Sums& s : sums) out.push_back(s.pixels < kEnough || s.one * s.other <= 0 ? 0.0f : static_cast<float>(s.both / std::sqrt(s.one * s.other)));
    return out;
}
// book-end: upright

void put_upright(const Pattern& p, const std::vector<float>& how_upright, std::vector<uint8_t>& relief)
{
    // What is wide is what is left when the fine things are taken away. One mean takes away much of the narrow folds as well; so whatever was lost goes through
    // the same sieve again, three times.
    constexpr int kFold = 3;
    const int side = static_cast<int>(p.side);
    Grey left(p.of_pixel.size(), 0), green = left, cloth = left;
    for (size_t i = 0; i < left.size(); ++i) if (p.of_pixel[i]) left[i] = static_cast<float>(relief[4 * i + 1]) / 127.5f - 1, cloth[i] = 1;
    cloth = soft(std::move(cloth), side, kFold);
    for (int time = 0; time < 4; ++time) {
        const Grey wide = soft(left, side, kFold);
        for (size_t i = 0; i < left.size(); ++i) if (p.of_pixel[i]) green[i] += wide[i] / std::max(cloth[i], 1e-3f), left[i] -= wide[i] / std::max(cloth[i], 1e-3f);
    }
    for (size_t i = 0; i < green.size(); ++i) {
        if (!p.of_pixel[i] || how_upright[p.of_pixel[i] - 1u] >= kUpsideDown) continue;
        vec3 n;
        for (int k = 0; k < 3; ++k) n[k] = static_cast<float>(relief[4 * i + static_cast<size_t>(k)]) / 127.5f - 1;
        n.y -= 2 * green[i];
        n = glm::normalize(vec3(n.x, n.y, std::max(n.z, 0.1f)));
        for (int k = 0; k < 3; ++k) relief[4 * i + static_cast<size_t>(k)] = byte(n[k] * 0.5f + 0.5f);
    }
}

// book-begin: heights
// Each pixel wants to be as much higher than its neighbour as the slope between them says, and a little to be at 0. They take turns, 160 times, and
// each goes further than it wants: that way the news travels faster (successive over-relaxation).
std::vector<float> heights(const Pattern& p, std::span<const uint8_t> relief)
{
    constexpr float kHand = 0.045f;          // metres: what is wider than some of these belongs to the body, and is in its shape already
    constexpr float kFurther = 1.85f, kRimFrom = 1.5f, kRimTo = 8;
    const Slopes s = slopes_of(p, relief);
    const Grey rim = from_rim(p);
    const int side = static_cast<int>(p.side);
    const float home = (p.metre / kHand) * (p.metre / kHand);
    Grey h(p.of_pixel.size(), 0);
    for (int round = 0; round < 160; ++round) {
        for (int y = 1; y + 1 < side; ++y) {
            for (int x = 1; x + 1 < side; ++x) {
                const size_t i = static_cast<size_t>(y) * p.side + static_cast<size_t>(x), r = i + 1, l = i - 1, u = i - p.side, d = i + p.side;
                const uint16_t piece = p.of_pixel[i];
                if (!piece) continue;
                float sum = 0, count = home;
                if (p.of_pixel[r] == piece) sum += h[r] - 0.5f * p.metre * (s.right[i] + s.right[r]), ++count;
                if (p.of_pixel[l] == piece) sum += h[l] + 0.5f * p.metre * (s.right[i] + s.right[l]), ++count;
                if (p.of_pixel[u] == piece) sum += h[u] - 0.5f * p.metre * (s.up[i] + s.up[u]), ++count;
                if (p.of_pixel[d] == piece) sum += h[d] + 0.5f * p.metre * (s.up[i] + s.up[d]), ++count;
                h[i] += kFurther * (sum / count - h[i]);
            }
        }
    }
    for (size_t i = 0; i < h.size(); ++i) h[i] *= ramp(kRimFrom, kRimTo, rim[i]);
    return h;
}
// book-end: heights
