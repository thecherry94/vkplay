#include "canvas.h"

#include "base/share_work.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <tuple>

namespace land {

Canvas::Canvas(int width, int height, float metres_wide, const std::function<std::pair<float, vec3>(vec2)>& soil)
    : w(width), h(height), pixel(metres_wide / static_cast<float>(width)), high(static_cast<size_t>(width) * height), color(high.size())
{
    share_work(static_cast<uint32_t>(h), work_threads(), [&](uint32_t y) {
        for (int x = 0; x < w; ++x) {
            const size_t i = static_cast<size_t>(y) * w + static_cast<size_t>(x);
            std::tie(high[i], color[i]) = soil((vec2(x, y) + 0.5f) * pixel);
        }
    });
}

void Canvas::stone(vec2 at, float size, float out, float dust, bool round, vec3 of, Rng& rng)
{
    const float r = size / 2, a = rng.in(0, 2 * kPi), longer = rng.in(1.05f, 1.6f), base = height_at(at);
    const vec2 along(std::cos(a), std::sin(a)), tilt = 0.35f * out * vec2(rng.in(-1, 1), rng.in(-1, 1));
    vec3 sides[7];                          // which way it looks, and how far out it is
    const int corners = round ? 0 : 5 + static_cast<int>(rng.next() % 3);
    for (int i = 0; i < corners; ++i) {
        const float b = 2 * kPi * (static_cast<float>(i) + rng.in(-0.3f, 0.3f)) / static_cast<float>(corners);
        sides[i] = {std::cos(b), std::sin(b), rng.in(0.66f, 1.0f)};
    }
    const vec2 grain(rng.in(0, 50), rng.in(0, 50));
    around(at, r * 1.7f, [&](vec2 off, float& high_here, vec3& color_here) {
        const vec2 p(glm::dot(off, along) / (r * longer), (off.y * along.x - off.x * along.y) / r);
        float inside = 1;                   // 0 at its edge
        if (round) inside = 1 - glm::length(p);
        else for (int i = 0; i < corners; ++i) inside = std::min(inside, sides[i].z - glm::dot(p, vec2(sides[i])));
        if (inside <= 0) return;
        const float dome = round ? std::sqrt(std::min(inside * (2 - inside), 1.0f)) : ramp(0.0f, 0.42f, inside);
        const float top = base + size * out * dome * (1 + glm::dot(p, tilt));
        if (top <= high_here) return;
        high_here = top;
        const float speck = noise2(off / (0.22f * size) + grain, 0, 0, 141), dirty = saturate(dust + 0.6f * noise2(off / (0.5f * size) + grain, 0, 0, 142) + 0.5f * (1 - ramp(0.0f, 0.35f, inside)) - 0.25f);
        color_here = glm::mix(of * (1 + 0.28f * speck), color_here, dirty);
    });
}

void Canvas::clod(vec2 at, float size, float out, vec3 of, Rng& rng)
{
    const float r = size / 2, base = height_at(at);
    const vec2 grain(rng.in(0, 50), rng.in(0, 50));
    around(at, r * 1.3f, [&](vec2 off, float& high_here, vec3& color_here) {
        const float inside = 1 - glm::length(off) / r * (1 + 0.45f * noise2(off / (0.55f * size) + grain, 0, 0, 143));
        if (inside <= 0) return;
        const float top = base + size * out * (std::sqrt(std::min(inside * (2 - inside), 1.0f)) + 0.25f * noise2(off / (0.20f * size) + grain, 0, 0, 144));
        if (top <= high_here) return;
        high_here = top;
        color_here = of * (1 + 0.35f * noise2(off / (0.25f * size) + grain, 0, 0, 145)) * (0.90f + 0.18f * ramp(0.0f, 0.5f, inside));
    });
}

void Canvas::straw(vec2 from, float angle, float length, float wide, vec3 of, vec3 lit, Rng& rng)
{
    constexpr int kPieces = 5;
    const float bend = rng.in(-0.9f, 0.9f);
    vec2 at = from;
    float base = height_at(from);
    for (int i = 0; i < kPieces; ++i) {
        const float a = angle + bend * static_cast<float>(i) / kPieces, piece = length / kPieces;
        const vec2 way(std::cos(a), std::sin(a));
        const float next = std::max(height_at(at + way * piece), base - 0.0015f);       // it lies over hollows
        around(at + way * (piece / 2), piece / 2 + wide, [&](vec2 off, float& high_here, vec3& color_here) {
            const float s = glm::dot(off, way) / piece + 0.5f, t = (static_cast<float>(i) + s) / kPieces;
            if (s < -0.06f || s > 1.06f) return;
            const float half = wide / 2 * std::min(1.0f, 4 * (1 - t) + 0.15f), across = std::abs(off.y * way.x - off.x * way.y);
            const float cover = saturate((half - across) / pixel + 0.5f);
            if (cover <= 0) return;
            const float top = glm::mix(base, next, saturate(s)) + 0.35f * wide * (1 - 0.5f * across / half);
            if (top <= high_here - 0.0004f) return;
            high_here = glm::mix(high_here, std::max(top, high_here), cover);
            color_here = glm::mix(color_here, glm::mix(of, lit, saturate(t)) * (0.86f + 0.24f * (1 - across / half)), cover);
        });
        base = next, at += way * piece;
    }
}

void Canvas::leaf(vec2 from, float angle, float length, float wide, vec3 of, Rng& rng)
{
    const vec2 way(std::cos(angle), std::sin(angle));
    const float base = height_at(from + way * (0.4f * length)), lift = rng.in(0.02f, 0.10f) * length;
    around(from + way * (length / 2), 0.6f * length, [&](vec2 off, float& high_here, vec3& color_here) {
        const float s = glm::dot(off, way) / length + 0.5f, across = off.y * way.x - off.x * way.y;
        if (s <= 0 || s >= 1) return;
        const float half = wide / 2 * std::pow(std::sin(kPi * std::pow(s, 0.8f)), 0.7f), d = std::abs(across) / std::max(half, 1e-5f), cover = saturate((half - std::abs(across)) / pixel + 0.5f);
        if (cover <= 0) return;
        const float top = base + lift * std::sin(kPi * s) + 0.10f * wide * d;
        if (top <= high_here) return;
        high_here = glm::mix(high_here, top, cover);
        const float rib = std::max(ramp(0.10f, 0.03f, d), 0.45f * ramp(0.10f, 0.04f, std::abs(std::remainder(d - 1.3f * s, 0.36f))));
        color_here = glm::mix(color_here, of * (0.9f + 0.45f * rib + 0.2f * noise2(off / 0.006f, 0, 0, 146)), cover);
    });
}

void Canvas::write(const char* name, float dark) const
{
    const Field relief(w, h, high);
    std::vector<vec3> shown(color.size());
    share_work(static_cast<uint32_t>(h), work_threads(), [&](uint32_t row) {
        const int y = static_cast<int>(row);
        for (int x = 0; x < w; ++x) shown[index(x, y)] = color[index(x, y)] * (1 - dark * std::max(hollow(relief, x, y, 3, 0.004f), 0.8f * hollow(relief, x, y, 9, 0.010f)));
    });
    save_color((std::string(name) + ".jpg").c_str(), w, h, [&](int x, int y) { return shown[index(x, y)]; }, 91);
    save_normal((std::string(name) + "_n.jpg").c_str(), relief, pixel, 93);
}

Strewn::Strewn(int cells_across, int cells_down, uint64_t seed) : across(cells_across), down(cells_down)
{
    Rng rng(seed);
    for (int i = 0; i < across * down; ++i) {
        const float x = rng.in(0.05f, 0.95f), y = rng.in(0.05f, 0.95f);
        points.push_back({x, y, rng.unit()});
    }
}

namespace {
template <typename F> void nine_around(const Strewn& s, vec2 uv, const F& f)       // f(from uv to the point in cells, its number)
{
    const vec2 p = uv * vec2(s.across, s.down), cell = glm::floor(p), in = p - cell;
    const int x = static_cast<int>(cell.x) + s.across, y = static_cast<int>(cell.y) + s.down;
    for (int j = -1; j <= 1; ++j) {
        const size_t row = static_cast<size_t>((y + j) % s.down) * static_cast<size_t>(s.across);
        for (int i = -1; i <= 1; ++i) {
            const vec3& point = s.points[row + static_cast<size_t>((x + i) % s.across)];
            f(vec2(point) + vec2(i, j) - in, point.z);
        }
    }
}
}   // namespace

Strewn::Nearest Strewn::nearest(vec2 uv) const
{
    Nearest best{1e9f, 1e9f, 1e9f, 0, 0, {}, {}};
    nine_around(*this, uv, [&](vec2 off, float number) {
        const float away = glm::length(off);
        if (away < best.first) best = {away, best.first, best.second, number, best.number, off, best.to_first};
        else if (away < best.second) best.third = best.second, best.second = away, best.other = number, best.to_second = off;
        else best.third = std::min(best.third, away);
    });
    return best;
}

float Strewn::to_border(const Nearest& n) const
{
    const vec2 steepest = (n.to_first / std::max(n.first, 1e-6f) - n.to_second / std::max(n.second, 1e-6f)) * vec2(across, down);
    return (n.second - n.first) / std::max(glm::length(steepest), 1e-3f);
}

float Strewn::grains(vec2 uv) const
{
    float top = 0;
    nine_around(*this, uv, [&](vec2 off, float number) {
        const float r = 0.38f + 0.52f * number * number, d = glm::dot(off, off) / (r * r);
        if (d < 1) top = std::max(top, r * std::sqrt(1 - d) * (0.85f + 0.3f * number));
    });
    return top;
}

}   // namespace land
