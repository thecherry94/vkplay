// The ground floors: what a walker passes at arm's length, so most of the work is here.
//
// Each stands in a hole of a house's front: x along the wall, z out of it, y = 0 the street; one stands 11 cm higher, on the
// pavement. A shop is a room with light in it, and its light falls on the street. That makes the bright and
// dark places along a street: no wall lamp could do it as well.
#include "town.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace town {

namespace {

constexpr float kFloor = 0.125f;
Rng& chance = alley::rng;

// The room behind a hole `w` wide: floor at kFloor, a ceiling, three walls. Its slabs reach into each other.
void room(Parts& parts, float w, float ceiling, float depth, const char* walls, const char* floor, float uv, float floor_uv = 1.1f, const char* above = "ceiling")
{
    const float back = -0.28f - depth, middle = back / 2 - 0.13f, deep = depth + 0.10f;
    put(parts, walls, cuboid({w + 0.40f, ceiling + 0.32f, 0.15f}, uv), at(0, ceiling / 2, back - 0.075f));
    for (float s : {-1.0f, 1.0f}) put(parts, walls, cuboid({0.15f, ceiling + 0.28f, deep}, uv), at(s * (w / 2 + 0.105f), ceiling / 2, middle));
    put(parts, floor, cuboid({w + 0.38f, 0.15f, deep + 0.02f}, floor_uv), at(0, kFloor - 0.075f, middle));
    put(parts, above, cuboid({w + 0.33f, 0.15f, deep - 0.02f}, 2.0f), at(0, ceiling + 0.075f, middle));
}
void tubes(Parts& parts, float x, float y, float z, float length, bool along, const char* glow = "shop white")
{
    const vec3 size = along ? vec3(length, 0.035f, 0.14f) : vec3(0.14f, 0.035f, length);
    put(parts, glow, cuboid(size), at(x, y - 0.045f, z));
    put(parts, "enamel white", cuboid(size + vec3(0.04f, 0.0f, 0.04f)), at(x, y - 0.012f, z));
}
void bulb(Parts& parts, vec3 p, float cord)
{
    put(parts, "festoon", turned({{0, -0.105f}, {0.038f, -0.088f}, {0.048f, -0.058f}, {0.034f, -0.030f}, {0.014f, -0.018f, true}}, 8, 1, 1, 0.2f), at(p.x, p.y, p.z));
    put(parts, "lacquer", rod(p + vec3(0, -0.02f, 0), p + vec3(0, 0.03f, 0), 0.016f, 6));
    put(parts, "cable", rod(p + vec3(0, 0.02f, 0), p + vec3(0, cord, 0), 0.004f, 4));
}
void shade_lamp(Parts& parts, vec3 p, float r, const char* shade, float cord)
{
    put(parts, shade, turned({{r, 0, true}, {r * 0.92f, r * 0.12f}, {r * 0.40f, r * 0.55f}, {r * 0.18f, r * 0.80f, true}, {0, r * 0.82f}}, 16, 2, 1, 0.2f), at(p.x, p.y, p.z), 40);
    put(parts, "enamel white", turned({{0, r * 0.62f}, {r * 0.38f, r * 0.50f}, {r * 0.90f, r * 0.08f}, {r, 0}}, 16, 2, 1, 0.2f), at(p.x, p.y, p.z), 40);
    put(parts, "bulb", turned({{0, 0.010f, true}, {r * 0.72f, 0.016f, true}, {0, 0.026f}}, 10, 1, 1, 0.2f), at(p.x, p.y, p.z));
    put(parts, "cable", rod({p.x, p.y + r * 0.8f, p.z}, {p.x, p.y + cord, p.z}, 0.004f, 4));
}
MeshData bottle(float high, float r)
{
    return turned({{0, 0, true}, {r, 0.004f, true}, {r, high * 0.58f}, {r * 0.36f, high * 0.78f}, {r * 0.36f, high, true}, {0, high}}, 8, 1, 1, 0.2f);
}
MeshData bowl(float r)
{
    return turned({{r * 0.42f, 0, true}, {r * 0.80f, r * 0.25f}, {r, r * 0.62f, true}, {r * 0.70f, r * 0.28f}, {0, r * 0.14f}}, 11, 1, 1, 0.2f);
}

// A row of things, from x0 to x1, their fronts at z, on a board at y. books: their backs, side by side; otherwise packets, often
// several of a kind.
void packets(Parts& parts, float x0, float x1, float y, float z, float highest, float deep, bool books, float widest = 0.24f)
{
    int kind = 0;
    for (float x = x0; x < x1 - 0.02f;) {
        if (books || chance.unit() < 0.40f) kind = (books ? 0 : kBooks) + static_cast<int>(chance.next() % 32);
        const float w = std::min(books ? chance.in(0.028f, 0.062f) : chance.in(0.07f, widest), x1 - x), h = highest * (books ? chance.in(0.66f, 0.95f) : chance.in(0.45f, 0.95f)), back = chance.in(0, 0.025f), lean = chance.in(-3, 3);
        if (chance.unit() < (books ? 0.97f : 0.93f)) put(parts, "goods", goods(kind, {w - (books ? 0.002f : 0.008f), h, deep}), at(x + w / 2, y + h / 2, z - deep / 2 - back) * turn_y(books ? 0.0f : lean));
        x += w;
    }
}
void shelf(Parts& parts, float x0, float x1, float z, float deep, const std::vector<float>& heights, bool books, const char* boards = "wood dark", float widest = 0.24f)
{
    for (size_t i = 0; i < heights.size(); ++i) {
        put(parts, boards, cuboid({x1 - x0, 0.028f, deep}, 1.1f), at((x0 + x1) / 2, heights[i], z - deep / 2));
        const float room_above = i + 1 < heights.size() ? heights[i + 1] - heights[i] : 0.34f;
        packets(parts, x0 + 0.03f, x1 - 0.03f, heights[i] + 0.014f, z - 0.03f, room_above - 0.05f, deep - 0.08f, books, widest);
    }
    for (float x : {x0, x1}) put(parts, boards, cuboid({0.03f, heights.back() + 0.36f - kFloor, deep + 0.004f}, 1.1f), at(x, (heights.back() + 0.36f + kFloor) / 2, z - deep / 2));
}

// Cloths that hang in a doorway, with a picture on them (the lane's sheet of signs).
void door_cloths(Parts& parts, float x0, float x1, float top, int count, int picture_number, float length)
{
    put(parts, "wood dark", rod({x0 - 0.05f, top + 0.012f, -0.02f}, {x1 + 0.05f, top + 0.012f, -0.02f}, 0.013f, 7));
    const float each = (x1 - x0) / static_cast<float>(count);
    for (int i = 0; i < count; ++i) {
        const float u = 0.25f * static_cast<float>((picture_number + i) % 4);
        put(parts, "cloth signs", curtain(each - 0.02f, length, 1, 0.022f, 510 + static_cast<uint32_t>(i + picture_number * 5), {u + 0.004f, 0.2535f}, {u + 0.246f, 0.4965f}), at(x0 + each * static_cast<float>(i) + 0.01f, top, -0.02f), 80);
    }
}
// A sliding door of laths and paper with light behind it.
void paper_door(Parts& parts, float x, float w, float high, float z, bool lit)
{
    const mat4 here = at(x, kFloor, z);
    put(parts, lit ? "paper lit" : "cloth white", picture(w - 0.08f, high - 0.50f, {0.30f, 0.30f}, {0.45f, 0.70f}), here * at(0, 0.42f + (high - 0.50f) / 2, 0));
    put(parts, "wood dark", cuboid({w, 0.42f, 0.030f}, 1.1f), here * at(0, 0.21f, 0));
    put(parts, "wood dark", cuboid({w, 0.09f, 0.034f}, 1.1f), here * at(0, high - 0.045f, 0));
    for (float s : {-1.0f, 1.0f}) put(parts, "wood dark", cuboid({0.055f, high, 0.036f}, 1.1f), here * at(s * (w / 2 - 0.026f), high / 2 + 0.003f, 0));
    for (int i = 1; i < 5; ++i) put(parts, "wood dark", cuboid({0.016f, high - 0.5f, 0.022f}, 1.1f), here * at(w * (static_cast<float>(i) / 5 - 0.5f), 0.42f + (high - 0.5f) / 2, 0.012f));
    for (int i = 1; i < 6; ++i) put(parts, "wood dark", cuboid({w - 0.1f, 0.016f, 0.018f}, 1.1f), here * at(0, 0.42f + (high - 0.5f) * static_cast<float>(i) / 6, 0.012f));
}
// Posts, a lintel and a sill around a hole, and panes between them. Returns how wide each pane is.
void glazing(Parts& parts, float w, float h, const char* frame, const std::vector<float>& posts, float rail, bool glass = true)
{
    for (float x : posts) put(parts, frame, cuboid({0.06f, h, 0.09f}), at(x, h / 2 + 0.03f, -0.11f));
    put(parts, frame, cuboid({w - 0.01f, 0.09f, 0.10f}), at(0, h - 0.045f, -0.11f));
    put(parts, frame, cuboid({w - 0.01f, 0.10f, 0.10f}), at(0, kFloor + 0.05f, -0.11f));
    if (rail > 0) put(parts, frame, cuboid({w - 0.01f, 0.05f, 0.07f}), at(0, rail, -0.11f));
    if (glass) put(parts, "pane", picture(w - 0.02f, h - kFloor - 0.02f), at(0, (h + kFloor) / 2, -0.115f));
}

// ---- Shops -----------------------------------------------------------------------------

void noodles(Parts& parts, int variant)   // 3.8 x 2.45: a paper door under cloths, and a window to the kitchen
{
    constexpr float w = 3.8f, h = 2.45f, back = -2.48f;
    room(parts, w, 2.62f, 2.2f, "warm wall", "wood light", 2.6f);
    const float s = variant % 2 ? -1.0f : 1.0f;
    put(parts, "cedar", cuboid({1.98f, 0.86f, 0.06f}, 1.13f), at(-s * 0.88f, 0.55f, -0.05f));
    put(parts, "wood light", plank({2.08f, 0.05f, 0.42f}, 0.008f), at(-s * 0.88f, 1.0f, 0.0f));
    for (float x : {-1.86f, -0.0f, 1.86f}) put(parts, "wood dark", plank({0.09f, h, 0.10f}, 0.006f), at(x == 0.0f ? s * 0.13f : x, h / 2, -0.05f));
    put(parts, "wood dark", plank({w - 0.02f, 0.12f, 0.12f}, 0.006f), at(0, h - 0.063f, -0.05f));
    paper_door(parts, s * 1.36f, 0.92f, 2.18f, -0.09f, true);
    paper_door(parts, s * 0.72f, 0.92f, 2.18f, -0.14f, true);
    door_cloths(parts, std::min(s * 0.22f, s * 1.76f), std::max(s * 0.22f, s * 1.76f), 2.31f, 3, variant, 0.62f);
    // Inside: a counter, the stove, shelves with bowls, two shades.
    for (float x : {-0.4f, -1.35f}) shade_lamp(parts, {s * x, 1.92f, -0.62f}, 0.14f, "enamel green", 0.7f);
    put(parts, "lamp warm", cuboid({1.6f, 0.03f, 0.2f}), at(-s * 0.7f, 2.585f, -1.2f));
    put(parts, "steel", cuboid({1.6f, 0.84f, 0.55f}), at(-s * 0.9f, 0.55f, -1.55f));
    for (float x : {-0.45f, -1.15f}) {
        put(parts, "steel", turned({{0, 0, true}, {0.18f, 0, true}, {0.19f, 0.02f}, {0.19f, 0.27f, true}, {0.175f, 0.27f, true}, {0.17f, 0.2f, true}, {0, 0.2f}}, 18, 1, 1, 0.5f), at(s * x, 0.97f, -1.52f));
    }
    for (float y : {1.42f, 1.78f}) {
        put(parts, "wood dark", cuboid({3.4f, 0.03f, 0.26f}, 1.1f), at(0, y, back + 0.13f));
        for (float x = -1.6f; x < 1.6f; x += 0.19f) {
            if (chance.next() % 3) {
                const int high = 2 + static_cast<int>(chance.next() % 4);
                for (int i = 0; i < high; ++i) put(parts, i % 3 == 1 ? "porcelain blue" : "porcelain", bowl(0.075f), at(x, y + 0.016f + 0.022f * static_cast<float>(i), back + 0.13f));
            } else put(parts, chance.next() % 2 ? "glass green" : "glass brown", bottle(chance.in(0.20f, 0.30f), 0.036f), at(x, y + 0.015f, back + 0.13f));
        }
    }
    for (int i = 0; i < 6; ++i) {
        const float u = static_cast<float>((i + variant) % 8) / 8;
        put(parts, "signs", picture(0.13f, 0.33f, {u + 0.004f, 0.504f}, {u + 0.121f, 0.746f}), at(-1.3f + 0.42f * static_cast<float>(i), 2.24f, back + 0.0125f));
    }
    // On the counter.
    for (float x : {-0.35f, -1.05f, -1.60f}) {
        put(parts, "lacquer", turned({{0, 0, true}, {0.034f, 0, true}, {0.038f, 0.09f, true}, {0, 0.085f}}, 10, 1, 1, 0.2f), at(s * x, 1.025f, 0.06f));
        for (int i = 0; i < 5; ++i) put(parts, "wood light", rod(vec3(s * x + 0.006f * std::cos(static_cast<float>(i) * 1.3f), 1.09f + 0.0006f * static_cast<float>(i), 0.06f + 0.006f * std::sin(static_cast<float>(i) * 1.3f)), vec3(s * x + 0.018f * std::cos(static_cast<float>(i) * 1.3f), 1.232f + 0.0014f * static_cast<float>(i), 0.06f + 0.018f * std::sin(static_cast<float>(i) * 1.3f)), 0.003f, 4));
        put(parts, "glass brown", bottle(0.15f, 0.028f), at(s * x + 0.12f, 1.025f, 0.05f));
    }
    put(parts, "porcelain", bowl(0.095f), at(-s * 0.72f, 1.026f, 0.08f));
}

void grocer(Parts& parts, int variant)   // 4.4 x 2.6: open, fruit on slanting crates out to the pavement
{
    constexpr float w = 4.4f;
    room(parts, w, 2.72f, 2.8f, variant % 2 ? "render cream" : "warm wall", "yard", 2.6f, 2.4f);
    shelf(parts, -2.1f, 2.1f, -2.72f, 0.34f, {0.55f, 0.95f, 1.35f, 1.75f}, false);
    for (float z : {-0.75f, -2.0f}) tubes(parts, 0.9f, 2.70f, z, 1.5f, true, "room warm");
    for (float x : {-1.6f, -0.6f, 0.45f, 1.55f}) bulb(parts, {x, 2.08f, 0.10f}, 0.62f);
    static constexpr const char* fruits[] = {"plastic orange", "plastic yellow", "plastic red", "leaf", "cloth plum", "plastic green", "leaf yellow", "cloth mustard"};
    for (int row = 0; row < 3; ++row) {
        for (int i = 0; i < 6; ++i) {   // boxes that lean towards the customer
            const float x = -1.80f + 0.72f * static_cast<float>(i), y = 0.42f + 0.20f * static_cast<float>(row), z = 0.42f - 0.47f * static_cast<float>(row);
            const mat4 place = at(x, y, z) * turn(17, {1, 0, 0});
            put(parts, "wood light", cuboid({0.672f, 0.02f, 0.45f}, 1.1f), place);
            for (float s : {-1.0f, 1.0f}) put(parts, "wood light", cuboid({0.68f, 0.12f, 0.018f}, 1.1f), place * at(0, 0.052f, s * 0.226f)), put(parts, "wood light", cuboid({0.018f, 0.12f, 0.43f}, 1.1f), place * at(s * 0.329f, 0.054f, 0));
            const char* fruit = fruits[(i * 3 + row * 5 + variant) % 8];
            const float r = 0.050f + 0.008f * static_cast<float>((i + row) % 3);
            const MeshData one = ball(r, 7, 4);
            for (float px = -0.31f + r; px < 0.31f; px += r * 1.95f)
                for (float pz = -0.21f + r; pz < 0.21f; pz += r * 1.95f) put(parts, fruit, one, place * at(px + chance.in(-0.006f, 0.006f), 0.012f + r + chance.in(0, 0.035f), pz));
            if ((i + row) % 2 == 0) put(parts, "menu", picture(0.14f, 0.11f, {0.1f, 0.40f + 0.13f * static_cast<float>(row)}, {0.9f, 0.52f + 0.13f * static_cast<float>(row)}), place * at(0.12f, 0.20f, -0.19f) * turn(-14, {1, 0, 0}));
        }
        put(parts, "wood dark", cuboid({4.30f, 0.05f, 0.05f}, 1.1f), at(0, 0.33f + 0.20f * static_cast<float>(row), 0.58f - 0.47f * static_cast<float>(row)));
    }
    for (float x : {-2.1f, 0.0f, 2.1f}) put(parts, "wood dark", cuboid({0.046f, 0.28f, 0.046f}, 1.1f), at(x, kPave + 0.128f, 0.58f)), put(parts, "wood dark", cuboid({0.046f, 0.62f, 0.046f}, 1.1f), at(x, kPave + 0.308f, -0.36f));
    // Strings of onions, and paper bags on a hook.
    for (int k = 0; k < 3; ++k)
        for (int i = 0; i < 7; ++i) put(parts, k == 1 ? "porcelain" : "cloth mustard", ball(0.040f, 7, 4), at(-2.0f + 0.13f * static_cast<float>(k) + (i % 2 ? 0.03f : -0.03f), 2.28f - 0.075f * static_cast<float>(i), -0.16f));
    put(parts, "cardboard", cuboid({0.24f, 0.34f, 0.05f}, 0.7f), at(2.02f, 1.9f, -0.10f));
}

void laundry(Parts& parts, int)   // 4.4 x 2.5: two rows of drums behind glass, in cold light all night
{
    constexpr float w = 4.4f, h = 2.5f, back = -2.58f;
    room(parts, w, 2.66f, 2.3f, "tiles white", "tiles", 1.27f, 1.27f);
    glazing(parts, w, h, "enamel white", {-2.17f, -0.55f, 0.55f, 2.17f}, 0);
    for (float z : {-0.75f, -1.75f}) tubes(parts, 0, 2.64f, z, 3.6f, true);
    for (int row = 0; row < 2; ++row) {
        for (int i = 0; i < 6; ++i) {
            const float x = -1.80f + 0.72f * static_cast<float>(i), y = kFloor + 0.12f + 0.50f + 1.00f * static_cast<float>(row);
            put(parts, (i + row) % 5 == 3 ? "enamel cream" : "enamel white", rounded_box({0.70f, 0.98f, 0.72f}, 0.018f, {1.2f, Grain::None, anywhere()}), at(x, y, back + 0.37f));
            const mat4 door = at(x, y - 0.06f, back + 0.735f) * turn(90, {1, 0, 0});
            put(parts, "chrome", turned({{0.185f, 0.0f, true}, {0.245f, 0.0f, true}, {0.240f, 0.030f}, {0.195f, 0.036f, true}, {0.185f, 0.0f}}, 24, 1, 1, 0.3f), door);
            put(parts, "glass dark", turned({{0.19f, 0.012f, true}, {0.12f, 0.028f}, {0, 0.034f}}, 20, 2, 1, 0.3f), door);
            put(parts, "steel", cuboid({0.62f, 0.13f, 0.012f}), at(x, y + 0.36f, back + 0.733f));
            put(parts, (i * 3 + row) % 4 == 0 ? "button red" : "button green", picture(0.05f, 0.022f), at(x + 0.20f, y + 0.37f, back + 0.7405f));
            put(parts, "screen", picture(0.11f, 0.05f, {0.01f, 0.51f}, {0.2f, 0.6f}), at(x + 0.05f, y + 0.37f, back + 0.7405f));
        }
    }
    put(parts, "enamel white", cuboid({4.36f, 0.12f, 0.70f}), at(0, kFloor + 0.06f, back + 0.36f));
    // A bench, baskets, somebody's magazine, a soap machine.
    put(parts, "wood light", plank({1.7f, 0.05f, 0.40f}, 0.01f), at(-1.15f, 0.55f, -0.62f));
    for (float x : {-1.85f, -0.45f}) put(parts, "steel", cuboid({0.04f, 0.42f, 0.34f}), at(x, 0.33f, -0.62f));
    put(parts, "posters", picture(0.26f, 0.20f, {0.51f, 0.1f}, {0.74f, 0.8f}), at(-1.5f, 0.577f, -0.6f) * turn(-90, {1, 0, 0}));
    for (int i = 0; i < 2; ++i) put(parts, i ? "plastic teal" : "plastic orange", turned({{0, 0, true}, {0.19f, 0, true}, {0.25f, 0.27f, true}, {0.24f, 0.27f, true}, {0.18f, 0.02f, true}, {0, 0.02f}}, 14, 1, 1, 0.4f), at(1.1f + 0.58f * static_cast<float>(i), kFloor + 0.005f, -0.75f - 0.3f * static_cast<float>(i)));
    put(parts, "cloth white", ball(0.17f, 9, 5), at(1.1f, 0.36f, -0.75f));
    put(parts, "posters", picture(0.50f, 0.72f, {0.252f, 0.002f}, {0.498f, 0.998f}), at(2.195f, 1.6f, -1.1f) * turn_y(-90));
    put(parts, "signs", picture(0.30f, 0.30f, {0.252f, 0.752f}, {0.498f, 0.998f}), at(-1.35f, 1.75f, -0.108f));
}

void lamps(Parts& parts, int variant)   // 3.6 x 2.5: every lamp in the shop is lit
{
    constexpr float w = 3.6f, h = 2.5f, back = -2.28f;
    room(parts, w, 2.66f, 2.0f, "render dark", "wood dark", 3.0f, 1.1f, "wood dark");
    glazing(parts, w, h, "wood dark", {-1.77f, -0.62f, 0.5f, 1.77f}, 0.62f);
    put(parts, "wood dark", cuboid({2.2f, 0.45f, 0.08f}, 1.1f), at(-0.68f, 0.36f, -0.08f));
    put(parts, "wood light", plank({2.25f, 0.05f, 0.75f}, 0.006f), at(-0.65f, 0.60f, -0.55f));
    static constexpr const char* globes[] = {"globe warm", "globe amber", "globe rose", "globe warm", "globe teal", "globe amber"};
    for (int i = 0; i < 17; ++i) {      // hanging at all heights
        const float x = -1.55f + 3.1f * static_cast<float>((i * 7) % 17) / 16, z = -0.42f - 1.55f * static_cast<float>((i * 5) % 9) / 8, r = 0.075f + 0.022f * static_cast<float>((i * 3 + variant) % 4);
        const float y = 1.42f + 0.95f * static_cast<float>((i * 11) % 17) / 17;
        const char* glow = globes[(i + variant) % 6];
        if (i % 4 == 1) put(parts, glow, turned({{0, -r * 1.3f}, {r * 0.9f, -r * 0.5f, true}, {r * 0.5f, r * 0.9f, true}, {0, r * 0.9f}}, 8, 1, 1, 1), at(x, y, z));
        else put(parts, glow, ball(r, 9, 5), at(x, y, z));
        put(parts, "brass", turned({{r * 0.42f, r * 0.86f, true}, {r * 0.36f, r * 1.12f, true}, {0, r * 1.14f}}, 9, 1, 1, 1), at(x, y, z));
        put(parts, "cable", rod({x, y + r, z}, {x, 2.66f, z}, 0.004f, 4));
    }
    for (int i = 0; i < 5; ++i) {       // on the table in the window: feet of brass, shades of cloth
        const float x = -1.55f + 0.44f * static_cast<float>(i), high = 0.24f + 0.05f * static_cast<float>((i * 2) % 3);
        put(parts, i % 2 ? "porcelain blue" : "brass", turned({{0, 0, true}, {0.06f, 0, true}, {0.055f, 0.014f, true}, {0.014f, 0.03f}, {0.026f, high * 0.5f}, {0.010f, high, true}, {0, high}}, 10, 2, 1, 1), at(x, 0.626f, -0.52f - 0.1f * static_cast<float>(i % 2)));
        put(parts, globes[(i * 2 + 1 + variant) % 6], turned({{0.115f, 0, true}, {0.065f, 0.13f, true}}, 10, 1, 1, 1), at(x, 0.626f + high - 0.02f, -0.52f - 0.1f * static_cast<float>(i % 2)));
    }
    shelf(parts, -1.7f, 1.7f, back + 0.32f, 0.30f, {0.62f, 1.02f, 1.42f}, false);
}

void books(Parts& parts, int)   // 3.8 x 2.5: books up to the ceiling, and more of them in boxes outside
{
    constexpr float w = 3.8f, back = -2.58f;
    room(parts, w, 2.66f, 2.3f, "warm wall", "wood light", 2.6f);
    const std::vector<float> rows = {0.36f, 0.66f, 0.96f, 1.26f, 1.56f, 1.86f, 2.16f};
    shelf(parts, -1.86f, 1.86f, back + 0.26f, 0.25f, rows, true);
    for (float s : {-1.0f, 1.0f}) {     // along both walls: the same, turned
        Parts side;
        shelf(side, -1.0f, 1.0f, 0, 0.24f, rows, true);
        for (const Part& p : side) put(parts, p.material.c_str(), p.mesh, at(s * 1.66f, 0, -1.28f) * turn_y(-90 * s));
    }
    put(parts, "wood light", cuboid({1.1f, 0.75f, 0.8f}, 1.1f), at(0, 0.50f, -1.35f));
    packets(parts, -0.50f, 0.50f, 0.876f, -1.0f, 0.22f, 0.16f, true);
    packets(parts, -0.50f, 0.50f, 0.876f, -1.35f, 0.26f, 0.18f, true);
    for (float x : {-0.75f, 0.75f}) shade_lamp(parts, {x, 2.05f, -0.85f}, 0.17f, "enamel green", 0.6f);
    put(parts, "lamp warm", cuboid({2.4f, 0.03f, 0.16f}), at(0, 2.63f, -1.75f));
    for (int i = 0; i < 4; ++i) {       // boxes of cheap ones on trestles, under the awning
        const float x = -1.35f + 0.90f * static_cast<float>(i);
        put(parts, "wood light", cuboid({0.79f, 0.02f, 0.39f}, 1.1f), at(x, 0.72f, 0.34f));
        for (float s : {-1.0f, 1.0f}) put(parts, "wood light", cuboid({0.80f, 0.16f, 0.016f}, 1.1f), at(x, 0.792f, 0.34f + s * 0.195f)), put(parts, "wood light", cuboid({0.016f, 0.16f, 0.37f}, 1.1f), at(x + s * 0.390f, 0.794f, 0.34f));
        packets(parts, x - 0.38f, x + 0.38f, 0.73f, 0.51f, 0.25f, 0.16f, true);
        packets(parts, x - 0.38f, x + 0.38f, 0.73f, 0.33f, 0.27f, 0.16f, true);
        for (float s : {-1.0f, 1.0f}) put(parts, "wood dark", cuboid({0.04f, 0.60f, 0.36f}, 1.1f), at(x + s * 0.33f, kPave + 0.30f, 0.34f));
    }
}

void garage(Parts& parts, int variant)   // 3.9 x 2.75: the shutter half up, a workshop under a tube
{
    constexpr float w = 3.9f, h = 2.75f, back = -4.28f;
    room(parts, w, 2.95f, 4.0f, "concrete", "yard", 2.4f, 2.4f, "concrete");
    const float open = 1.98f;
    put(parts, variant % 2 ? "shutter green" : "shutter", cuboid({w + 0.012f, h - open + 0.05f, 0.04f}, 2.0f), at(0, open + (h - open) / 2, -0.17f));
    put(parts, "steel", cuboid({w - 0.1f, 0.06f, 0.06f}), at(0, open, -0.17f));
    for (float s : {-1.0f, 1.0f}) put(parts, "steel dark", cuboid({0.09f, h, 0.13f}), at(s * (w / 2 - 0.035f), h / 2, -0.12f));
    for (float x : {-0.9f, 0.9f}) tubes(parts, x, 2.93f, -1.7f, 1.8f, false);
    tubes(parts, 0, 2.93f, -3.4f, 1.8f, true);
    // The bench at the back, tools on a board.
    put(parts, "wood dark", plank({3.2f, 0.07f, 0.65f}, 0.01f), at(0.1f, 0.92f, back + 0.34f));
    for (float x : {-1.4f, 0.1f, 1.6f}) put(parts, "steel dark", cuboid({0.06f, 0.78f, 0.58f}), at(x, 0.51f, back + 0.34f));
    put(parts, "paint green", cuboid({2.6f, 0.95f, 0.03f}, 1.6f), at(0.1f, 1.68f, back + 0.02f));
    for (int i = 0; i < 15; ++i) {
        const float x = -1.05f + 0.165f * static_cast<float>(i), l = 0.16f + 0.05f * static_cast<float>((i * 3) % 5), y = 1.98f - 0.42f * static_cast<float>(i % 2);
        put(parts, i % 3 ? "steel" : "plastic red", cuboid({0.022f, l, 0.014f}), at(x, y - l / 2, back + 0.045f));
        put(parts, i % 3 == 1 ? "plastic orange" : "steel", cuboid({0.052f, 0.05f, 0.018f}), at(x, y - (i % 2 ? 0.0f : l), back + 0.046f));
    }
    packets(parts, -1.2f, 0.6f, 0.956f, back + 0.50f, 0.22f, 0.20f, false);
    put(parts, "steel dark", cuboid({0.22f, 0.20f, 0.16f}), at(1.2f, 1.05f, back + 0.45f));
    // Tyres, a drum of oil, a trolley.
    for (int i = 0; i < 4; ++i) put(parts, "rubber", alley::ring(0.235f, 0.075f, 22, 8), at(-1.50f + 0.02f * static_cast<float>(i % 2), kFloor + 0.08f + 0.150f * static_cast<float>(i), -1.38f + 0.015f * static_cast<float>(i)));
    for (int i = 0; i < 2; ++i) put(parts, i ? "enamel blue" : "enamel red", turned({{0, 0, true}, {0.285f, 0, true}, {0.29f, 0.29f}, {0.298f, 0.30f}, {0.29f, 0.31f}, {0.29f, 0.59f}, {0.298f, 0.60f}, {0.29f, 0.61f}, {0.285f, 0.88f, true}, {0.265f, 0.86f, true}, {0, 0.86f}}, 20, 1, 1, 0.8f), at(1.55f, kFloor - 0.004f, -2.2f - 0.66f * static_cast<float>(i)));
    put(parts, "enamel red", rounded_box({0.62f, 0.62f, 0.42f}, 0.012f, {0.8f}), at(-1.45f, 0.50f, -2.6f));
    for (int i = 0; i < 4; ++i) put(parts, "steel", cuboid({0.52f, 0.02f, 0.03f}), at(-1.45f, 0.28f + 0.14f * static_cast<float>(i), -2.38f));
    for (float s : {-1.0f, 1.0f}) {     // on the side walls: shelves with cans, a calendar, hoses, a jacket
        const mat4 side = at(s * 1.955f, 0, 0) * turn_y(-90 * s);
        put(parts, "posters", picture(0.42f, 0.60f, {s > 0 ? 0.502f : 0.002f, 0.002f}, {s > 0 ? 0.748f : 0.248f, 0.998f}), side * at(-s * 1.15f, 1.72f, 0.004f));        // x of this frame runs into the shop on one side and out of it on the other
        put(parts, "cable", alley::ring(0.20f, 0.018f, 22, 6), side * at(-s * 0.55f, 1.62f, 0.03f) * turn(90, {1, 0, 0}));
        put(parts, "plastic orange", alley::ring(0.17f, 0.014f, 22, 6), side * at(-s * 0.55f, 1.55f, 0.055f) * turn(86, {1, 0, 0}));
        Parts rack;
        shelf(rack, -0.7f, 0.7f, 0, 0.26f, {1.25f, 1.62f}, false, "steel dark", 0.18f);
        for (const Part& p : rack) put(parts, p.material.c_str(), p.mesh, side * at(-s * 2.3f, 0, 0.27f));
    }
    // An engine out of something, on a stand under the light.
    put(parts, "steel dark", cuboid({0.7f, 0.05f, 0.5f}), at(0.15f, 0.55f, -1.75f));
    for (float x : {-0.12f, 0.42f}) for (float z : {-1.95f, -1.55f}) put(parts, "steel dark", rod({x, kFloor, z}, {x, 0.55f, z}, 0.02f, 6));
    put(parts, "steel", rounded_box({0.36f, 0.26f, 0.30f}, 0.03f, {0.6f}), at(0.15f, 0.71f, -1.75f));
    for (int i = 0; i < 7; ++i) put(parts, "steel", cuboid({0.30f, 0.012f, 0.26f}), at(0.15f, 0.87f + 0.030f * static_cast<float>(i), -1.75f) * turn(8, {0, 0, 1}));
    put(parts, "chrome", pipe({{0.33f, 0.76f, -1.62f}, {0.50f, 0.72f, -1.55f}, {0.66f, 0.60f, -1.50f}, {0.95f, 0.585f, -1.48f}}, 0.030f, 9, 3));
}

void arcade(Parts& parts, int variant)   // 4.4 x 2.6: screens and claws in a dark room
{
    constexpr float w = 4.4f, h = 2.6f, back = -3.08f, foot = kFloor - 0.004f;      // things stand a little in the floor
    room(parts, w, 2.76f, 2.8f, "render dark", "lacquer", 3.0f, 1.0f, "steel dark");
    static constexpr const char* prizes[] = {"plastic red", "plastic yellow", "cloth white", "plastic teal", "cloth plum", "plastic orange"};
    static constexpr const char* bodies[] = {"plastic blue", "plastic red", "plastic teal", "cloth plum", "plastic orange"};
    static constexpr const char* glows[] = {"glow pink", "glow teal", "glow violet", "glow amber", "glow green"};
    for (int i = 0; i < 5; ++i) {       // along the back
        const float x = -1.74f + 0.87f * static_cast<float>(i), z = back + 0.42f;
        const char* body = bodies[(i + variant) % 5];
        put(parts, body, cuboid({0.68f, 1.02f, 0.62f}), at(x, foot + 0.51f, z));
        put(parts, body, cuboid({0.68f, 0.72f, 0.34f}), at(x, foot + 1.36f, z - 0.14f));
        put(parts, "screen", window_picture((i * 5 + 4 + variant) % 16, 0.54f, 0.44f), at(x, foot + 1.29f, z + 0.045f) * turn(-12, {1, 0, 0}));
        put(parts, glows[(i + variant) % 5], cuboid({0.60f, 0.13f, 0.02f}), at(x, foot + 1.64f, z + 0.045f));
        put(parts, "lacquer", cuboid({0.62f, 0.05f, 0.26f}), at(x, foot + 1.03f, z + 0.18f) * turn(10, {1, 0, 0}));
        for (int b = 0; b < 4; ++b) put(parts, b % 2 ? "button red" : "button green", turned({{0.018f, 0, true}, {0.016f, 0.012f, true}, {0, 0.014f}}, 7, 1, 1, 1), at(x + 0.02f + 0.07f * static_cast<float>(b), foot + 1.062f, z + 0.19f));
        put(parts, "stool", turned({{0, 0.42f, true}, {0.16f, 0.42f, true}, {0.165f, 0.45f}, {0.15f, 0.48f}, {0, 0.485f}}, 14, 1, 1, 0.4f), at(x, foot, z + 0.72f));
        put(parts, "chrome", rod({x, foot, z + 0.72f}, {x, foot + 0.43f, z + 0.72f}, 0.03f, 8));
    }
    for (float s : {-1.0f, 1.0f}) {     // two glass boxes with prizes, by the door
        const float x = s * 1.45f, z = -0.72f;
        const char* body = bodies[(variant + (s > 0)) % 5];
        put(parts, body, cuboid({0.86f, 0.70f, 0.80f}), at(x, foot + 0.43f, z));
        put(parts, "soot", cuboid({0.80f, 0.08f, 0.74f}), at(x, foot + 0.04f, z));
        put(parts, body, cuboid({0.88f, 0.26f, 0.82f}), at(x, foot + 1.86f, z));
        put(parts, glows[(variant + (s > 0 ? 3 : 0)) % 5], cuboid({0.80f, 0.035f, 0.02f}), at(x, foot + 1.965f, z + 0.415f));
        put(parts, "sign lit", sign_picture(kUprights + (variant * 5 + (s > 0 ? 9 : 2)) % 16, 0.76f, 0.19f), at(x, foot + 1.845f, z + 0.4115f));
        // Its front: where the prizes come out, where the coins go in, a stick and a button to steer, and what it calls itself.
        const float face = z + 0.4005f;
        put(parts, "steel dark", cuboid({0.30f, 0.23f, 0.012f}), at(x - 0.22f, foot + 0.30f, face));
        put(parts, "lacquer", cuboid({0.255f, 0.185f, 0.012f}), at(x - 0.22f, foot + 0.30f, face + 0.0035f) * turn(-3, {1, 0, 0}));
        put(parts, "steel", cuboid({0.17f, 0.25f, 0.014f}), at(x + 0.27f, foot + 0.31f, face));
        put(parts, "soot", cuboid({0.045f, 0.007f, 0.006f}), at(x + 0.27f, foot + 0.38f, face + 0.0085f));
        put(parts, "chrome", cuboid({0.050f, 0.036f, 0.008f}), at(x + 0.27f, foot + 0.27f, face + 0.0085f));
        put(parts, "sign lit", sign_picture(kUprights + (variant * 5 + (s > 0 ? 9 : 2)) % 16, 0.68f, 0.17f), at(x, foot + 0.57f, face + 0.0012f));
        put(parts, "lacquer", cuboid({0.82f, 0.045f, 0.17f}), at(x, foot + 0.765f, z + 0.455f) * turn(14, {1, 0, 0}));
        put(parts, "chrome", rod({x - 0.17f, foot + 0.78f, z + 0.47f}, {x - 0.172f, foot + 0.845f, z + 0.485f}, 0.006f, 6));
        put(parts, "plastic red", ball(0.019f, 9, 6), at(x - 0.172f, foot + 0.855f, z + 0.487f));
        for (const float b : {0.10f, 0.19f}) put(parts, "plastic yellow", turned({{0.026f, 0, true}, {0.023f, 0.014f, true}, {0, 0.017f}}, 12, 1, 1, 1), at(x + b, foot + 0.783f, z + 0.465f) * turn(14, {1, 0, 0}));
        put(parts, "shop white", cuboid({0.70f, 0.02f, 0.10f}), at(x, foot + 1.715f, z + 0.28f));
        for (float a : {-1.0f, 1.0f}) for (float b : {-1.0f, 1.0f}) put(parts, "chrome", cuboid({0.03f, 0.97f, 0.03f}), at(x + a * 0.4135f, foot + 1.26f, z + b * 0.3835f));
        for (int i = 0; i < 26; ++i) put(parts, prizes[chance.next() % 6], ball(chance.in(0.05f, 0.09f), 7, 4), at(x + chance.in(-0.32f, 0.32f), foot + 0.82f + chance.in(0, 0.13f), z + chance.in(-0.30f, 0.30f)));
        put(parts, "chrome", rod({x + 0.05f, foot + 1.71f, z}, {x + 0.05f, foot + 1.42f, z}, 0.008f, 5));
        for (int i = 0; i < 3; ++i) put(parts, "chrome", pipe({{x + 0.05f, foot + 1.42f, z}, vec3(x + 0.05f + 0.09f * std::cos(2.1f * static_cast<float>(i)), foot + 1.36f, z + 0.09f * std::sin(2.1f * static_cast<float>(i))), vec3(x + 0.05f + 0.05f * std::cos(2.1f * static_cast<float>(i)), foot + 1.27f, z + 0.05f * std::sin(2.1f * static_cast<float>(i)))}, 0.008f, 5, 2));
    }
    // Light around the opening, in two colours.
    const char *a = glows[variant % 5], *b = glows[(variant + 2) % 5];
    for (float s : {-1.0f, 1.0f}) put(parts, a, rod({s * (w / 2 - 0.09f), 0.30f, -0.05f}, {s * (w / 2 - 0.09f), h - 0.12f, -0.05f}, 0.016f, 5)), put(parts, b, rod({s * (w / 2 - 0.17f), 0.30f, -0.07f}, {s * (w / 2 - 0.17f), h - 0.20f, -0.07f}, 0.012f, 5));
    put(parts, a, rod({-w / 2 + 0.09f, h - 0.10f, -0.05f}, {w / 2 - 0.09f, h - 0.10f, -0.05f}, 0.016f, 5));
    put(parts, b, rod({-w / 2 + 0.17f, h - 0.18f, -0.07f}, {w / 2 - 0.17f, h - 0.18f, -0.07f}, 0.012f, 5));
    for (float s : {-1.0f, 1.0f}) put(parts, "steel dark", cuboid({0.24f, h, 0.05f}), at(s * (w / 2 - 0.12f), h / 2, -0.12f));
    put(parts, "steel dark", cuboid({w - 0.47f, 0.26f, 0.05f}), at(0, h - 0.13f, -0.12f));
}

void chemist(Parts& parts, int variant)   // 5.0 x 2.6: the brightest shop in the street
{
    constexpr float w = 5.0f, h = 2.6f, back = -3.38f;
    room(parts, w, 2.78f, 3.1f, "tiles white", "tiles white", 1.27f, 1.27f, "enamel white");
    glazing(parts, w, h, "steel", {-2.47f, -0.95f, 0.0f, 0.95f, 2.47f}, 0);
    for (float z : {-0.7f, -1.6f, -2.5f}) for (float x : {-1.25f, 1.25f}) tubes(parts, x, 2.76f, z, 1.9f, true);
    shelf(parts, -2.45f, 2.45f, back + 0.40f, 0.38f, {0.45f, 0.82f, 1.19f, 1.56f, 1.93f}, false, "enamel white", 0.17f);
    for (float x : {-1.62f, 0.25f, 1.7f}) {     // low shelves one looks over, from the front to the back
        for (float s : {-1.0f, 1.0f}) {
            Parts side;
            shelf(side, -0.85f, 0.85f, 0, 0.20f, {0.32f, 0.62f, 0.92f}, false, "enamel white", 0.15f);
            for (const Part& p : side) put(parts, p.material.c_str(), p.mesh, at(x + s * 0.21f, 0, -1.65f) * turn_y(90 * s));
        }
    }
    // A counter with a till, a stand by the door, posters on the glass.
    put(parts, variant % 2 ? "plastic teal" : "plastic orange", cuboid({0.55f, 0.90f, 1.1f}), at(-2.18f, 0.57f, -1.2f));
    put(parts, "plastic dark", cuboid({0.30f, 0.22f, 0.32f}), at(-2.18f, 1.13f, -1.1f));
    put(parts, "posters", picture(0.44f, 0.62f, {0.502f, 0.002f}, {0.748f, 0.998f}), at(-1.70f, 1.55f, -0.108f));
    put(parts, "posters", picture(0.44f, 0.62f, {0.252f, 0.002f}, {0.498f, 0.998f}), at(1.72f, 1.50f, -0.108f));
    put(parts, "signs", picture(0.24f, 0.24f, {0.502f, 0.752f}, {0.748f, 0.998f}), at(0.47f, 1.35f, -0.108f));
    for (float s : {-1.0f, 1.0f}) put(parts, "steel", rod({s * 0.10f, 0.95f, -0.045f}, {s * 0.10f, 1.45f, -0.045f}, 0.014f, 7));
}

void tea(Parts& parts, int variant)   // 4.2 x 2.5: an old house front of laths, light through paper
{
    constexpr float w = 4.2f, h = 2.5f;
    room(parts, w, 2.62f, 1.2f, "warm wall", "wood light", 2.6f);
    put(parts, "lamp warm", cuboid({3.2f, 0.03f, 0.14f}), at(0, 2.585f, -0.75f));
    const float s = variant % 2 ? -1.0f : 1.0f;
    // Laths before the glowing paper.
    put(parts, "paper lit", picture(2.55f, 1.62f, {0.27f, 0.30f}, {0.48f, 0.70f}), at(-s * 0.74f, 1.42f, -0.14f));
    put(parts, "cedar dark", cuboid({2.62f, 0.50f, 0.08f}, 1.13f), at(-s * 0.74f, 0.36f, -0.08f));
    for (int i = 0; i < 38; ++i) put(parts, "wood dark", cuboid({i % 4 ? 0.024f : 0.042f, 1.62f, 0.042f}, 1.1f), at(-s * 0.74f + 2.52f * (static_cast<float>(i) / 37 - 0.5f), 1.42f, -0.055f));
    for (float y : {0.64f, 1.42f, 2.24f}) put(parts, "wood dark", cuboid({2.60f, 0.05f, 0.05f}, 1.1f), at(-s * 0.74f, y, -0.088f));
    for (float x : {-2.05f, 2.05f, s * 0.62f}) put(parts, "wood dark", plank({0.11f, h, 0.13f}, 0.006f), at(x, h / 2, -0.05f));
    put(parts, "wood dark", plank({w - 0.02f, 0.16f, 0.14f}, 0.006f), at(0, h - 0.083f, -0.05f));
    paper_door(parts, s * 1.34f, 1.34f, 2.18f, -0.10f, true);
    door_cloths(parts, s * 1.34f - 0.62f, s * 1.34f + 0.62f, 2.30f, 2, variant * 2 + 1, 0.85f);
    // A stone to step on, a bench, a barrel for rain.
    put(parts, "kerb", rounded_box({1.15f, 0.13f, 0.36f}, 0.03f, {2.0f}), at(s * 1.34f, kPave + 0.055f, 0.24f));
    put(parts, "wood dark", plank({1.35f, 0.05f, 0.32f}, 0.008f), at(-s * 1.0f, kPave + 0.42f, 0.26f));
    for (float x : {-0.55f, 0.55f}) put(parts, "wood dark", plank({0.06f, 0.40f, 0.28f}, 0.006f), at(-s * 1.0f + x, kPave + 0.20f, 0.26f));
}

void shutter(Parts& parts, float w, float h, const char* material)
{
    put(parts, material, cuboid({w + 0.02f, h, 0.04f}, 2.0f), at(0, h / 2 + 0.04f, -0.15f));
    for (float s : {-1.0f, 1.0f}) put(parts, "steel dark", cuboid({0.09f, h + 0.02f, 0.13f}), at(s * (w / 2 - 0.01f), h / 2 + 0.02f, -0.09f));
    put(parts, "steel dark", rounded_box({w + 0.24f, 0.32f, 0.30f}, 0.012f, {1.0f}), at(0, h + 0.14f, 0.02f));
    put(parts, "steel", cuboid({w - 0.12f, 0.055f, 0.06f}), at(0, 0.16f, -0.135f));
    put(parts, "steel", cuboid({0.16f, 0.03f, 0.03f}), at(0, 0.23f, -0.1165f));
}
void steel_door(Parts& parts, float x, float w, float h, const char* paint)
{
    put(parts, paint, cuboid({w + 0.02f, h, 0.05f}), at(x, h / 2 + 0.05f, -0.17f));
    for (float s : {-1.0f, 1.0f}) put(parts, "steel dark", cuboid({0.07f, h + 0.02f, 0.10f}), at(x + s * (w / 2 - 0.015f), h / 2 + 0.03f, -0.11f));
    put(parts, "steel dark", cuboid({w - 0.03f, 0.07f, 0.095f}), at(x, h - 0.02f, -0.11f));
    for (float y : {0.62f, 1.55f}) put(parts, paint, cuboid({w - 0.28f, 0.68f, 0.02f}), at(x, y, -0.142f));
    put(parts, "steel", pipe({{x + w * 0.32f, 1.02f, -0.145f}, {x + w * 0.32f, 1.03f, -0.09f}, {x + w * 0.32f, 1.20f, -0.09f}, {x + w * 0.32f, 1.21f, -0.145f}}, 0.010f, 6));
}

void shutter_pair(Parts& parts, int variant)   // 3.4 x 2.6: two that do not match
{
    for (float s : {-1.0f, 1.0f}) {
        Parts one;
        shutter(one, 1.58f, s < 0 ? 2.36f : 2.44f, s < 0 ? (variant % 2 ? "shutter cream" : "shutter green") : "shutter blue");
        for (const Part& p : one) put(parts, p.material.c_str(), p.mesh, at(s * 0.86f, 0, 0));
    }
    put(parts, "concrete", cuboid({0.12f, 2.6f, 0.16f}, 2.4f), at(0, 1.3f, -0.09f));
    put(parts, "soot", cuboid({3.42f, 2.62f, 0.02f}), at(0, 1.31f, -0.24f));
}

void stairs(Parts& parts, int variant)   // 1.7 x 2.5: the way up to the flats, a lamp above it, letter boxes
{
    constexpr float w = 1.7f;
    room(parts, w, 2.62f, 2.6f, variant % 2 ? "tiles cream" : "tiles blue", "yard", 1.27f, 2.4f);
    for (int i = 0; i < 9; ++i) put(parts, "concrete light", cuboid({1.12f, 0.19f, 0.30f}, 2.4f), at(0.26f, kFloor + 0.095f + 0.185f * static_cast<float>(i), -0.95f - 0.215f * static_cast<float>(i)));
    put(parts, "steel", pipe({{-0.24f, 0.95f, -0.85f}, {-0.24f, 1.05f, -0.95f}, {-0.24f, 2.45f, -2.6f}}, 0.022f, 7, 2));
    put(parts, "steel", rod({-0.24f, kFloor + 0.004f, -0.92f}, {-0.24f, 1.03f, -0.92f}, 0.018f, 7));
    put(parts, "room cold", turned({{0, -0.060f}, {0.18f, -0.040f}, {0.21f, 0, true}, {0, 0}}, 12, 1, 1, 1), at(0, 2.61f, -0.85f));
    for (int row = 0; row < 3; ++row) for (int i = 0; i < 3; ++i) {
        const vec3 p(-0.85f + 0.075f, 1.05f + 0.26f * static_cast<float>(row), -0.55f - 0.27f * static_cast<float>(i));
        put(parts, "enamel grey", cuboid({0.12f, 0.24f, 0.25f}), at(p.x, p.y, p.z));
        put(parts, "soot", cuboid({0.004f, 0.018f, 0.17f}), at(p.x + 0.061f, p.y + 0.06f, p.z));
        if ((row + i) % 3 == 0) put(parts, "posters", picture(0.15f, 0.10f, {0.3f, 0.2f}, {0.45f, 0.5f}), at(p.x + 0.075f, p.y + 0.055f, p.z) * turn_y(80) * turn(20, {1, 0, 0}));
    }
    for (float s : {-1.0f, 1.0f}) put(parts, "steel dark", cuboid({0.06f, 2.5f, 0.09f}), at(s * (w / 2 - 0.02f), 1.25f, -0.08f));
    put(parts, "steel dark", cuboid({w, 0.07f, 0.09f}), at(0, 2.47f, -0.08f));
}

void bar(Parts& parts, int variant)   // 1.3 x 2.35: a padded door, a window to see who knocks, and a lamp over it
{
    constexpr float w = 1.3f, h = 2.35f;
    static constexpr const char* doors[] = {"cloth red", "paint green", "cloth plum", "wood light", "enamel blue"};
    static constexpr const char* glows[] = {"globe rose", "globe amber", "globe teal", "globe warm", "globe amber"};
    const int k = variant % 5;
    put(parts, "wood dark", cuboid({w + 0.02f, h, 0.05f}, 1.1f), at(0, h / 2 + 0.03f, -0.20f));
    put(parts, doors[k], rounded_box({0.86f, 2.02f, 0.055f}, 0.012f, {1.6f}), at(0.12f, kFloor + 1.01f, -0.155f));
    for (int row = 0; row < 7; ++row) for (int i = 0; i < 3; ++i) if (row != 4 && row != 5) put(parts, "brass", turned({{0.012f, 0, true}, {0, 0.008f}}, 6, 1, 1, 1), at(-0.16f + 0.28f * static_cast<float>(i), kFloor + 0.22f + 0.27f * static_cast<float>(row), -0.1275f) * turn(90, {1, 0, 0}));
    // The window: a porthole, a slit, or three small squares on their corners.
    const auto pane = [&](vec2 size, const mat4& where) {
        put(parts, "brass", cuboid({size.x + 0.05f, size.y + 0.05f, 0.016f}), where * at(0, 0, 0.004f));
        put(parts, glows[k], cuboid({size.x, size.y, 0.006f}), where * at(0, 0, 0.012f));
    };
    const vec3 eye(0.12f, kFloor + 1.44f, -0.127f);
    if (k % 3 == 0) {
        const mat4 port = glm::translate(mat4(1), eye) * turn(90, {1, 0, 0});
        put(parts, "brass", turned({{0.125f, 0, true}, {0.16f, 0, true}, {0.155f, 0.018f}, {0.13f, 0.020f, true}, {0.125f, 0}}, 20, 1, 1, 1), port);
        put(parts, glows[k], turned({{0.125f, 0.004f, true}, {0, 0.004f}}, 16, 1, 1, 1), port);
    } else if (k % 3 == 1) {
        pane({0.09f, 0.50f}, glm::translate(mat4(1), eye));
    } else {
        for (int i = -1; i <= 1; ++i) pane({0.13f, 0.13f}, glm::translate(mat4(1), eye + vec3(0.235f * static_cast<float>(i), 0, 0)) * turn(45, {0, 0, 1}));
    }
    put(parts, "brass", pipe({{-0.22f, 1.02f, -0.13f}, {-0.22f, 1.04f, -0.07f}, {-0.22f, 1.30f, -0.07f}, {-0.22f, 1.32f, -0.13f}}, 0.012f, 7));
    for (float s : {-1.0f, 1.0f}) put(parts, "wood dark", plank({0.09f, h, 0.15f}, 0.006f), at(s * (w / 2 - 0.045f), h / 2 + 0.02f, -0.10f));
    put(parts, "wood dark", plank({w - 0.02f, 0.10f, 0.144f}, 0.006f), at(0, h - 0.04f, -0.10f));
    // The lamp: a dome on an arm.
    put(parts, "brass", pipe({{0.12f, h + 0.18f, 0.0f}, {0.12f, h + 0.26f, 0.12f}, {0.12f, h + 0.20f, 0.24f}}, 0.010f, 6, 3));
    put(parts, "enamel green", turned({{0.13f, 0, true}, {0.12f, 0.03f}, {0.05f, 0.09f}, {0.02f, 0.11f, true}, {0, 0.11f}}, 14, 1, 1, 1), at(0.12f, h + 0.09f, 0.24f), 40);
    put(parts, "enamel white", turned({{0, 0.10f}, {0.045f, 0.085f}, {0.115f, 0.028f}, {0.13f, 0}}, 14, 1, 1, 1), at(0.12f, h + 0.09f, 0.24f), 40);
    put(parts, "bulb", turned({{0, 0, true}, {0.124f, 0.006f, true}, {0, 0.02f}}, 10, 1, 1, 1), at(0.12f, h + 0.09f, 0.24f));
}

}   // namespace

namespace {

struct Kind {
    const char* name;
    float width, height, depth;
    int variants;
    bool lights;
};
constexpr Kind kinds[] = {{"noodles", 3.8f, 2.45f, 2.6f, 2, true}, {"grocer", 4.4f, 2.6f, 3.2f, 1, true}, {"laundry", 4.4f, 2.5f, 2.7f, 1, true}, {"lamps", 3.6f, 2.5f, 2.4f, 2, true}, {"books", 3.8f, 2.5f, 2.7f, 1, true},
                        {"garage", 3.9f, 2.75f, 4.4f, 2, true}, {"arcade", 4.4f, 2.6f, 3.2f, 1, true}, {"chemist", 5.0f, 2.6f, 3.5f, 1, true}, {"tea", 4.2f, 2.5f, 1.6f, 2, true}, {"shutter", 3.0f, 2.45f, 0.4f, 5, false},
                        {"shutters", 3.4f, 2.6f, 0.4f, 2, false}, {"stairs", 1.7f, 2.5f, 3.0f, 2, true}, {"bar", 1.3f, 2.35f, 0.4f, 5, true}, {"door", 1.0f, 2.2f, 0.4f, 4, false}};
// Which paints of some shops have other colours as well: the row in `paints` below, or none.
int paint_row(Shop shop) { return shop == Shop::Noodles ? 0 : shop == Shop::Grocer ? 1 : shop == Shop::Arcade ? 2 : shop == Shop::Chemist ? 3 : -1; }

}   // namespace

int front_variants(Shop shop) { return kinds[static_cast<size_t>(shop)].variants * (paint_row(shop) < 0 ? 1 : 3); }

Front front(Shop shop, int variant)
{
    const Kind& k = kinds[static_cast<size_t>(shop)];
    const int v = variant % k.variants;
    const int mesh = once(std::format("front: {} {}", k.name, v), [&](Parts& parts) {
        switch (shop) {
        case Shop::Noodles: noodles(parts, v); break;
        case Shop::Grocer: grocer(parts, v); break;
        case Shop::Laundry: laundry(parts, v); break;
        case Shop::Lamps: lamps(parts, v); break;
        case Shop::Books: books(parts, v); break;
        case Shop::Garage: garage(parts, v); break;
        case Shop::Arcade: arcade(parts, v); break;
        case Shop::Chemist: chemist(parts, v); break;
        case Shop::Tea: tea(parts, v); break;
        case Shop::Shutter: {
            static constexpr const char* paints[] = {"shutter", "shutter green", "shutter blue", "shutter cream", "shutter"};
            shutter(parts, k.width, k.height, paints[v]);
            put(parts, "soot", cuboid({k.width + 0.02f, k.height + 0.04f, 0.02f}), at(0, k.height / 2, -0.24f));
            break;
        }
        case Shop::ShutterPair: shutter_pair(parts, v); break;
        case Shop::Stairs: stairs(parts, v); break;
        case Shop::Bar: bar(parts, v); break;
        default: {
            static constexpr const char* paints[] = {"enamel green", "enamel blue", "enamel grey", "enamel red"};
            steel_door(parts, 0, k.width, k.height, paints[v]);
        }
        }
    });
    if (shop == Shop::Door) {       // three hinges, on the side away from the handle
        std::vector<Streak> hinges;
        for (const float y : {0.36f, 1.12f, 1.95f}) hinges.push_back({{-k.width / 2 + 0.06f, y, -0.145f}, 0.012f, 0.28f, 1});
        streaked(mesh, hinges);
    }
    // In other colours: what is stored already, with other names for its paints.
    static constexpr const char* paints[][2][3] = {{{"enamel green", "enamel blue", "enamel red"}, {"warm wall", "tiles cream", "render cream"}},                 // noodles
                                                   {{"warm wall", "render cream", "paint green"}, {"room warm", "room cold", "room warm"}},                       // grocer
                                                   {{"glow pink", "glow ice", "glow honey"}, {"plastic blue", "cloth plum", "plastic red"}},                       // arcade
                                                   {{"plastic orange", "plastic teal", "plastic red"}, {"steel", "enamel white", "enamel blue"}}};                // chemist
    const int row = paint_row(shop), colour = variant / k.variants % 3;
    int painted = mesh;
    if (row >= 0 && colour > 0) {
        const std::string name = std::format("front: {} {} in colour {}", k.name, v, colour);
        painted = repainted(name + ", first", mesh, paints[row][0][0], paints[row][0][colour]);
        painted = repainted(name, painted, paints[row][1][0], paints[row][1][colour]);
    }
    return {painted, k.width, k.height, k.depth, k.lights};
}

}   // namespace town
