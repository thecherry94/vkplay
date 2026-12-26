// Three places one remembers, so that the quarter has more than streets: the square with its tree, the railway across the long
// street, and the tower at its end. And the town beyond, for whoever looks over the roofs.
#include "town.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace town {

namespace {

// book-begin: tree
// A ginkgo: where the yellow leaves in the lane come from. Each branch ends in thinner ones, and the last carry leaves.
struct Tree {
    Parts wood;
    std::vector<mat4> twigs;
    Rng chance{1964};
    void grow(vec3 from, vec3 way, float length, float thick, int depth)
    {
        std::vector<vec3> path = {from};
        for (int i = 0; i < 4; ++i) {
            way = glm::normalize(way + vec3(chance.in(-0.20f, 0.20f), 0.10f, chance.in(-0.20f, 0.20f)));
            path.push_back(path.back() + way * length / 4.0f);
        }
        const float end = thick * 0.62f;
        put(wood, "bark", tube(curve(path, depth < 2 ? 3 : 2), [=](float t) { return glm::mix(thick, end, t); }, depth < 2 ? 12 : depth < 3 ? 7 : 5, false, 0.8f));
        for (int i = depth == 2 ? 3 : 1; depth >= 2 && i <= 4; ++i) {
            twigs.push_back(glm::translate(mat4(1), path[static_cast<size_t>(i)]) * turn_y(chance.in(0, 360)) * turn(chance.in(-40, 40), {1, 0, 0}) * glm::scale(mat4(1), vec3(chance.in(0.75f, 1.25f))));
        }
        if (depth == 4) return;
        const int count = depth == 0 ? 6 : 3;
        for (int i = 0; i < count; ++i) {
            const float a = 2 * kPi * (static_cast<float>(i) + chance.in(-0.25f, 0.25f)) / static_cast<float>(count), wide = depth == 0 ? chance.in(0.55f, 1.0f) : chance.in(0.45f, 0.85f);
            const vec3 side = glm::normalize(glm::cross(way, std::abs(way.y) > 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0))), other = glm::cross(way, side);
            const vec3 begin = depth == 0 ? glm::mix(path[2], path[4], static_cast<float>(i) / 5) : path[4] - way * (0.012f * static_cast<float>(i + 1));
            grow(begin, glm::normalize(way + wide * (std::cos(a) * side + std::sin(a) * other)), length * chance.in(0.62f, 0.80f), end * (depth == 0 ? 0.55f : 0.78f), depth + 1);
        }
    }
};
// book-end: tree

int leaves(int variant)     // a handful of them, 45 cm around the origin
{
    return once(std::format("leaves {}", variant), [&](Parts& parts) {
        Rng chance(static_cast<uint64_t>(variant) + 71);
        for (int i = 0; i < 120; ++i) {
            vec3 p;
            do p.x = chance.in(-1, 1), p.y = chance.in(-1, 1), p.z = chance.in(-1, 1); while (glm::length(p) > 1);
            const float size = chance.in(0.055f, 0.085f);
            const mat4 one = turn_y(chance.in(0, 360)), two = turn(chance.in(-60, 60), {1, 0, 0}), three = turn(chance.in(-40, 40), {0, 0, 1});
            put(parts, "ginkgo", sheet(2, 1, [=](float u, float v) { const float a = (u - 0.5f) * 1.9f; return vec3(std::sin(a) * v, 0.20f * std::abs(u - 0.5f) * v, -std::cos(a) * v) * size; }, [](float u, float v) { return vec2(u, v); }),
                glm::translate(mat4(1), p * vec3(0.48f, 0.36f, 0.48f)) * one * two * three, 80);
        }
    });
}

int stall(int variant)      // 2.4 m wide, open towards +z: a table, a cloth over a frame, lamps
{
    return once(std::format("stall {}", variant), [&](Parts& parts) {
        static constexpr const char* cloths[][2] = {{"awning blue", "awning cream"}, {"awning red", "awning cream"}, {"awning green", "awning cream"}, {"awning orange", "awning orange"}};
        constexpr float w = 2.4f, d = 1.7f, high = 2.15f;
        for (float x : {-w / 2, w / 2}) for (float z : {-d / 2, d / 2}) put(parts, "steel dark", cuboid({0.035f, high, 0.035f}), at(x, high / 2, z));
        for (int i = 0; variant >= 4 && i < 1; ++i) {    // a sheet somebody has tied to the poles, and a lath under it where it sags
            put(parts, variant % 2 ? "tarpaulin blue" : "tarpaulin green", crumpled(variant % 2 ? "awning tied" : "awning torn"), at(0, high + 0.10f, 0.05f) * turn_y(180), 75);
        }
        for (int i = 0; variant < 4 && i < 8; ++i) {
            const float x0 = -w / 2 - 0.12f + (w + 0.24f) * static_cast<float>(i) / 8, x1 = x0 + (w + 0.24f) / 8;
            const char* cloth = cloths[variant % 4][i % 2];
            for (float s : {-1.0f, 1.0f}) {
                put(parts, cloth, sheet(2, 8, [=](float u, float v) {
                    const float down = 1 - v, x = s > 0 ? glm::mix(x0, x1, u) : glm::mix(x1, x0, u), slope = std::min(down / 0.82f, 1.0f), over = std::max(down - 0.82f, 0.0f) / 0.18f;
                    const float sag = 0.035f * std::sin(slope * kPi) * (0.6f + 0.4f * std::cos(x * 5.2f));      // water has stood in it
                    return vec3(x, high + 0.42f - 0.42f * slope - sag - 0.20f * over - (over > 0.99f ? 0.14f * u * (1 - u) : 0.0f), s * ((d / 2 + 0.16f) * slope + 0.012f * over));
                }, [=](float u, float v) { return vec2(glm::mix(x0, x1, u), v * 1.3f) * 2.0f; }), mat4(1), 50);
            }
        }
        for (float z : {-d / 2, d / 2}) put(parts, "steel dark", cuboid({w, 0.03f, 0.03f}), at(0, high, z));
        put(parts, "wood light", plank({w - 0.1f, 0.05f, 0.85f}, 0.008f), at(0, 0.86f, 0.32f));
        put(parts, "awning cream", sheet(24, 3, [=](float u, float v) { return vec3((u - 0.5f) * (w - 0.08f), 0.10f + v * 0.74f, 0.76f + 0.025f * std::sin(u * 40) * (1 - v)); }, [](float u, float v) { return vec2(u * 6, v * 2); }), mat4(1), 80);
        put(parts, "steel dark", cuboid({1.56f, 0.42f, 0.05f}), at(0, high - 0.12f, d / 2 + 0.022f));
        put(parts, "sign lit", sign_picture(kUprights + (variant * 3 + 2) % 8, 1.5f, 0.375f), at(0, high - 0.12f, d / 2 + 0.05f));
        for (float x : {-0.75f, 0.0f, 0.75f}) {
            put(parts, "festoon", turned({{0, -0.12f}, {0.042f, -0.10f}, {0.054f, -0.065f}, {0.036f, -0.032f}, {0.014f, -0.018f, true}}, 8, 1, 1, 0.2f), at(x, high - 0.22f, 0.15f));
            put(parts, "cable", rod({x, high - 0.24f, 0.15f}, {x, high + 0.35f, 0.15f}, 0.004f, 4));
        }
        Rng& chance = alley::rng;
        if (variant % 2) {      // cooking: a hot plate, a pot, bowls, bottles
            put(parts, "steel dark", cuboid({0.95f, 0.10f, 0.55f}), at(-0.55f, 0.935f, 0.28f));
            for (int i = 0; i < 18; ++i) put(parts, i % 3 ? "plastic orange" : "leather", turned({{0, 0, true}, {0.045f, 0.004f}, {0.05f, 0.02f}, {0, 0.034f}}, 8, 1, 1, 1), at(-0.92f + 0.145f * static_cast<float>(i % 6), 0.987f, 0.12f + 0.15f * static_cast<float>(i / 6)));
            put(parts, "steel", turned({{0, 0, true}, {0.20f, 0, true}, {0.21f, 0.02f}, {0.21f, 0.30f, true}, {0.19f, 0.30f, true}, {0.18f, 0.22f, true}, {0, 0.22f}}, 18, 1, 1, 1), at(0.35f, 0.885f, 0.20f));
            for (int i = 0; i < 6; ++i) put(parts, "porcelain", turned({{0, 0.012f, true}, {0.032f, 0, true}, {0.062f, 0.022f}, {0.078f, 0.050f, true}, {0.055f, 0.022f}, {0, 0.018f}}, 12, 1, 1, 0.2f), at(0.80f, 0.888f + 0.022f * static_cast<float>(i), 0.28f));
            for (int i = 0; i < 5; ++i) put(parts, i % 2 ? "glass brown" : "glass green", turned({{0, 0, true}, {0.03f, 0.004f, true}, {0.03f, 0.13f}, {0.012f, 0.19f}, {0.012f, 0.24f, true}, {0, 0.24f}}, 8, 1, 1, 0.2f), at(0.62f + 0.09f * static_cast<float>(i), 0.886f, 0.60f));
        } else {                // things to sell, in heaps
            static constexpr const char* goods[] = {"plastic orange", "plastic yellow", "cloth plum", "leaf", "plastic red", "cloth mustard"};
            for (int k = 0; k < 5; ++k) {
                const float x = -0.92f + 0.46f * static_cast<float>(k);
                put(parts, "wood light", cuboid({0.42f, 0.09f, 0.60f}, 1.1f), at(x, 0.93f, 0.34f));
                for (int i = 0; i < 22; ++i) {
                    const float dx = chance.in(-0.16f, 0.16f), dy = chance.in(0, 0.07f), dz = chance.in(-0.25f, 0.25f);
                    put(parts, goods[(k + variant) % 6], ball(0.044f, 9, 5), at(x + dx, 1.01f + dy, 0.34f + dz) * turn(37 * static_cast<float>(i), {1, 0.4f, 0.2f}));      // each lies as it fell
                }
            }
        }
        for (int i = 0; i < 3; ++i) put(parts, i % 2 ? "plastic blue" : "plastic yellow", cuboid({0.42f, 0.27f, 0.32f}), at(-0.7f + 0.55f * static_cast<float>(i), 0.14f, -0.45f));
    });
}

// Bulbs from one place to another; `known`: the length of the stored string, which is stretched to fit.
void hang(vec3 a, vec3 b, float known, int variant)
{
    const vec3 way = b - a;
    const float flat = std::hypot(way.x, way.z);
    file().node("string of bulbs", garland(known, variant), glm::translate(mat4(1), (a + b) / 2.0f) * turn_y(glm::degrees(std::atan2(-way.z, way.x))) * turn(glm::degrees(std::atan2(way.y, flat)), {0, 0, 1}) * glm::scale(mat4(1), vec3(glm::length(way) / known, 1, 1)));
}

void tree(vec3 middle)      // in a ring of stone where people sit, with lamps that light it from below
{
    Tree tree;
    tree.grow({0, 0.3f, 0}, {0.05f, 1, 0.02f}, 3.4f, 0.34f, 0);
    file().object("tree", tree.wood, at(middle.x, 0, middle.z));
    int number = 0;
    for (const mat4& twig : tree.twigs) file().node("leaves", leaves(number++ % 4), at(middle.x, 0, middle.z) * twig);
    Parts ring;
    put(ring, "kerb", turned({{1.55f, -0.05f, true}, {1.55f, 0.40f, true}, {1.60f, 0.44f, true}, {1.60f, 0.50f, true}, {1.12f, 0.50f, true}, {1.12f, 0.30f, true}}, 40, 1, 5, 2.0f));
    put(ring, "yard", alley::disc(1.13f, 24), at(0, 0.40f, 0));
    for (int i = 0; i < 6; ++i) {
        const float a = static_cast<float>(i) * kPi / 3 + 0.4f, x = 0.92f * std::cos(a), z = 0.92f * std::sin(a);
        put(ring, "steel dark", turned({{0.09f, 0, true}, {0.09f, 0.10f, true}, {0.07f, 0.10f, true}, {0.07f, 0.06f, true}, {0, 0.06f}}, 12, 1, 1, 1), at(x, 0.40f, z));
        put(ring, "street lamp", turned({{0.068f, 0, true}, {0, 0.006f}}, 10, 1, 1, 1), at(x, 0.475f, z));
    }
    file().object("ring", ring, at(middle.x, 0, middle.z));
    for (int i = 0; i < 260; ++i) {     // what the rain has brought down already
        const float a = dice.in(0, 2 * kPi), r = 1.7f + 5.5f * std::pow(dice.unit(), 1.6f), angle = dice.in(0, 360), size = dice.in(1.0f, 1.7f);
        file().node("yellow leaf", lane_mesh("yellow leaf"), at(middle.x + r * std::cos(a), 0.0015f, middle.z + r * std::sin(a)) * turn_y(angle) * glm::scale(mat4(1), vec3(size)));
    }
}

void gate()                 // where the long street begins: two posts, beams, its name, lanterns
{
    Parts parts;
    constexpr float half = 3.1f, high = 5.2f;
    for (float s : {-1.0f, 1.0f}) {
        put(parts, "enamel red", turned({{0.26f, 0, true}, {0.26f, 0.45f, true}, {0.17f, 0.55f}, {0.15f, 5.9f, true}, {0, 5.9f}}, 18, 1, 1, 1.0f), at(s * half, 0, 0));
        put(parts, "brass", ball(0.17f, 12, 8), at(s * half, 6.0f, 0));
    }
    put(parts, "enamel red", rounded_box({2 * half + 1.5f, 0.26f, 0.30f}, 0.02f, {1.0f}), at(0, high + 0.35f, 0));
    put(parts, "enamel red", rounded_box({2 * half, 0.18f, 0.20f}, 0.02f, {1.0f}), at(0, high - 0.85f, 0));
    put(parts, "sign back dark", rounded_box({4.6f, 0.94f, 0.16f}, 0.02f, {1.0f}), at(0, high - 0.27f, 0));
    for (float a : {0.0f, 180.0f}) {
        const mat4 side = turn_y(a) * at(0, high - 0.27f, 0.13f);
        const int word[] = {12, 9, 4, 10, 6};
        for (int i = 0; i < 5; ++i) put(parts, "glow honey", alley::neon(alley::glyph(word[i]), 0.62f, 0.017f), side * at(-1.6f + 0.8f * static_cast<float>(i), 0, 0));
        put(parts, "glow coral", alley::neon({{{-2.2f, -0.39f}, {-2.2f, 0.39f}, {2.2f, 0.39f}, {2.2f, -0.39f}, {-2.2f, -0.39f}}}, 1, 0.012f), side * at(0, 0, -0.012f));
    }
    file().object("gate", parts, at(38, 0, -38.2f));
    for (float x : {-2.4f, -1.2f, 0.0f, 1.2f, 2.4f}) file().node("lantern", lane_mesh("lantern"), at(38 + x, high - 0.965f, -38.2f) * turn_y(x * 40));
}

int bench()
{
    return once("bench", [](Parts& p) {
        for (int i = 0; i < 4; ++i) put(p, "wood dark", plank({1.7f, 0.035f, 0.09f}, 0.006f), at(0, 0.45f, -0.16f + 0.105f * static_cast<float>(i)));
        for (int i = 0; i < 3; ++i) put(p, "wood dark", plank({1.7f, 0.09f, 0.03f}, 0.006f), at(0, 0.58f + 0.115f * static_cast<float>(i), -0.24f - 0.02f * static_cast<float>(i)));
        for (float x : {-0.7f, 0.7f}) put(p, "steel dark", cuboid({0.05f, 0.45f, 0.40f}), at(x, 0.215f, 0)), put(p, "steel dark", cuboid({0.05f, 0.42f, 0.03f}), at(x, 0.64f, -0.275f) * turn(-8, {1, 0, 0}));
    });
}

}   // namespace

void square()
{
    const vec3 middle(37.0f, 0, -20.5f);
    tree(middle);
    gate();
    const std::array<vec3, 4> masts = {vec3(28.5f, 4.9f, -30.5f), {47.0f, 4.9f, -30.0f}, {47.2f, 4.9f, -11.0f}, {28.6f, 4.9f, -11.2f}};
    for (size_t i = 0; i < masts.size(); ++i) {
        const int mast = once("mast", [](Parts& p) { put(p, "stair paint", turned({{0.12f, 0, true}, {0.12f, 0.12f, true}, {0.055f, 0.20f}, {0.04f, 5.0f, true}, {0, 5.05f}}, 12, 1, 1, 1)), put(p, "brass", ball(0.09f, 10, 6), at(0, 5.1f, 0)); });
        file().node("mast", mast, at(masts[i].x, 0, masts[i].z));
        hang(masts[i], {middle.x, 5.2f, middle.z}, 12.0f, 0);
        hang(masts[i], masts[(i + 1) % 4], 18.6f, static_cast<int>(i) % 3);
    }
    struct Spot {
        float x, z, angle;
        int kind;
    };
    for (const Spot& s : {Spot{29.5f, -26.5f, 62, 1}, {31.8f, -30.0f, 24, 0}, {44.8f, -27.2f, -58, 5}, {46.2f, -14.4f, -112, 2}, {43.0f, -11.0f, -160, 3}, {30.0f, -13.2f, 118, 4}}) {
        const mat4 here = at(s.x, 0, s.z) * turn_y(s.angle);
        file().node("stall", stall(s.kind), here);
        for (float x : {-0.7f, 0.25f, 0.85f}) {
            const float z = 1.35f + dice.in(-0.08f, 0.1f), angle = dice.in(0, 90);
            if (dice.unit() < 0.7f) file().node("stool", lane_mesh("stool"), here * at(x, 0, z) * turn_y(angle));
        }
    }
    for (const Spot& s : {Spot{31.0f, -14.9f, 30, 0}, {46.3f, -28.9f, 80, 1}, {44.9f, -9.6f, 10, 2}, {28.0f, -28.6f, 140, 3}}) file().node("tarpaulin", tarpaulin(s.kind), at(s.x, 0, s.z) * turn_y(s.angle));
    const mat4 cart = at(41.8f, 0, -28.8f) * turn_y(-30);
    file().node("cart", lane_mesh("cart"), cart);
    for (float x : {-0.66f, 0.66f}) file().node("lantern", lane_mesh("lantern"), cart * at(x, 1.945f, 0.56f));
    for (const Spot& s : {Spot{35.6f, -25.4f, 20, 0}, {39.6f, -14.0f, 200, 0}, {32.0f, -18.0f, 95, 0}}) file().node("bench", bench(), at(s.x, 0, s.z) * turn_y(s.angle));
}

// ---- The railway ---------------------------------------------------------------------------------

namespace {

constexpr float kDeck = 12;             // metres of one piece of the railway

int pier()
{
    return once("pier", [](Parts& p) {
        const float high = kTrainHigh - 1.1f;
        for (float z : {-2.7f, 2.7f}) {
            put(p, "concrete", rounded_box({1.0f, 0.7f, 1.0f}, 0.03f, {2.4f, Grain::None, anywhere()}), at(0, 0.3f, z));
            for (float s : {-1.0f, 1.0f}) put(p, "stair paint", cuboid({0.46f, high, 0.05f}), at(0, 0.6f + high / 2, z + s * 0.20f));
            put(p, "stair paint", cuboid({0.05f, high - 0.004f, 0.36f}), at(0, 0.6f + high / 2, z));
            for (int i = 0; i < 12; ++i) for (float s : {-1.0f, 1.0f}) for (float x : {-0.16f, 0.16f}) put(p, "stair paint", turned({{0.022f, 0, true}, {0, 0.014f}}, 6, 1, 1, 1), at(x, 0.9f + 0.42f * static_cast<float>(i), z + s * 0.226f) * turn(90 * s, {1, 0, 0}));
        }
        put(p, "stair paint", cuboid({0.50f, 0.62f, 6.6f}), at(0, kTrainHigh - 0.80f, 0));
        for (float s : {-1.0f, 1.0f}) put(p, "stair paint", rod({0, kTrainHigh - 2.0f, s * 2.6f}, {0, kTrainHigh - 1.05f, s * 1.5f}, 0.07f, 6));
    });
}
int deck()                              // girders of steel with stiffeners, a slab, rails, something to hold on to
{
    return once("deck", [](Parts& p) {
        for (float z : {-3.0f, -1.1f, 1.1f, 3.0f}) {
            put(p, "stair paint", cuboid({kDeck, 0.90f, 0.04f}), at(0, -0.50f, z));
            for (float y : {-0.97f, -0.03f}) put(p, "stair paint", cuboid({kDeck - 0.002f, 0.05f, 0.34f}), at(0, y, z));
            for (int i = 0; std::abs(z) > 2 && i < 12; ++i) put(p, "stair paint", cuboid({0.025f, 0.89f, 0.15f}), at(-kDeck / 2 + 0.5f + static_cast<float>(i), -0.50f, z + (z > 0 ? 0.09f : -0.09f)));
        }
        put(p, "concrete", cuboid({kDeck, 0.28f, 7.6f}, 2.4f), at(0, 0.145f, 0));
        for (float s : {-1.0f, 1.0f}) {
            put(p, "concrete light", cuboid({kDeck - 0.003f, 0.85f, 0.14f}, 2.4f), at(0, 0.60f, s * 3.725f));
            for (int i = 0; i < 6; ++i) put(p, "steel dark", cuboid({0.05f, 0.62f, 0.05f}), at(-kDeck / 2 + 1 + 2 * static_cast<float>(i), 1.33f, s * 3.725f));
            for (float y : {1.32f, 1.62f}) put(p, "steel dark", cuboid({kDeck, 0.04f, 0.04f}), at(0, y, s * 3.725f));
        }
        for (float z : {-2.45f, -1.05f, 1.05f, 2.45f}) put(p, "rust", cuboid({kDeck, 0.15f, 0.07f}), at(0, 0.47f, z));
        for (int i = 0; i < 20; ++i) for (float z : {-1.75f, 1.75f}) put(p, "wood dark", cuboid({0.22f, 0.12f, 2.2f}, 1.1f), at(-kDeck / 2 + 0.3f + 0.6f * static_cast<float>(i), 0.34f, z));
    });
}
int wire_mast()
{
    return once("mast of the railway", [](Parts& p) {
        for (float s : {-1.0f, 1.0f}) put(p, "steel dark", cuboid({0.16f, 6.2f, 0.16f}), at(0, 3.4f, s * 3.45f));
        put(p, "steel dark", cuboid({0.14f, 0.22f, 7.0f}), at(0, 6.4f, 0));
        for (float z : {-1.75f, 1.75f}) put(p, "porcelain", turned({{0.03f, 0, true}, {0.06f, 0.05f}, {0.03f, 0.10f}, {0.06f, 0.15f}, {0.03f, 0.20f}, {0.05f, 0.25f}, {0.02f, 0.32f, true}, {0, 0.32f}}, 9, 1, 1, 1), at(0, 5.97f, z));
    });
}
int coach()                             // lit inside, 17.4 m along x, its rails at y = 0
{
    return once("coach", [](Parts& p) {
        constexpr float l = 17.4f, w = 2.75f, low = 0.95f, sill = low + 0.95f, lintel = low + 1.85f, top = low + 2.45f;
        const char* paint = "enamel cream";
        for (float s : {-1.0f, 1.0f}) {
            const mat4 side = at(0, 0, s * w / 2) * turn_y(s > 0 ? 0.0f : 180.0f);
            put(p, paint, cuboid({l, sill - low, 0.06f}, 1.4f), side * at(0, (sill + low) / 2, -0.03f));
            put(p, "enamel red", cuboid({l + 0.01f, 0.22f, 0.012f}, 1.4f), side * at(0, sill - 0.20f, 0.004f));
            put(p, paint, cuboid({l, top - lintel, 0.06f}, 1.4f), side * at(0, (top + lintel) / 2, -0.03f));
            for (int i = 0; i <= 12; ++i) put(p, paint, cuboid({i % 4 ? 0.12f : 0.34f, lintel - sill, 0.058f}, 1.4f), side * at(l * (static_cast<float>(i) / 12 - 0.5f) * 0.975f, (sill + lintel) / 2, -0.03f));
            for (int i = 0; i < 3; ++i) for (float d : {-0.33f, 0.33f}) put(p, "steel", cuboid({0.62f, sill - low - 0.04f, 0.02f}), side * at(l * (static_cast<float>(i) - 1) / 3 + d, (sill + low) / 2, 0.012f));    // doors
            put(p, "leather", cuboid({l - 0.6f, 0.45f, 0.10f}), at(0, low + 0.75f, s * (w / 2 - 0.14f)));       // seats along the walls
            put(p, "leather", cuboid({l - 0.6f, 0.12f, 0.45f}), at(0, low + 0.45f, s * (w / 2 - 0.32f)));
            put(p, "steel", rod({-l / 2 + 0.4f, low + 1.80f, s * 0.62f}, {l / 2 - 0.4f, low + 1.80f, s * 0.62f}, 0.016f, 6));
            for (int i = 0; i < 14; ++i) {      // straps to hold on to
                const float x = -l / 2 + 1.2f + 1.15f * static_cast<float>(i);
                put(p, "plastic pale", alley::ring(0.055f, 0.009f, 10, 4), at(x, low + 1.55f, s * 0.62f) * turn(90, {1, 0, 0})), put(p, "plastic pale", rod({x, low + 1.60f, s * 0.62f}, {x, low + 1.80f, s * 0.62f}, 0.006f, 4));
            }
            put(p, "shop white", cuboid({l - 1.6f, 0.025f, 0.10f}), at(0, top - 0.06f, s * 0.42f));
            put(p, paint, cuboid({0.06f, top - low, w - 0.13f}, 1.4f), at(s * (l / 2 - 0.035f), (top + low) / 2, 0));
        }
        put(p, "plastic pale", cuboid({l - 0.05f, 0.10f, w - 0.13f}), at(0, low + 0.053f, 0));
        put(p, "enamel grey", sheet(1, 10, [=](float u, float v) { return vec3((u - 0.5f) * l, top + 0.34f * std::sin(kPi * v), std::cos(kPi * v) * (w / 2 + 0.01f)); }, [=](float u, float v) { return vec2(u * l, v * 3) / 1.4f; }), mat4(1), 60);     // the roof is round
        put(p, "ceiling", cuboid({l - 0.1f, 0.05f, w - 0.13f}), at(0, top - 0.02f, 0));
        for (float x : {-5.2f, 0.4f, 5.0f}) put(p, "enamel grey", rounded_box({2.1f, 0.26f, 1.3f}, 0.04f, {1.0f}), at(x, top + 0.42f, 0));
        put(p, "soot", cuboid({l - 0.4f, 0.55f, 2.1f}), at(0, low - 0.27f, 0));
        for (float x : {-6.4f, -4.4f, 4.4f, 6.4f}) for (float s : {-1.0f, 1.0f}) put(p, "steel dark", turned({{0, -0.06f, true}, {0.40f, -0.06f, true}, {0.43f, 0.0f, true}, {0.40f, 0.06f, true}, {0, 0.06f}}, 20, 1, 1, 1), at(x, 0.42f, s * 0.70f) * turn(90, {1, 0, 0}));
    });
}

}   // namespace

void train()
{
    const float middle = (kTrainZ0 + kTrainZ1) / 2, x0 = -62, x1 = 106;
    int number = 0;
    for (float x = x0 + kDeck / 2; x < x1; x += kDeck, ++number) {
        file().node("deck", deck(), at(x, kTrainHigh, middle));
        if (number % 2) continue;
        file().node("mast", wire_mast(), at(x, kTrainHigh, middle));
        const float pier_x = x + kDeck / 2;                 // none in the road
        file().node("pier", pier(), at(std::abs(pier_x - 38) < 5 ? 38 + (pier_x < 38 ? -5.2f : 5.2f) : pier_x, 0, middle));
    }
    Parts wires;
    for (float z : {-1.75f, 1.75f}) for (float x = x0 + 6; x + 24 < x1; x += 24) wire(wires, {x, 5.95f, z}, {x + 24, 5.95f, z}, 0.5f, 0.012f), wire(wires, {x, 5.35f, z}, {x + 24, 5.35f, z}, 0.02f, 0.012f, 4);
    file().object("contact wires", wires, at(0, kTrainHigh, middle));
    for (int i = 0; i < 4; ++i) file().node("coach", coach(), at(17.0f + 17.9f * static_cast<float>(i), kTrainHigh + 0.545f, middle + 1.75f));     // it waits for its signal
    for (float s : {-1.0f, 1.0f}) {                         // bars under the railway, on both sides of the long street
        House h;
        h.width = 7.4f, h.depth = 6.5f, h.floors = 1, h.wall = s < 0 ? 1 : 7, h.style = 0, h.signs = false, h.seed = 3;
        h.shops = {static_cast<int>(s < 0 ? Shop::Noodles : Shop::Bar), static_cast<int>(s < 0 ? Shop::Bar : Shop::Noodles)};
        h.place = at(s < 0 ? kLongX0 - 0.1f : kLongX1 + 0.1f, 0, middle) * turn_y(-90 * s);
        under_the_railway(h);
    }
}

// ---- Far away --------------------------------------------------------------------------------------

namespace {

int far_block(int variant)
{
    static constexpr const char* far_walls[] = {"far walls", "far walls ochre", "far walls brick", "far walls green", "far walls blue"};
    return once(std::format("far block {}", variant), [&](Parts& p) {
        static constexpr float wide[] = {8, 12, 14};        // whole windows of 2 m
        const vec3 size(wide[variant % 3], 6.7f + 3.0f * static_cast<float>(variant % 4), 8 + 2 * static_cast<float>(variant % 2));
        // The picture begins with a floor and a window. Cut anywhere, a roof goes through the middle of a row of windows, and by daylight that is a castle.
        MeshData walls = shell(size, 24, true, false);
        vec2 begin(1e9f, -1e9f);
        for (const Vertex& v : walls.vertices) begin = {std::min(begin.x, v.uv.x), std::max(begin.y, v.uv.y)};
        const vec2 off = begin - glm::round(begin * vec2(12, 8)) / vec2(12, 8);
        for (Vertex& v : walls.vertices) v.uv -= off;
        put(p, far_walls[variant % 5], walls);
        put(p, "far roofs", shell({size.x, 0.02f, size.z}, 4), at(0, size.y, 0));
        put(p, "far roofs", shell({2.4f, 2.2f, 2.6f}, 4), at(size.x * 0.2f, size.y, -size.z * 0.15f));
        if (variant % 2) put(p, "far roofs", shell({1.6f, 1.9f, 1.6f}, 4), at(-size.x * 0.25f, size.y, size.z * 0.2f));
    });
}

void tower()                            // a round sign on each side, and a lamp for aeroplanes
{
    Parts parts;
    put(parts, "tiles brown", shell({9.4f, 24, 9.0f}, 1.27f));
    for (int i = 1; i < 8; ++i) put(parts, "kerb", cuboid({9.7f, 0.18f, 9.3f}, 2.0f), at(0, 3.0f * static_cast<float>(i) + 0.4f, 0));
    put(parts, "concrete light", rounded_box({6.4f, 6.0f, 6.4f}, 0.05f, {2.4f}), at(0, 27, 0));
    put(parts, "concrete light", rounded_box({7.2f, 0.4f, 7.2f}, 0.05f, {2.4f}), at(0, 30.2f, 0));
    put(parts, "steel", rod({0, 30.1f, 0}, {0, 38, 0}, 0.08f, 8));
    put(parts, "warning lamp", ball(0.22f, 10, 6), at(0, 38, 0));
    std::vector<vec2> circle;
    for (int i = 0; i <= 40; ++i) circle.push_back(2.2f * vec2(std::cos(static_cast<float>(i) * kPi / 20), std::sin(static_cast<float>(i) * kPi / 20)));
    for (float a : {0.0f, 90.0f, 180.0f, 270.0f}) {
        const mat4 face = turn_y(a) * at(0, 27.1f, 3.26f);
        put(parts, "sign back dark", moved(alley::disc(2.35f, 40), turn(90, {1, 0, 0})), face);
        put(parts, "glow ice", alley::neon({circle}, 1, 0.035f), face * at(0, 0, 0.10f));
        put(parts, "glow honey", alley::neon(alley::umbrella_picture(), 2.5f, 0.040f), face * at(0, 0.05f, 0.11f));
    }
    for (int row = 1; row < 7; ++row) {
        for (int i = 0; i < 3; ++i) {
            const float x = -2.9f + 2.9f * static_cast<float>(i), y = 3.0f * static_cast<float>(row) + 1.9f;
            const int fill = static_cast<int>(dice.next() % 16);
            put(parts, fill < 5 ? "window unlit" : "window lit", window_picture(fill, 1.9f, 1.5f), at(x, y, 4.515f));
            for (float s : {-1.0f, 1.0f}) put(parts, "steel dark", cuboid({0.07f, 1.6f, 0.09f}), at(x + s * 0.98f, y, 4.53f)), put(parts, "steel dark", cuboid({2.0f, 0.07f, 0.09f}), at(x, y + s * 0.78f, 4.53f));
        }
    }
    file().object("tower", parts, at(38, 0, kLongEnd - 5.0f));
    file().node("vending machine", vending(1), at(39.6f, kPave, kLongEnd - 0.45f));
}

}   // namespace

void far_town()
{
    tower();
    // Hills all round, a few hundred metres off, so that the world has no edge.
    if (!in_a_world) file().object("hills", {{"far roofs", finish(sheet(96, 5, [](float u, float v) {
        const float a = u * 2 * kPi, wide = 330 + 90 * v, ridge = 34 + 22 * noise2({u * 9, 1.5f}, 9, 0, 891) + 9 * noise2({u * 31, 4.5f}, 31, 0, 892);
        return vec3(22 + wide * std::cos(a), -2 + ridge * std::sin(v * kPi / 2), -90 + wide * std::sin(a));
    }, [](float u, float v) { return vec2(u * 40, v * 4); }), 80)}});
    // Blocks around the quarter, five deep and higher the farther they are. Nobody will ever stand before them.
    for (int ring = 0; ring < 5; ++ring) {
        const float grow = 9 + 15.0f * static_cast<float>(ring);
        const vec2 low(-60 - grow, -212 - grow), high(104 + grow, 34 + grow);
        const auto put_block = [&](float x, float z) {
            const int variant = static_cast<int>(dice.next() % 12);
            const float up = 1 + 0.10f * static_cast<float>(ring) + (dice.unit() < 0.04f ? 1.0f : 0.0f), dx = dice.in(-1, 1), dz = dice.in(-1, 1);
            file().node("far block", far_block(variant), at(x + dx, -0.1f, z + dz) * turn_y(90.0f * static_cast<float>(dice.next() % 4)) * glm::scale(mat4(1), vec3(1, up, 1)));
        };
        for (float x = low.x; x <= high.x; x += dice.in(13, 17)) {
            put_block(x, low.y);
            if (!in_a_world) put_block(x, high.y);          // there somebody walks out into the land
        }
        for (float z = low.y + 14; z <= (in_a_world ? 30.0f : high.y - 14); z += dice.in(13, 17)) put_block(low.x, z), put_block(high.x, z);
    }
}

}   // namespace town
