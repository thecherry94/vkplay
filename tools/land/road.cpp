// Country roads: asphalt that was laid thirty years ago, four to five metres wide. It is highest in the middle, so that water runs off, a little lower where wheels go, and
// crumbles along its rim, where gravel lies and grass comes in. Its picture (road_floor) repeats every twelve metres; what one would recognise again, patches, seams that were filled with
// tar and cracks, lies on it as thin meshes, each in its own place.
#include "canvas.h"
#include "home.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>

namespace land {

namespace {

constexpr float kPictureWide = 5.9f, kPictureHalf = 2.4f, kRepeats = 11.8f;     // metres that the picture shows across, half of the asphalt in it, and metres along the road
constexpr float kShoulder = 0.55f;                                              // beside the asphalt, on each side

struct Road {
    std::vector<vec2> way;
    std::vector<float> along;               // of each point, in metres from the first
    float half;
    // Some points of it and the box around them: most questions are about places far away from it.
    struct Piece { size_t first, last; vec2 low, high; bool on_foot; };
    std::vector<Piece> pieces;
};

Road made(const std::vector<vec2>& way, float wide, bool on_foot)
{
    Road r{way, {0}, wide / 2, {}};
    for (size_t i = 0; i + 1 < way.size(); ++i) r.along.push_back(r.along.back() + glm::distance(way[i], way[i + 1]));
    for (size_t i = 0; i + 1 < way.size(); i += 8) {
        Road::Piece p{i, std::min(i + 8, way.size() - 1), vec2(1e9f), vec2(-1e9f), on_foot};
        for (size_t k = p.first; k <= p.last; ++k) p.low = glm::min(p.low, way[k]), p.high = glm::max(p.high, way[k]);
        p.on_foot = on_foot || glm::distance(glm::clamp(kHamlet, p.low, p.high), kHamlet) < 170;
        r.pieces.push_back(p);
    }
    return r;
}

std::vector<Road>& all_roads()
{
    static std::vector<Road> all = {made(valley_road(), 4.8f, false)};
    return all;
}

struct OnRoad { float side = 1e9f, along = 0; };        // metres from its middle, to the right > 0
OnRoad beside(const Road& r, vec2 at, float within, bool only_on_foot = false)
{
    OnRoad best{within, 0};
    for (const Road::Piece& p : r.pieces) {
        if (only_on_foot && !p.on_foot) continue;
        const vec2 off = glm::max(glm::max(p.low - at, at - p.high), vec2(0));
        if (std::max(off.x, off.y) >= std::abs(best.side)) continue;
        for (size_t i = p.first; i < p.last; ++i) {
            const vec2 way = r.way[i + 1] - r.way[i], to = at - r.way[i];
            const float length = r.along[i + 1] - r.along[i], s = std::clamp(glm::dot(to, way) / std::max(length * length, 1e-9f), 0.0f, 1.0f), away = glm::length(to - s * way);
            if (away < std::abs(best.side)) best = {way.x * to.y - way.y * to.x > 0 ? away : -away, r.along[i] + s * length};
        }
    }
    return best;
}

vec2 on_road(const Road& r, float along, vec2& way)
{
    const auto point = [&](float a) {
        a = std::clamp(a, 0.0f, r.along.back());
        const size_t i = std::clamp<size_t>(static_cast<size_t>(std::ranges::upper_bound(r.along, a) - r.along.begin()), 1, r.way.size() - 1) - 1;
        return glm::mix(r.way[i], r.way[i + 1], (a - r.along[i]) / std::max(r.along[i + 1] - r.along[i], 1e-6f));
    };
    way = glm::normalize(point(along + 1.5f) - point(along - 1.5f));
    return point(along);
}
vec2 right_of(vec2 way) { return {-way.y, way.x}; }

// How much further out than usual the asphalt ends there, in metres. The same in the picture and in the mesh.
float rim_at(float along, float side)
{
    const float v = along / kRepeats, which = side > 0 ? 0.5f : 5.5f;
    return 0.085f * noise2({v * 6, which}, 6, 0, 881) + 0.045f * noise2({v * 21, which}, 21, 0, 882) + 0.020f * noise2({v * 77, which}, 77, 0, 883) - 0.02f;
}
float wheels_at(float side) { return std::exp(-std::pow((std::abs(side) - 0.86f) / 0.34f, 2.0f)); }     // narrow roads are driven in the middle

// book-begin: road-height
// Metres above the ground: a crown, two shallow ruts, a rim a finger thick, and a shoulder of gravel that goes under the grass.
float profile(const Road& r, float along, float side)
{
    const float s = std::abs(side) * kPictureHalf / r.half, out = std::abs(side) - r.half - rim_at(along, side);
    const float asphalt = 0.105f - 0.0112f * std::min(s, 2.5f) * std::min(s, 2.5f) - 0.010f * wheels_at(side) + 0.007f * noise2({along / 2.9f, side / 1.4f}, 0, 0, 884) - 0.012f * ramp(-0.40f, 0.0f, out);
    const float shoulder = 0.006f + 0.016f * noise2({along / 0.9f, side / 0.4f}, 0, 0, 885) - 0.11f * ramp(0.26f, 0.58f, out);
    return glm::mix(asphalt, shoulder, ramp(-0.012f, 0.045f, out));
}
// Where two roads meet, the later one goes under the rim of the one that was there before.
float road_height(size_t which, float along, float side, vec2 at)
{
    const std::vector<Road>& all = all_roads();
    float high = profile(all[which], along, side);
    for (size_t i = 0; i < which; ++i) {
        const OnRoad b = beside(all[i], at, 4);
        if (std::abs(b.side) < 3.9f) high = glm::mix(high, profile(all[i], b.along, b.side) - 0.018f, ramp(all[i].half + 0.35f, all[i].half + 0.05f, std::abs(b.side)));
    }
    return road_on_land(at, high);
}
// book-end: road-height

struct Laid { vec3 at; vec2 way; };
Laid laid(size_t which, float along, float side)
{
    vec2 way;
    const vec2 on = on_road(all_roads()[which], along, way), at = on + right_of(way) * side;
    return {{at.x, road_height(which, along, side, at), at.y}, way};
}

void upwards(MeshData& m)               // whichever way its rows ran
{
    set_normals(m, 80);
    for (size_t i = 0; i < m.indices.size(); i += 3) {
        const vec3 a = m.vertices[m.indices[i]].position, b = m.vertices[m.indices[i + 1]].position, c = m.vertices[m.indices[i + 2]].position;
        if (glm::cross(b - a, c - a).y < 0) std::swap(m.indices[i + 1], m.indices[i + 2]);
    }
    for (Vertex& v : m.vertices) if (v.normal.y < 0) v.normal = -v.normal;
}
void rows_of(MeshData& m, uint32_t row, uint32_t rows)
{
    for (uint32_t j = 0; j + 1 < rows; ++j) for (uint32_t i = 0; i + 1 < row; ++i) m.indices.insert(m.indices.end(), {j * row + i, j * row + i + 1, (j + 1) * row + i + 1, j * row + i, (j + 1) * row + i + 1, (j + 1) * row + i});
}

// From `from` to `to` metres along it.
MeshData surface(size_t which, float from, float to, float step, const std::vector<float>& inner, float lower = 0)
{
    const float half = all_roads()[which].half;
    std::vector<float> sides;
    for (const float s : inner) sides.push_back(s * half / kPictureHalf);
    for (const float s : {half - 0.16f, half - 0.05f, half + 0.04f, half + 0.16f, half + 0.34f, half + kShoulder}) sides.push_back(s);
    std::vector<float> across;
    for (size_t i = sides.size(); i-- > 0;) if (sides[i] > 0) across.push_back(-sides[i]);
    across.insert(across.end(), sides.begin(), sides.end());
    MeshData m;
    const int rows = std::max(static_cast<int>(std::ceil((to - from) / step)), 1) + 1;
    for (int j = 0; j < rows; ++j) {
        const float along = glm::mix(from, to, static_cast<float>(j) / static_cast<float>(rows - 1));
        for (const float s : across) {
            // The rim of the mesh follows that of the picture.
            const float near_rim = ramp(half - 0.4f, half - 0.05f, std::abs(s)) * ramp(half + 0.5f, half + 0.2f, std::abs(s)), side = s + (s > 0 ? 1.0f : -1.0f) * near_rim * rim_at(along, s);
            const Laid l = laid(which, along, side);
            const float shown = std::abs(side) < half ? side * kPictureHalf / half : side + (side > 0 ? kPictureHalf - half : half - kPictureHalf);
            m.vertices.push_back({l.at - vec3(0, lower, 0), {}, {0.5f + shown / kPictureWide, along / kRepeats}});
        }
    }
    rows_of(m, static_cast<uint32_t>(across.size()), static_cast<uint32_t>(rows));
    upwards(m);
    return m;
}

// ---- What has been mended, and what has not ------------------------------------------------------------------------

// A line on the road through places (along, side), `wide(t)` metres wide, its middle `high` above the asphalt.
MeshData line_on(size_t which, const std::vector<vec2>& path, const std::function<float(float)>& wide, float high)
{
    MeshData m;
    for (size_t i = 0; i < path.size(); ++i) {
        const vec2 to = path[std::min(i + 1, path.size() - 1)] - path[i > 0 ? i - 1 : 0], out = vec2(-to.y, to.x) / std::max(glm::length(to), 1e-6f);
        const float w = wide(static_cast<float>(i) / static_cast<float>(path.size() - 1)) / 2;
        for (const float s : {-1.0f, 0.0f, 1.0f}) {
            const vec2 p = path[i] + out * (s * w);
            m.vertices.push_back({laid(which, p.x, p.y).at + vec3(0, s == 0 ? high : 0.0012f, 0), {}, p / 1.6f});
        }
    }
    rows_of(m, 3, static_cast<uint32_t>(path.size()));
    upwards(m);
    return m;
}

// Wanders from a to b, both (along, side).
std::vector<vec2> wandering(Rng& rng, vec2 a, vec2 b, float strays, float step)
{
    const vec2 way = b - a, out = vec2(-way.y, way.x) / glm::length(way);
    const int n = std::max(static_cast<int>(glm::length(way) / step), 2);
    const float seed = 100 * rng.unit(), length = glm::length(way);
    std::vector<vec2> path;
    for (int i = 0; i <= n; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(n), x = t * length;
        path.push_back(a + way * t + out * strays * (noise2({x / 1.3f, seed}, 0, 0, 886) + 0.45f * noise2({x / 0.35f, seed}, 0, 0, 887) + 0.2f * noise2({x / 0.11f, seed}, 0, 0, 888)));
    }
    return path;
}

// A piece of younger asphalt, from low to high (along, side), and the tar around it.
void patch(size_t which, Rng& rng, vec2 low, vec2 high, float apart, MeshData& asphalt, MeshData& tar)
{
    const float seed = 100 * rng.unit();
    const vec2 size = high - low, offset(rng.unit(), rng.unit());
    const auto n = glm::max(glm::ivec2(glm::ceil(size / apart)), glm::ivec2(2));
    const auto at = [&](vec2 t) {
        const vec2 edge = 0.020f * vec2(noise2({t.y * size.y / 0.3f, seed + 9 * t.x}, 0, 0, 889), noise2({t.x * size.x / 0.3f, seed + 9 * t.y}, 0, 0, 889));
        return low + size * t + edge;
    };
    MeshData m;
    for (int j = 0; j <= n.y; ++j) {
        for (int i = 0; i <= n.x; ++i) {
            const vec2 t = vec2(i, j) / vec2(n), p = at(t);
            const float in = std::min({t.x * size.x, (1 - t.x) * size.x, t.y * size.y, (1 - t.y) * size.y});
            m.vertices.push_back({laid(which, p.x, p.y).at + vec3(0, 0.002f + 0.005f * ramp(0, 0.2f, in), 0), {}, p / 1.6f + offset});
        }
    }
    rows_of(m, static_cast<uint32_t>(n.x) + 1, static_cast<uint32_t>(n.y) + 1);
    upwards(m);
    append(asphalt, m);
    std::vector<vec2> around;
    const vec2 corners[] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, 0}};
    for (int k = 0; k < 4; ++k) {
        const float length = glm::length((corners[k + 1] - corners[k]) * size);
        const int steps = std::max(static_cast<int>(length / (0.6f * apart)), 1);
        for (int i = k ? 1 : 0; i <= steps; ++i) around.push_back(at(glm::mix(corners[k], corners[k + 1], static_cast<float>(i) / static_cast<float>(steps))));
    }
    append(tar, line_on(which, around, [&](float t) { return 0.040f + 0.034f * noise2({t * 40, seed}, 0, 0, 890); }, 0.0095f));
}

struct Mended { MeshData road, patches, tar, cracks; };

// One stretch: `fine` where somebody walks.
void mend(size_t which, float from, float to, bool fine, Mended& all)
{
    const Road& r = all_roads()[which];
    Rng rng(static_cast<uint64_t>(from * 10) + 7919 * which + 31);
    const float half = r.half, step = fine ? 0.10f : 0.8f, apart = fine ? 0.30f : 1.2f;
    for (float a = from + rng.in(2, 14); a < to - 4; a += rng.in(9, 26)) {
        const float u = rng.unit(), s = rng.in(-half + 0.5f, half - 1.4f);
        if (u < 0.52f) patch(which, rng, {a, s}, {a + rng.in(0.5f, 2.6f), s + rng.in(0.45f, 1.1f)}, apart, all.patches, all.tar);
        else if (u < 0.66f) patch(which, rng, {a, -half + 0.12f}, {a + rng.in(0.45f, 0.7f), half - 0.12f}, apart, all.patches, all.tar);                  // a pipe goes across
        else if (u < 0.80f) patch(which, rng, {a, s}, {std::min(a + rng.in(6, 22), to - 1), s + rng.in(0.42f, 0.60f)}, apart, all.patches, all.tar);        // and one along it
        else if (rng.unit() < 0.6f) patch(which, rng, {a, s > 0 ? half - rng.in(0.6f, 1.0f) : -half + 0.03f}, {a + rng.in(2, 5), s > 0 ? half - 0.03f : -half + rng.in(0.6f, 1.0f)}, apart, all.patches, all.tar);
    }
    // Cracks that frost has opened from side to side, most of them filled with tar, and long ones beside the wheels.
    for (float a = from + rng.in(1, 6); a < to - 1; a += rng.in(3.5f, 13)) {
        const float begins = rng.unit() < 0.6f ? -half + 0.05f : rng.in(-half + 0.3f, 0), ends = rng.unit() < 0.6f ? half - 0.05f : rng.in(0.3f, half - 0.3f);
        const std::vector<vec2> path = wandering(rng, {a, begins}, {a + rng.in(-0.6f, 0.6f), ends}, 0.16f, step);
        const float seed = 100 * rng.unit();
        if (rng.unit() < 0.55f) append(all.tar, line_on(which, path, [&](float t) { return 0.045f + 0.024f * noise2({t * 17, seed}, 0, 0, 891); }, 0.0055f));
        else if (fine) append(all.cracks, line_on(which, path, [&](float t) { return 0.010f + 0.008f * noise2({t * 23, seed}, 0, 0, 892); }, 0.0014f));
    }
    for (float a = from + rng.in(0, 9); a < to - 9; a += rng.in(6, 21)) {
        const float s = (rng.unit() < 0.5f ? -1.0f : 1.0f) * (rng.unit() < 0.45f ? rng.in(0, 0.25f) : rng.in(1.2f, half - 0.35f)), seed = 100 * rng.unit();
        const std::vector<vec2> path = wandering(rng, {a, s}, {a + rng.in(2.5f, 9), s + rng.in(-0.3f, 0.3f)}, 0.09f, step);
        if (rng.unit() < 0.40f) append(all.tar, line_on(which, path, [&](float t) { return 0.045f + 0.024f * noise2({t * 31, seed}, 0, 0, 891); }, 0.0055f));
        else if (fine) {
            append(all.cracks, line_on(which, path, [&](float t) { return (0.011f + 0.008f * noise2({t * 31, seed}, 0, 0, 892)) * std::min(1.0f, 6 * std::min(t, 1 - t) + 0.15f); }, 0.0014f));
            for (int side_cracks = static_cast<int>(rng.next() % 4); side_cracks-- > 0;) {
                const vec2 on = path[rng.next() % path.size()];
                append(all.cracks, line_on(which, wandering(rng, on, on + vec2(rng.in(-0.7f, 0.7f), rng.in(0.25f, 0.8f) * (rng.unit() < 0.5f ? -1.0f : 1.0f)), 0.05f, step), [](float t) { return 0.008f * (1.1f - t); }, 0.0014f));
            }
        }
    }
}

// ---- Beside it --------------------------------------------------------------------------------------------------------

// book-begin: verge
// Grass that is low at the rim, where wheels and the mower come, and tall before the field. It stands along the road, not along the field, and overlaps with what grows there: so the squares of which both consist end nowhere in steps.
void verge(size_t which, float from, float to)
{
    const Road& r = all_roads()[which];
    Rng rng(static_cast<uint64_t>(from * 10) + 104729 * which + 77);
    const auto free = [&](vec2 at, float along, float reach) {
        for (size_t i = 0; i < all_roads().size(); ++i) if (i != which && std::abs(beside(all_roads()[i], at, 9).side) < all_roads()[i].half + reach) return false;
        const OnRoad own = beside(r, at, 9);                // on the inside of a bend the next piece may be closer
        return std::abs(own.side) > r.half + reach - 0.08f && along >= 0 && std::abs(beside_track(at).across) > 1.35f + reach && clear_of_buildings(at, 0.2f);
    };
    for (float along = from; along < to; along += 0.90f) {
        for (const float side : {-1.0f, 1.0f}) {
            for (const float out : {0.62f, 1.40f, 2.20f}) {
                vec2 way;
                const float wavy = 0.16f * noise2({along / 2.6f, side * 3}, 0, 0, 893), a = along + rng.in(-0.04f, 0.04f);
                const vec2 on = on_road(r, a, way), at = on + right_of(way) * (side * (r.half + out + wavy));
                if (!free(at, a, out < 1 ? 0.25f : 0.7f)) continue;
                if (const Acre acre = field_at(at); out > 1 && (ground_at(at) != Ground::Wild || acre.crop == Crop::Meadow || acre.edge < 0.4f)) continue;        // it grows there by itself (places.cpp)
                const float ends = std::min(along - from, to - along);       // where nobody walks any more it is the picture's turn
                const float tall = glm::mix(0.72f, 2.3f, ramp(0.5f, 2.7f, out)) * (1 + 0.28f * noise2(at / 3.7f, 0, 0, 894)) * glm::mix(0.15f, 1.0f, ramp(0.0f, 16.0f, ends));
                stand("short grass", short_grass(rng.next()), on_slope(at, 1, glm::degrees(std::atan2(-way.y, way.x)) + 180.0f * static_cast<float>(rng.next() % 2), tall, {}), 0.4f);
            }
        }
    }
    // What has come over the rim, and gravel that wheels have thrown out.
    for (float along = from; along < to; along += rng.in(0.07f, 0.23f)) {
        const float side = rng.unit() < 0.5f ? -1.0f : 1.0f, comes = 0.16f + 0.14f * noise2({along / 1.9f, side * 6}, 0, 0, 895), out = rim_at(along, side) + comes + 0.24f * rng.unit() * rng.unit(), u = rng.unit();
        const Laid l = laid(which, along, side * (r.half + out));
        const vec2 at(l.at.x, l.at.z);
        if (!free(at, along, 0.02f)) continue;
        const float yaw = glm::degrees(std::atan2(-l.way.y, l.way.x)) + (side > 0 ? 90.0f : -90.0f) + rng.in(-28, 28);
        const Clump kind = u < 0.42f ? Clump::Beside : u < 0.62f ? Clump::Turf : u < 0.75f ? Clump::Plantain : u < 0.86f ? Clump::Rye : u < 0.96f ? Clump::Clover : Clump::Dandelion;
        stand("clump", clump_mesh(kind, rng.next()), {.at = l.at - vec3(0, 0.004f, 0), .turn = turned(kind == Clump::Beside ? yaw : rng.in(0, 360)), .scale = vec3(rng.in(0.5f, 1.0f))}, 0.35f);
    }
    for (float along = from; along < to; along += rng.in(0.10f, 0.7f)) {
        const float side = rng.unit() < 0.5f ? -1.0f : 1.0f, out = rng.unit() < 0.75f ? rng.in(-0.10f, 0.30f) : -rng.in(0.1f, 0.9f);
        const Laid l = laid(which, along, side * (r.half + out));
        if (!free({l.at.x, l.at.z}, along, out < 0 ? -9.0f : 0.0f)) continue;
        stand("grit", gravel_mesh(rng.next()), {.at = l.at, .turn = turned(rng.in(0, 360)), .scale = vec3(rng.in(0.7f, 1.1f))});
    }
}
// book-end: verge

}   // namespace

// Where a lake stands in the valley its road only leads through the hamlet, and at both ends into the water, where boats are let in.
static std::vector<vec2> on_dry_land(const std::vector<vec2>& way)
{
    std::vector<vec2> dry;
    for (const vec2 p : way) if (!under_water(p, -1)) dry.push_back(p);
    return dry;
}
const std::vector<vec2>& valley_road()
{
    static const std::vector<vec2> way = on_dry_land(smooth({{-1500, -1180}, {-1180, -1010}, {-850, -960}, {-560, -900}, {-330, -800}, {-190, -770}, {-92, -768}, {30, -790}, {190, -770}, {420, -830}, {700, -870}, {980, -1000}, {1300, -1040}, {1600, -1120}}));
    return way;
}

void road(const std::vector<vec2>& way, float wide, bool on_foot) { all_roads().push_back(made(way, wide, on_foot)); }

float beside_roads(vec2 at, float within)
{
    float best = within;
    for (const Road& r : all_roads()) best = std::min(best, std::abs(beside(r, at, best + r.half).side) - r.half);
    return best;
}
float from_walked_roads(vec2 at)
{
    float best = 1e9f;
    for (const Road& r : all_roads()) best = std::min(best, std::abs(beside(r, at, best, true).side));
    return best;
}
void beside_walked_roads(float out, float step, const std::function<void(vec2 at, vec2 way)>& each)
{
    for (const Road& r : all_roads()) {
        for (const Road::Piece& p : r.pieces) {
            if (!p.on_foot) continue;
            for (float along = r.along[p.first]; along < r.along[p.last]; along += step) {
                vec2 way;
                const vec2 on = on_road(r, along, way);
                for (const float side : {-1.0f, 1.0f}) if (const vec2 at = on + right_of(way) * (side * (r.half + out)); beside_roads(at, out) > out - 0.3f) each(at, way);
            }
        }
    }
}

void roads()
{
    file().tangents["road"] = [](const Vertex& v) {
        const vec2 at(v.position.x, v.position.z);
        const Road* nearest = &all_roads()[0];
        float best = 1e9f;
        for (const Road& r : all_roads()) if (const float side = std::abs(beside(r, at, best).side); side < best) best = side, nearest = &r;
        vec2 way;
        on_road(*nearest, beside(*nearest, at, 1e9f).along, way);
        const vec3 across(-way.y, 0, way.x);
        return glm::vec4(glm::normalize(across - v.normal * glm::dot(v.normal, across)), -1);
    };
    Mended all;
    for (size_t which = 0; which < all_roads().size(); ++which) {
        const Road& r = all_roads()[which];
        for (size_t i = 0; i < r.pieces.size();) {
            const bool on_foot = r.pieces[i].on_foot;
            const float from = r.along[r.pieces[i].first];
            while (i < r.pieces.size() && r.pieces[i].on_foot == on_foot) ++i;
            const float to = r.along[r.pieces[i - 1].last];
            if (on_foot) append(all.road, surface(which, from, to, 0.45f, {0, 0.30f, 0.58f, 0.86f, 1.14f, 1.45f, 1.80f, 2.10f}));
            else append(all.road, surface(which, std::max(from - 1, 0.0f), std::min(to + 1, r.along.back()), 4, {0, 1.2f}, 0.008f));
            mend(which, from, to, on_foot, all);
            if (on_foot) verge(which, from, to);
        }
    }
    file().object("road", {{"road", all.road}, {"road patch", all.patches}, {"bitumen", all.tar}, {"crack", all.cracks}});
}

// ---- Its picture ----------------------------------------------------------------------------------------------------------

// Seen from above, from verge to verge. Asphalt bleaches: what is left to see are the stones in it, polished pale where wheels go; dirt stays along the rim.
void road_floor()
{
    const Strewn stones(1050, 2100, 896), plates(30, 60, 897), crumbs(300, 600, 898);
    Canvas c(2048, 4096, kPictureWide, [&](vec2 p) -> std::pair<float, vec3> {
        const vec2 uv = p / vec2(kPictureWide, kRepeats);
        const float side = p.x - kPictureWide / 2, out = std::abs(side) - kPictureHalf - rim_at(p.y, side), wheels = wheels_at(side), broad = fbm2(uv * vec2(5, 10), 5, 10, 4, 899), patchy = fbm2(uv * vec2(31, 62), 31, 62, 3, 900);
        if (out > 0.06f) {                      // gravel and soil, and at the very edge the ground of the meadow
            const float edge = ramp(0.12f, 0.46f, out + 0.16f * patchy), grain = crumbs.grains(uv);
            return {-0.010f + 0.007f * grain + 0.005f * patchy, glm::mix(glm::mix(vec3(0.150f, 0.118f, 0.082f), vec3(0.235f, 0.195f, 0.145f), saturate(0.5f + 1.4f * patchy)), vec3(0.076f, 0.053f, 0.034f), 0.94f * edge) * (0.55f + 0.7f * grain)};
        }
        const Strewn::Nearest one = stones.nearest(uv);
        const float stone = ramp(0.52f, 0.30f, one.first), worn = saturate(0.55f + 0.45f * wheels + 0.9f * patchy);
        const vec3 of = one.number < 0.10f ? vec3(0.300f, 0.290f, 0.265f) : one.number < 0.30f ? vec3(0.088f, 0.087f, 0.088f) : one.number < 0.42f ? vec3(0.200f, 0.165f, 0.130f) : vec3(0.170f, 0.166f, 0.158f);
        vec3 color = 1.08f * glm::mix(vec3(0.096f, 0.093f, 0.088f), of, stone * worn) * (1 + 0.26f * broad + 0.16f * patchy + 0.15f * wheels - 0.10f * std::exp(-10 * side * side));
        float high = 0.0011f * stone * worn + 0.0022f * patchy;
        // Tired asphalt breaks into pieces as large as a hand, most where wheels go.
        const float tired = ramp(0.26f, 0.44f, fbm2(uv * vec2(3, 9), 3, 9, 4, 901) + 0.12f * wheels + 0.14f * ramp(-0.55f, -0.15f, out));
        if (tired > 0) {
            const Strewn::Nearest piece = plates.nearest(uv + 0.22f * vec2(noise2(uv * vec2(70, 140), 70, 140, 902), noise2(uv * vec2(70, 140), 70, 140, 903)) / vec2(plates.across, plates.down));
            const float gap = tired * ramp(0.055f, 0.015f, piece.second - piece.first) * ramp(0.35f, 0.75f, piece.number + piece.other);
            color *= 1 - 0.72f * gap, high -= 0.0035f * gap;
        }
        const float dirt = saturate(ramp(-0.50f, 0.02f, out) * (0.55f + 1.5f * patchy) + 0.25f * ramp(0.1f, 0.5f, broad)), moss = ramp(-0.22f, -0.02f, out) * ramp(0.05f, 0.35f, patchy + 0.5f * broad);
        color = glm::mix(color, vec3(0.205f, 0.168f, 0.120f), 0.55f * dirt);
        color = glm::mix(color, vec3(0.070f, 0.088f, 0.030f), 0.6f * moss);
        return {high - 0.004f * ramp(-0.05f, 0.05f, out), color * (1 - 0.35f * ramp(-0.02f, 0.05f, out))};
    });
    Rng rng(904);
    static constexpr vec3 kinds[] = {{0.330f, 0.300f, 0.245f}, {0.270f, 0.250f, 0.210f}, {0.220f, 0.210f, 0.190f}, {0.170f, 0.165f, 0.155f}, {0.270f, 0.210f, 0.145f}, {0.140f, 0.138f, 0.136f}};
    for (int i = 0; i < 42000; ++i) {
        const float sideways = rng.unit() < 0.5f ? -1.0f : 1.0f, along = rng.unit() * kRepeats, off = rng.unit() < 0.86f ? 0.02f + 0.40f * rng.unit() * (0.4f + 0.6f * rng.unit()) : -1.2f * rng.unit() * rng.unit(), side = sideways * (kPictureHalf + rim_at(along, sideways) + off);
        if (off < 0 && rng.unit() < 0.6f) continue;
        c.stone({side + kPictureWide / 2, along}, off < 0 ? rng.in(0.004f, 0.010f) : std::clamp(0.0080f * std::exp(1.1f * (rng.unit() + rng.unit() + rng.unit() - 1.5f)), 0.004f, 0.026f), rng.in(0.25f, 0.5f), rng.in(0.05f, 0.3f), rng.unit() < 0.25f, kinds[rng.next() % 6] * rng.in(0.80f, 1.12f), rng);
    }
    for (int i = 0; i < 5200; ++i) {
        const float sideways = rng.unit() < 0.5f ? -1.0f : 1.0f, off = rng.unit() < 0.9f ? rng.in(0.05f, 0.55f) : -1.5f * rng.unit(), light = rng.in(0.7f, 1.15f);
        const bool green = off > 0.1f && rng.unit() < 0.45f;
        const vec3 of = light * (green ? glm::mix(vec3(0.060f, 0.120f, 0.026f), vec3(0.135f, 0.165f, 0.050f), rng.unit()) : glm::mix(vec3(0.200f, 0.163f, 0.105f), vec3(0.36f, 0.290f, 0.155f), rng.unit()));
        c.straw({sideways * (kPictureHalf + off) + kPictureWide / 2, rng.unit() * kRepeats}, rng.in(0, 2 * kPi), rng.in(0.015f, 0.09f), rng.in(0.0018f, 0.0036f), of, 1.15f * of, rng);
    }
    c.write("land_road", 0.45f);

    // Asphalt of a few years: darker, and its stones still have their skin of tar.
    const Strewn fresh(290, 290, 905);
    Canvas young(1024, 1024, 1.6f, [&](vec2 p) -> std::pair<float, vec3> {
        const vec2 uv = p / 1.6f;
        const Strewn::Nearest one = fresh.nearest(uv);
        const float stone = ramp(0.55f, 0.28f, one.first), patchy = fbm2(uv * 9.0f, 9, 9, 4, 906);
        return {0.0017f * stone + 0.0020f * patchy, glm::mix(vec3(0.064f, 0.062f, 0.059f), one.number < 0.16f ? vec3(0.195f, 0.188f, 0.172f) : vec3(0.122f, 0.119f, 0.114f), stone * saturate(0.75f + patchy)) * (1 + 0.35f * patchy)};
    });
    young.write("land_road_patch", 0.35f);
}

}   // namespace land
