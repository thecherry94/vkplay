// The ground under everything: far away as water has made it, near by with our own small hollows, and the shape of a field track. One grid for all of it,
// fine where somebody walks and coarser with every step away from there, so that it has no seams and no holes.
#include "home.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>

namespace land {

namespace {

const std::vector<vec2>& bends()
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
        site_lines(xs, zs);
        lake_lines(xs, zs);
        for (float z : zs) {
            for (float x : xs) {
                const float side = std::abs(beside_track({x, z}).across);
                height.push_back(ground_height({x, z}) - 0.30f * ramp(1.50f, 1.05f, side) * ramp(275, 262, -z) - below_bank({x, z}));      // the track lies above, and the bank of a lake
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
    const std::vector<vec2>& t = bends();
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
        for (size_t i = 0; i + 1 < bends().size(); ++i) sum += glm::distance(bends()[i], bends()[i + 1]);
        return sum;
    }();
    return all;
}

vec2 on_track(float along, vec2& way)
{
    const std::vector<vec2>& t = bends();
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
    return std::min({track + 2 * away, glm::distance(at, kLookout), from_walked_roads(at)});
}

float from_ways(vec2 at)
{
    constexpr vec2 kCorner(-80, -912);              // where three fields meet
    const vec2 border = kCorner - kLookout;
    const float beside = glm::distance(at, kLookout + border * std::clamp(glm::dot(at - kLookout, border) / glm::dot(border, border), 0.0f, 1.0f));
    // Beside a field one stands before a wall of corn: only its first six metres are seen as single plants (as 30 metres of open meadow are), and all of it ends after 44.
    const auto of_fields = [](float metres) { return metres < 6 ? 5 * metres : 30 + 2.1f * (metres - 6); };
    const float across = std::abs(beside_track(at).across), track = glm::mix(across, of_fields(across), ramp(0, -30, inside_meadow(at))) + 2 * std::max(at.y - 100, 0.0f);
    return std::min({track, 1.5f * beside, of_fields(std::min(from_walked_roads(at), from_open_yards(at)))});
}

// Without the ruts: what plants stand on.
float ground_height(vec2 at)
{
    static const float base = carved_height(kPlace);
    const float small = 0.75f * noise2(at / 31.0f, 0, 0, 51) + 0.22f * noise2(at / 9.0f, 0, 0, 52) + 0.05f * noise2(at / 2.6f, 0, 0, 53);
    return with_lake(at, with_sites(at, carved_height(kPlace + at) - base + small * ramp(500, 250, glm::length(at))));
}

// Where the grid is coarse the track lies on it like a low dam, and its ruts are less deep.
static float coarse(vec2 at) { return std::max({ramp(-246, -258, at.y), ramp(118, 128, at.y), ramp(23, 25, std::abs(at.x))}); }

// book-begin: track-height
// A cross section: two ruts, flat below, with soft shoulders and a low bank outside of them; between them a ridge where nobody drives. None of it is the same three metres further on.
float track_height(vec2 at, const Beside& b)
{
    const float side = std::abs(b.across), which = b.across > 0 ? 3.5f : 8.5f, far_off = coarse(at);
    const float rut = ramp(0.38f, 0.18f, std::abs(side - kRut + 0.05f * noise2({b.along / 1.8f, which}, 0, 0, 207)));
    const float uneven = 0.45f + 0.55f * ramp(-0.3f, 0.5f, noise2({b.along / 3.5f, which}, 0, 0, 54)), puddle = ramp(0.15f, 0.45f, noise2({b.along / 4.2f, which}, 0, 0, 208));
    const float middle = ramp(0.52f, 0.22f, side) * (0.032f + 0.024f * noise2({b.along / 1.2f, 0.5f}, 0, 0, 209)), bank = std::exp(-std::pow((side - 1.17f) / 0.11f, 2.0f)) * (0.018f + 0.020f * noise2({b.along / 0.8f, which}, 0, 0, 210));
    const float lumps = (0.014f * noise2(at / 0.42f, 0, 0, 55) + 0.009f * noise2(at / 0.19f, 0, 0, 211)) * (1 - 0.75f * rut) * ramp(1.7f, 1.4f, side);
    const float wavy = 0.13f * noise2({b.along / 1.1f, which}, 0, 0, 58) + 0.07f * noise2({b.along / 0.37f, which}, 0, 0, 212), tucked = 0.10f * ramp(1.26f, 1.52f, side + wavy);    // its edges go under the meadow
    const float floor = far_off <= 0 ? ground_height(at) : glm::mix(ground_height(at), mesh_height(at) + 0.05f, far_off);
    return floor + 0.035f - tucked - 0.06f * ramp(1.52f, 1.6f, side) + (1 - 0.45f * far_off) * (middle + bank + lumps - rut * (0.084f * uneven + 0.040f * puddle));
}
// book-end: track-height

float mesh_height(vec2 at)
{
    if (below_bank(at) > 0) return ground_height(at);            // the finer bank lies there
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
    // Its pictures are laid on from above, that of the track along the track.
    const auto level = [](vec3 n, vec3 way, float side) { return glm::vec4(glm::normalize(way - n * glm::dot(n, way)), side); };
    for (const char* material : {"soil", "cut grass", "field soil", "yard", "gravel"}) file().tangents[material] = [level](const Vertex& v) { return level(v.normal, {1, 0, 0}, 1); };
    file().tangents["track"] = [level](const Vertex& v) {
        vec2 way;
        on_track(v.uv.y * kTrackRepeats, way);
        return level(v.normal, {-way.y, 0, way.x}, -1);
    };
    const Grid& g = grid();
    const size_t row = g.xs.size();
    const auto normal = [&](size_t i, size_t j) {
        const auto at = [&](size_t a, size_t b) { return g.at(std::min(a, row - 1), std::min(b, g.zs.size() - 1)); };
        return glm::normalize(glm::cross(at(i, j + 1) - at(i, j > 0 ? j - 1 : 0), at(i + 1, j) - at(i > 0 ? i - 1 : 0, j)));
    };
    std::vector<Part> parts;
    // Pictures of what one stands on, close to the ways, and two of the land from above: a square of 1.6 km around us, and all of it.
    struct Floor { const char* material; float wide; };
    static constexpr Floor floors[] = {{"soil", 2}, {"near cover", 0}, {"far cover", 0}, {"cut grass", 2}, {"field soil", 3}};
    const auto floor_of = [&](size_t i, size_t j) {
        const vec2 mid((g.xs[i] + g.xs[i + 1]) / 2, (g.zs[j] + g.zs[j + 1]) / 2);
        if (std::max({std::abs(g.xs[i]), std::abs(g.xs[i + 1]), std::abs(g.zs[j]), std::abs(g.zs[j + 1])}) > kNearCover / 2 && from_ways(mid) > kFieldsReach) return 2;
        if (std::abs(mid.x) < 25.6f && mid.y > -262 && mid.y < 130) return 0;
        if (inside_meadow(mid) > 2) return from_ways(mid) < 66 ? 0 : 1;
        if (wooded(mid) > 0.3f || from_ways(mid) > kFieldsReach) return 1;
        if (ground_at(mid) != Ground::Wild) return 0;
        bool bare = true, cut = false;
        for (const vec2 at : {mid, vec2(g.xs[i], g.zs[j]), vec2(g.xs[i + 1], g.zs[j]), vec2(g.xs[i], g.zs[j + 1]), vec2(g.xs[i + 1], g.zs[j + 1])}) {
            const Crop crop = field_at(at).crop;
            bare = bare && (crop == Crop::Wheat || crop == Crop::Barley || crop == Crop::Maize), cut = cut || crop == Crop::Mown || crop == Crop::Hay;
        }
        return cut ? 3 : bare && from_walked_roads(mid) > 7 ? 4 : 0;       // no clods under the grass beside a road
    };
    std::vector<int> floor(g.height.size(), 0);
    for (size_t j = 0; j + 1 < g.zs.size(); ++j) for (size_t i = 0; i + 1 < row; ++i) floor[j * row + i] = floor_of(i, j);
    for (int which = 0; which < static_cast<int>(std::size(floors)); ++which) {
        MeshData m;
        std::vector<uint32_t> number(g.height.size(), UINT32_MAX);
        const auto corner = [&](size_t i, size_t j) {
            uint32_t& n = number[j * row + i];
            if (n == UINT32_MAX) {
                n = static_cast<uint32_t>(m.vertices.size());
                const vec3 p = g.at(i, j);
                const vec2 uv = floors[which].wide > 0 ? vec2(p.x, p.z) / floors[which].wide : vec2(p.x, p.z) / (which == 1 ? kNearCover : kFarCover) + 0.5f;
                m.vertices.push_back({p, normal(i, j), uv});
            }
            return n;
        };
        for (size_t j = 0; j + 1 < g.zs.size(); ++j) {
            for (size_t i = 0; i + 1 < row; ++i) {
                if (floor[j * row + i] != which) continue;
                if (too_deep({g.xs[i], g.zs[j]}) && too_deep({g.xs[i + 1], g.zs[j + 1]}) && too_deep({g.xs[i], g.zs[j + 1]}) && too_deep({g.xs[i + 1], g.zs[j]})) continue;
                const uint32_t a = corner(i, j), b = corner(i, j + 1), c = corner(i + 1, j + 1), d = corner(i + 1, j);
                m.indices.insert(m.indices.end(), {a, b, c, a, c, d});
            }
        }
        parts.push_back({floors[which].material, std::move(m)});
    }
    g_ground_mesh = file().mesh("ground", parts);
    file().node("ground", g_ground_mesh, mat4(1));
}

namespace {

// The rows and columns of the track. Finest where one walks and across the shoulders of the ruts; coarser where the meadow has ended, and in the wood behind us, where nobody goes.
struct TrackGrid {
    std::vector<float> along, across;
    TrackGrid()
    {
        for (float a = 0; a < track_length(); a += a < 150 ? 0.45f : a < 520 ? 0.17f : 0.40f) along.push_back(a);
        along.push_back(track_length());
        static constexpr float kColumns[] = {0, 0.11f, 0.22f, 0.33f, 0.41f, 0.49f, 0.57f, 0.65f, 0.78f, 0.91f, 0.99f, 1.07f, 1.15f, 1.23f, 1.31f, 1.39f, 1.48f, kTrackWide / 2};
        for (size_t i = std::size(kColumns); i-- > 1;) across.push_back(-kColumns[i]);
        for (const float s : kColumns) across.push_back(s);
    }
};
const TrackGrid& track_grid()
{
    static const TrackGrid g;
    return g;
}
vec2 beside_way(float along, float across)
{
    vec2 way;
    const vec2 on = on_track(along, way);
    return on + across * vec2(-way.y, way.x);
}

}   // namespace

float on_track_mesh(const Beside& b)
{
    const TrackGrid& g = track_grid();
    const auto cell = [](const std::vector<float>& l, float x) { return static_cast<size_t>(std::clamp<std::ptrdiff_t>(std::ranges::upper_bound(l, x) - l.begin() - 1, 0, static_cast<std::ptrdiff_t>(l.size()) - 2)); };
    const size_t j = cell(g.along, b.along), i = cell(g.across, b.across);
    const float v = saturate((b.along - g.along[j]) / (g.along[j + 1] - g.along[j])), u = saturate((b.across - g.across[i]) / (g.across[i + 1] - g.across[i]));
    const auto high = [&](size_t row, size_t column) { return track_height(beside_way(g.along[row], g.across[column]), {g.across[column], g.along[row]}); };
    const float here = high(j, i), there = high(j + 1, i + 1);
    return u > v ? glm::mix(here, high(j, i + 1), u) + (there - high(j, i + 1)) * v : glm::mix(here, high(j + 1, i), v) + (there - high(j + 1, i)) * u;       // the two triangles of the cell
}

MeshData track_mesh()
{
    const TrackGrid& g = track_grid();
    MeshData m;
    for (const float along : g.along) {
        for (const float s : g.across) {
            const vec2 p = beside_way(along, s);
            m.vertices.push_back({{p.x, track_height(p, {s, along}), p.y}, {}, {s / kTrackWide + 0.5f, along / kTrackRepeats}});
        }
    }
    const auto n = static_cast<uint32_t>(g.across.size());
    for (uint32_t j = 0; j + 1 < g.along.size(); ++j) for (uint32_t i = 0; i + 1 < n; ++i) m.indices.insert(m.indices.end(), {j * n + i, (j + 1) * n + i + 1, j * n + i + 1, j * n + i, (j + 1) * n + i, (j + 1) * n + i + 1});
    flat_normals(m);
    if (m.vertices[0].normal.y < 0) {
        for (size_t i = 0; i < m.indices.size(); i += 3) std::swap(m.indices[i + 1], m.indices[i + 2]);
        for (Vertex& v : m.vertices) v.normal = -v.normal;
    }
    return m;
}

}   // namespace land
