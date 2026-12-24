// The ground under everything: far away as water has made it, near by with our own small hollows, and a field track with two ruts. One grid for all of it,
// half a metre fine where one walks and coarser with every step away from there, so that it has no seams and no holes.
#include "land.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>

namespace land {

namespace {

// Where on the carved land our meadow lies: on a spur above the main valley.
constexpr vec2 kPlace(-120, 520);
constexpr float kFineX = 26, kFineZ = 96;

const std::vector<vec2>& track()
{
    static const std::vector<vec2> points = [] {
        std::vector<vec3> bends;
        for (const vec2 p : {vec2(16, 170), {13, 120}, {5, 84}, {-3, 56}, {-1, 30}, {5, 8}, {4, -14}, {-4, -38}, {-6, -62}, {2, -88}, {12, -116}, {10, -150}, {-8, -190}, {-40, -240}}) bends.push_back({p.x, 0, p.y});
        std::vector<vec2> fine;
        for (const vec3 p : curve(bends, 24)) fine.push_back({p.x, p.z});
        return fine;
    }();
    return points;
}

}   // namespace

Beside beside_track(vec2 at)
{
    const std::vector<vec2>& t = track();
    Beside best{1e9f, 0};
    float along = 0;
    for (size_t i = 0; i + 1 < t.size(); ++i) {
        const vec2 way = t[i + 1] - t[i], off = at - t[i];
        const float length = glm::length(way), s = std::clamp(glm::dot(off, way) / (length * length), 0.0f, 1.0f);
        const vec2 from = off - s * way;
        const float far = glm::length(from);
        if (far < std::abs(best.across)) best = {way.x * off.y - way.y * off.x > 0 ? far : -far, along + s * length};
        along += length;
    }
    return best;
}

vec2 on_track(float along, vec2& way)
{
    const std::vector<vec2>& t = track();
    for (size_t i = 0; i + 1 < t.size(); ++i) {
        const float length = glm::distance(t[i], t[i + 1]);
        if (along <= length || i + 2 == t.size()) {
            way = (t[i + 1] - t[i]) / length;
            return t[i] + way * along;
        }
        along -= length;
    }
    return {};
}

// Without the ruts: what plants stand on.
float ground_height(vec2 at)
{
    static const float base = carved_height(kPlace);
    const float small = 0.75f * noise2(at / 31.0f, 0, 0, 51) + 0.22f * noise2(at / 9.0f, 0, 0, 52) + 0.05f * noise2(at / 2.6f, 0, 0, 53);
    return carved_height(kPlace + at) - base + small * ramp(900, 200, glm::length(at));
}

float track_height(vec2 at, const Beside& b)
{
    const float side = std::abs(b.across), wheel = std::exp(-std::pow((side - 0.78f) / 0.26f, 2.0f));
    const float uneven = 0.35f + 0.65f * ramp(-0.3f, 0.5f, noise2({b.along / 3.5f, b.across > 0 ? 3.5f : 8.5f}, 0, 0, 54));
    return ground_height(at) - 0.075f * wheel * uneven + 0.012f * noise2(at / 0.45f, 0, 0, 55) * ramp(1.6f, 1.0f, side);
}

// 0 meadow, 1 wood. Woods stand where it is steep or high, and never quite where one expects them.
float wooded(vec2 at)
{
    const vec2 c = kPlace + at;
    const float dx = carved_height(c + vec2(30, 0)) - carved_height(c - vec2(30, 0)), dz = carved_height(c + vec2(0, 30)) - carved_height(c - vec2(0, 30));
    const float steep = std::sqrt(dx * dx + dz * dz) / 60, high = carved_height(c);
    const float likes = 5.0f * (steep - 0.15f) + 0.0022f * (high - 150) + 0.95f * noise2(at / 520.0f, 0, 0, 56) + 0.35f * noise2(at / 130.0f, 0, 0, 57);
    return ramp(0.0f, 0.06f, likes) * ramp(230, 290, glm::length(at) + 60 * noise2(at / 60.0f, 0, 0, 59));
}

void grounds()
{
    // Fine in the middle, then each line a tenth further from the one before.
    const auto lines = [](float fine, float step, float low, float high) {
        std::vector<float> l;
        for (float x = -fine; x <= fine + 0.01f; x += step) l.push_back(x);
        for (float x = fine, s = step; x < high;) s *= 1.09f, x += s, l.push_back(x);
        for (float x = -fine, s = step; x > low;) s *= 1.09f, x -= s, l.push_back(x);
        std::ranges::sort(l);
        return l;
    };
    const std::vector<float> xs = lines(kFineX, 0.5f, -5800, 5800), zs = lines(kFineZ, 0.8f, -6700, 4500);
    std::vector<vec3> grid;
    for (float z : zs) for (float x : xs) grid.push_back({x, ground_height({x, z}) - 0.16f * ramp(1.3f, 0.9f, std::abs(beside_track({x, z}).across)), z});      // the track lies above
    const size_t row = xs.size();
    const auto normal = [&](size_t i, size_t j) {
        const auto at = [&](size_t a, size_t b) { return grid[std::min(b, zs.size() - 1) * row + std::min(a, row - 1)]; };
        return glm::normalize(glm::cross(at(i, j + 1) - at(i, j > 0 ? j - 1 : 0), at(i + 1, j) - at(i > 0 ? i - 1 : 0, j)));
    };
    std::vector<Part> parts;
    // Three pictures: what lies between the stalks, a square of 1.6 km around us, and all of it.
    for (int which = 0; which < 3; ++which) {
        MeshData m;
        std::vector<uint32_t> number(grid.size(), UINT32_MAX);
        const auto corner = [&](size_t i, size_t j) {
            uint32_t& n = number[j * row + i];
            if (n == UINT32_MAX) {
                n = static_cast<uint32_t>(m.vertices.size());
                const vec3 p = grid[j * row + i];
                const vec2 uv = which == 0 ? vec2(p.x, p.z) / 2.0f : vec2(p.x, p.z) / (which == 1 ? kNearCover : kFarCover) + 0.5f;
                m.vertices.push_back({p, normal(i, j), uv});
            }
            return n;
        };
        for (size_t j = 0; j + 1 < zs.size(); ++j) {
            for (size_t i = 0; i + 1 < row; ++i) {
                const vec2 mid((xs[i] + xs[i + 1]) / 2, (zs[j] + zs[j + 1]) / 2);
                const float reach = std::max(std::abs(xs[i]), std::abs(xs[i + 1])), deep = std::max(std::abs(zs[j]), std::abs(zs[j + 1]));
                const int here = std::max(reach, deep) > kNearCover / 2 ? 2 : std::abs(beside_track(mid).across) > 27 ? 1 : 0;
                if (here != which) continue;
                const uint32_t a = corner(i, j), b = corner(i, j + 1), c = corner(i + 1, j + 1), d = corner(i + 1, j);
                m.indices.insert(m.indices.end(), {a, b, c, a, c, d});
            }
        }
        parts.push_back({which == 0 ? "soil" : which == 1 ? "near cover" : "far cover", std::move(m)});
    }
    file().object("ground", parts);

    // The track lies on it like a cloth whose edges are tucked in.
    std::vector<vec3> middle;
    MeshData strip;
    constexpr int kAcross = 18;
    const float from = 24, length = 300, step = 0.35f;
    const int rows = static_cast<int>(length / step);
    for (int j = 0; j <= rows; ++j) {
        const float along = from + step * static_cast<float>(j);
        vec2 way;
        const vec2 on = on_track(along, way), right(way.y, -way.x);
        for (int i = 0; i <= kAcross; ++i) {
            const float s = 2.5f * (static_cast<float>(i) / kAcross - 0.5f), wavy = 0.10f * noise2({along / 1.1f, s > 0 ? 1.5f : 7.5f}, 0, 0, 58);
            const vec2 p = on + right * s;
            const float tucked = 0.035f - 0.11f * ramp(0.94f, 1.22f, std::abs(s) + wavy);
            strip.vertices.push_back({{p.x, track_height(p, {s, along}) + tucked, p.y}, {}, vec2(s, along) / 2.6f});
        }
    }
    for (uint32_t j = 0; j < static_cast<uint32_t>(rows); ++j) {
        for (uint32_t i = 0; i < kAcross; ++i) {
            const uint32_t a = j * (kAcross + 1) + i, b = a + 1, c = a + kAcross + 1, d = c + 1;
            strip.indices.insert(strip.indices.end(), {a, b, d, a, d, c});
        }
    }
    set_normals(strip, 80);
    if (strip.vertices[strip.indices[0]].normal.y < 0) {
        for (size_t i = 0; i < strip.indices.size(); i += 3) std::swap(strip.indices[i + 1], strip.indices[i + 2]);
        for (Vertex& v : strip.vertices) v.normal = -v.normal;
    }
    file().object("track", {{"track", strip}});
}

}   // namespace land
