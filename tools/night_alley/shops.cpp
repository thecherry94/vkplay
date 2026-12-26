// The two shops one can look into, the noodle bar and the umbrella mender's,
// and the doors and shutters of the other houses.
#include "alley.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace alley {

using glm::mat4, glm::vec2, glm::vec3;

int stool_mesh()   // 0.66 m high, stands on the origin
{
    static const int once = [] {
        Parts parts;
        put(parts, "stool", turned({{0, 0.60f, true}, {0.155f, 0.60f, true}, {0.168f, 0.615f}, {0.168f, 0.635f}, {0.155f, 0.65f}, {0, 0.655f}}, 24, 2, 2, 0.4f));
        for (int i = 0; i < 4; ++i) {
            const float a = 0.785f + static_cast<float>(i) * kPi / 2;
            put(parts, "steel", rod({std::cos(a) * 0.11f, 0.61f, std::sin(a) * 0.11f}, {std::cos(a) * 0.19f, 0, std::sin(a) * 0.19f}, 0.011f, 7));
        }
        put(parts, "steel", ring(0.165f, 0.008f, 24, 6), at(0, 0.22f, 0));
        return file.mesh("stool", parts);
    }();
    return once;
}

namespace {

// Walls, floor and ceiling of a room behind a house's front, open towards it.
// The slabs are thick, reach into each other, and stand behind the front wall.
void room(Parts& parts, float x0, float x1, float ceiling, float depth, const char* walls, const char* floor, float uv)
{
    const float mid = (x0 + x1) / 2, w = x1 - x0, front = -0.27f, back = -0.30f - depth, mid_z = (front + back) / 2, long_z = front - back;
    put(parts, walls, rounded_box({w + 0.4f, ceiling + 0.32f, 0.15f}, 0.005f, {uv, Grain::None, anywhere()}), at(mid, ceiling / 2, back - 0.075f));
    for (float s : {-1.0f, 1.0f}) put(parts, walls, rounded_box({0.15f, ceiling + 0.28f, long_z + 0.1f}, 0.005f, {uv, Grain::None, anywhere()}), at(mid + s * (w / 2 + 0.075f), ceiling / 2, mid_z - 0.05f));
    put(parts, floor, rounded_box({w + 0.38f, 0.15f, long_z + 0.09f}, 0.005f, {1.1f, Grain::AlongV, anywhere()}), at(mid, 0.115f - 0.075f, mid_z - 0.049f));
    put(parts, "ceiling", box({w + 0.36f, 0.15f, long_z + 0.08f}, 0.005f, 2.0f), at(mid, ceiling + 0.075f, mid_z - 0.048f));
}

MeshData bottle(float height, float radius)
{
    return turned({{0, 0, true}, {radius * 0.92f, 0, true}, {radius, 0.01f}, {radius, height * 0.58f}, {radius * 0.36f, height * 0.78f}, {radius * 0.34f, height * 0.94f, true}, {radius * 0.42f, height * 0.95f, true}, {radius * 0.42f, height, true}, {0, height}}, 10, 2, 1, 0.2f);
}
MeshData bowl(float radius)
{
    return turned({{0, 0.012f, true}, {radius * 0.42f, 0, true}, {radius * 0.45f, 0.014f, true}, {radius * 0.80f, radius * 0.25f}, {radius, radius * 0.62f, true}, {radius * 0.95f, radius * 0.63f, true}, {radius * 0.72f, radius * 0.28f}, {0, radius * 0.14f}}, 16, 2, 1, 0.2f);
}

void lamp_shade(Parts& parts, vec3 p, float radius, const char* shade, float cord)   // enamel outside, a glowing bulb
{
    put(parts, shade, turned({{radius, 0, true}, {radius * 0.96f, 0.012f}, {radius * 0.45f, radius * 0.55f}, {radius * 0.22f, radius * 0.72f, true}, {radius * 0.22f, radius * 0.95f, true}, {0, radius * 0.95f}}, 20, 3, 1, 0.2f), at(p.x, p.y, p.z), 40);
    put(parts, "enamel white", turned({{0, radius * 0.68f}, {radius * 0.42f, radius * 0.52f}, {radius * 0.92f, 0.010f}, {radius, 0}}, 20, 3, 1, 0.2f), at(p.x, p.y, p.z), 40);
    put(parts, "bulb", turned({{0, 0.012f, true}, {radius * 0.80f, 0.016f, true}, {0, 0.026f}}, 12, 1, 1, 0.2f), at(p.x, p.y, p.z));
    if (cord > 0) put(parts, "cable", rod({p.x, p.y + radius * 0.9f, p.z}, {p.x, p.y + cord, p.z}, 0.004f, 5));
}

// ---- The noodle bar ----------------------------------------------------------

void bar_front(const mat4& place)
{
    Parts parts;
    // Boards below the counter and between the openings; a lintel over both.
    put(parts, "cedar", rounded_box({3.60f, 0.92f, 0.05f}, 0.004f, {1.13f, Grain::None, anywhere()}), at(3.0f, 0.551f, 0.012f));
    for (float x : {0.98f, 4.885f, 6.12f}) put(parts, "wood dark", plank({x < 1 ? 0.30f : x < 5 ? 0.23f : 0.38f, 2.30f, 0.075f}, 0.006f), at(x, 1.15f + 0.06f, 0.018f));
    put(parts, "wood dark", plank({5.50f, 0.19f, 0.13f}, 0.008f), at(3.55f, 2.335f, 0.02f));
    // The counter, and a rail for feet.
    put(parts, "wood light", plank({3.72f, 0.05f, 0.62f}, 0.008f), at(3.0f, 1.025f, 0.09f));
    for (float x : {1.5f, 3.0f, 4.5f}) put(parts, "wood dark", plank({0.06f, 0.24f, 0.26f}, 0.006f), at(x, 0.89f, 0.155f));
    put(parts, "brass", rod({1.25f, 0.30f, 0.17f}, {4.75f, 0.30f, 0.17f}, 0.018f, 8));
    for (float x : {1.4f, 3.0f, 4.6f}) put(parts, "brass", rod({x, 0.30f, -0.02f}, {x, 0.30f, 0.17f}, 0.012f, 6));
    file.object("bar front", parts, place);

    // On the counter.
    parts.clear();
    for (float x : {1.62f, 2.60f, 3.55f, 4.42f}) {
        put(parts, "lacquer", turned({{0.0f, 0, true}, {0.034f, 0, true}, {0.038f, 0.09f, true}, {0.032f, 0.09f, true}, {0.030f, 0.03f, true}, {0, 0.03f}}, 12, 1, 1, 0.2f), at(x, 1.047f, 0.24f));
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) * 1.05f + rng.in(0, 0.6f), lean = rng.in(0.004f, 0.018f);
            put(parts, "wood light", tube({vec3(0, 0.031f + 0.002f * static_cast<float>(i), 0), vec3(std::cos(a) * lean, 0.21f + rng.in(-0.004f, 0.004f), std::sin(a) * lean)}, [](float) { return 0.0028f; }, 4, false), at(x + std::cos(a) * 0.012f, 1.05f, 0.24f + std::sin(a) * 0.012f));
        }
        put(parts, "glass green", bottle(0.17f, 0.026f), at(x + 0.10f, 1.047f, 0.22f + rng.in(-0.01f, 0.01f)));
        put(parts, "glass brown", bottle(0.15f, 0.028f), at(x + 0.17f, 1.047f, 0.245f));
    }
    put(parts, "porcelain", bowl(0.095f), at(2.18f, 1.05f, 0.25f));
    put(parts, "wood light", tube({vec3(2.08f, 1.118f, 0.30f), vec3(2.31f, 1.118f, 0.22f)}, [](float) { return 0.0035f; }, 5, false));
    put(parts, "wood light", tube({vec3(2.08f, 1.1187f, 0.31f), vec3(2.31f, 1.1187f, 0.245f)}, [](float) { return 0.0035f; }, 5, false));
    file.object("on the counter", parts, place);

    for (float x : {1.75f, 2.45f, 3.28f, 4.10f}) file.node("stool", stool_mesh(), place * at(x + rng.in(-0.05f, 0.05f), kFoot, 0.60f + rng.in(-0.05f, 0.03f)) * turn_y(rng.in(0, 90)));
}

void bar_inside(const mat4& place)
{
    Parts parts;
    room(parts, 1.0f, 6.1f, 2.75f, 1.9f, "warm wall", "wood light", 2.6f);
    const float back = -2.2f;
    // Light: tubes behind the lintel, and two shades over the counter.
    for (float x : {2.1f, 3.9f}) put(parts, "lamp warm", block({1.3f, 0.03f, 0.22f}), at(x, 2.62f, -0.75f));
    for (float x : {2.1f, 3.9f}) put(parts, "steel dark", box({1.36f, 0.06f, 0.26f}, 0.004f), at(x, 2.668f, -0.75f));
    put(parts, "lamp warm", block({0.6f, 0.03f, 0.22f}), at(5.45f, 2.68f, -1.1f));
    for (float x : {2.0f, 3.0f, 4.0f}) lamp_shade(parts, {x, 1.96f, -0.42f}, 0.13f, "enamel red", 0.80f);
    // Shelves with bowls and bottles; plaques above them.
    for (float y : {1.28f, 1.66f}) {
        put(parts, "wood dark", plank({3.7f, 0.035f, 0.26f}, 0.004f), at(2.95f, y, back + 0.125f));
        for (float x = 1.25f; x < 4.6f;) {
            const uint32_t kind = rng.next() % 5;
            if (kind < 2) {
                const int high = 2 + static_cast<int>(rng.next() % 4);
                for (int i = 0; i < high; ++i) put(parts, i % 3 == 1 ? "porcelain blue" : "porcelain", bowl(0.075f), at(x + 0.08f, y + 0.018f + 0.022f * static_cast<float>(i), back + 0.13f));
                x += 0.19f;
            } else {
                put(parts, kind == 2 ? "glass green" : kind == 3 ? "glass brown" : "porcelain", bottle(rng.in(0.20f, 0.29f), 0.036f), at(x + 0.04f, y + 0.018f, back + rng.in(0.09f, 0.16f)));
                x += 0.10f;
            }
        }
    }
    for (int i = 0; i < 8; ++i) {
        const float u = static_cast<float>(i) / 8;
        put(parts, "signs", picture(0.13f, 0.33f, {u + 0.004f, 0.504f}, {u + 0.121f, 0.746f}), at(1.45f + 0.42f * static_cast<float>(i) + rng.in(-0.01f, 0.01f), 2.12f, back + 0.0125f) * turn(rng.in(-1.5f, 1.5f), {0, 0, 1}));
    }
    // The stove with two pots, a board, ladles on a rail.
    put(parts, "steel", box({1.5f, 0.86f, 0.55f}, 0.008f), at(3.6f, 0.55f, -1.45f));
    for (float x : {3.25f, 3.95f}) {
        put(parts, "steel", turned({{0, 0, true}, {0.19f, 0, true}, {0.20f, 0.02f}, {0.20f, 0.30f, true}, {0.212f, 0.31f, true}, {0.195f, 0.312f, true}, {0.19f, 0.24f, true}, {0, 0.24f}}, 28, 2, 1, 0.5f), at(x, 0.977f, -1.42f));
        for (float s : {-1.0f, 1.0f}) put(parts, "steel dark", pipe({{x + s * 0.195f, 1.21f, -1.46f}, {x + s * 0.245f, 1.215f, -1.45f}, {x + s * 0.245f, 1.215f, -1.39f}, {x + s * 0.195f, 1.21f, -1.38f}}, 0.007f, 6));
    }
    put(parts, "wood light", plank({1.1f, 0.05f, 0.45f}, 0.006f), at(1.9f, 0.93f, -0.62f));
    put(parts, "steel", rod({2.75f, 2.0f, -1.9f}, {4.5f, 2.0f, -1.9f}, 0.008f, 7));
    for (int i = 0; i < 7; ++i) {
        const float x = 2.9f + 0.24f * static_cast<float>(i), l = rng.in(0.22f, 0.34f);
        put(parts, "steel", rod({x, 1.995f, -1.885f}, {x, 1.995f - l, -1.875f}, 0.005f, 5));
        put(parts, "steel", turned({{0, 0, true}, {0.035f, 0.012f}, {0.045f, 0.036f, true}, {0.041f, 0.036f, true}, {0.03f, 0.016f}, {0, 0.008f}}, 12, 2, 1, 0.2f), at(x, 1.985f - l, -1.875f) * turn(rng.in(-15, 15), {1, 0, 0}));
    }
    file.object("bar inside", parts, place);

    // The far wall is what one sees from the lane: bottles before a lit panel,
    // a cupboard below, plaques above.
    parts.clear();
    const float wall = 6.1f, middle = -1.25f, wide = 1.50f;
    put(parts, "back bar", picture(wide, 0.98f), at(wall - 0.030f, 1.66f, middle) * turn_y(-90));
    for (float z : {-1.0f, 1.0f}) put(parts, "wood dark", plank({0.24f, 1.10f, 0.05f}, 0.004f), at(wall - 0.115f, 1.66f, middle + z * (wide / 2 + 0.02f)));
    put(parts, "wood dark", box({0.26f, 0.06f, wide + 0.16f}, 0.004f), at(wall - 0.125f, 2.20f, middle));
    for (int row = 0; row < 3; ++row) {
        const float y = 1.155f + 0.335f * static_cast<float>(row);
        put(parts, "wood dark", box({0.22f, 0.028f, wide + 0.02f}, 0.003f), at(wall - 0.120f, y, middle));
        for (float z = middle - wide / 2 + 0.07f; z < middle + wide / 2 - 0.05f;) {
            static const char* const kinds[] = {"glass green", "glass brown", "porcelain", "lens red", "glass brown", "porcelain blue"};
            const float r = rng.in(0.030f, 0.044f), high = rng.in(0.17f, 0.285f);
            put(parts, kinds[rng.next() % 6], bottle(high, r), at(wall - rng.in(0.10f, 0.17f), y + 0.0135f, z));
            z += 2 * r + rng.in(0.008f, 0.05f);
        }
    }
    put(parts, "wood dark", box({0.42f, 0.98f, wide + 0.10f}, 0.006f, 1.1f), at(wall - 0.205f, 0.595f, middle));
    for (int i = 0; i < 5; ++i) {
        const float u = static_cast<float>(i) / 8 + 0.25f;
        put(parts, "signs", picture(0.15f, 0.36f, {u + 0.004f, 0.504f}, {u + 0.121f, 0.746f}), at(wall - 0.0125f, 2.45f, middle - 0.62f + 0.31f * static_cast<float>(i)) * turn_y(-90) * turn(rng.in(-1.5f, 1.5f), {0, 0, 1}));
    }
    file.object("back bar", parts, place);

    // The stove's air leaves through a duct up the front.
    parts.clear();
    put(parts, "iron plain", box({0.30f, 0.30f, 0.30f}, 0.006f, 1.8f), at(5.95f, 3.55f, 0.13f));
    put(parts, "iron plain", box({0.28f, 2.10f, 0.25f}, 0.006f, 1.8f), at(5.95f, 4.60f, 0.15f));
    for (float y : {3.72f, 4.45f, 5.20f}) put(parts, "steel dark", box({0.31f, 0.035f, 0.29f}, 0.004f), at(5.95f, y, 0.15f));
    put(parts, "iron plain", box({0.44f, 0.05f, 0.42f}, 0.006f, 1.8f), at(5.95f, 5.80f, 0.16f));
    for (float s : {-1.0f, 1.0f}) put(parts, "steel dark", rod({5.95f + s * 0.12f, 5.60f, 0.15f}, {5.95f + s * 0.12f, 5.79f, 0.15f}, 0.008f, 6));
    file.object("duct", parts, place);

    // Cloths in the doorway, and short ones over the counter's near end.
    parts.clear();
    put(parts, "wood dark", rod({4.98f, 2.165f, -0.05f}, {5.94f, 2.165f, -0.05f}, 0.014f, 8));
    for (int i = 0; i < 2; ++i) {
        const float u = static_cast<float>(i) * 0.25f + 0.25f * static_cast<float>(i == 1);
        const uint32_t seed = 510 + static_cast<uint32_t>(i);
        Parts cloth;
        put(cloth, "cloth signs", sheet(16, 18, [=](float a, float b) {
            const float down = 1 - b, x = (a - 0.5f) * 0.42f;
            return vec3(x, -down * 0.92f, 0.018f * std::sin(a * 11 + static_cast<float>(i)) * (0.3f + down) + 0.05f * down * noise2({a * 2, down * 2}, 0, 0, seed));
        }, [=](float a, float b) { return vec2(glm::mix(u + 0.004f, u + 0.246f, a), glm::mix(0.4965f, 0.2535f, b)); }), mat4(1), 80);
        sways("door cloth", file.mesh("door cloth", cloth), place * at(5.245f + 0.43f * static_cast<float>(i), 2.165f, -0.032f), {{1, 0, 0}, 5, 3, 0, 8});
    }
    file.object("door cloths", parts, place);
}

void bar_canopy(const mat4& place)
{
    // A roof of iron sheets on rafters; it slopes away from the wall.
    Parts parts;
    const float slope = 13.0f;
    const mat4 roof = at(3.55f, 2.98f, 0.0f) * turn(slope, {1, 0, 0});
    put(parts, "iron sheet", rounded_box({5.36f, 0.018f, 1.16f}, 0.003f, {1.8f, Grain::None, anywhere()}), roof * at(0, 0.03f, 0.55f));
    put(parts, "cedar", rounded_box({5.30f, 0.020f, 1.10f}, 0.003f, {1.13f, Grain::None, anywhere()}), roof * at(0, 0.0095f, 0.54f));
    for (int i = 0; i < 9; ++i) put(parts, "wood dark", plank({0.055f, 0.085f, 1.12f}, 0.005f), roof * at(-2.56f + 0.64f * static_cast<float>(i), -0.040f, 0.54f));
    put(parts, "wood dark", plank({5.34f, 0.13f, 0.035f}, 0.005f), roof * at(0, -0.02f, 1.12f));
    for (float x : {-2.45f, 0.0f, 2.45f}) put(parts, "wood dark", tube({vec3(3.55f + x, 2.44f, 0.02f), vec3(3.55f + x, 2.76f, 0.80f)}, [](float) { return 0.022f; }, 6, false));
    // A lamp under the roof lights counter, stools and the wet ground before them.
    put(parts, "steel dark", box({2.7f, 0.05f, 0.18f}, 0.005f), at(3.2f, 2.565f, 0.19f));
    put(parts, "canopy lamp", block({2.6f, 0.03f, 0.14f}), at(3.2f, 2.535f, 0.19f));
    file.object("bar canopy", parts, place);

    for (int i = 0; i < 5; ++i) {
        const float x = 1.32f + 0.88f * static_cast<float>(i);
        lantern(place * at(x, 2.665f, 1.03f) * turn_y(rng.in(-25, 25)) * turn(rng.in(-1.5f, 1.5f), {0, 0, 1}), 1);
    }
}

// ---- The umbrella mender's ---------------------------------------------------

int rolled_umbrella(const char* cloth)   // tip at the origin, stick along +Y
{
    Parts parts;
    MeshData cone = turned({{0.004f, 0.02f, true}, {0.012f, 0.06f}, {0.026f, 0.30f}, {0.030f, 0.52f}, {0.020f, 0.60f}, {0.007f, 0.63f}}, 24, 3, 1, 0.25f);
    for (Vertex& v : cone.vertices) {   // folds wound around the stick
        const float a = std::atan2(v.position.x, v.position.z), k = 1 + 0.16f * std::sin(a * 8 + v.position.y * 7);
        v.position.x *= k, v.position.z *= k;
    }
    put(parts, cloth, cone, mat4(1), 70);
    put(parts, "steel", rod({0, 0, 0}, {0, 0.82f, 0}, 0.0045f, 6));
    put(parts, "wood light", pipe({{0, 0.80f, 0}, {0, 0.88f, 0}, {0.012f, 0.918f, 0}, {0.045f, 0.932f, 0}, {0.078f, 0.915f, 0}, {0.088f, 0.875f, 0}}, 0.010f, 7, 3));
    return file.mesh(std::format("rolled umbrella, {}", cloth), parts);
}

void mender(const mat4& place)
{
    Parts parts;
    // The front: green wood around window and door.
    const char* green = "paint green";
    put(parts, green, rounded_box({2.72f, 0.50f, 0.055f}, 0.005f, {1.6f, Grain::None, anywhere()}), at(-6.30f, 0.345f, 0.014f));
    for (float x : {-7.79f, -4.60f, -9.20f}) put(parts, green, plank({x > -5 ? 0.70f : x > -8 ? 0.34f : 0.42f, 2.42f, 0.075f}, 0.006f, 1.6f), at(x, 1.27f, 0.018f));
    put(parts, green, plank({5.05f, 0.66f, 0.10f}, 0.010f, 1.6f), at(-6.90f, 2.70f, 0.02f));
    put(parts, green, plank({5.20f, 0.075f, 0.24f}, 0.012f, 1.6f), at(-6.90f, 3.06f, 0.08f));
    put(parts, green, plank({2.74f, 0.05f, 0.26f}, 0.008f, 1.6f), at(-6.30f, 0.615f, 0.0f));
    put(parts, "signs", picture(2.5f, 0.52f, {0.004f, 0.004f}, {0.996f, 0.246f}), at(-6.30f, 2.70f, 0.0765f));
    // Bars of the window.
    for (int i = 0; i <= 4; ++i) put(parts, green, box({i % 4 ? 0.032f : 0.064f, 1.71f, 0.05f}, 0.004f), at(-7.575f + 0.6375f * static_cast<float>(i), 1.49f, -0.10f));
    put(parts, green, box({2.56f, 0.032f, 0.046f}, 0.004f), at(-6.30f, 1.90f, -0.10f));
    put(parts, "pane", picture(2.54f, 1.70f), at(-6.30f, 1.49f, -0.10f));       // held by the bars
    // The door stands open, folded back against the inside.
    file.object("mender's front", parts, place);
    parts.clear();
    room(parts, -9.35f, -4.55f, 2.80f, 2.2f, "warm wall", "wood light", 2.6f);
    const float back = -2.5f;
    for (float x : {-8.2f, -5.8f}) {
        put(parts, "lamp warm", block({1.4f, 0.03f, 0.40f}), at(x, 2.68f, -1.0f));
        put(parts, "steel dark", box({1.46f, 0.05f, 0.44f}, 0.004f), at(x, 2.725f, -1.0f));
    }
    lamp_shade(parts, {-6.35f, 1.62f, -0.75f}, 0.15f, "enamel green", 1.15f);
    // The bench behind the window: tools, spools, a box of handles.
    put(parts, "wood light", plank({2.5f, 0.06f, 0.62f}, 0.008f), at(-6.3f, 0.86f, -0.72f));
    for (float x : {-7.4f, -5.2f}) put(parts, "wood dark", plank({0.08f, 0.76f, 0.52f}, 0.006f), at(x, 0.47f, -0.72f));
    static const char* const threads[] = {"cloth red", "cloth mustard", "cloth teal", "cloth cream", "cloth plum"};
    for (int i = 0; i < 9; ++i) {
        const mat4 spot = at(-7.25f + 0.085f * static_cast<float>(i % 5), 0.888f + (i > 4 ? 0.062f : 0.0f), -0.55f + rng.in(-0.01f, 0.01f));
        put(parts, threads[i % 5], turned({{0.0f, 0.004f, true}, {0.026f, 0.004f, true}, {0.028f, 0.03f}, {0.026f, 0.056f, true}, {0.0f, 0.056f}}, 12, 2, 1, 0.1f), spot);
        put(parts, "wood light", turned({{0, 0, true}, {0.031f, 0, true}, {0.031f, 0.005f, true}, {0.012f, 0.005f, true}, {0.012f, 0.060f, true}, {0, 0.060f}}, 12, 1, 1, 0.1f), spot);
    }
    put(parts, "enamel red", box({0.34f, 0.16f, 0.20f}, 0.012f, 0.6f), at(-5.45f, 0.968f, -0.72f) * turn_y(12));
    put(parts, "steel", pipe({{-5.55f, 1.045f, -0.72f}, {-5.54f, 1.10f, -0.72f}, {-5.36f, 1.10f, -0.76f}, {-5.35f, 1.045f, -0.76f}}, 0.007f, 6));
    // Shelves on the back wall, for boxes and rolls of cloth.
    for (float y : {1.05f, 1.50f, 1.95f}) {
        put(parts, "wood dark", plank({3.4f, 0.035f, 0.32f}, 0.004f), at(-6.6f, y, back + 0.155f));
        for (float x = -8.2f; x < -5.1f;) {
            if (rng.next() % 3) {
                const float r = rng.in(0.035f, 0.055f);
                put(parts, threads[rng.next() % 5], turned({{0, 0, true}, {r, 0, true}, {r, 0.27f, true}, {0, 0.27f}}, 14, 1, 1, 0.16f), at(x + r, y + 0.018f + r, back + 0.03f) * turn(90, {1, 0, 0}));
                x += 2 * r + 0.012f;
            } else {
                const float w = rng.in(0.20f, 0.34f), h = rng.in(0.12f, 0.28f);
                put(parts, "cardboard", box({w, h, 0.24f}, 0.004f, 0.6f), at(x + w / 2, y + 0.0165f + h / 2, back + 0.15f));
                x += w + 0.03f;
            }
        }
    }
    file.object("mender's inside", parts, place);

    std::vector<int> rolled;
    for (const char* cloth : {"canopy red", "canopy mustard", "canopy teal", "canopy plum", "canopy cream"}) rolled.push_back(rolled_umbrella(cloth));
    // A rack along the wall beside the door, and a drum before the shop.
    for (int i = 0; i < 9; ++i) file.node("rolled umbrella", rolled[static_cast<size_t>(i * 3 % 5)], place * at(-9.25f, 0.12f, -0.62f - 0.17f * static_cast<float>(i)) * turn(6 + rng.in(-1, 1), {0, 0, 1}) * turn_y(90 + rng.in(-20, 20)));
    parts.clear();
    put(parts, "enamel blue", turned({{0, 0.02f, true}, {0.17f, 0, true}, {0.185f, 0.01f}, {0.185f, 0.19f}, {0.192f, 0.20f}, {0.185f, 0.21f}, {0.185f, 0.40f}, {0.195f, 0.42f, true}, {0.180f, 0.42f, true}, {0.176f, 0.04f, true}, {0, 0.04f}}, 28, 1, 1, 1.0f), mat4(1), 40);
    const mat4 drum = place * at(-7.78f, kFoot, 0.27f);
    file.object("drum", parts, drum);
    for (int i = 0; i < 7; ++i) {
        const float a = static_cast<float>(i) * 0.9f + rng.in(-0.2f, 0.2f);
        file.node("rolled umbrella", rolled[static_cast<size_t>((i * 2 + 1) % 5)], drum * turn_y(glm::degrees(a)) * at(0.085f, 0.045f, 0) * turn(-rng.in(5, 9), {0, 0, 1}) * turn_y(rng.in(0, 360)));
    }
    // Finished work hangs open under the ceiling and in the window.
    file.node("hung umbrella", umbrella_mesh("canopy mustard", "canopy cream"), place * at(-5.35f, 2.52f, -1.15f) * turn(8, {0, 0, 1}));
    // Waiting: rolled ones on a rail behind the glass, bare ribs, a lamp's worth of plates.
    parts.clear();
    put(parts, "brass", rod({-7.62f, 2.262f, -0.32f}, {-4.98f, 2.262f, -0.32f}, 0.009f, 8));
    put(parts, "signs", picture(0.21f, 0.21f, {0.002f, 0.752f}, {0.248f, 0.998f}), at(-6.72f, 1.004f, -0.47f) * turn(-14, {1, 0, 0}));
    put(parts, "wood dark", box({0.23f, 0.23f, 0.012f}, 0.003f), at(-6.72f, 1.004f, -0.478f) * turn(-14, {1, 0, 0}));
    // A sewing machine: a base, an arm, a wheel.
    put(parts, "enamel green", box({0.36f, 0.05f, 0.17f}, 0.010f, 0.6f), at(-6.32f, 0.913f, -0.80f));
    put(parts, "enamel green", box({0.075f, 0.21f, 0.085f}, 0.022f, 0.6f), at(-6.20f, 1.03f, -0.80f));
    put(parts, "enamel green", box({0.30f, 0.070f, 0.075f}, 0.026f, 0.6f), at(-6.315f, 1.125f, -0.80f));
    put(parts, "enamel green", box({0.060f, 0.105f, 0.066f}, 0.018f, 0.6f), at(-6.431f, 1.085f, -0.80f));
    put(parts, "chrome", rod({-6.435f, 1.05f, -0.80f}, {-6.435f, 0.945f, -0.80f}, 0.004f, 6));
    put(parts, "chrome", moved(ring(0.052f, 0.008f, 24, 7), turn(90, {0, 0, 1})), at(-6.143f, 1.11f, -0.80f));
    put(parts, "chrome", rod({-6.17f, 1.11f, -0.80f}, {-6.135f, 1.11f, -0.80f}, 0.012f, 9));
    put(parts, "cloth teal", box({0.26f, 0.012f, 0.20f}, 0.005f, 0.3f), at(-6.52f, 0.9455f, -0.78f) * turn_y(9));
    file.object("mender's work", parts, place);
    for (int i = 0; i < 4; ++i) file.node("rolled umbrella", rolled[static_cast<size_t>((i * 2 + 2) % 5)], place * at(-7.46f + 0.135f * static_cast<float>(i), 1.341f, -0.32f + 0.0f) * turn(rng.in(-1.5f, 1.5f), {0, 0, 1}) * turn_y(90 + rng.in(-10, 10)));
    file.node("bare ribs", umbrella_mesh(nullptr, nullptr), place * at(-6.95f, 2.18f, -0.80f) * turn(16, {1, 0, 0}));
    file.node("umbrella in the window", umbrella_mesh("canopy red", "canopy cream"), place * at(-5.58f, 1.56f, -0.24f) * turn(74, {1, 0, 0}) * turn_y(10));
    file.node("hung umbrella", umbrella_mesh("canopy teal", "canopy teal"), place * at(-7.35f, 2.50f, -1.45f) * turn(-10, {1, 0, 0}));
}

// ---- Doors and shutters of the others ----------------------------------------

void shutter(const mat4& place, const Hole& h, const char* material, float open)
{
    Parts parts;
    const float w = h.x1 - h.x0, high = h.y1 - h.y0 - open, mid = (h.x0 + h.x1) / 2;
    put(parts, material, rounded_box({w + 0.06f, high + 0.04f, 0.04f}, 0.004f, {2.0f, Grain::None, anywhere()}), at(mid, h.y0 + open + high / 2, -0.17f));
    if (open > 0) put(parts, "soot", box({w + 0.05f, open + 0.06f, 0.02f}, 0.002f), at(mid, h.y0 + open / 2, -0.24f));
    for (float x : {h.x0, h.x1}) put(parts, "steel dark", box({0.09f, h.y1 - h.y0 + 0.03f, 0.13f}, 0.006f), at(x, (h.y0 + h.y1) / 2, -0.09f));
    put(parts, "steel dark", box({w + 0.24f, 0.34f, 0.32f}, 0.012f), at(mid, h.y1 + 0.14f, 0.02f));
    put(parts, "steel", box({w - 0.12f, 0.055f, 0.06f}, 0.006f), at(mid, h.y0 + open + 0.03f, -0.155f));
    file.object("shutter", parts, place);
}

void steel_door(const mat4& place, const Hole& h, const char* paint, bool lit = false)   // lit: a barred pane, somebody is in the kitchen
{
    Parts parts;
    const float w = h.x1 - h.x0, high = h.y1 - h.y0, mid = (h.x0 + h.x1) / 2, y = (h.y0 + h.y1) / 2;
    put(parts, paint, box({w + 0.03f, high + 0.03f, 0.05f}, 0.004f), at(mid, y, -0.17f));
    for (float s : {-1.0f, 1.0f}) put(parts, "steel dark", box({0.07f, high + 0.02f, 0.10f}, 0.005f), at(mid + s * (w / 2 - 0.015f), y, -0.11f));
    put(parts, "steel dark", box({w - 0.03f, 0.07f, 0.095f}, 0.005f), at(mid, h.y1 - 0.017f, -0.11f));
    for (float dy : {-0.55f, 0.45f}) put(parts, paint, box({w - 0.30f, 0.62f, 0.02f}, 0.008f), at(mid, y + dy * 0.85f, -0.143f));
    put(parts, "steel", pipe({{mid + w * 0.32f, y - 0.12f, -0.145f}, {mid + w * 0.32f, y - 0.11f, -0.09f}, {mid + w * 0.32f, y + 0.06f, -0.09f}, {mid + w * 0.32f, y + 0.07f, -0.145f}}, 0.010f, 7));
    if (lit) {
        const SpareChance spare;
        const mat4 pane = at(mid - 0.02f, y + 0.41f, 0);
        put(parts, "window warm", picture(0.36f, 0.42f, vec2(0.008f), vec2(0.492f)), pane * at(0, 0, -0.1315f));
        for (float s : {-1.0f, 1.0f}) {
            put(parts, "steel dark", box({0.035f, 0.49f, 0.030f}, 0.003f), pane * at(s * 0.190f, 0, -0.123f));
            put(parts, "steel dark", box({0.36f, 0.035f, 0.028f}, 0.003f), pane * at(0, s * 0.225f, -0.123f));
        }
        for (float x : {-0.09f, 0.0f, 0.09f}) put(parts, "steel", rod({x, -0.215f, -0.118f}, {x, 0.215f, -0.118f}, 0.005f, 6), pane);
        put(parts, "steel", box({w - 0.16f, 0.24f, 0.006f}, 0.002f, 0.8f), at(mid, h.y0 + 0.17f, -0.143f));   // against kicks
    }
    file.object("door", parts, place);
    std::vector<Streak> hinges;     // three, on the side away from the handle
    for (const float up : {-0.76f, 0.0f, 0.83f}) hinges.push_back({{h.x0 + 0.06f, y + up * high / 2.2f, -0.145f}, 0.012f, 0.28f, 1});
    file.leaves_streaks(file.mesh_count - 1, hinges);
}

}   // namespace

void shops()
{
    const mat4 bar = on_wall(-1, 0, 0, 0.12f);
    bar_front(bar);
    bar_inside(bar);
    bar_canopy(bar);
    mender(on_wall(1, 0, 0, 0.10f));
    shutter(on_wall(1, 0), {1.55f, 4.15f, 0.06f, 2.55f}, "shutter blue", 0.0f);
    shutter(on_wall(1, 0), {-15.20f, -12.60f, 0.06f, 2.60f}, "shutter", 0.35f);
    steel_door(on_wall(1, 0), {-11.60f, -10.60f, 0.06f, 2.30f}, "enamel green", true);
    steel_door(on_wall(-1, 0, 0, 0.02f), {9.30f, 10.20f, 3.20f, 5.25f}, "enamel blue");
}

}   // namespace alley
