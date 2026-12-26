// Houses and barns. Walls with their holes and roofs are made for each of them; all that repeats is a part (parts.cpp), set into the holes or along an edge.
#include "outskirts.h"

#include "../paint.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <functional>
#include <map>
#include <vector>

namespace land {

void face(MeshData& m, const vec3 (&p)[4], const vec2 (&t)[4])
{
    const vec3 across = glm::cross(p[2] - p[0], p[3] - p[1]);
    if (glm::length(across) < 1e-8f) return;
    const auto first = static_cast<uint32_t>(m.vertices.size());
    for (int k = 0; k < 4; ++k) m.vertices.push_back({p[k], glm::normalize(across), t[k]});
    if (glm::length(glm::cross(p[1] - p[0], p[2] - p[0])) > 1e-9f) m.indices.insert(m.indices.end(), {first, first + 1, first + 2});
    if (glm::length(glm::cross(p[2] - p[0], p[3] - p[0])) > 1e-9f) m.indices.insert(m.indices.end(), {first, first + 2, first + 3});
}

// book-begin: walls
// A wall in the plane z = 0 from x = -half to half and from `low` up to `top(x)`, which has a corner at x = 0 at most. All edges of holes are drawn through from side to side, so that
// neighbouring pieces share their corners and no ray slips through between them.
MeshData wall(float half, float low, const std::function<float(float)>& top, const std::vector<Hole>& holes, float uv, vec2 offset)
{
    std::vector<float> xs = {-half, 0, half}, ys = {low};
    for (const Hole& h : holes) xs.insert(xs.end(), {h.x - h.w / 2, h.x + h.w / 2}), ys.insert(ys.end(), {h.y, h.y + h.h});
    std::ranges::sort(xs), std::ranges::sort(ys);
    MeshData m;
    for (size_t i = 0; i + 1 < xs.size(); ++i) {
        const float a = xs[i], b = xs[i + 1], x = (a + b) / 2;
        if (b - a < 1e-4f) continue;
        for (size_t j = 0; j < ys.size(); ++j) {
            const float y0 = ys[j], a1 = std::min(j + 1 < ys.size() ? ys[j + 1] : 1e9f, top(a)), b1 = std::min(j + 1 < ys.size() ? ys[j + 1] : 1e9f, top(b)), y = (y0 + std::min(a1, b1)) / 2;
            if (std::max(a1, b1) - y0 < 1e-4f) continue;
            if (std::ranges::any_of(holes, [&](const Hole& h) { return std::abs(x - h.x) < h.w / 2 && y > h.y && y < h.y + h.h; })) continue;
            const vec3 p[4] = {{a, std::min(y0, a1), 0}, {b, std::min(y0, b1), 0}, {b, b1, 0}, {a, a1, 0}};
            vec2 t[4];
            for (int k = 0; k < 4; ++k) t[k] = vec2(p[k].x, -p[k].y) / uv + offset;
            face(m, p, t);
        }
    }
    return m;
}
// book-end: walls

// The four sides of a house: which way each looks, and half its width.
namespace {
struct Side { float turn, half, out; bool gable; };
std::array<Side, 4> sides_of(float wide, float deep) { return {{{0, wide / 2, deep / 2, false}, {90, deep / 2, wide / 2, true}, {180, wide / 2, deep / 2, false}, {-90, deep / 2, wide / 2, true}}}; }
}   // namespace

constexpr float kRow = 0.16f, kTilesWide = 2.7f;
constexpr int kRowsInPicture = 16;

// Old rafters have given way: the ridge hangs a little, and no row is straight.
static float sagging(const RoofShape& r, float x, float up, uint32_t seed)       // up: 0 at the eaves, 1 at the ridge
{
    const float t = 2 * x / r.wide;
    return -(0.045f + 0.006f * r.wide / 3) * (1 - t * t) * (0.25f + 0.75f * up) + 0.012f * noise2({x * 0.6f, up * 3}, 0, 0, seed);
}

// book-begin: roof
// Each row of tiles lies with its lower edge on the row below: two slopes like saws. That is where the shadows between the rows come from, and the teeth along the verge.
MeshData tiles(const RoofShape& r, uint32_t seed)
{
    MeshData m;
    const float half = r.wide / 2 + r.verge, run = r.deep / 2 + r.over, length = run * std::sqrt(1 + r.steep * r.steep);
    const int rows = static_cast<int>(std::lround(length / kRow)), across = std::max(static_cast<int>(half * 2 / 0.9f), 2);
    for (const float side : {1.0f, -1.0f}) {
        const vec3 up = glm::normalize(vec3(0, r.steep, -side)), out = glm::normalize(vec3(0, 1, side * r.steep));
        const auto point = [&](float x, float row, float lifted) {
            const float t = row / static_cast<float>(rows);
            return vec3(x, r.eaves - r.over * r.steep + kThick, side * run) + up * (t * length) + out * lifted + vec3(0, sagging(r, x, t, seed), 0);
        };
        const vec2 offset(0.37f * static_cast<float>(seed % 7), side > 0 ? 0.0f : 0.5f);
        for (int j = 0; j < rows; ++j) {
            const float low = static_cast<float>(j), v = 1 - (low) / kRowsInPicture, own = 0.19f * r.tooth * noise2({low * 0.7f, 3.5f}, 0, 0, seed + 1);
            for (int i = 0; i < across; ++i) {
                const float a = side * (2 * half * static_cast<float>(i) / static_cast<float>(across) - half), b = side * (2 * half * static_cast<float>(i + 1) / static_cast<float>(across) - half);
                const vec2 ua = vec2(a * side / kTilesWide, v) + offset, ub = vec2(b * side / kTilesWide, v) + offset, one(0, -1.0f / kRowsInPicture);
                const vec3 p[4] = {point(a, low, 0.010f + r.tooth + own), point(b, low, 0.010f + r.tooth + own), point(b, low + 1, 0.010f), point(a, low + 1, 0.010f)};
                const vec2 t[4] = {ua, ub, ub + one, ua + one};
                face(m, p, t);
                const vec3 q[4] = {point(a, low, j == 0 ? -0.03f : 0.004f), point(b, low, j == 0 ? -0.03f : 0.004f), p[1], p[0]};
                const vec2 dark(0, 0.05f / kRowsInPicture);
                const vec2 s[4] = {ua, ub, ub - dark, ua - dark};
                face(m, q, s);
            }
        }
    }
    return m;
}
// book-end: roof

// What carries them: boards seen from below, and a board along each verge.
void under_roof(Kit& kit, const RoofShape& r, const char* wood)
{
    const float half = r.wide / 2 + r.verge, run = r.deep / 2 + r.over, ridge = r.eaves + r.steep * r.deep / 2;
    MeshData under;
    for (const float side : {1.0f, -1.0f}) {
        const vec3 low(0, r.eaves - r.over * r.steep, side * run), top(0, ridge, 0), x(side * half, 0, 0), lift(0, 0.10f, 0);
        const float length = glm::distance(low, top);
        const vec3 p[4] = {low + x, low - x, top - x, top + x};
        const vec2 t[4] = {{0, 0}, {0, 2 * half / 1.2f}, {length / 1.2f, 2 * half / 1.2f}, {length / 1.2f, 0}};
        face(under, p, t);
        const vec3 q[4] = {low - x, low + x, low + x + lift, low - x + lift};          // the board that the lowest tiles rest on
        const vec2 s[4] = {{0, 0}, {0, 2 * half / 1.2f}, {0.08f, 2 * half / 1.2f}, {0.08f, 0}};
        face(under, q, s);
        for (const float e : {1.0f, -1.0f}) kit.add(wood, beam(vec3(e * half, 0.035f, 0) + low - vec3(0, 0.02f, side * 0.02f), vec3(e * half, 0.035f, 0) + top, 0.026f, 0.23f));
    }
    kit.add(wood, under);
}

void along_the_roof(const Spot& s, const RoofShape& r, const char* roof, uint64_t seed, const std::vector<vec2>& pipes)       // pipes: x, and 1 for the front or -1 for the back
{
    const float half = r.wide / 2 + r.verge, run = r.over + 0.101f, y = r.eaves - r.over * r.steep - 0.01f, ridge = r.eaves + r.steep * r.deep / 2;
    for (const float side : {1.0f, -1.0f}) {
        const float turns = side > 0 ? 0.0f : 180.0f, z = side * (r.deep / 2);
        const int n = static_cast<int>(std::lround(r.wide / kEaves));
        for (int i = 0; i < n; ++i) stand("eaves", eaves_piece(r.steep), s.place({r.wide * ((static_cast<float>(i) + 0.5f) / static_cast<float>(n) - 0.5f), r.eaves, z}, turns, {r.wide / static_cast<float>(n) / kEaves, 1, 1}));
        const vec3 left(-side * half, y, z + side * run);
        Place long_one = s.place(left, turns, {2 * half, 1, 1});
        long_one.turn = long_one.turn * glm::angleAxis(-0.004f, vec3(0, 0, 1));
        stand("gutter", gutter(), long_one);
        for (const float e : {0.0f, 1.0f}) stand("gutter end", gutter_end(), s.place(left + vec3(side * 2 * half * e, -0.004f * 2 * half * e, 0), turns));
    }
    for (const vec2 p : pipes) {
        const float turns = p.y > 0 ? 0.0f : 180.0f, z = p.y * (r.deep / 2 + run);
        const vec3 middle(p.x, y - 0.03f, z), wall_at(p.x, 0, p.y * (r.deep / 2 + run - 0.52f));
        stand("downpipe", downpipe_top(), s.place(middle, turns));
        const vec2 g = s.ground({wall_at.x, wall_at.z});
        const float ground = floor_height(g) - s.at.y, from = ground + 1.0f, to = middle.y - 0.77f;
        stand("downpipe", downpipe(), s.place({wall_at.x, from, wall_at.z}, turns, {1, to - from, 1}));
        stand("downpipe", downpipe_foot(), s.place({wall_at.x, ground, wall_at.z}, turns));
    }
    const int pieces = static_cast<int>(std::lround(2 * half / kRidge));
    for (int i = 0; i < pieces; ++i) {
        const float each = 2 * half / static_cast<float>(pieces), a = -half + each * static_cast<float>(i), high = sagging(r, a, 1, static_cast<uint32_t>(seed)), next = sagging(r, a + each, 1, static_cast<uint32_t>(seed));
        Place one = s.place({a, ridge + kThick + high, 0}, 0, {each / kRidge, 1, 1});
        one.turn = one.turn * glm::angleAxis((next - high) / each, vec3(0, 0, 1));
        stand("ridge", ridge_piece(roof), one);
    }
}

// A row of stones along the foot of a wall, which looks to +Z.
void plinth(Kit& kit, Rng& rng, float half, float low, float high, const mat4& by)
{
    for (float x = -half - 0.035f; x < half + 0.03f;) {
        float wide = rng.in(0.55f, 1.05f);
        if (half + 0.035f - x - wide < 0.4f) wide = half + 0.035f - x;
        kit.add("sandstone", bar({x + 0.003f, low, -0.10f}, {x + wide - 0.003f, high, 0.035f + rng.in(-0.004f, 0.004f)}, 0.010f, false), by);
        x += wide;
    }
}

static mat4 beside(const Side& side) { return glm::rotate(mat4(1), glm::radians(side.turn), vec3(0, 1, 0)) * glm::translate(mat4(1), {0, 0, side.out}); }

// Seven kinds, all of this valley, and three barns.
const HouseKind kHouses[7] = {
    {12.4f, 8.6f, 5.55f, 1.06f, "wall white", "roof red", true, Paint::Green, Paint::None, false, true, 3, -0.15f, 8901},
    {9.6f, 8.2f, 3.00f, 1.15f, "wall cream", "roof red", false, Paint::None, Paint::Green, true, true, 2, 0.90f, 8911},
    {12.4f, 9.2f, 5.60f, 0.95f, "wall ochre", "roof brown", true, Paint::Brown, Paint::Brown, false, false, 3, 0.10f, 8921},
    {10.2f, 8.6f, 5.45f, 1.05f, "wall green", "roof red", false, Paint::None, Paint::None, true, true, 2, -1.10f, 8931},
    {13.5f, 9.6f, 3.10f, 1.10f, "wall white", "roof brown", true, Paint::Brown, Paint::Green, true, false, 2, 1.30f, 8941},
    {10.8f, 8.4f, 3.00f, 1.08f, "wall grey", "roof brown", false, Paint::Blue, Paint::Blue, false, true, 1, -0.80f, 8951},
    {9.6f, 7.8f, 5.50f, 1.12f, "wall cream", "roof brown", false, Paint::Green, Paint::Brown, false, true, 3, 0.95f, 8961}};
const BarnKind kBarns[3] = {{15.0f, 9.0f, 4.5f, 1.00f, "roof brown", 118, 8902}, {12.0f, 8.4f, 4.3f, 0.96f, "roof red", 0, 8912}, {17.0f, 10.0f, 4.6f, 0.92f, "roof brown", 97, 8922}};

float door_height(const HouseKind& h) { return 0.05f + kStep * static_cast<float>(h.steps); }

namespace {

// Planks of all widths side by side, never quite touching, from `low` up to `top(x)`, and none before a hole.
void boarding(Kit& kit, const char* wood, Rng& rng, float half, const std::function<float(float)>& low, const std::function<float(float)>& top, const std::vector<Hole>& holes, const mat4& by)
{
    for (float x = -half; x < half - 0.02f;) {
        const float wide = std::min(rng.in(0.15f, 0.24f), half - x), from = x, to = x + wide - rng.in(0.003f, 0.012f), out = rng.in(-0.003f, 0.004f);
        x += wide;
        std::vector<vec2> spans = {{low((from + to) / 2) + rng.in(-0.012f, 0.012f), 1e3f}};
        for (const Hole& h : holes) {
            if (to < h.x - h.w / 2 || from > h.x + h.w / 2) continue;
            std::vector<vec2> left;
            for (const vec2 span : spans) {
                if (h.y > span.x + 0.05f) left.push_back({span.x, std::min(span.y, h.y)});
                if (h.y + h.h < span.y) left.push_back({std::max(span.x, h.y + h.h), span.y});
            }
            spans = left;
        }
        for (const vec2 span : spans) {
            const float highest = std::max(top(from), top(to));
            if (span.x > std::min(top(from), top(to)) - 0.03f) continue;
            const float up = std::min(span.y, highest + 1);
            MeshData plank = bar({from, span.x, -0.024f + out}, {to, up, out});
            if (span.y > highest) for (Vertex& v : plank.vertices) if (v.position.y > up - 1e-3f) v.uv.y += (up - top(v.position.x)) / 1.2f, v.position.y = top(v.position.x);
            kit.add(wood, plank, by);
        }
    }
}

}   // namespace

void build_house(const Spot& s, const HouseKind& h)
{
    static std::map<uint64_t, int> known;               // walls and roof of each kind
    const auto [body, isnew] = known.try_emplace(h.seed);
    Rng rng(h.seed), own(h.seed + 1), here(static_cast<uint64_t>(std::llround(10 * s.at.x + 80000)) * 7919 + static_cast<uint64_t>(std::llround(10 * s.at.z + 80000)));
    const RoofShape roof = {h.wide, h.deep, h.eaves, h.steep, 0.50f, 0.22f};
    const float ridge = h.eaves + h.steep * h.deep / 2;
    Kit kit;
    const auto sides = sides_of(h.wide, h.deep);
    for (int k = 0; k < 4; ++k) {
        const Side& side = sides[static_cast<size_t>(k)];
        const bool front = k == 0, back = k == 2;
        std::vector<Hole> holes;
        const auto open = [&](Window kind, float x, float y, bool shut, bool flowers) {
            const vec2 size = window_size(kind);
            holes.push_back({x, y, size.x, size.y});
            const vec3 where = vec3(turned(side.turn) * vec3(x, y, side.out));
            const int behind = static_cast<int>(kind == Window::Attic ? (here.unit() < 0.5f ? 7u : here.next() % 7) : here.next() % 7);        // nobody cleans the panes of an attic
            stand("window", window(kind, behind, h.stone), s.place(where, side.turn));
            if (shut && h.shutters != Paint::None) stand("shutters", shutters(kind, h.shutters), s.place(where, side.turn));
            if (flowers) stand("flower box", flower_box(), s.place(where + turned(side.turn) * vec3(0, 0.01f, 0), side.turn));
        };
        const int columns = std::max(static_cast<int>((2 * side.half - 0.6f) / (side.gable ? 2.9f : 2.45f)), 1);
        const float apart = (2 * side.half - 0.5f) / static_cast<float>(columns);
        const bool vine_here = side.gable;                  // the lower windows of a gable leave room for one
        for (int floor = 0; floor < (h.eaves > 4.6f ? 2 : 1); ++floor) {
            const float y = 0.92f + 2.78f * static_cast<float>(floor);
            for (int i = 0; i < columns; ++i) {
                float x = (static_cast<float>(i) + 0.5f - 0.5f * static_cast<float>(columns)) * apart + rng.in(-0.12f, 0.12f);
                if (vine_here && columns == 2) x = (i ? 2.1f : -2.1f) + rng.in(-0.08f, 0.08f);
                if (front && floor == 0 && std::abs(x - h.door_at) < 1.45f) continue;
                if (front && floor == 0 && std::abs(x - h.door_at) < 2.05f) x = h.door_at + (x > h.door_at ? 2.05f : -2.05f);        // its shutters need room beside the door
                if (std::abs(x) > side.half - 0.85f) continue;
                if (back && rng.unit() < 0.15f) continue;                   // rooms look to the yard
                if (back && rng.unit() < 0.3f) open(Window::Small, x, y + 0.55f, false, false);
                else open(Window::Tall, front && floor == 1 && std::abs(x - h.door_at) < 1.0f ? h.door_at : x, y, !back, front && floor == 1 && i % 2 == 0 && here.unit() < 0.7f);
            }
        }
        if (front) {
            holes.push_back({h.door_at, 0, kDoor.x, kDoor.y});
            const float z = side.out;
            stand("front door", front_door(h.door), s.place({h.door_at, 0, z}));
            stand("door steps", door_steps(h.steps), s.place({h.door_at, -0.02f, z + 0.02f}));
            if (h.porch) stand("porch", porch(), s.place({h.door_at, -0.42f, z}));
            stand("lamp", lamp_at_door(), s.place({h.door_at - 1.00f, 2.16f, z}));
            stand("letter box", letter_box(), s.place({h.door_at - 1.08f, 1.10f, z}));
        }
        std::vector<Hole> above;                            // in the gable
        if (side.gable) {
            const size_t before = holes.size();
            for (const float x : {-1.05f, 1.05f}) if (h.steep * (side.half - 1.05f - 0.6f) > 1.9f) open(Window::Attic, x, h.eaves + 0.55f, false, false);
            holes.push_back({0, ridge - 1.25f, 0.34f, 0.42f});              // for bats and swallows
            above.assign(holes.begin() + static_cast<std::ptrdiff_t>(before), holes.end());
        }
        if (!isnew) continue;
        const auto top = [&](float x) { return side.gable ? h.eaves + h.steep * (side.half - std::abs(x)) + 0.02f : h.eaves + 0.02f; };
        kit.add(h.wall, wall(side.half, -0.04f, top, holes, 1.8f, {own.unit(), own.unit()}), beside(side));
        plinth(kit, own, side.half, -1.4f, 0.0f, beside(side));
        if (side.gable && h.boarded) {
            for (Hole& a : above) if (a.w > 0.5f) a = {a.x, a.y - 0.14f, a.w + 0.28f, a.h + 0.28f};         // their frames stay free
            boarding(kit, "wood brown", own, side.half, [&](float) { return h.eaves - 0.12f; }, [&](float x) { return top(x) - 0.03f; }, above, beside({side.turn, side.half, side.out + 0.045f, true}));
            kit.add("wood brown", bar({-side.half, h.eaves - 0.17f, 0.0f}, {side.half, h.eaves - 0.13f, 0.075f}), beside(side));       // where the rain drips off
        }
        if (side.gable) kit.add("iron", bar({-0.2f, ridge - 1.3f, -0.4f}, {0.2f, ridge - 0.8f, -0.35f}, 0, false), beside(side));      // dark behind the hole
    }
    // The chimney goes through the ridge, and zinc keeps the water out around it.
    const float at_x = 0.21f * h.wide, high = ridge + kThick;
    if (isnew) {
        under_roof(kit, roof, "wood brown");
        kit.add(h.roof, tiles(roof, static_cast<uint32_t>(h.seed)));
        for (const float side : {1.0f, -1.0f}) {
            const vec3 down = glm::normalize(vec3(0, -h.steep, side)), foot(at_x, high + 0.040f, 0);
            kit.add("zinc", beam(foot, foot + down * 0.62f, 0.92f, 0.008f));
            for (const float e : {1.0f, -1.0f}) kit.add("zinc", beam(foot + vec3(e * 0.335f, 0.07f, 0), foot + vec3(e * 0.335f, 0.07f, 0) + down * 0.42f, 0.010f, 0.16f));
            kit.add("zinc", bar({at_x - 0.345f, high - 0.27f * h.steep, side * 0.262f - 0.006f}, {at_x + 0.345f, high - 0.27f * h.steep + 0.22f, side * 0.262f + 0.006f}, 0, false));
        }
        body->second = file().mesh("farmhouse", kit.parts);
    }
    stand("farmhouse", body->second, {.at = s.at, .turn = turned(s.turn)});
    stand("chimney", chimney(), s.place({at_x, high, 0}));
    if (here.unit() < 0.6f) stand("dish", dish(), s.place({-h.wide / 2 + 0.7f, h.eaves - 0.85f, h.deep / 2 + 0.20f}, 24));
    along_the_roof(s, roof, h.roof, h.seed, {{h.wide / 2 - 0.22f, 1}, {-h.wide / 2 + 0.22f, -1}});
    // So that no snow falls onto who stands before the door.
    const float run = 0.55f;
    for (const float x : {-2.0f, 0.0f}) {
        Place guard = s.place({h.door_at + x, h.eaves - (0.50f - run) * h.steep + kThick + 0.03f, h.deep / 2 + 0.50f - run});
        guard.turn = guard.turn * glm::angleAxis(std::atan(h.steep), vec3(1, 0, 0));
        stand("snow guard", snow_guard(h.steep), guard);
    }
}

// ---- Barns -------------------------------------------------------------------------------------------------------

namespace {

constexpr float kGateWide = 1.80f, kGateHigh = 3.60f, kStoneHigh = 0.82f;

// Two metres of a wall of sandstone blocks, three courses high, its front at z = 0.
int stone_wall(int which)
{
    return once(std::format("stone wall {}", which % 3), [&](Kit& kit) {
        Rng rng(8800 + static_cast<uint64_t>(which % 3));
        float y = -0.85f;
        for (const float high : {0.85f, 0.29f, 0.25f, 0.28f}) {
            for (float x = 0; x < 2;) {
                float wide = rng.in(0.36f, 0.78f);
                if (2 - x - wide < 0.3f) wide = 2 - x;
                kit.add("sandstone", bar({x + 0.004f, y + 0.004f, -0.22f}, {x + wide - 0.004f, y + high - 0.004f, rng.in(-0.012f, 0.012f)}, 0.014f, false));
                x += wide;
            }
            y += high;
        }
        kit.add("mortar", bar({0, -0.85f, -0.20f}, {2, y - 0.004f, -0.016f}, 0, false));
    });
}

// Hangs on the left, its front looks along +Z. The other wing is its mirror image.
int gate_wing(bool right)
{
    return once(right ? "right wing" : "left wing", [&](Kit& kit) {
        Rng rng(8810);
        const float s = right ? -1.0f : 1.0f;
        const auto add = [&](const char* material, vec3 low, vec3 high, float bevel, bool wood) { kit.add(material, bar({std::min(s * low.x, s * high.x), low.y, low.z}, {std::max(s * low.x, s * high.x), high.y, high.z}, bevel, wood)); };
        for (float x = 0.01f; x < kGateWide - 0.05f;) {
            const float wide = std::min(rng.in(0.16f, 0.22f), kGateWide - 0.01f - x);
            add("wood dark", {x, 0.04f + rng.in(-0.015f, 0.01f), -0.026f + rng.in(-0.002f, 0.002f)}, {x + wide - 0.005f, kGateHigh - 0.02f, rng.in(-0.002f, 0.002f)}, 0, true);
            x += wide;
        }
        for (const float y : {0.45f, 1.85f, 3.15f}) add("wood dark", {0.03f, y, -0.066f}, {kGateWide - 0.03f, y + 0.14f, -0.027f}, 0, true);
        for (const float y : {0.59f, 1.99f}) kit.add("wood dark", beam({s * 0.10f, y, -0.048f}, {s * (kGateWide - 0.12f), y + 1.18f, -0.048f}, 0.036f, 0.13f));
        for (const float y : {0.50f, 3.20f}) add("iron", {-0.03f, y, 0.003f}, {1.05f, y + 0.055f, 0.010f}, 0, false);
        if (!right) add("iron", {kGateWide - 0.32f, 1.25f, 0.003f}, {kGateWide - 0.02f, 1.29f, 0.028f}, 0, false);
    });
}

}   // namespace

void build_barn(const Spot& s, const BarnKind& b)
{
    static std::map<uint64_t, int> known;
    const auto [body, isnew] = known.try_emplace(b.seed);
    Rng rng(b.seed);
    const RoofShape roof = {b.wide, b.deep, b.eaves, b.steep, 0.50f, 0.22f};
    Kit kit;
    const auto sides = sides_of(b.wide, b.deep);
    constexpr float kDoorAt = -4.6f;            // of the small one, for people
    const float z = b.deep / 2;
    for (int k = 0; k < 4; ++k) {
        const Side& side = sides[static_cast<size_t>(k)];
        std::vector<Hole> holes;
        if (k == 0) holes = {{0, -1, 2 * kGateWide, kGateHigh + 1}, {kDoorAt, -1, 1.0f, 3.05f}};
        if (isnew) {
            boarding(kit, "wood dark", rng, side.half, [&](float x) { return std::ranges::any_of(holes, [&](const Hole& h) { return std::abs(x - h.x) < h.w / 2; }) ? 1.0f : kStoneHigh - 0.03f; },
                     [&](float x) { return side.gable ? b.eaves + b.steep * (side.half - std::abs(x)) : b.eaves + 0.05f; }, holes, beside(side));
            kit.add("wood dark", bar({-side.half, b.eaves - 0.25f, -0.20f}, {side.half, b.eaves - 0.07f, -0.03f}), beside(side));
        }
        // Stones up to the gate and the door, and none before them.
        std::vector<vec2> spans = {{-side.half, side.half}};
        if (k == 0) spans = {{-side.half, kDoorAt - 0.55f}, {kDoorAt + 0.55f, -kGateWide}, {kGateWide, side.half}};
        for (const vec2 span : spans) {
            const int n = std::max(static_cast<int>(std::lround((span.y - span.x) / 2)), 1);
            const float wide = (span.y - span.x) / static_cast<float>(n);
            for (int i = 0; i < n && wide > 0.1f; ++i) stand("stone wall", stone_wall(static_cast<int>(rng.next() % 3)), s.place(turned(side.turn) * vec3(span.x + wide * static_cast<float>(i), 0, side.out + 0.03f), side.turn, {wide / 2, 1, 1}));
        }
    }
    if (isnew) {
        for (const float e : {-1.0f, 1.0f}) kit.add("wood dark", bar({e * (kGateWide + 0.08f) - 0.08f, -0.1f, z - 0.17f}, {e * (kGateWide + 0.08f) + 0.08f, kGateHigh + 0.1f, z - 0.03f}));
        kit.add("wood dark", bar({-kGateWide - 0.16f, kGateHigh, z - 0.17f}, {kGateWide + 0.16f, kGateHigh + 0.17f, z + 0.03f}, 0.006f));
        kit.add("sandstone", bar({-kGateWide, -0.30f, z - 0.25f}, {kGateWide, 0.02f, z + 0.10f}, 0.012f, false));
        // The small door.
        for (int i = 0; i < 5; ++i) kit.add("wood grey", bar({kDoorAt - 0.48f + 0.19f * static_cast<float>(i), 0.03f, z + 0.005f}, {kDoorAt - 0.295f + 0.19f * static_cast<float>(i), 2.06f, z + 0.036f}));
        for (const float y : {0.35f, 1.62f}) kit.add("iron", bar({kDoorAt - 0.50f, y, z + 0.037f}, {kDoorAt + 0.25f, y + 0.045f, z + 0.043f}, 0, false));
        kit.add("sandstone", bar({kDoorAt - 0.6f, -0.3f, z - 0.05f}, {kDoorAt + 0.6f, 0.02f, z + 0.35f}, 0.012f, false));
        // Inside: a floor of planks, a loft, and hay on it. Nobody sees it where the gate is closed.
        if (b.opens > 0) {
            for (float x = -b.wide / 2 + 0.25f; x < b.wide / 2 - 0.45f; x += 0.24f) kit.add("wood grey", bar({x, -0.02f, -z + 0.2f}, {x + 0.232f, 0.02f, z - 0.2f}));
            kit.add("wood dark", bar({-b.wide / 2 + 0.2f, 2.75f, -z + 0.2f}, {b.wide / 2 - 0.2f, 2.80f, -0.6f}));
            for (float x = -b.wide / 2 + 1; x < b.wide / 2; x += 3.2f) kit.add("wood dark", bar({x - 0.10f, 0, -0.75f}, {x + 0.10f, b.eaves + b.steep * (z - 0.65f), -0.55f})), kit.add("wood dark", bar({x - 0.09f, 2.55f, -z + 0.1f}, {x + 0.09f, 2.75f, -0.5f}));
            for (int i = 0; i < 14; ++i) {
                const vec3 at(rng.in(-4, 5), 0.02f + 0.38f * static_cast<float>(i % 3), -z + 0.9f + 0.6f * static_cast<float>(i % 2));
                kit.add("hay", moved(bar({-0.45f, 0, -0.24f}, {0.45f, 0.37f, 0.24f}, 0.03f, false), glm::translate(mat4(1), at) * glm::rotate(mat4(1), rng.in(-0.15f, 0.15f), vec3(0, 1, 0))));
            }
        }
        under_roof(kit, roof, "wood dark");
        kit.add(b.roof, tiles(roof, static_cast<uint32_t>(b.seed)));
        body->second = file().mesh("barn", kit.parts);
    }
    stand("barn", body->second, {.at = s.at, .turn = turned(s.turn)});
    stand("gate", gate_wing(false), s.place({-kGateWide, 0, z + 0.03f}, 0));
    stand("gate", gate_wing(true), s.place({kGateWide, 0, z + (b.opens > 0 ? 0.05f : 0.03f)}, b.opens));
    along_the_roof(s, roof, b.roof, b.seed, {{b.wide / 2 - 0.25f, 1}});
}

}   // namespace land
