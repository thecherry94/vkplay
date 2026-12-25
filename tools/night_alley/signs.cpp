// Everything that glows outside the shops: neon, lit boxes, lanterns, lamps on
// walls, and the shop front across the street.
//
// The renderer chooses lamps by their power, area times brightness. So lamps
// are few and simple: tubes with five sides, straight where the letter is
// straight, and flat panels.
#include "alley.h"

#include <algorithm>
#include <cmath>

namespace alley {

using glm::mat4, glm::vec2, glm::vec3;

void lantern(const mat4& place, float wind)
{
    static const int body = [] {
        Parts parts;
        put(parts, "lantern", turned({{0.070f, -0.44f}, {0.118f, -0.415f}, {0.150f, -0.355f}, {0.166f, -0.285f}, {0.166f, -0.235f}, {0.150f, -0.165f}, {0.118f, -0.105f}, {0.070f, -0.08f}}, 24, 1, 1, 0.435f), mat4(1), 80);
        for (float y : {-0.455f, -0.085f}) put(parts, "lacquer", turned({{0, 0, true}, {0.078f, 0, true}, {0.080f, 0.030f, true}, {0, 0.032f}}, 16, 1, 1, 0.2f), at(0, y, 0));
        put(parts, "cable", rod({0, -0.055f, 0}, {0, 0.02f, 0}, 0.004f, 5));
        return file.mesh("lantern", parts);
    }();
    static const int tassel = [] {
        Parts parts;
        put(parts, "cloth red", tube({vec3(0), vec3(0, -0.111f, 0)}, [](float t) { return 0.004f + 0.007f * t; }, 6, false));
        return file.mesh("tassel", parts);
    }();
    const Pivot hook = sways_about("lantern's hook", place, {{0.2f, 0, 1}, 3.2f * wind, 3.6f * wind, 2.8f * wind, 10});
    file.node("lantern", body, place, hook.node);
    follows("tassel", tassel, place * at(0, -0.449f, 0), hook, 0.25f, 1.7f);
}

namespace {

// A sign standing out from a wall; its faces look up and down the lane.
void blade(Parts& parts, vec2 size, float thick, const char* face, const char* rim)
{
    put(parts, rim, rounded_box({size.x, size.y, thick}, 0.012f, {1.0f, Grain::None, anywhere()}));
    for (float s : {1.0f, -1.0f}) put(parts, face, block({size.x - 0.07f, size.y - 0.07f, 0.012f}), at(0, 0, s * (thick / 2)));
}
void arms(Parts& parts, float reach, float y0, float y1)   // to a wall on the right
{
    for (float y : {y0, y1}) {
        put(parts, "steel dark", box({reach + 0.10f, 0.045f, 0.045f}, 0.004f), at(reach / 2, y, 0));
        put(parts, "steel dark", box({0.02f, 0.18f, 0.12f}, 0.004f), at(reach - 0.004f, y, 0));
    }
}

void menders_sign()   // the first thing one sees
{
    Parts parts;
    const vec2 size(0.74f, 2.42f);
    blade(parts, size, 0.13f, "sign back", "steel dark");
    for (float s : {0.0f, 180.0f}) {
        const mat4 face = turn_y(s) * at(0, 0, 0.100f);
        put(parts, "glow coral", neon(umbrella_picture(), 0.60f, 0.0155f), face * at(0, 0.80f, 0));
        const int word[] = {8, 1, 13};
        for (int i = 0; i < 3; ++i) put(parts, "glow coral", neon(glyph(word[i]), 0.43f, 0.0155f), face * at(0, 0.20f - 0.52f * static_cast<float>(i), 0));
        // A line of another colour around it, open where the wires go in.
        const float x = 0.325f, y = 1.165f, r = 0.07f;
        put(parts, "glow amber", neon({{{-0.05f, -y}, {-x + r, -y}, {-x, -y + r}, {-x, y - r}, {-x + r, y}, {x - r, y}, {x, y - r}, {x, -y + r}, {x - r, -y}, {0.05f, -y}}}, 1, 0.0085f), face * at(0, 0, -0.012f));
    }
    const float reach = 0.30f;
    Parts holders;
    arms(holders, reach, -0.8f, 0.8f);
    for (Part& p : holders) put(parts, p.material.c_str(), p.mesh, at(size.x / 2, 0, 0));
    file.object("mender's sign", parts, at(kHalf + 0.10f - reach - size.x / 2, 4.12f, -4.35f));
}

void bars_sign()
{
    Parts parts;
    put(parts, "steel dark", turned({{0, -0.055f, true}, {0.43f, -0.055f, true}, {0.445f, -0.04f}, {0.445f, 0.04f}, {0.43f, 0.055f, true}, {0, 0.055f}}, 40, 1, 1, 1.0f), turn(90, {1, 0, 0}));
    for (float s : {0.0f, 180.0f}) {
        const mat4 face = turn_y(s) * at(0, 0, 0.085f);
        put(parts, "sign back dark", moved(disc(0.41f, 40), turn(90, {1, 0, 0})), face * at(0, 0, -0.026f));
        put(parts, "glow gold", neon(bowl_picture(), 0.60f, 0.0115f), face * at(-0.01f, 0.01f, 0));
        put(parts, "glow gold", moved(ring(0.385f, 0.008f, 28, 6), turn(90, {1, 0, 0})), face * at(0, 0, -0.008f));
    }
    Parts holders;
    arms(holders, 0.20f, -0.2f, 0.2f);
    for (Part& p : holders) put(parts, p.material.c_str(), p.mesh, turn_y(180) * at(0.40f, 0, 0));
    file.object("bar's sign", parts, at(-(kHalf + 0.12f) + 0.20f + 0.40f, 3.34f, -0.66f));
}

void lit_box(vec3 where, vec2 size, bool right_half, float to_wall)   // to_wall: < 0 to the left
{
    Parts parts;
    const float u = right_half ? 0.5f : 0.0f;
    put(parts, "steel dark", rounded_box({size.x, size.y, 0.17f}, 0.010f, {1.0f}));
    for (float s : {0.0f, 180.0f}) put(parts, right_half ? "box cold" : "box warm", picture(size.x - 0.06f, size.y - 0.06f, {u + 0.004f, 0.002f}, {u + 0.496f, 0.998f}), turn_y(s) * at(0, 0, 0.0865f));
    Parts holders;
    arms(holders, std::abs(to_wall), -size.y * 0.32f, size.y * 0.32f);
    for (Part& p : holders) put(parts, p.material.c_str(), p.mesh, turn_y(to_wall < 0 ? 180.0f : 0.0f) * at(size.x / 2, 0, 0));
    file.object("lit box", parts, at(where.x, where.y, where.z));
}

void wall_lamp(const mat4& place, const char* glow, float radius)   // a dish on a bent arm, shining down
{
    Parts parts;
    put(parts, "steel dark", turned({{0, -0.012f, true}, {0.055f, -0.012f, true}, {0.05f, 0.018f}, {0, 0.022f}}, 14, 1, 1, 0.3f), turn(90, {1, 0, 0}));
    put(parts, "steel dark", pipe({{0, 0, 0.01f}, {0, 0.06f, 0.12f}, {0, 0.08f, 0.25f}, {0, 0.02f, 0.34f}}, 0.011f, 7, 5));
    const mat4 head = at(0, -0.07f, 0.36f) * turn(14, {1, 0, 0});
    put(parts, "enamel green", turned({{radius * 0.95f, 0.004f, true}, {radius, 0, true}, {radius * 0.98f, 0.012f}, {radius * 0.55f, radius * 0.45f}, {radius * 0.26f, radius * 0.62f, true}, {radius * 0.24f, radius * 0.95f, true}, {0, radius * 0.95f}}, 22, 3, 1, 0.4f), head, 40);
    put(parts, "enamel white", turned({{0, radius * 0.60f}, {radius * 0.5f, radius * 0.44f}, {radius * 0.90f, 0.018f, true}, {radius * 0.95f, 0.003f, true}, {radius * 0.985f, 0.003f}}, 22, 3, 1, 0.4f), head, 40);
    put(parts, glow, turned({{0, -0.008f}, {radius * 0.55f, 0.004f}, {radius * 0.86f, 0.030f, true}, {0, 0.034f}}, 12, 1, 1, 0.2f), head);   // frosted glass
    file.object("wall lamp", parts, place);
}

void tube_lamp(const mat4& place, float length, const char* glow)
{
    Parts parts;
    put(parts, "enamel white", box({length + 0.10f, 0.04f, 0.13f}, 0.006f), at(0, 0.030f, 0.070f));
    for (float s : {-1.0f, 1.0f}) put(parts, "enamel white", box({0.03f, 0.08f, 0.13f}, 0.005f), at(s * (length / 2 + 0.02f), -0.012f, 0.075f));
    put(parts, glow, block({length + 0.02f, 0.045f, 0.11f}), at(0, -0.008f, 0.075f));   // a frosted cover: a bare tube so near a wall is hard to render
    file.object("tube lamp", parts, place);
}

void across_the_street()
{
    const mat4 front = at(0, 0, kFarWall);
    Parts parts;
    // Frosted panes with a lit room behind them.
    put(parts, "shop front", picture(4.98f, 2.48f), front * at(0, 1.55f, -0.17f));
    put(parts, "soot", box({5.2f, 2.7f, 0.05f}, 0.005f), front * at(0, 1.55f, -0.215f));
    for (float x : {-2.45f, -1.35f, -0.55f, 0.55f, 1.35f, 2.45f}) put(parts, "steel dark", box({0.07f, 2.42f, 0.09f}, 0.006f), front * at(x, 1.55f, -0.10f));
    for (float y : {0.36f, 2.05f, 2.74f}) put(parts, "steel dark", box({4.92f, 0.07f, 0.085f}, 0.006f), front * at(0, y, -0.10f));
    put(parts, "steel", rod(vec3(0.40f, 1.0f, kFarWall - 0.03f), vec3(0.40f, 1.5f, kFarWall - 0.03f), 0.014f, 8));
    // Things in the window, dark against the light.
    for (int i = 0; i < 9; ++i) {
        const float x = i < 5 ? -2.28f + 0.21f * static_cast<float>(i) : 1.52f + 0.22f * static_cast<float>(i - 5), h = rng.in(0.16f, 0.42f), r = rng.in(0.055f, 0.085f);
        put(parts, "porcelain blue", turned({{0, 0, true}, {r * 0.6f, 0, true}, {r, h * 0.4f}, {r * 0.8f, h * 0.75f}, {r * 0.35f, h * 0.9f}, {r * 0.45f, h, true}, {0, h * 0.98f}}, 14, 3, 1, 0.3f), front * at(x, 1.05f, -0.09f));
    }
    for (float s : {-1.0f, 1.0f}) put(parts, "wood dark", plank({1.04f, 0.035f, 0.14f}, 0.004f), front * at(s * 1.90f, 1.03f, -0.08f));
    // A flat canopy.
    put(parts, "steel dark", box({5.6f, 0.10f, 0.95f}, 0.012f), front * at(0, 2.98f, 0.44f));
    for (float x : {-2.4f, 2.4f}) put(parts, "steel dark", rod(vec3(x, 3.02f, kFarWall + 0.85f), vec3(x, 3.75f, kFarWall - 0.02f), 0.012f, 7));
    file.object("shop across the street", parts);

    // The moon over three waves.
    parts.clear();
    const vec3 middle(0, 5.05f, kFarWall);
    const mat4 upright = turn(90, {1, 0, 0});
    put(parts, "sign back dark", moved(turned({{0, 0, true}, {1.34f, 0, true}, {1.36f, 0.03f}, {1.34f, 0.07f, true}, {0, 0.07f}}, 64, 1, 1, 1.0f), upright), at(0, 0, 0.12f));
    for (float a : {45.0f, 135.0f, 225.0f, 315.0f}) put(parts, "steel dark", rod(vec3(std::cos(glm::radians(a)), std::sin(glm::radians(a)), -0.06f), vec3(std::cos(glm::radians(a)), std::sin(glm::radians(a)), 0.13f), 0.02f, 7));
    const auto circle = [](float r, float from, float to, int n) {
        std::vector<vec2> p;
        for (int i = 0; i <= n; ++i) p.push_back(r * vec2(std::cos(glm::radians(from + (to - from) * static_cast<float>(i) / static_cast<float>(n))), std::sin(glm::radians(from + (to - from) * static_cast<float>(i) / static_cast<float>(n)))));
        return p;
    };
    put(parts, "glow ice", neon({circle(1.20f, -22, 202, 40)}, 1, 0.022f), at(0, 0, 0.24f));
    put(parts, "glow ice", neon({circle(1.10f, -14, 194, 36)}, 1, 0.014f), at(0, 0, 0.24f));
    std::vector<std::vector<vec2>> waves;
    for (int k = 0; k < 3; ++k) {
        std::vector<vec2> wave;
        const float reach = 1.10f - 0.24f * static_cast<float>(k);
        for (int i = 0; i <= 24; ++i) {
            const float x = (static_cast<float>(i) / 12 - 1) * reach;
            wave.push_back({x, -0.50f - 0.22f * static_cast<float>(k) + 0.055f * std::sin(x * 7.5f + static_cast<float>(k) * 1.4f)});
        }
        waves.push_back(wave);
    }
    put(parts, "glow teal", neon(waves, 1, 0.018f), at(0, 0, 0.24f));
    file.object("moon sign", parts, at(middle.x, middle.y, middle.z));
}

}   // namespace

void signs()
{
    menders_sign();
    bars_sign();
    lit_box({kHalf - 0.24f - 0.25f, 4.05f, -10.0f}, {0.50f, 1.90f}, true, 0.24f);
    lit_box({-(kHalf + 0.16f) + 0.20f + 0.24f, 3.75f, -11.75f}, {0.48f, 1.60f}, false, -0.20f);
    wall_lamp(on_wall(1, 0.95f, 2.95f), "dish", 0.21f);
    for (float z : {-7.6f, -5.2f}) wall_lamp(on_wall(1, z, 3.42f, 0.10f), "dish", 0.12f);   // over the mender's board
    wall_lamp(at(-0.9f, 3.05f, kNearEnd) * turn_y(180), "dish", 0.21f);                      // over the gate
    wall_lamp(on_wall(-1, 3.30f, 2.85f), "dish", 0.21f);   // outside the first picture: light for its lower left corner
    wall_lamp(on_wall(-1, 1.30f, 2.80f), "dish", 0.21f);
    tube_lamp(on_wall(1, 2.85f, 2.500f) * at(0, 0, 0.10f), 1.5f, "tube shutter");   // under the shutter's box
    wall_lamp(on_wall(1, -9.25f, 3.32f, 0.10f), "dish", 0.19f);
    tube_lamp(on_wall(-1, -9.75f, 5.42f, 0.02f), 0.9f, "tube cold");
    tube_lamp(on_wall(1, -13.9f, 3.05f), 1.2f, "tube cold");
    wall_lamp(at(-3.3f, 3.05f, kMouth) * turn_y(180), "dish", 0.21f);   // round the corner: for the cart and the cross street
    wall_lamp(on_wall(-1, -9.95f, 2.84f, 0.02f), "dish", 0.18f);   // under the landing, over the painted wall
    across_the_street();
}

}   // namespace alley
