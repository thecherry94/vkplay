#include "oilskin.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <numeric>
#include <set>
#include <tuple>

namespace alley {

using glm::vec2, glm::vec3;

namespace {

float smooth(float a, float b, float x) { return ramp(a, b, x); }

// ---- The cut -----------------------------------------------------------------------
constexpr float kHem = 0.57f;          // knee length; lower, it catches on the boots
constexpr float kNeck = 1.525f;        // where the hood is sewn on

// How wide it is around the body, and how far its middle lies behind the body's.
struct Ring {
    float y, wide, deep, back;
};
constexpr Ring kRings[] = {{0.40f, 0.310f, 0.250f, 0.000f}, {0.62f, 0.295f, 0.235f, -0.004f}, {0.80f, 0.282f, 0.222f, -0.006f}, {0.95f, 0.270f, 0.210f, -0.010f}, {1.10f, 0.262f, 0.200f, -0.012f},
                           {1.25f, 0.254f, 0.188f, -0.010f}, {1.36f, 0.240f, 0.170f, -0.002f}, {1.42f, 0.200f, 0.145f, 0.004f}, {1.60f, 0.120f, 0.110f, 0.000f}};
float torso(vec3 p)
{
    size_t i = 0;
    while (i + 2 < std::size(kRings) && kRings[i + 1].y < p.y) ++i;
    const Ring &a = kRings[i], &b = kRings[i + 1];
    const float t = saturate((p.y - a.y) / (b.y - a.y));
    const vec2 size(glm::mix(a.wide, b.wide, t), glm::mix(a.deep, b.deep, t)), q = glm::abs(vec2(p.x, p.z - glm::mix(a.back, b.back, t)) / size);
    const float k = std::pow(std::pow(q.x, 2.4f) + std::pow(q.y, 2.4f), 1 / 2.4f);   // between an ellipse and a box
    return std::max((k - 1) * std::min(size.x, size.y), p.y - 1.44f);
}
float body(vec3 p)                     // with shoulders and neck, without sleeves and hood
{
    float d = both(torso(p), capsule({std::abs(p.x), p.y, p.z}, {0, 1.450f, 0.004f}, {0.155f, 1.410f, 0.016f}, 0.084f, 0.080f), 0.05f);
    return both(d, capsule(p, {0, 1.45f, 0.004f}, {0, 1.56f, -0.004f}, 0.108f, 0.106f), 0.03f);
}
float hood(vec3 p)                     // with a peak over the forehead
{
    const float d = both(egg(p, {0, 1.672f, -0.030f}, {0.130f, 0.172f, 0.150f}), egg(p, {0, 1.690f, 0.050f}, {0.105f, 0.135f, 0.110f}), 0.05f);
    return both(d, egg(p, {0, 1.768f, -0.105f}, {0.112f, 0.055f, 0.122f}), 0.03f);
}

// The middle of the right sleeve; the left one is its mirror image.
constexpr vec3 kShoulder(0.190f, 1.398f, 0.020f), kElbow(0.416f, 1.215f, 0.016f), kCuff(0.606f, 1.021f, -0.093f);
struct OnSleeve {
    float metres;                      // along it from the shoulder
    float angle;                       // around it, 0 on top; the seam is at the lower side
    float distance;                    // from its cloth
};
float sleeve_radius(float metres) { return glm::mix(0.096f, 0.076f, saturate(metres / 0.58f)); }
struct SleeveLine {
    static constexpr int kPieces = 28;
    vec3 at[kPieces + 1];
    float metres[kPieces + 1];
    SleeveLine()                       // straight, a wide bend through the elbow, straight
    {
        const vec3 before = glm::mix(kShoulder, kElbow, 0.55f), after = glm::mix(kElbow, kCuff, 0.45f);
        for (int i = 0; i <= kPieces; ++i) {
            const float t = static_cast<float>(i) / kPieces, b = saturate((t - 0.2f) / 0.6f);
            at[i] = t < 0.2f ? glm::mix(kShoulder, before, t / 0.2f) : t > 0.8f ? glm::mix(after, kCuff, (t - 0.8f) / 0.2f) : glm::mix(glm::mix(before, kElbow, b), glm::mix(kElbow, after, b), b);
            metres[i] = i ? metres[i - 1] + glm::distance(at[i], at[i - 1]) : 0;
        }
    }
};
OnSleeve on_sleeve(vec3 p)
{
    static const SleeveLine line;
    p.x = std::abs(p.x);
    OnSleeve best{0, 0, 1e9f};
    for (int i = 0; i < SleeveLine::kPieces; ++i) {
        const float length = line.metres[i + 1] - line.metres[i];
        const vec3 along = (line.at[i + 1] - line.at[i]) / length;
        const float t = glm::dot(p - line.at[i], along), inside = std::clamp(t, 0.0f, length), metres = line.metres[i] + inside;
        const vec3 out = p - line.at[i] - along * inside;
        const float distance = glm::length(out) - sleeve_radius(metres);
        if (distance >= best.distance) continue;
        const vec3 up = glm::normalize(vec3(0, 1, 0) - along * along.y);
        best = {(i == 0 && t < 0) || (i + 1 == SleeveLine::kPieces && t > length) ? line.metres[i] + t : metres, std::atan2(glm::dot(out, glm::cross(along, up)), glm::dot(out, up)), distance};
    }
    return best;
}

float shell(vec3 p) { return both(both(body(p), hood(p), 0.03f), on_sleeve(p).distance, 0.03f); }

// Above 0 where the coat is open: below the hem, before the face, beyond the cuffs.
float beyond_cuff(vec3 p) { p.x = std::abs(p.x); return p.x > 0.42f ? glm::dot(p - kCuff + 0.028f * glm::normalize(kCuff - kElbow), glm::normalize(kCuff - kElbow)) : -1.0f; }
float before_face(vec3 p) { return std::min((1 - glm::length(vec2(p.x / 0.092f, (p.y - 1.660f) / 0.126f))) * 0.092f, -0.05f - p.z); }
float open_at(vec3 p) { return std::max({kHem - p.y, beyond_cuff(p), before_face(p)}); }

template <class F> vec3 slope(const F& f, vec3 p)
{
    constexpr float e = 1e-3f;
    return vec3(f(p + vec3(e, 0, 0)) - f(p - vec3(e, 0, 0)), f(p + vec3(0, e, 0)) - f(p - vec3(0, e, 0)), f(p + vec3(0, 0, e)) - f(p - vec3(0, 0, e))) / (2 * e);
}
template <class F> vec3 onto(const F& f, vec3 p)   // one step to where f is 0
{
    const vec3 g = slope(f, p);
    return glm::dot(g, g) > 1e-4f ? p - g * (f(p) / glm::dot(g, g)) : p;
}

std::map<std::pair<uint32_t, uint32_t>, int> edge_uses(const std::vector<glm::uvec3>& triangles)
{
    std::map<std::pair<uint32_t, uint32_t>, int> uses;
    for (const glm::uvec3& t : triangles) for (int k = 0; k < 3; ++k) ++uses[std::minmax(t[k], t[(k + 1) % 3])];
    return uses;
}

// book-begin: coat-cut
ClothCut cut_coat(float step)
{
    const MeshData m = grown([](vec3 p) { return std::max(shell(p), open_at(p)); }, {-0.78f, 0.40f, -0.45f}, {0.78f, 1.95f, 0.45f}, step);
    // `grown` closes the openings with lids. They go, and so does whatever does not hang together with the rest.
    std::vector<uint32_t> piece(m.vertices.size());
    std::iota(piece.begin(), piece.end(), 0u);
    const auto find = [&](uint32_t i) { while (piece[i] != i) i = piece[i] = piece[piece[i]]; return i; };
    std::vector<glm::uvec3> kept;
    for (size_t i = 0; i < m.indices.size(); i += 3) {
        const glm::uvec3 t(m.indices[i], m.indices[i + 1], m.indices[i + 2]);
        const vec3 middle = (m.vertices[t.x].position + m.vertices[t.y].position + m.vertices[t.z].position) / 3.0f;
        if (open_at(middle) > shell(middle)) continue;
        kept.push_back(t);
        piece[find(t.x)] = find(t.y), piece[find(t.y)] = find(t.z);
    }
    std::map<uint32_t, int> size;
    for (const glm::uvec3& t : kept) ++size[find(t.x)];
    const uint32_t largest = std::max_element(size.begin(), size.end(), [](const auto& a, const auto& b) { return a.second < b.second; })->first;
    ClothCut cut;
    std::map<uint32_t, uint32_t> number;
    for (glm::uvec3 t : kept) {
        if (find(t.x) != largest) continue;
        for (int k = 0; k < 3; ++k) {
            const auto [it, added] = number.try_emplace(t[k], static_cast<uint32_t>(cut.points.size()));
            if (added) cut.points.push_back(m.vertices[t[k]].position);
            t[k] = it->second;
        }
        cut.triangles.push_back(t);
    }
    // The scissors: every point of a rim goes exactly to where cloth and opening meet.
    for (const auto& [edge, uses] : edge_uses(cut.triangles)) {
        for (const uint32_t i : {edge.first, edge.second}) {
            vec3 p = cut.points[i];
            for (int k = 0; uses == 1 && k < 6; ++k) p = onto(open_at, onto(shell, p));
            if (glm::distance(p, cut.points[i]) < 2 * step) cut.points[i] = p;
        }
    }
    // That leaves some points nearly on top of each other. They become one: cloth with such edges tears at them.
    std::vector<uint32_t> same(cut.points.size());
    std::iota(same.begin(), same.end(), 0u);
    const auto one = [&](uint32_t i) { while (same[i] != i) i = same[i]; return i; };
    for (const auto& [edge, uses] : edge_uses(cut.triangles)) {
        if (glm::distance(cut.points[edge.first], cut.points[edge.second]) < 0.3f * step) same[one(edge.second)] = one(edge.first);
    }
    ClothCut out;
    std::map<uint32_t, uint32_t> last;
    for (glm::uvec3 t : cut.triangles) {
        t = {one(t.x), one(t.y), one(t.z)};
        if (t.x == t.y || t.y == t.z || t.z == t.x) continue;
        for (int k = 0; k < 3; ++k) {
            const auto [it, added] = last.try_emplace(t[k], static_cast<uint32_t>(out.points.size()));
            if (added) out.points.push_back(cut.points[t[k]]);
            t[k] = it->second;
        }
        out.triangles.push_back(t);
    }
    // And the grid has put the others where it met the rim, here close, there far apart, which shows as corners in the hood.
    // So each moves towards the middle between its neighbours, along the rim.
    std::map<uint32_t, std::vector<uint32_t>> beside;
    for (const auto& [edge, uses] : edge_uses(out.triangles)) if (uses == 1) beside[edge.first].push_back(edge.second), beside[edge.second].push_back(edge.first);
    for (int round = 0; round < 40; ++round) {
        const std::vector<vec3> before = out.points;
        for (const auto& [i, two] : beside) if (two.size() == 2) out.points[i] = onto(open_at, onto(shell, glm::mix(before[i], (before[two[0]] + before[two[1]]) * 0.5f, 0.4f)));
    }
    // The same for all others, in the plane. Cloth buckles along rows of long thin triangles, and one sees the grid.
    std::vector<std::set<uint32_t>> around(out.points.size());
    for (const auto& [edge, uses] : edge_uses(out.triangles)) around[edge.first].insert(edge.second), around[edge.second].insert(edge.first);
    for (int round = 0; round < 12; ++round) {
        const std::vector<vec3> before = out.points;
        for (uint32_t i = 0; i < out.points.size(); ++i) {
            if (beside.contains(i)) continue;
            vec3 middle(0);
            for (const uint32_t j : around[i]) middle += before[j] / static_cast<float>(around[i].size());
            out.points[i] = onto(shell, glm::mix(before[i], middle, 0.6f));
        }
    }
    return out;
}
// book-end: coat-cut

// ---- The sewing pattern --------------------------------------------------------------
// Flat pieces, in metres, that lie on the picture without being stretched: drops and stitches are as long as they are
// wide only then. A pixel is a millimetre.
constexpr int kPixels = 2048;
constexpr size_t kAll = static_cast<size_t>(kPixels) * kPixels;
size_t pixel_at(int x, int y) { return static_cast<size_t>(y) * kPixels + static_cast<size_t>(x); }
enum Chart { Front, Back, RightSleeve, LeftSleeve, HoodMiddle, HoodRight, HoodLeft, Strips, kCharts };
struct Place {                         // where a chart's (0, 0) lies in the picture
    int x, y;
};
constexpr Place kPlaces[kCharts] = {{512, 626}, {1536, 626}, {306, 1250}, {926, 1250}, {1370, 1570}, {1690, 1400}, {1690, 1770}, {0, 0}};
vec2 to_uv(Chart chart, vec2 metres) { return (vec2(kPlaces[chart].x, kPlaces[chart].y) + vec2(metres.x, -metres.y) * 1000.0f) / static_cast<float>(kPixels); }

// Body: lengths measured on the cloth itself, around it from the middle of the piece, and up or down from y = 1.
struct BodyTable {
    static constexpr int kAround = 96, kUp = 110;
    static constexpr float kLow = 0.50f, kHigh = 1.60f;
    float across[2][kAround + 1][kUp + 1]{}, up[2][kAround + 1][kUp + 1]{};
    BodyTable()
    {
        for (int side = 0; side < 2; ++side) {
            std::vector<vec3> at(static_cast<size_t>((kAround + 1) * (kUp + 1)));
            const auto id = [](int i, int j) { return static_cast<size_t>(j * (kAround + 1) + i); };
            for (int j = 0; j <= kUp; ++j) {
                for (int i = 0; i <= kAround; ++i) {
                    const float angle = (static_cast<float>(i) / kAround - 0.5f) * kPi, y = glm::mix(kLow, kHigh, static_cast<float>(j) / kUp);
                    const vec3 way(std::sin(angle), 0, side ? std::cos(angle) : -std::cos(angle));
                    float r = 0.45f;
                    while (r > 0.02f && body(vec3(0, std::min(y, 1.62f), 0) + way * r) > 0) r -= 0.001f;
                    at[id(i, j)] = vec3(0, y, 0) + way * r;
                }
            }
            const int middle = kAround / 2, start = static_cast<int>(std::lround((1.0f - kLow) / (kHigh - kLow) * kUp));
            for (int j = 0; j <= kUp; ++j) {
                for (int i = middle + 1; i <= kAround; ++i) across[side][i][j] = across[side][i - 1][j] + glm::distance(at[id(i, j)], at[id(i - 1, j)]);
                for (int i = middle - 1; i >= 0; --i) across[side][i][j] = across[side][i + 1][j] - glm::distance(at[id(i, j)], at[id(i + 1, j)]);
            }
            for (int i = 0; i <= kAround; ++i) {
                for (int j = start + 1; j <= kUp; ++j) up[side][i][j] = up[side][i][j - 1] + glm::distance(at[id(i, j)], at[id(i, j - 1)]);
                for (int j = start - 1; j >= 0; --j) up[side][i][j] = up[side][i][j + 1] - glm::distance(at[id(i, j)], at[id(i, j + 1)]);
            }
        }
    }
    vec2 look(int side, vec3 p) const
    {
        const float angle = std::atan2(p.x, side ? p.z : -p.z);
        const float x = std::clamp((angle / kPi + 0.5f) * kAround, 0.0f, kAround - 0.001f), y = std::clamp((p.y - kLow) / (kHigh - kLow) * kUp, 0.0f, kUp - 0.001f);
        const int i = static_cast<int>(x), j = static_cast<int>(y);
        const float fx = x - static_cast<float>(i), fy = y - static_cast<float>(j);
        const auto mix = [&](const auto& t) { return glm::mix(glm::mix(t[side][i][j], t[side][i + 1][j], fx), glm::mix(t[side][i][j + 1], t[side][i + 1][j + 1], fx), fy); };
        return {mix(across), mix(up)};
    }
};
const BodyTable& body_table()
{
    static const BodyTable table;
    return table;
}

Chart chart_of(vec3 p)
{
    const OnSleeve sleeve = on_sleeve(p);
    if (sleeve.distance < std::min(body(p), hood(p)) && sleeve.metres > 0.02f) return p.x > 0 ? RightSleeve : LeftSleeve;
    if (p.y > kNeck) {
        const vec3 n = glm::normalize(slope(hood, p));
        return n.x > 0.72f ? HoodRight : n.x < -0.72f ? HoodLeft : HoodMiddle;
    }
    return p.z < 0 ? Front : Back;
}
vec2 on_chart(Chart chart, vec3 p)
{
    switch (chart) {
        // Seen from outside, so that whatever is sewn on lies with its right side up: from the front his right is at the left.
        case Front: return body_table().look(0, p) * vec2(-1, 1);
        case Back: return body_table().look(1, p);
        case RightSleeve:
        case LeftSleeve: {
            const OnSleeve on = on_sleeve(p);
            return {(chart == RightSleeve ? 1.0f : -1.0f) * on.angle * sleeve_radius(on.metres), -on.metres};
        }
        case HoodMiddle: {             // a band over the head, from the forehead to the neck
            const float angle = std::atan2(p.z + 0.01f, p.y - 1.655f);
            return {-p.x * 1.08f, -0.155f * angle};
        }
        case HoodRight: return {-(p.z + 0.02f), p.y - 1.66f};
        default: return {p.z + 0.02f, p.y - 1.66f};
    }
}

// book-begin: looser
// How much larger the cloth is than the shape it was cut around. Folds are cloth that is too much: a coat that fits has none.
constexpr float kSleeveLong = 1.22f, kSleeveWide = 1.16f, kCuffWide = 0.68f, kCoatWide = 1.21f, kHoodLarge = 1.20f;
constexpr float kThread = 0.95f;       // the thread of a seam is shorter than the cloth, which therefore stands in small waves along it
glm::mat3 looser_at(vec3 p)
{
    const auto along = [](vec3 way, float times) { return (times - 1) * glm::outerProduct(way, way); };
    const OnSleeve on = on_sleeve(p);
    const vec3 n = glm::normalize(slope(shell, p));
    const float arm = smooth(0.02f, -0.02f, on.distance - std::min(body(p), hood(p))) * smooth(0.02f, 0.10f, on.metres), head = smooth(kNeck - 0.03f, kNeck + 0.05f, p.y);
    glm::mat3 m(1);
    if (arm > 0) {
        const vec3 down = slope([](vec3 q) { return on_sleeve(q).metres; }, p), flat = down - n * glm::dot(down, n), way = glm::length(flat) > 1e-3f ? glm::normalize(flat) : vec3(1, 0, 0);
        const float cuff = smooth(0.065f, 0.030f, -beyond_cuff(p));     // a tab holds it together at the wrist
        m += arm * (along(way, glm::mix(kSleeveLong, 1.0f, cuff)) + along(glm::cross(n, way), glm::mix(kSleeveWide, kCuffWide, cuff)));
    }
    const vec3 across = glm::cross(vec3(0, 1, 0), n), around = glm::length(across) > 0.1f ? glm::normalize(across) : vec3(1, 0, 0), up = glm::cross(n, around);
    const float rim = p.z < -0.04f ? smooth(0.02f, 0.07f, -before_face(p)) : 1.0f, below = smooth(1.42f, 1.25f, p.y);      // the shoulders fit, and so does the rim of the hood
    m += (1 - arm) * (1 - head) * below * along(around, kCoatWide) + (1 - arm) * head * rim * (along(around, kHoodLarge) + along(up, kHoodLarge));
    const auto sewn = [&](float away, vec3 way) { m += smooth(0.012f, 0.004f, std::abs(away)) * along(way, kThread); };
    if ((1 - arm) * (1 - head) > 0.5f) {
        if (p.y < 1.30f) sewn(p.z, up);                                 // at the sides
        sewn(p.y - (p.z < 0 ? 1.300f : 1.235f), around);                // the yoke
    }
    if (head > 0.8f) sewn(0.12f * (std::abs(glm::normalize(slope(hood, p)).x) - 0.72f), glm::normalize(glm::cross(n, vec3(1, 0, 0))));
    return m;
}
// book-end: looser

// ---- Sewing on ------------------------------------------------------------------------
struct Tailor {
    Oilskin coat;
    std::vector<Chart> chart;          // of each triangle of the cut
    std::vector<std::array<vec2, 3>> flat;   // its corners there

    explicit Tailor(float step)
    {
        coat.cut = cut_coat(step);
        for (const vec3& p : coat.cut.points) coat.cut.looser.push_back(looser_at(p));
        // Hems lie double, or threefold where a cord runs in them; the closure is three layers wide.
        for (const vec3& p : coat.cut.points) coat.cut.layers.push_back(std::abs(open_at(p)) < 0.035f ? (p.y > 1.72f ? 60.0f : 6.0f) : std::abs(p.x) < 0.032f && p.z < 0 && p.y < kNeck ? 5.0f : 1.0f);
        CoatPiece cloth{"oilskin", {}, {}};
        std::map<std::pair<uint32_t, Chart>, uint32_t> known;
        for (const glm::uvec3& t : coat.cut.triangles) {
            const Chart c = chart_of((coat.cut.points[t.x] + coat.cut.points[t.y] + coat.cut.points[t.z]) / 3.0f);
            chart.push_back(c);
            std::array<vec2, 3>& corners = flat.emplace_back();
            for (int k = 0; k < 3; ++k) corners[static_cast<size_t>(k)] = on_chart(c, coat.cut.points[t[k]]);
            if (c == RightSleeve || c == LeftSleeve) {   // a triangle over the seam: its corners all to one side
                const float around = 2 * kPi * sleeve_radius(-corners[0].y);
                for (size_t k = 1; k < 3; ++k) corners[k].x += around * std::round((corners[0].x - corners[k].x) / around);
            }
            for (int k = 0; k < 3; ++k) {
                const vec2 uv = to_uv(c, corners[static_cast<size_t>(k)]);
                auto [it, added] = known.try_emplace({t[k], c}, static_cast<uint32_t>(cloth.corners.size()));
                if (!added && glm::distance(cloth.corners[it->second].uv, uv) > 1e-4f) added = true, it->second = static_cast<uint32_t>(cloth.corners.size());
                if (added) cloth.corners.push_back({glm::uvec3(t[k]), {1, 0, 0}, 0, uv});
                cloth.indices.push_back(it->second);
            }
        }
        coat.pieces.push_back(std::move(cloth));
        for (uint32_t i = 0; i < coat.cut.points.size(); ++i) {
            const vec3 p = coat.cut.points[i];
            if (std::abs(p.x) < 0.045f && p.y > 1.80f && p.z > -0.10f && p.z < 0.03f) coat.crown.push_back(i);
            if (std::abs(beyond_cuff(p)) < 0.002f) coat.cuffs[p.x > 0].push_back(i);
            if (p.y > kNeck && std::abs(before_face(p)) < 0.002f) coat.opening.push_back(i);
        }
    }

    // The place `at` of the pattern, or the nearest there is.
    Sewn sew(Chart c, vec2 at, float above, vec2 uv) const
    {
        Sewn best{glm::uvec3(0), vec3(1, 0, 0), above, uv};
        float least = 1e9f;
        for (size_t i = 0; i < flat.size(); ++i) {
            if (chart[i] != c) continue;
            const vec2 a = flat[i][0], b = flat[i][1] - a, d = flat[i][2] - a, p = at - a;
            const float whole = b.x * d.y - b.y * d.x;
            if (std::abs(whole) < 1e-12f) continue;
            vec3 s;
            s.y = (p.x * d.y - p.y * d.x) / whole, s.z = (b.x * p.y - b.y * p.x) / whole, s.x = 1 - s.y - s.z;
            vec3 in = glm::max(s, vec3(0));
            in /= in.x + in.y + in.z;
            const float away = glm::distance(at, a + b * in.y + d * in.z);
            if (away < least) least = away, best.points = coat.cut.triangles[i], best.shares = in;
            if (least < 1e-6f) break;
        }
        return best;
    }

    // A strip or a flap: a net of (across + 1) x (up + 1) corners, f(u, v) = place in the pattern and height above it.
    void sheet_on(const std::string& material, Chart c, int across, int up, const std::function<vec3(float, float)>& f, const std::function<vec2(float, float)>& uv)
    {
        CoatPiece piece{material, {}, {}};
        for (int j = 0; j <= up; ++j) {
            for (int i = 0; i <= across; ++i) {
                const float u = static_cast<float>(i) / static_cast<float>(across), v = static_cast<float>(j) / static_cast<float>(up);
                const vec3 p = f(u, v);
                piece.corners.push_back(sew(c, vec2(p), p.z, uv(u, v)));
            }
        }
        const uint32_t row = static_cast<uint32_t>(across) + 1;
        for (uint32_t j = 0; j < static_cast<uint32_t>(up); ++j) {
            for (uint32_t i = 0; i < static_cast<uint32_t>(across); ++i) {
                const uint32_t a = j * row + i;
                piece.indices.insert(piece.indices.end(), {a, a + 1, a + row + 1, a, a + row + 1, a + row});
            }
        }
        coat.pieces.push_back(std::move(piece));
    }

    void snap(Chart c, vec2 at, float above)   // a press stud: a flat dome
    {
        CoatPiece piece{"snaps", {}, {}};
        constexpr int kSides = 12;
        const vec2 outline[] = {{0.0078f, 0.0f}, {0.0076f, 0.0022f}, {0.0060f, 0.0033f}, {0.0032f, 0.0030f}};   // a dent in its middle
        piece.corners.push_back(sew(c, at, above + 0.0026f, {0.5f, 0.5f}));
        for (const vec2 ring : outline) {
            for (int i = 0; i < kSides; ++i) {
                const float angle = 2 * kPi * static_cast<float>(i) / kSides;
                const vec2 way(std::cos(angle), std::sin(angle));
                piece.corners.push_back(sew(c, at + ring.x * way, above + ring.y, vec2(0.5f) + 40.0f * ring.x * way));
            }
        }
        for (uint32_t i = 0; i < kSides; ++i) {
            const uint32_t next = (i + 1) % kSides;
            for (uint32_t r = 0; r + 1 < std::size(outline); ++r) {
                const uint32_t a = 1 + r * kSides;
                piece.indices.insert(piece.indices.end(), {a + i, a + next, a + kSides + next, a + i, a + kSides + next, a + kSides + i});
            }
            const uint32_t last = 1 + (static_cast<uint32_t>(std::size(outline)) - 1) * kSides;
            piece.indices.insert(piece.indices.end(), {last + i, last + next, 0});
        }
        coat.pieces.push_back(std::move(piece));
    }

    void cord(Chart c, const std::vector<vec3>& path, float radius)   // path: place in the pattern, height of its middle
    {
        CoatPiece piece{"cord", {}, {}, 0};
        constexpr uint32_t kSides = 6;
        const std::vector<vec3> smooth_path = curve(path, 5);
        for (size_t k = 0; k < smooth_path.size(); ++k) {
            const vec3 along = glm::normalize(smooth_path[std::min(k + 1, smooth_path.size() - 1)] - smooth_path[k ? k - 1 : 0]), side = glm::normalize(glm::cross(along, vec3(0, 0, 1))), out = glm::cross(side, along);
            const float t = static_cast<float>(k) / static_cast<float>(smooth_path.size() - 1);
            const float r = radius * (t > 0.88f ? 1 + 1.2f * std::sin(kPi * (t - 0.88f) / 0.12f) : 1);   // a knot before its end
            for (uint32_t i = 0; i < kSides; ++i) {
                const float angle = 2 * kPi * static_cast<float>(i) / kSides;
                const vec3 p = smooth_path[k] + r * (std::cos(angle) * side + std::sin(angle) * out);
                piece.corners.push_back(sew(c, vec2(p), p.z, {static_cast<float>(i) / kSides, t * 8}));
            }
        }
        for (uint32_t k = 0; k + 1 < smooth_path.size(); ++k) {
            for (uint32_t i = 0; i < kSides; ++i) {
                const uint32_t a = k * kSides + i, b = k * kSides + (i + 1) % kSides;
                piece.indices.insert(piece.indices.end(), {a, b + kSides, b, a, a + kSides, b + kSides});
            }
        }
        coat.pieces.push_back(std::move(piece));
    }

    // book-begin: turned-in
    // Rims are turned in: the cloth goes round the edge, 2.5 mm thick, and ends as a band inside.
    void turn_in_rims()
    {
        CoatPiece edge{"oilskin", {}, {}, 0}, band{"oilskin", {}, {}, -1};
        std::map<std::pair<uint32_t, uint32_t>, int> uses = edge_uses(coat.cut.triangles);
        std::map<uint32_t, std::vector<std::pair<Chart, vec2>>> inwards;   // of each point of a rim: which way the cloth lies, by chart
        std::map<uint32_t, std::pair<Chart, vec2>> spot;
        const auto each_rim = [&](const auto& what) {
            for (size_t i = 0; i < flat.size(); ++i) {
                const glm::uvec3& t = coat.cut.triangles[i];
                for (size_t k = 0; k < 3; ++k) if (uses[std::minmax(t[static_cast<int>(k)], t[static_cast<int>((k + 1) % 3)])] == 1) what(i, k, (k + 1) % 3, (k + 2) % 3);
            }
        };
        each_rim([&](size_t i, size_t a, size_t b, size_t c) {
            const vec2 along = flat[i][b] - flat[i][a];
            if (glm::length(along) < 1e-5f) return;
            vec2 in = vec2(-along.y, along.x) / glm::length(along);
            if (glm::dot(in, flat[i][c] - flat[i][a]) < 0) in = -in;
            for (const size_t k : {a, b}) {
                const uint32_t point = coat.cut.triangles[i][static_cast<int>(k)];
                spot.try_emplace(point, chart[i], flat[i][k]);
                inwards[point].push_back({chart[i], in});
            }
        });
        constexpr float kRows[][2] = {{0, 0}, {0.0000f, -0.0013f}, {0.0010f, -0.0026f}, {0.0120f, -0.0034f}, {0.0300f, -0.0022f}};   // metres inwards, and above
        std::map<uint32_t, std::array<uint32_t, 2>> first;               // its corners in both pieces
        for (const auto& [point, ways] : inwards) {
            const Chart c = spot[point].first;
            const vec2 at = spot[point].second;
            vec2 in(0);
            for (const auto& [chart_there, way] : ways) if (chart_there == c) in += way;
            in = glm::length(in) > 1e-3f ? glm::normalize(in) : vec2(0, 1);
            first[point] = {static_cast<uint32_t>(edge.corners.size()), static_cast<uint32_t>(band.corners.size())};
            const vec2 uv = to_uv(c, at + in * 0.004f);
            for (int r = 0; r < 3; ++r) edge.corners.push_back(r == 0 ? Sewn{glm::uvec3(point), {1, 0, 0}, 0, uv} : sew(c, at + in * kRows[r][0], kRows[r][1], uv));
            for (int r = 2; r < 5; ++r) band.corners.push_back(sew(c, at + in * kRows[r][0], kRows[r][1], uv + 3.0f * in * kRows[r][0]));
        }
        each_rim([&](size_t i, size_t a, size_t b, size_t) {
            if (!first.contains(coat.cut.triangles[i][static_cast<int>(a)]) || !first.contains(coat.cut.triangles[i][static_cast<int>(b)])) return;
            const std::array<uint32_t, 2> p = first[coat.cut.triangles[i][static_cast<int>(a)]], q = first[coat.cut.triangles[i][static_cast<int>(b)]];
            for (uint32_t r = 0; r < 2; ++r) {
                edge.indices.insert(edge.indices.end(), {q[0] + r, p[0] + r, p[0] + r + 1, q[0] + r, p[0] + r + 1, q[0] + r + 1});
                band.indices.insert(band.indices.end(), {q[1] + r, p[1] + r, p[1] + r + 1, q[1] + r, p[1] + r + 1, q[1] + r + 1});
            }
        });
        coat.pieces.push_back(std::move(edge)), coat.pieces.push_back(std::move(band));
    }
    // book-end: turned-in

    void line_hood()                   // blue inside, where one looks into it
    {
        CoatPiece lining{"lining", {}, {}, -1};
        std::map<uint32_t, uint32_t> number;
        for (size_t i = 0; i < flat.size(); ++i) {
            const glm::uvec3& t = coat.cut.triangles[i];
            const vec3 middle = (coat.cut.points[t.x] + coat.cut.points[t.y] + coat.cut.points[t.z]) / 3.0f;
            if (chart[i] < HoodMiddle && !(chart[i] <= Back && middle.y > 1.455f)) continue;
            for (const int k : {0, 2, 1}) {
                const auto [it, added] = number.try_emplace(t[k], static_cast<uint32_t>(lining.corners.size()));
                if (added) lining.corners.push_back({glm::uvec3(t[k]), {1, 0, 0}, -0.0020f, flat[i][static_cast<size_t>(k)]});
                lining.indices.push_back(it->second);
            }
        }
        coat.pieces.push_back(std::move(lining));
    }
};

// Where the strips lie on the picture, in pixels: left, top, width, height.
struct Patch {
    int x, y, w, h;
    vec2 at(float u, float v) const { return vec2(static_cast<float>(x) + 3 + u * static_cast<float>(w - 6), static_cast<float>(y) + 3 + (1 - v) * static_cast<float>(h - 6)) / static_cast<float>(kPixels); }
};
constexpr Patch kPlacket{1970, 1112, 72, 934}, kFlaps[] = {{40, 1900, 190, 84}, {260, 1900, 190, 84}};
constexpr float kPlacketWide = 0.062f, kPlacketLow = -0.422f, kPlacketHigh = 0.500f;
constexpr vec2 kPocket(0.150f, -0.030f);                      // the middle of its flap's upper edge
constexpr float kFlapWide = 0.178f, kFlapHigh = 0.072f, kFlapTilt = 0.10f;

}   // namespace

// book-begin: sew
Oilskin sew_oilskin(float step, bool cloth_only)
{
    Tailor tailor(step);
    if (cloth_only) return std::move(tailor.coat);
    tailor.turn_in_rims();
    tailor.line_hood();
    // The front closes under a strip with seven press studs.
    const float outline[][2] = {{-0.5f, 0.0002f}, {-0.488f, 0.0026f}, {-0.30f, 0.0040f}, {0, 0.0046f}, {0.30f, 0.0042f}, {0.488f, 0.0032f}, {0.5f, 0.0002f}};   // share of its width, metres above
    tailor.sheet_on("oilskin", Front, 6, 62, [&](float u, float v) {
        const float* o = outline[std::lround(u * 6)];
        return vec3(o[0] * kPlacketWide, glm::mix(kPlacketLow, kPlacketHigh, v), o[1]);
    }, [&](float u, float v) { return kPlacket.at(outline[std::lround(u * 6)][0] + 0.5f, v); });
    for (int i = 0; i < 7; ++i) tailor.snap(Front, {-0.006f, glm::mix(0.455f, -0.330f, static_cast<float>(i) / 6)}, 0.0044f);
    // Two pockets under flaps, a little askew, each with a stud.
    for (int side = 0; side < 2; ++side) {
        const float s = side ? 1.0f : -1.0f;
        const auto place = [=](float u, float v) {
            const vec2 d((u - 0.5f) * kFlapWide, -(1 - v) * kFlapHigh * (1 - 0.10f * std::pow(std::abs(2 * u - 1), 6.0f)));
            return vec2(s * kPocket.x, kPocket.y) + vec2(d.x, d.y - s * kFlapTilt * d.x);
        };
        tailor.sheet_on("oilskin", Front, 9, 5, [&](float u, float v) {
            const float edge = std::min({u, 1 - u, v * 0.6f});
            return vec3(place(u, v), v > 0.99f ? 0.0002f : (edge < 0.001f ? 0.0005f : 0.0040f + 0.0035f * (1 - v)));
        }, [&](float u, float v) { return kFlaps[side].at(u, v); });
        tailor.snap(Front, place(0.5f, 0.30f), 0.0062f);
        // The cord that draws the hood together comes out beside the closure and hangs down.
        tailor.cord(Front, {{s * 0.052f, 0.515f, 0.000f}, {s * 0.053f, 0.505f, 0.006f}, {s * 0.056f, 0.470f, 0.005f}, {s * 0.060f, 0.42f, 0.005f}, {s * 0.058f, side ? 0.355f : 0.375f, 0.005f}}, 0.0024f);
    }
    return std::move(tailor.coat);
}
// book-end: sew

std::vector<Sewn> lie_on(const ClothCut& cut, const ClothCut& other)
{
    constexpr float kCell = 0.03f;
    const auto cell = [](vec3 p) { const glm::ivec3 c = glm::ivec3(glm::floor(p / kCell)); return std::tuple(c.x, c.y, c.z); };
    std::map<std::tuple<int, int, int>, std::vector<size_t>> cells;
    for (size_t i = 0; i < other.triangles.size(); ++i) {
        const glm::uvec3& t = other.triangles[i];
        cells[cell((other.points[t.x] + other.points[t.y] + other.points[t.z]) / 3.0f)].push_back(i);
    }
    std::vector<Sewn> places;
    for (const vec3 p : cut.points) {
        Sewn best;
        float least = 1e9f;
        for (int k = 0; k < 27; ++k) {
            const auto found = cells.find(cell(p + kCell * vec3(k % 3 - 1, k / 3 % 3 - 1, k / 9 - 1)));
            if (found == cells.end()) continue;
            for (const size_t i : found->second) {
                const glm::uvec3& t = other.triangles[i];
                const vec3 a = other.points[t.x], b = other.points[t.y] - a, c = other.points[t.z] - a, n = glm::cross(b, c);
                const float size = std::max(glm::dot(n, n), 1e-20f), y = glm::dot(glm::cross(p - a, c), n) / size, z = glm::dot(glm::cross(b, p - a), n) / size;
                vec3 in = glm::max(vec3(1 - y - z, y, z), vec3(0));
                in /= in.x + in.y + in.z;
                if (const float away = glm::distance(p, a + b * in.y + c * in.z); away < least) least = away, best = {t, in, 0, vec2(0)};
            }
        }
        places.push_back(best);
    }
    return places;
}

std::vector<vec3> cloth_normals(const ClothCut& cut, const std::vector<vec3>& points)
{
    std::vector<vec3> n(points.size(), vec3(0));
    for (const glm::uvec3& t : cut.triangles) {
        const vec3 big = glm::cross(points[t.y] - points[t.x], points[t.z] - points[t.x]);
        for (int k = 0; k < 3; ++k) n[t[k]] += big;
    }
    for (vec3& v : n) v = glm::length(v) > 1e-12f ? glm::normalize(v) : vec3(0, 1, 0);
    return n;
}
vec3 where(const Sewn& c, const std::vector<vec3>& points, const std::vector<vec3>& normals)
{
    vec3 p(0), n(0);
    for (int k = 0; k < 3; ++k) p += c.shares[k] * points[c.points[k]], n += c.shares[k] * normals[c.points[k]];
    return c.above == 0 ? p : p + c.above * glm::normalize(n);
}

// ---- Its pictures ------------------------------------------------------------------------
namespace {

struct Spot {
    float relief = 0;                  // millimetres
    vec3 color = vec3(0.66f, 0.385f, 0.036f);
    float roughness = 0.27f;
};
// Rubbed for years, by hands and other things: the gloss goes first, then the color.
void rub(Spot& s, float much) { s.roughness += 0.20f * much, s.color = glm::mix(s.color, vec3(0.70f, 0.52f, 0.20f), 0.55f * much); }
void soil(Spot& s, float much) { s.roughness += 0.10f * much, s.color *= glm::mix(vec3(1), vec3(0.42f, 0.33f, 0.30f), much); }
float line(float x, float wide) { return std::exp(-x * x / (wide * wide)); }
float ridge(float x) { return 1 - 2 * std::sqrt(x * x + 0.010f); }   // of noise: soft hills with sharp valleys between them
float stitches(float x, float along) { return -0.55f * line(x, 0.0011f) * smooth(0.12f, 0.3f, std::abs(std::fmod(std::abs(along), 0.0052f) / 0.0052f - 0.5f) * 2); }   // x: metres beside the thread
// The cloth lies double from an edge to `wide` metres, and is sewn down there.
float hem(float x, float along, float wide) { return 0.7f * smooth(wide + 0.0025f, wide - 0.0005f, x) + stitches(x - wide + 0.004f, along) - 0.5f * smooth(0.003f, 0, x); }
float seam(float x, float along) { return 0.6f * smooth(0.0125f, 0.0100f, x) * smooth(-0.0005f, 0.0015f, x) - 0.8f * line(x, 0.0014f) + stitches(x - 0.0075f, along); }
float fold_line(float x, float strength) { return strength * (1.1f * std::exp(-std::abs(x) / 0.004f)); }   // where it lay folded in the cupboard

// book-begin: coat-spot
Spot everywhere(vec3 p, float bent)       // weather and wear; `bent`: see bends()
{
    Spot s;
    s.relief += 0.35f * ridge(noise3(p * 13.0f, 41)) + 0.05f * noise3(p * 320.0f, 43) + 0.035f * noise3(p * 700.0f, 40);
    // Never one yellow: the sun has bleached it here, rain has run down it there.
    const float warm = noise3(p * vec3(5, 3, 5), 44), run = noise3(p * vec3(34, 3, 34), 50);
    s.color *= glm::mix(vec3(1.07f, 1.17f, 2.2f), vec3(0.92f, 0.76f, 0.60f), saturate(0.5f + 1.3f * warm)) * (1 - 0.16f * smooth(0.1f, 0.5f, run));
    s.roughness += 0.09f * noise3(p * vec3(9, 4, 9), 45) + 0.05f * noise3(p * 23.0f, 46) - 0.05f * smooth(0.95f, 0.60f, p.y);
    s.roughness += 0.10f * smooth(0.25f, 0.6f, noise3(p * vec3(6, 14, 6), 47));
    // Ridges are rubbed, and dirt stays in the valleys.
    const float speckle = 0.65f + 0.7f * noise3(p * 90.0f, 52);
    rub(s, smooth(10, 50, bent) * speckle), soil(s, 0.60f * smooth(8, 50, -bent) * speckle);
    const float low = smooth(kHem + 0.22f, kHem, p.y);
    soil(s, 0.45f * low * smooth(-0.1f, 0.5f, noise3(p * 14.0f, 48)) + 0.6f * smooth(0.50f, 0.60f, noise3(p * 62.0f, 49)) * low);   // splashed from the street
    return s;
}

Spot spot_at(Chart chart, vec2 m, vec3 p, float bent)
{
    const OnSleeve sleeve = on_sleeve(p);
    const bool on_arm = chart == RightSleeve || chart == LeftSleeve, on_body = chart == Front || chart == Back;
    Spot s = everywhere(p, bent);
    // Hems and seams.
    if (on_body) {
        s.relief += hem(p.y - kHem, m.x, 0.030f);
        const float side = std::abs(body_table().look(chart == Back, vec3(1, p.y, 0)).x) - std::abs(m.x);
        if (chart == Front) s.relief += seam(side, m.y);
        const float armhole = sleeve.distance + 0.004f;
        if (p.y > 1.12f) s.relief += seam(armhole, m.y + m.x);
        const float neck = kNeck - p.y;
        s.relief += seam(neck, m.x);
        // A yoke over the shoulders, loose below: it stands off a little.
        const float yoke = m.y - (chart == Back ? 0.235f : 0.300f);
        s.relief += 1.6f * smooth(-0.0010f, 0.0010f, yoke) + stitches(yoke - 0.006f, m.x);
        soil(s, 0.22f * line(yoke + 0.002f, 0.005f));
        // Folded twice across and once along, since it was sold.
        const float strength = 0.5f + 0.5f * noise3(p * 7.0f, 51);
        s.relief += fold_line(m.y + 0.21f, 0.8f * strength) - fold_line(m.y - 0.11f, 0.7f * strength) + fold_line(std::abs(m.x) - 0.215f, 0.7f * strength);
    }
    if (chart == Front) {              // pockets: a bag sewn on below each flap
        const vec2 q((std::abs(m.x) - kPocket.x), m.y - kPocket.y + kFlapTilt * (std::abs(m.x) - kPocket.x));
        const float in = std::min({0.084f - std::abs(q.x), q.y + 0.215f, 0.004f - q.y});
        s.relief += 1.5f * smooth(-0.0008f, 0.0012f, in) + stitches(in - 0.0045f, q.x + q.y);
        soil(s, 0.25f * line(in + 0.002f, 0.004f)), rub(s, 0.35f * line(in - 0.002f, 0.003f) * smooth(0, 0.06f, -q.y));
    }
    if (on_arm) {
        s.relief += hem(-beyond_cuff(p), m.x, 0.026f);
        s.relief += seam((kPi - std::abs(sleeve.angle)) * sleeve_radius(sleeve.metres), sleeve.metres);
    }
    if (chart >= HoodMiddle) {
        const float rim = p.z < -0.04f ? -before_face(p) : 1.0f;
        s.relief += hem(rim, m.x + m.y, 0.022f) + 0.9f * std::sqrt(std::max(1 - std::pow((rim - 0.011f) / 0.0045f, 2.0f), 0.0f));   // the cord runs inside
        const float side = std::abs(glm::normalize(slope(hood, p)).x) - 0.72f;
        s.relief += seam(0.12f * std::abs(side), m.y);
    }
    return s;
}
// book-end: coat-spot


// Each pixel of the pattern that cloth lies on, once: what(pixel, chart, metres on the chart, the number of the triangle, the shares of its three corners).
template <class F> void each_pixel(const Oilskin& coat, const F& what)
{
    std::vector<uint8_t> known(kAll, 0);
    const CoatPiece& cloth = coat.pieces[0];
    for (const uint8_t sure : {uint8_t{2}, uint8_t{1}}) {     // first what is inside of a triangle, then a rim of three pixels, for whoever looks at the picture from farther away
        for (size_t i = 0; i < cloth.indices.size(); i += 3) {
            vec2 a[3];
            vec3 middle(0);
            for (size_t k = 0; k < 3; ++k) {
                const Sewn& c = cloth.corners[cloth.indices[i + k]];
                a[k] = c.uv * static_cast<float>(kPixels) - 0.5f, middle += coat.cut.points[c.points.x] / 3.0f;
            }
            const Chart chart = chart_of(middle);
            const vec2 b = a[1] - a[0], c = a[2] - a[0];
            const float whole = b.x * c.y - b.y * c.x;
            if (std::abs(whole) < 1e-9f) continue;
            const vec2 low = glm::min(glm::min(a[0], a[1]), a[2]) - 3.0f, high = glm::max(glm::max(a[0], a[1]), a[2]) + 3.0f;
            for (int y = std::max(static_cast<int>(low.y), 0); y <= std::min(static_cast<int>(high.y), kPixels - 1); ++y) {
                for (int x = std::max(static_cast<int>(low.x), 0); x <= std::min(static_cast<int>(high.x), kPixels - 1); ++x) {
                    const vec2 d = vec2(x, y) - a[0];
                    const float v = (d.x * c.y - d.y * c.x) / whole, w = (b.x * d.y - b.y * d.x) / whole, u = 1 - v - w;
                    if (known[pixel_at(x, y)] || (sure == 2 && std::min({u, v, w}) < -1e-4f)) continue;
                    known[pixel_at(x, y)] = 1;
                    what(pixel_at(x, y), chart, vec2(static_cast<float>(x) + 0.5f - static_cast<float>(kPlaces[chart].x), static_cast<float>(kPlaces[chart].y) - static_cast<float>(y) - 0.5f) / 1000.0f, i, vec3(u, v, w));
                }
            }
        }
    }
}
template <class T> T blend(const Oilskin& coat, const std::vector<T>& of_points, size_t i, vec3 shares)
{
    T sum(0);
    for (size_t k = 0; k < 3; ++k) sum += shares[static_cast<int>(k)] * of_points[coat.pieces[0].corners[coat.pieces[0].indices[i + k]].points.x];
    return sum;
}

// How much the cloth is bent at each point, in 1 / metres of radius: above 0 on a ridge, below in a valley.
std::vector<float> bends(const Worn& w)
{
    std::vector<float> sum(w.points.size(), 0), count = sum;
    for (const auto& [edge, uses] : edge_uses(w.coat.cut.triangles)) {
        const vec3 d = w.points[edge.second] - w.points[edge.first];
        const float bend = glm::dot(w.normals[edge.second] - w.normals[edge.first], d) / std::max(glm::dot(d, d), 1e-8f);
        for (const uint32_t p : {edge.first, edge.second}) sum[p] += bend, count[p] += 1;
    }
    for (size_t i = 0; i < sum.size(); ++i) sum[i] /= std::max(count[i], 1.0f);
    return sum;
}

// book-begin: folds-into-picture
// What the fine cloth has and the drawn one has not: for each pixel the direction in which the fine one looks, seen from the drawn one.
std::vector<vec3> folds_between(const Worn& drawn, const Worn& fine)
{
    std::vector<vec3> looks(kAll, vec3(0));
    each_pixel(fine.coat, [&](size_t pixel, Chart, vec2, size_t i, vec3 shares) { looks[pixel] = glm::normalize(blend(fine.coat, fine.normals, i, shares)); });
    // Which way the picture lies on the drawn cloth, as the renderer will find it (MikkTSpace).
    const CoatPiece& cloth = drawn.coat.pieces[0];
    std::vector<vec3> right(cloth.corners.size(), vec3(0)), up = right;
    for (size_t i = 0; i < cloth.indices.size(); i += 3) {
        const Sewn *c[3] = {&cloth.corners[cloth.indices[i]], &cloth.corners[cloth.indices[i + 1]], &cloth.corners[cloth.indices[i + 2]]};
        const vec2 a = c[1]->uv - c[0]->uv, b = c[2]->uv - c[0]->uv;
        const vec3 p = drawn.points[c[1]->points.x] - drawn.points[c[0]->points.x], q = drawn.points[c[2]->points.x] - drawn.points[c[0]->points.x];
        const float whole = a.x * b.y - a.y * b.x;
        if (std::abs(whole) < 1e-12f) continue;
        for (size_t k = 0; k < 3; ++k) right[cloth.indices[i + k]] += (p * b.y - q * a.y) * std::copysign(1.0f, whole), up[cloth.indices[i + k]] -= (q * a.x - p * b.x) * std::copysign(1.0f, whole);
    }
    std::vector<vec3> tilts(kAll, vec3(0, 0, 1));
    each_pixel(drawn.coat, [&](size_t pixel, Chart, vec2, size_t i, vec3 shares) {
        if (looks[pixel] == vec3(0)) return;
        glm::mat3 frame(0);
        for (size_t k = 0; k < 3; ++k) {
            const uint32_t corner = cloth.indices[i + k];
            const vec3 n = drawn.normals[cloth.corners[corner].points.x], t = glm::normalize(right[corner] - n * glm::dot(right[corner], n) + vec3(1e-9f)), b = glm::cross(n, t);
            frame += shares[static_cast<int>(k)] * glm::mat3(t, b * std::copysign(1.0f, glm::dot(b, up[corner])), n);
        }
        const vec3 seen = glm::inverse(frame) * looks[pixel];
        tilts[pixel] = glm::normalize(vec3(vec2(seen), std::max(seen.z, 0.25f)));
    });
    return tilts;
}
// book-end: folds-into-picture

}   // namespace

// book-begin: paint-pattern
// Painted through the pattern: each triangle is laid flat on the picture, and each pixel under it asks what the coat is
// like at that place.
void oilskin_pictures(const Worn& drawn, const Worn& fine, const std::filesystem::path& folder, uint32_t mistake)
{
    std::vector<Spot> spots(kAll);
    std::vector<uint8_t> known(kAll, 0);
    std::vector<float> bent(kAll, 0);
    std::vector<vec3> tilts = folds_between(drawn, fine);
    for (vec3& t : tilts) if (mistake == 634) t.y = -t.y;
    const std::vector<float> all_bends = bends(fine);
    each_pixel(fine.coat, [&](size_t pixel, Chart, vec2, size_t i, vec3 shares) { bent[pixel] = blend(fine.coat, all_bends, i, shares); });
    each_pixel(drawn.coat, [&](size_t pixel, Chart chart, vec2 metres, size_t i, vec3 shares) {
        spots[pixel] = spot_at(chart, metres, blend(drawn.coat, drawn.coat.cut.points, i, shares), bent[pixel]), known[pixel] = 1;
    });
    const auto strip = [&](const Patch& patch, vec2 metres, vec3 at) {
        for (int y = patch.y; y < patch.y + patch.h; ++y) {
            for (int x = patch.x; x < patch.x + patch.w; ++x) {
                const vec2 m = vec2(static_cast<float>(x - patch.x - 3) / static_cast<float>(patch.w - 6), 1 - static_cast<float>(y - patch.y - 3) / static_cast<float>(patch.h - 6)) * metres;
                const float edge = std::min({m.x, metres.x - m.x, m.y});
                Spot s = everywhere(at + vec3(m, 0), 0);
                s.relief += hem(edge, m.x + m.y, 0.009f);
                rub(s, 0.7f * smooth(0.004f, 0, edge));
                spots[pixel_at(x, y)] = s, known[pixel_at(x, y)] = 1;
            }
        }
    };
    strip(kPlacket, {kPlacketWide, kPlacketHigh - kPlacketLow}, {0, kHem, -0.3f});
    for (const Patch& flap : kFlaps) strip(flap, {kFlapWide, kFlapHigh}, {flap.x > 100 ? 0.1f : -0.1f, 0.95f, -0.3f});

    std::vector<uint8_t> color(kAll * 4, 255), relief(kAll * 4, 255), orm(kAll * 4, 255);
    for (int y = 0; y < kPixels; ++y) {
        for (int x = 0; x < kPixels; ++x) {
            const size_t pixel = pixel_at(x, y);
            const Spot& s = spots[pixel];
            const auto height = [&](int i, int j) { return i >= 0 && j >= 0 && i < kPixels && j < kPixels && known[pixel_at(i, j)] ? spots[pixel_at(i, j)].relief : s.relief; };
            const vec2 slope(-(height(x + 1, y) - height(x - 1, y)) / 2, (height(x, y + 1) - height(x, y - 1)) / 2);   // millimetres by pixels of a millimetre
            const vec3 n = glm::normalize(vec3(vec2(tilts[pixel]) + slope * tilts[pixel].z, tilts[pixel].z));
            for (size_t k = 0; k < 3; ++k) {
                color[pixel * 4 + k] = byte(to_srgb(saturate(s.color[static_cast<int>(k)])));
                relief[pixel * 4 + k] = byte(n[static_cast<int>(k)] * 0.5f + 0.5f);
            }
            orm[pixel * 4 + 1] = byte(std::clamp(s.roughness, 0.18f, 0.75f)), orm[pixel * 4 + 2] = 0;
        }
    }
    paint_into(folder);
    save("oilskin_base.jpg", kPixels, kPixels, color, 92);
    save("oilskin_normal.jpg", kPixels, kPixels, relief, 94);
    save("oilskin_orm.jpg", kPixels, kPixels, orm, 90);
}
// book-end: paint-pattern

void oilskin_materials()
{
    file.material({.name = "oilskin", .base = "oilskin_base.jpg", .normal = "oilskin_normal.jpg", .orm = "oilskin_orm.jpg", .both_sides = true});
    file.material({.name = "lining", .color = vec3(0.022f, 0.034f, 0.075f), .roughness = 0.62f, .both_sides = true});
    file.material({.name = "snaps", .color = vec3(0.70f, 0.67f, 0.60f), .roughness = 0.42f, .metallic = 1});
    file.material({.name = "cord", .color = vec3(0.50f, 0.47f, 0.40f), .roughness = 0.85f});
}

}   // namespace alley
