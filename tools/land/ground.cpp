// The ground under everything: far away as water has made it, near by with our own small hollows, and a field track with two ruts. One grid for all of it,
// fine where somebody walks and coarser with every step away from there, so that it has no seams and no holes.
#include "land.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>

namespace land {

namespace {

const std::vector<vec2>& track()
{
    static const std::vector<vec2> points = smooth({{30, 330}, {22, 250}, {16, 170}, {13, 120}, {5, 84}, {-3, 56}, {-1, 30}, {5, 8}, {4, -14}, {-4, -38}, {-6, -62}, {2, -88}, {12, -116}, {10, -150}, {-8, -190}, {-34, -250},
                                                    {-62, -330}, {-70, -430}, {-50, -540}, {-58, -640}, {-84, -720}, {-92, -768}});
    return points;
}

// The lines of the grid: `fine` metres apart from `low` to `high`, then each 6 % further from the one before, up to `end` metres away; and those of a second place.
std::vector<float> lines(float low, float high, float fine, float first_end, float last_end, float low2, float high2, float fine2)
{
    std::vector<float> l;
    for (float x = low; x <= high + 0.01f; x += fine) l.push_back(x);
    for (float x = high, s = fine; x < last_end;) s *= 1.06f, x += s, l.push_back(x);
    for (float x = low, s = fine; x > first_end;) s *= 1.06f, x -= s, l.push_back(x);
    for (float x = low2; x <= high2; x += fine2) if (x < low || x > high) l.push_back(x);
    std::ranges::sort(l);
    std::vector<float> apart;                       // no two so close that triangles become splinters
    for (float x : l) if (apart.empty() || x - apart.back() > 0.3f * fine) apart.push_back(x);
    return apart;
}

struct Grid {
    std::vector<float> xs = lines(-26, 26, 0.5f, -5800, 5800, kHamlet.x - 190, kHamlet.x + 190, 5), zs = lines(-262, 130, 1.0f, -6700, 4500, kHamlet.y - 170, kHamlet.y + 150, 5);
    std::vector<float> height;
    Grid()
    {
        for (float z : zs) {
            for (float x : xs) {
                const float side = std::abs(beside_track({x, z}).across);
                height.push_back(ground_height({x, z}) - 0.16f * ramp(1.3f, 0.9f, side) * ramp(275, 262, -z));      // the track lies above
            }
        }
    }
    vec3 at(size_t i, size_t j) const { return {xs[i], height[j * xs.size() + i], zs[j]}; }
};
const Grid& grid()
{
    static const Grid g;
    return g;
}

}   // namespace

std::vector<vec2> smooth(const std::vector<vec2>& points)
{
    std::vector<vec3> bends;
    for (const vec2 p : points) bends.push_back({p.x, 0, p.y});
    std::vector<vec2> fine;
    for (const vec3 p : curve(bends, 24)) fine.push_back({p.x, p.z});
    return fine;
}

Beside beside_track(vec2 at)
{
    const std::vector<vec2>& t = track();
    Beside best{1e9f, 0};
    float along = 0;
    for (size_t i = 0; i + 1 < t.size(); ++i) {
        const vec2 way = t[i + 1] - t[i], off = at - t[i];
        const float length = glm::length(way), s = std::clamp(glm::dot(off, way) / (length * length), 0.0f, 1.0f);
        const vec2 from = off - s * way;
        const float away = glm::length(from);
        if (away < std::abs(best.across)) best = {way.x * off.y - way.y * off.x > 0 ? away : -away, along + s * length};
        along += length;
    }
    return best;
}

float track_length()
{
    static const float all = [] {
        float sum = 0;
        for (size_t i = 0; i + 1 < track().size(); ++i) sum += glm::distance(track()[i], track()[i + 1]);
        return sum;
    }();
    return all;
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

// A hedge goes round it, and to the south the wood.
float inside_meadow(vec2 at)
{
    const vec2 off = at - vec2(4, -30);
    const float a = std::atan2(off.y, off.x), r = glm::length(off);
    return 212 + 34 * noise2({3 * std::cos(a), 3 * std::sin(a)}, 0, 0, 46) + 9 * noise2({11 * std::cos(a), 11 * std::sin(a)}, 0, 0, 47) - r;
}

float from_people(vec2 at)
{
    const float track = std::abs(beside_track(at).across), away = std::max(-inside_meadow(at) - 20, 0.0f) + std::max(at.y - 100, 0.0f);     // the walk begins where the wood has ended
    return std::min(track + 2 * away, glm::distance(at, kLookout));
}

// Without the ruts: what plants stand on.
float ground_height(vec2 at)
{
    static const float base = carved_height(kPlace);
    const float small = 0.75f * noise2(at / 31.0f, 0, 0, 51) + 0.22f * noise2(at / 9.0f, 0, 0, 52) + 0.05f * noise2(at / 2.6f, 0, 0, 53);
    return carved_height(kPlace + at) - base + small * ramp(500, 250, glm::length(at));
}

float track_height(vec2 at, const Beside& b)
{
    const float side = std::abs(b.across), wheel = std::exp(-std::pow((side - 0.78f) / 0.26f, 2.0f));
    const float uneven = 0.35f + 0.65f * ramp(-0.3f, 0.5f, noise2({b.along / 3.5f, b.across > 0 ? 3.5f : 8.5f}, 0, 0, 54));
    const float floor = at.y > -258 && at.y < 128 && std::abs(at.x) < 25 ? ground_height(at) : mesh_height(at) + 0.05f;
    return floor - 0.075f * wheel * uneven + 0.012f * noise2(at / 0.45f, 0, 0, 55) * ramp(1.6f, 1.0f, side);
}

float mesh_height(vec2 at)
{
    const Grid& g = grid();
    const auto cell = [](const std::vector<float>& l, float x) { return static_cast<size_t>(std::clamp<std::ptrdiff_t>(std::ranges::upper_bound(l, x) - l.begin() - 1, 0, static_cast<std::ptrdiff_t>(l.size()) - 2)); };
    const size_t i = cell(g.xs, at.x), j = cell(g.zs, at.y);
    const float u = std::clamp((at.x - g.xs[i]) / (g.xs[i + 1] - g.xs[i]), 0.0f, 1.0f), v = std::clamp((at.y - g.zs[j]) / (g.zs[j + 1] - g.zs[j]), 0.0f, 1.0f);
    const float a = g.at(i, j).y, b = g.at(i, j + 1).y, c = g.at(i + 1, j + 1).y, d = g.at(i + 1, j).y;
    return u < v ? a + (b - a) * v + (c - b) * u : a + (d - a) * u + (c - d) * v;      // the two triangles of the cell
}

// A road on the ground: `height` is asked for each corner. Its picture runs along it, as wide as the road.
MeshData strip(const std::vector<vec2>& way, float wide, int across, float step, const std::function<float(vec2, float)>& height)
{
    MeshData m;
    float along = 0, next = 0;
    uint32_t rows = 0;
    const auto row = [&](vec2 on, vec2 to, float gone) {
        const vec2 right(-to.y, to.x);
        for (int i = 0; i <= across; ++i) {
            const float s = wide * (static_cast<float>(i) / static_cast<float>(across) - 0.5f);
            const vec2 p = on + right * s;
            m.vertices.push_back({{p.x, height(p, s), p.y}, {0, 1, 0}, vec2(s, gone) / wide});
        }
        ++rows;
    };
    for (size_t i = 0; i + 1 < way.size(); ++i) {
        const float length = glm::distance(way[i], way[i + 1]);
        const vec2 to = (way[i + 1] - way[i]) / std::max(length, 1e-6f);
        for (; next <= along + length; next += step) row(way[i] + to * (next - along), to, next);
        along += length;
    }
    const auto n = static_cast<uint32_t>(across) + 1;
    for (uint32_t j = 0; j + 1 < rows; ++j) for (uint32_t i = 0; i + 1 < n; ++i) m.indices.insert(m.indices.end(), {j * n + i, j * n + i + 1, (j + 1) * n + i + 1, j * n + i, (j + 1) * n + i + 1, (j + 1) * n + i});
    set_normals(m, 80);
    if (!m.indices.empty() && m.vertices[m.indices[0]].normal.y < 0) {
        for (size_t i = 0; i < m.indices.size(); i += 3) std::swap(m.indices[i + 1], m.indices[i + 2]);
        for (Vertex& v : m.vertices) v.normal = -v.normal;
    }
    return m;
}

void grounds()
{
    const Grid& g = grid();
    const size_t row = g.xs.size();
    const auto normal = [&](size_t i, size_t j) {
        const auto at = [&](size_t a, size_t b) { return g.at(std::min(a, row - 1), std::min(b, g.zs.size() - 1)); };
        return glm::normalize(glm::cross(at(i, j + 1) - at(i, j > 0 ? j - 1 : 0), at(i + 1, j) - at(i > 0 ? i - 1 : 0, j)));
    };
    std::vector<Part> parts;
    // Three pictures: what lies between the stalks, a square of 1.6 km around us, and all of it.
    for (int which = 0; which < 3; ++which) {
        MeshData m;
        std::vector<uint32_t> number(g.height.size(), UINT32_MAX);
        const auto corner = [&](size_t i, size_t j) {
            uint32_t& n = number[j * row + i];
            if (n == UINT32_MAX) {
                n = static_cast<uint32_t>(m.vertices.size());
                const vec3 p = g.at(i, j);
                const vec2 uv = which == 0 ? vec2(p.x, p.z) / 2.0f : vec2(p.x, p.z) / (which == 1 ? kNearCover : kFarCover) + 0.5f;
                m.vertices.push_back({p, normal(i, j), uv});
            }
            return n;
        };
        for (size_t j = 0; j + 1 < g.zs.size(); ++j) {
            for (size_t i = 0; i + 1 < row; ++i) {
                const vec2 mid((g.xs[i] + g.xs[i + 1]) / 2, (g.zs[j] + g.zs[j + 1]) / 2);
                const float reach = std::max({std::abs(g.xs[i]), std::abs(g.xs[i + 1]), std::abs(g.zs[j]), std::abs(g.zs[j + 1])});
                const int here = reach > kNearCover / 2 ? 2 : std::abs(mid.x) < 25.6f && mid.y > -262 && mid.y < 130 ? 0 : 1;
                if (here != which) continue;
                const uint32_t a = corner(i, j), b = corner(i, j + 1), c = corner(i + 1, j + 1), d = corner(i + 1, j);
                m.indices.insert(m.indices.end(), {a, b, c, a, c, d});
            }
        }
        parts.push_back({which == 0 ? "soil" : which == 1 ? "near cover" : "far cover", std::move(m)});
    }
    file().object("ground", parts);

    // The track lies on it like a cloth whose edges are tucked in.
    float along = 0;
    file().object("track", {{"track", strip(track(), 2.5f, 18, 0.35f, [&](vec2 p, float s) {
        along = s < -1.24f ? along + 0.35f : along;                    // a new row
        const float wavy = 0.10f * noise2({along / 1.1f, s > 0 ? 1.5f : 7.5f}, 0, 0, 58);
        return track_height(p, {s, along}) + 0.035f - 0.11f * ramp(0.94f, 1.22f, std::abs(s) + wavy);
    })}});
}

}   // namespace land
