// What stands around houses and can stand anywhere else as well: fences, hedges, beds, a line for the washing, a shed. Each of them takes a place and finds the ground there by itself. Its chances come from
// that place, so that moving one thing changes no other.
#include "outskirts.h"
#include "plants.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace land {

namespace {

Rng dice_at(vec2 at) { return Rng(static_cast<uint64_t>(std::llround((at.x + 7000) * 50)) * 1000003u + static_cast<uint64_t>(std::llround((at.y + 7000) * 50))); }
float towards(vec2 way) { return glm::degrees(std::atan2(-way.y, way.x)); }       // the turn that makes +X that way
vec3 on_ground(vec2 at, float lift = 0) { return {at.x, floor_height(at) + lift, at.y}; }

// From one end to the other in pieces of about `usual` metres that follow the ground: each(its place, how long it is, whether it is the last).
template <typename Each> void in_pieces(vec2 from, vec2 to, float usual, const Each& each)
{
    const float length = glm::distance(from, to);
    const int n = std::max(static_cast<int>(std::lround(length / usual)), 1);
    for (int i = 0; i < n; ++i) {
        const vec2 a = glm::mix(from, to, static_cast<float>(i) / static_cast<float>(n)), b = glm::mix(from, to, static_cast<float>(i + 1) / static_cast<float>(n)), way = b - a;
        each(Place{.at = on_ground(a), .turn = turned(towards(way)), .slope = way * (floor_height(b) - floor_height(a)) / glm::dot(way, way)}, length / static_cast<float>(n), b);
    }
}

void grass_below(vec2 from, vec2 to, Rng& rng)
{
    const bool town = !sites().empty() && from_sites((from + to) * 0.5f) < 110;      // there is so much of it there that it only grows where people walk
    in_pieces(from, to, 1.5f, [&](Place p, float length, vec2 end) {
        p.at = on_ground((vec2(p.at.x, p.at.z) + end) * 0.5f);
        if (rng.unit() < 0.5f) p.turn = p.turn * turned(180);
        p.scale = {length / 1.5f, rng.in(0.8f, 1.15f), 1};
        if (town && from_walked_roads({p.at.x, p.at.z}) > 20) return;
        stand("grass row", grass_row(static_cast<int>(rng.next() % 4), false), p, 0.5f);
    });
}

void bed_soil(const Spot& s, float length, float deep, Rng& rng)
{
    const vec2 half = vec2(length / 2, 0);
    in_pieces(s.ground(-half), s.ground(half), 2, [&](Place p, float long_, vec2) {
        p.scale = {long_ / 2, 1, deep / kBedWide};
        stand("bed", bed_piece(static_cast<int>(rng.next() % 3)), p);
    });
}
constexpr float kBedHigh = 0.115f;

}   // namespace

void fence(vec2 from, vec2 to, bool last_post)
{
    Rng rng = dice_at(from);
    in_pieces(from, to, kPanel, [&](Place p, float length, vec2 end) {
        stand("post", picket_post(static_cast<int>(rng.next() % 3)), {.at = p.at, .turn = p.turn * turned(rng.in(-2, 2))});
        p.scale.x = length / kPanel;
        stand("fence", picket_panel(static_cast<int>(rng.next() % 4)), p);
        if (last_post && end == to) stand("post", picket_post(static_cast<int>(rng.next() % 3)), {.at = on_ground(to), .turn = p.turn});
    });
    grass_below(from, to, rng);
}

void garden_gate(vec2 at, float turn, float opens)
{
    const Spot middle = {on_ground(at), turn};
    stand("garden gate", picket_gate(), middle.place({-kGate / 2 + 0.04f, 0, 0}, opens));
}

void hedge(vec2 from, vec2 to, float high)
{
    Rng rng = dice_at(from);
    in_pieces(from, to, 1.5f, [&](Place p, float length, vec2 end) {
        const vec2 middle = (vec2(p.at.x, p.at.z) + end) * 0.5f;
        p.at = on_ground(middle);
        if (rng.unit() < 0.5f) p.turn = p.turn * turned(180);
        p.scale = {length / 1.5f, high / 1.35f * rng.in(0.97f, 1.03f), 1};
        stand("clipped hedge", hedge_piece(static_cast<int>(rng.next() % 3)), p);
    });
    const vec2 way = glm::normalize(to - from);
    for (const float s : {-1.0f, 1.0f}) {
        const vec2 at = (s < 0 ? from : to) + s * 0.10f * way;
        stand("clipped hedge", hedge_piece(kHedgeEnd), {.at = on_ground(at), .turn = turned(glm::degrees(std::atan2(-s * way.y, s * way.x))), .scale = {1, high / 1.35f, 1}});
    }
    grass_below(from, to, rng);
}

void low_wall(vec2 from, vec2 to)
{
    Rng rng = dice_at(from);
    in_pieces(from, to, 2, [&](Place p, float length, vec2) {
        p.scale.x = length / 2;
        const uint64_t which = rng.next() % 3;
        stand("low wall", once(std::format("low wall {}", which), [&](Kit& kit) {
            Rng own(8880 + which);
            float y = -0.5f;
            for (const float high : {0.62f, 0.27f, 0.24f, 0.26f}) {
                for (float x = 0; x < 2;) {
                    float wide = own.in(0.34f, 0.76f);
                    if (2 - x - wide < 0.3f) wide = 2 - x;
                    kit.add("sandstone", bar({x + 0.004f, y + 0.004f, -0.19f + own.in(-0.012f, 0.012f)}, {x + wide - 0.004f, y + high - 0.004f, 0.19f + own.in(-0.012f, 0.012f)}, 0.014f, false));
                    x += wide;
                }
                y += high;
            }
            kit.add("mortar", bar({0, -0.5f, -0.17f}, {2, y - 0.004f, 0.17f}, 0, false));
            for (const float x : {0.0f, 1.0f}) kit.add("sandstone", bar({x + 0.003f, y, -0.25f}, {x + 0.997f, y + 0.10f, 0.25f}, 0.018f, false));
        }), p);
    });
    for (const float side : {-1.0f, 1.0f}) {
        const vec2 out = 0.24f * side * vec2(-(to - from).y, (to - from).x) / glm::distance(from, to);
        grass_below(from + out, to + out, rng);
    }
}

void bed(const Spot& s, float length, Bed kind)
{
    Rng rng = dice_at({s.at.x, s.at.z});
    bed_soil(s, length, kBedWide, rng);
    in_pieces(s.ground({-length / 2 + 0.08f, 0}), s.ground({length / 2 - 0.08f, 0}), 2, [&](Place p, float long_, vec2 end) {
        p.at.y += kBedHigh - 0.02f;
        p.scale.x = long_ / 2;
        if (rng.unit() < 0.5f) p.at = on_ground(end, kBedHigh - 0.02f), p.turn = p.turn * turned(180);          // the other way round it looks like another one
        stand("in the garden", planted_piece(kind), p);
    });
}

void flower_bed(const Spot& s, float length, bool tall)
{
    Rng rng = dice_at({s.at.x, s.at.z});
    constexpr float kDeep = 0.85f;
    bed_soil(s, length, kDeep, rng);
    in_pieces(s.ground({-length / 2 + 0.05f, 0}), s.ground({length / 2 - 0.05f, 0}), 2, [&](Place p, float long_, vec2) {
        p.at.y += kBedHigh - 0.02f;
        p.scale.x = long_ / 2;
        stand("in the garden", flower_piece(static_cast<int>(rng.next() % 2), tall), p, 0.2f);
    });
}

void barrier(Barrier kind, vec2 from, vec2 to)
{
    if (kind == Barrier::Laths) return fence(from, to);
    if (kind == Barrier::Hedge) return hedge(from, to);
    Rng rng = dice_at(from);
    static constexpr const char* names[] = {"", "", "iron fence", "board fence", "slab fence"};
    const int kept = 2 * static_cast<int>(rng.next() % 2);              // most of a fence was bought at once
    in_pieces(from, to, kPanel, [&](Place p, float length, vec2) {
        p.scale.x = length / kPanel;
        p.at.y += rng.in(-0.03f, 0.02f);
        stand(names[static_cast<size_t>(kind)], panel(kind, rng.unit() < 0.8f ? kept : static_cast<int>(rng.next() % 3)), p);
    });
    stand("post", picket_post(static_cast<int>(rng.next() % 3)), {.at = on_ground(to), .scale = {1, 1.3f, 1}});
    grass_below(from, to, rng);
}

void washing_line(const Spot& s)
{
    constexpr float kHalf = 3.8f;
    for (const float x : {-kHalf, kHalf}) stand("washing post", washing_post(), {.at = on_ground(s.ground({x, 0})), .turn = turned(s.turn)});
    const vec2 a = s.ground({-kHalf, 0}), b = s.ground({kHalf, 0}), way = b - a, slope = way * (floor_height(b) - floor_height(a)) / glm::dot(way, way);
    stand("washing line", washing_wires(), {.at = on_ground(a), .turn = turned(s.turn), .slope = slope});
    // Every family has washed something else, and has begun at the end where the basket stood.
    Rng rng = dice_at({s.at.x, s.at.z});
    int last = -1;
    for (const float line : {0.58f, -0.20f}) {
        for (float x = -kHalf + rng.in(0.4f, 1.4f); x < kHalf - 0.5f;) {
            int what = static_cast<int>(rng.next() % 10);
            if (what == last) what = (what + 3) % 10;
            last = what;
            const float wide = washing_wide(what), middle = x + wide / 2, along = (middle + kHalf) / (2 * kHalf);
            if (middle + wide / 2 > kHalf - 0.3f) break;
            const vec2 on = s.ground({middle, line}), from = on - a;
            stand("washing", washing(what), {.at = {on.x, floor_height(a) + glm::dot(slope, from) + 1.94f - 0.34f * along * (1 - along), on.y}, .turn = turned(s.turn) * kHangs}, 0.45f);
            x += wide + rng.in(0.10f, 0.35f) + (rng.unit() < 0.25f ? 1.1f : 0.0f);
            if (line < 0 && rng.unit() < 0.35f) break;
        }
    }
}

void shed(const Spot& s, float wide, float deep)
{
    const int mesh = once(std::format("shed {:.1f} {:.1f}", wide, deep), [&](Kit& kit) {
        constexpr float kHigh = 3.35f, kLow = 2.45f;
        const float x = wide / 2, all = wide + 0.5f, out = deep + 0.45f;
        const int waves = static_cast<int>(all / 0.0762f);
        MeshData iron;
        for (const float side : {1.0f, -1.0f}) {
            append(iron, finish(sheet(waves * 6, 2, [&](float u, float v) {
                const float t = side > 0 ? u : 1 - u;
                return vec3((t - 0.5f) * all, glm::mix(kLow, kHigh, v) + 0.009f * std::sin(2 * kPi * t * static_cast<float>(waves)) + 0.012f * noise2({t * 4, v}, 0, 0, 850) + 0.001f * side, deep + 0.45f - out * v);
            }, [&](float u, float v) { return vec2(u * all, v * out); }), 80));
        }
        kit.add("sheet iron", iron);
        const int posts = std::max(static_cast<int>(wide / 3.2f), 1);
        for (int i = 0; i <= posts; ++i) {
            const float at = (static_cast<float>(i) / static_cast<float>(posts) - 0.5f) * (wide - 0.2f);
            kit.add("wood grey", bar({at - 0.08f, -0.3f, deep - 0.08f}, {at + 0.08f, kLow - 0.10f, deep + 0.08f}, 0.006f));
            kit.add("wood grey", beam({at, kLow - 0.09f, deep + 0.35f}, {at, kHigh - 0.09f, 0}, 0.08f, 0.14f));
            kit.add("sandstone", bar({at - 0.18f, -0.5f, deep - 0.18f}, {at + 0.18f, 0.12f, deep + 0.18f}, 0.02f, false));
        }
        kit.add("wood grey", bar({-x - 0.15f, kLow - 0.17f, deep - 0.07f}, {x + 0.15f, kLow - 0.03f, deep + 0.07f}));
    });
    const vec2 middle = s.ground({0, deep / 2});
    stand("shed", mesh, {.at = {s.at.x, floor_height(middle), s.at.z}, .turn = turned(s.turn)});
}

}   // namespace land
