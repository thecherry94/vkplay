// What stands, leans, hangs and lies in the lane.
#include "alley.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace alley {

using glm::mat4, glm::vec2, glm::vec3;

namespace {

constexpr float kCanopy = 0.52f, kCanopyHigh = 0.25f, kBend = 1.12f;   // radius, depth, how far it curves (radians)

vec3 canopy_point(float angle, float t)   // t: 0 the tip, 1 the end of a rib
{
    return {kCanopy * std::sin(t * kBend) / std::sin(kBend) * std::sin(angle), -kCanopyHigh * (1 - std::cos(t * kBend)) / (1 - std::cos(kBend)), kCanopy * std::sin(t * kBend) / std::sin(kBend) * std::cos(angle)};
}

}   // namespace

// Eight ribs hold the cloth; between them it is stretched flat, and its edge
// curves inwards. Without a cloth: what the mender starts with.
int umbrella_mesh(const char* cloth, const char* trim)
{
    constexpr int ribs = 8, across = 6, along = 9;
    Parts parts;
    MeshData inner, rim;
    for (int k = 0; k < ribs; ++k) {
        const float a0 = static_cast<float>(k) * 2 * kPi / ribs, a1 = static_cast<float>(k + 1) * 2 * kPi / ribs;
        const auto patch = [&](float t0, float t1, int rows) {
            return sheet(across, rows, [=](float u, float v) {
                const float t = t0 + (t1 - t0) * (1 - v), hang = 4 * u * (1 - u);
                const float reach = t * (1 - 0.075f * hang * t * t);
                const vec3 p = glm::mix(canopy_point(a0, reach), canopy_point(a1, reach), u);
                return p + vec3(0, -0.010f * hang * std::sin(t * kPi), 0);
            }, [=](float u, float v) { const float t = t0 + (t1 - t0) * (1 - v); const vec3 p = glm::mix(canopy_point(a0, t), canopy_point(a1, t), u); return vec2(p.x, p.z) / 0.25f; });
        };
        append(inner, patch(0.02f, 0.86f, along));
        append(rim, patch(0.86f, 1.0f, 2));
    }
    if (cloth) put(parts, cloth, inner, mat4(1), 14), put(parts, trim, rim, mat4(1), 14);
    for (int k = 0; k < ribs; ++k) {
        const float a = static_cast<float>(k) * 2 * kPi / ribs;
        std::vector<vec3> rib;
        for (int i = 0; i <= 6; ++i) rib.push_back(canopy_point(a, 0.03f + 0.985f * static_cast<float>(i) / 6) + vec3(0, -0.006f, 0));
        put(parts, "steel", tube(rib, [](float) { return 0.0022f; }, 4, false));
        put(parts, "steel", rod(vec3(0.010f * std::sin(a), -0.33f, 0.010f * std::cos(a)), canopy_point(a, 0.52f) + vec3(0, -0.009f, 0), 0.0020f, 4));
    }
    put(parts, "steel", rod({0, 0.061f, 0}, {0, -0.76f, 0}, 0.0048f, 7));
    put(parts, "steel", rod({0, -0.35f, 0}, {0, -0.31f, 0}, 0.0115f, 8));
    put(parts, "steel", turned({{0, -0.012f, true}, {0.016f, -0.012f, true}, {0.015f, 0.004f}, {0.008f, 0.020f, true}, {0, 0.020f}}, 10, 2, 1, 0.2f));
    put(parts, "wood light", pipe({{0, -0.70f, 0}, {0, -0.80f, 0}, {0.012f, -0.848f, 0}, {0.045f, -0.866f, 0}, {0.078f, -0.848f, 0}, {0.088f, -0.80f, 0}}, 0.0105f, 8, 3));
    return file.mesh(std::format("umbrella, {}", cloth ? cloth : "bare ribs"), parts);
}

namespace {

void umbrellas()
{
    // One lies on the wet ground, on its rim and its handle.
    const float lean = glm::radians(39.0f);
    const vec3 flat = glm::normalize(vec3(0.72f, 0, -0.69f)), stick = flat * std::cos(lean) + vec3(0, -std::sin(lean), 0);
    const vec3 up = -stick, side = glm::normalize(glm::cross(up, vec3(0, 1, 0))), third = glm::cross(side, up);
    const mat4 lying = glm::translate(mat4(1), vec3(0.62f, 0.555f, 0.35f)) * mat4(glm::vec4(side, 0), glm::vec4(up, 0), glm::vec4(third, 0), glm::vec4(0, 0, 0, 1)) * turn_y(22.5f);
    file.node("fallen umbrella", umbrella_mesh("canopy red", "canopy red"), lying);

    // Others hang over the lane from ropes, as if it were the mender's sky.
    std::vector<int> open;
    for (const auto& [cloth, trim] : {std::pair{"canopy red", "canopy cream"}, {"canopy mustard", "canopy mustard"}, {"canopy teal", "canopy cream"}, {"canopy plum", "canopy plum"}, {"canopy cream", "canopy red"}}) open.push_back(umbrella_mesh(cloth, trim));
    struct Rope {
        float z, y, sag;
        int count, first;
    };
    int next = 0;
    for (const Rope& r : {Rope{-6.6f, 5.35f, 0.30f, 3, 0}, Rope{-7.9f, 5.0f, 0.34f, 4, 1}, Rope{-9.3f, 5.45f, 0.30f, 3, 3}, Rope{-10.9f, 5.1f, 0.36f, 4, 2}, Rope{-12.8f, 5.5f, 0.32f, 3, 4}}) {
        const auto hang = [&](float x) { return r.y - r.sag * (1 - (x / 2.3f) * (x / 2.3f)); };
        std::vector<vec3> path;
        for (int i = 0; i <= 16; ++i) {
            const float x = -2.42f + 4.84f * static_cast<float>(i) / 16;
            path.push_back({x, hang(x), r.z});
        }
        file.object("rope", {{"cable", finish(tube(path, [](float) { return 0.006f; }, 5, false))}});
        // Small bulbs on a wire of their own below them, so that the cloth glows from below.
        Parts bulbs;
        std::vector<vec3> low;
        for (int i = 0; i <= 16; ++i) low.push_back(path[static_cast<size_t>(i)] + vec3(0, -0.62f - 0.10f * std::sin(static_cast<float>(i) / 16 * kPi), 0.22f));
        put(bulbs, "cable", tube(low, [](float) { return 0.005f; }, 5, false));
        for (int i = 0; i < 7; ++i) {   // none close to a wall
            const vec3 p = low[static_cast<size_t>(2 + 2 * i)];
            put(bulbs, "lacquer", rod(p + vec3(0, 0.01f, 0), p + vec3(0, -0.035f, 0), 0.013f, 7));
            put(bulbs, "festoon", turned({{0, -0.118f}, {0.032f, -0.104f}, {0.043f, -0.075f}, {0.032f, -0.046f}, {0.013f, -0.034f, true}}, 8, 1, 1, 0.2f), at(p.x, p.y, p.z));
        }
        // It swings about the line between its ends, which stay where they are.
        const Pivot ends = sways_about("ends of a string", at(0, low.front().y, low.front().z), {{0, 0, 1}, 1.5f, 1.6f, 0, 8});
        file.node("string of bulbs", file.mesh("string of bulbs", bulbs), mat4(1), ends.node);
        const bool crowded = r.count > 3;   // umbrellas are 1.05 m wide: neighbours nearly touch, so they swing together and never sideways
        const float width = crowded ? 4.16f : 3.5f, loose = crowded ? 0.012f : 0.12f;
        for (int i = 0; i < r.count; ++i) {
            const float x = width * ((static_cast<float>(i) + 0.5f) / static_cast<float>(r.count) - 0.5f) + rng.in(-loose, loose);
            sways("hung umbrella", open[static_cast<size_t>((r.first + next++) % 5)], at(x, hang(x) - 0.06f, r.z) * turn(rng.in(-9, 9), {1, 0, 0}) * turn(rng.in(-9, 9), {0, 0, 1}) * turn_y(rng.in(0, 45)), crowded ? Sway{{0, 0, 1}, 2.0f, 2.2f, 0, 7, false, i > 0} : Sway{{0.15f, 0, 1}, 2.0f, 2.2f, 1.5f, 7});
        }
    }
}

// ---- A bicycle ---------------------------------------------------------------

// Its wires are thicker than real ones, 4 to 6 mm: thinner ones fall between
// the pixels at the size the picture is traced in.
int bicycle()   // x forward, the wheels' line on the ground at z = 0
{
    Parts parts;
    const float r = 0.335f;
    const vec3 rear(0, r, 0), front(1.06f, r, 0), crank(0.43f, 0.28f, 0), seat(0.265f, 0.80f, 0), head(0.845f, 0.86f, 0), neck(0.885f, 0.68f, 0);
    const char* paint = "paint bicycle";
    const auto bar = [&](const char* m, vec3 a, vec3 b, float radius) { put(parts, m, rod(a, b, radius, 9)); };
    bar(paint, crank, seat, 0.0145f);
    bar(paint, glm::mix(crank, seat, 0.90f), glm::mix(neck, head, 0.72f), 0.0135f);
    bar(paint, crank, glm::mix(neck, head, 0.12f), 0.0160f);
    bar(paint, neck, head, 0.0185f);
    for (float s : {-1.0f, 1.0f}) {
        put(parts, paint, pipe({crank + vec3(-0.01f, 0, s * 0.02f), crank + vec3(-0.12f, 0.01f, s * 0.045f), rear + vec3(0, 0, s * 0.058f)}, 0.0085f, 7));
        put(parts, paint, pipe({glm::mix(crank, seat, 0.88f) + vec3(0, 0, s * 0.012f), glm::mix(seat, rear, 0.4f) + vec3(0, 0, s * 0.040f), rear + vec3(0, 0, s * 0.058f)}, 0.0075f, 7));
        put(parts, paint, pipe({neck + vec3(0.004f, -0.02f, s * 0.045f), neck + vec3(0.045f, -0.16f, s * 0.050f), front + vec3(0, 0, s * 0.050f)}, 0.0095f, 7));
        bar("chrome", rear + vec3(0, 0, s * 0.040f), rear + vec3(0, 0, s * 0.075f), 0.010f);
        bar("chrome", front + vec3(0, 0, s * 0.040f), front + vec3(0, 0, s * 0.070f), 0.010f);
    }
    bar(paint, neck + vec3(0.002f, -0.02f, -0.05f), neck + vec3(0.002f, -0.02f, 0.05f), 0.013f);
    for (const vec3& hub : {rear, front}) {
        const mat4 wheel = glm::translate(mat4(1), hub) * turn(90, {1, 0, 0});
        put(parts, "rubber", ring(r - 0.019f, 0.019f, 48, 9), wheel);
        put(parts, "chrome", turned({{r - 0.050f, -0.011f, true}, {r - 0.036f, -0.012f, true}, {r - 0.036f, 0.012f, true}, {r - 0.050f, 0.011f, true}, {r - 0.050f, -0.011f}}, 48, 1, 1, 0.2f), wheel);
        put(parts, "chrome", turned({{0, -0.045f, true}, {0.022f, -0.045f, true}, {0.018f, -0.035f, true}, {0.018f, 0.035f, true}, {0.022f, 0.045f, true}, {0, 0.045f}}, 12, 1, 1, 0.2f), wheel);
        for (int i = 0; i < 20; ++i) {
            const float a = static_cast<float>(i) * 2 * kPi / 20, b = a + (i % 4 < 2 ? 0.75f : -0.75f), s = i % 2 ? 1.0f : -1.0f;
            put(parts, "chrome", rod(hub + vec3(std::cos(b) * 0.020f, std::sin(b) * 0.020f, s * (0.032f + 0.0015f * static_cast<float>(i % 5))), hub + vec3(std::cos(a) * (r - 0.045f), std::sin(a) * (r - 0.045f), 0), 0.0021f, 4));
        }
        // Mudguards: a curved strip above each wheel.
        const bool back = hub.x < 0.5f;
        const float from = back ? 20.0f : 35.0f, to = back ? 200.0f : 165.0f;
        put(parts, paint, sheet(20, 4, [=](float u, float v) {
            const float a = glm::radians(from + (to - from) * u), w = (v - 0.5f) * 2, rr = r + 0.026f - 0.012f * w * w;
            return hub + vec3(std::cos(a) * rr, std::sin(a) * rr, w * 0.029f);
        }, [](float u, float v) { return vec2(u * 2, v * 0.2f); }));
    }
    // Saddle, on its post.
    bar("chrome", seat, seat + vec3(-0.028f, 0.115f, 0), 0.0115f);
    MeshData saddle = rounded_box({0.27f, 0.055f, 0.20f}, 0.024f, {0.4f}, {8, 1, 6});
    for (Vertex& v : saddle.vertices) {
        const float t = saddle.vertices.empty() ? 0 : std::clamp(v.position.x / 0.27f + 0.5f, 0.0f, 1.0f);   // 1: the nose
        v.position.z *= glm::mix(1.0f, 0.22f, glm::smoothstep(0.15f, 0.85f, t));
        v.position.y += 0.018f * (t - 0.5f) * (t - 0.5f) * 4;
    }
    put(parts, "leather", saddle, glm::translate(mat4(1), seat + vec3(-0.02f, 0.145f, 0)));
    // Handlebar, swept back; grips, bell, brake levers.
    const vec3 stem = head + vec3(-0.022f, 0.10f, 0);
    bar("chrome", glm::mix(head, neck, 0.15f), stem, 0.0125f);
    std::vector<vec3> handlebar = {stem + vec3(-0.17f, 0.055f, -0.285f), stem + vec3(-0.08f, 0.058f, -0.27f), stem + vec3(0.03f, 0.045f, -0.17f), stem + vec3(0.035f, 0.005f, -0.04f), stem + vec3(0.035f, 0.005f, 0.04f), stem + vec3(0.03f, 0.045f, 0.17f), stem + vec3(-0.08f, 0.058f, 0.27f), stem + vec3(-0.17f, 0.055f, 0.285f)};
    put(parts, "chrome", pipe(handlebar, 0.0110f, 8, 5));
    bar("chrome", stem, stem + vec3(0.035f, 0.005f, 0), 0.0125f);
    for (float s : {-1.0f, 1.0f}) {
        bar("rubber", stem + vec3(-0.175f, 0.055f, s * 0.2855f), stem + vec3(-0.075f, 0.0585f, s * 0.2695f), 0.0165f);
        put(parts, "chrome", pipe({stem + vec3(-0.02f, 0.054f, s * 0.225f), stem + vec3(-0.06f, 0.020f, s * 0.265f), stem + vec3(-0.15f, 0.010f, s * 0.285f)}, 0.0055f, 6));
    }
    put(parts, "chrome", turned({{0.026f, 0, true}, {0.024f, 0.014f}, {0, 0.024f}}, 14, 3, 1, 0.1f), glm::translate(mat4(1), stem + vec3(0.0f, 0.060f, 0.14f)));
    // Chain wheel, cranks, pedals, chain.
    const mat4 drive = glm::translate(mat4(1), crank + vec3(0, 0, 0.045f)) * turn(90, {1, 0, 0});
    put(parts, "chrome", turned({{0.070f, -0.002f, true}, {0.088f, -0.002f, true}, {0.088f, 0.002f, true}, {0.070f, 0.002f, true}, {0.070f, -0.002f}}, 28, 1, 1, 0.2f), drive);
    for (int i = 0; i < 5; ++i) {
        const float a = static_cast<float>(i) * 1.2566f;
        bar("chrome", crank + vec3(0, 0, 0.043f + 0.0008f * static_cast<float>(i)), crank + vec3(std::cos(a) * 0.075f, std::sin(a) * 0.075f, 0.045f), 0.005f);
    }
    bar("chrome", crank + vec3(0, 0, -0.07f), crank + vec3(0, 0, 0.07f), 0.012f);
    for (float s : {-1.0f, 1.0f}) {
        const vec3 end = crank + vec3(s * 0.15f, s * -0.085f, s * 0.075f);
        bar("chrome", crank + vec3(0, 0, s * 0.070f), end, 0.0085f);
        put(parts, "rubber", box({0.085f, 0.022f, 0.075f}, 0.006f), glm::translate(mat4(1), end + vec3(0, 0, s * 0.045f)));
    }
    bar("steel dark", rear + vec3(0, 0.040f, 0.045f), crank + vec3(0, 0.088f, 0.045f), 0.0038f);
    bar("steel dark", rear + vec3(0, -0.040f, 0.045f), crank + vec3(0, -0.088f, 0.045f), 0.0038f);
    put(parts, "steel dark", turned({{0, -0.003f, true}, {0.041f, -0.003f, true}, {0.041f, 0.003f, true}, {0, 0.003f}}, 16, 1, 1, 0.2f), glm::translate(mat4(1), rear + vec3(0, 0, 0.045f)) * turn(90, {1, 0, 0}));
    // Rack behind, basket and lamp in front, a stand.
    for (float s : {-1.0f, 1.0f}) {
        put(parts, "steel dark", pipe({seat + vec3(-0.02f, -0.07f, s * 0.02f), seat + vec3(-0.09f, -0.05f, s * 0.055f), rear + vec3(-0.22f, 0.40f, s * 0.055f)}, 0.0055f, 6));
        bar("steel dark", rear + vec3(-0.005f, 0.01f, s * 0.064f), rear + vec3(-0.13f, 0.405f, s * 0.056f), 0.005f);
    }
    for (int i = 0; i < 4; ++i) bar("steel dark", rear + vec3(-0.20f + 0.10f * static_cast<float>(i), 0.405f + 0.004f * static_cast<float>(i), -0.055f), rear + vec3(-0.20f + 0.10f * static_cast<float>(i), 0.405f + 0.004f * static_cast<float>(i), 0.055f), 0.0045f);
    const vec3 basket = head + vec3(0.21f, 0.045f, 0);
    const float bw = 0.17f, bd = 0.125f, bh = 0.115f;
    for (float y : {-bh, -bh * 0.33f, bh * 0.33f, bh}) {
        const float k = 1 + 0.12f * y / bh;
        const vec3 corners[] = {{-bd * k, y, -bw * k}, {bd * k, y + 0.0006f, -bw * k}, {bd * k, y, bw * k}, {-bd * k, y + 0.0006f, bw * k}};
        for (int i = 0; i < 4; ++i) put(parts, "steel", rod(basket + corners[i], basket + corners[(i + 1) % 4], y > 0.1f ? 0.0050f : 0.0030f, 6));
    }
    for (int side = 0; side < 4; ++side) {
        for (int i = 0; i < 6; ++i) {
            const float t = static_cast<float>(i) / 6 * 2 - 1;
            const vec2 q = side == 0 ? vec2(-1, t) : side == 1 ? vec2(1, -t) : side == 2 ? vec2(-t, -1) : vec2(t, 1);
            const auto p = [&](float y) { const float k = 1 + 0.12f * y / bh; return basket + vec3(q.x * bd * k, y, q.y * bw * k); };
            put(parts, "steel", rod(p(-bh), p(bh), 0.0027f, 5));
        }
    }
    for (int i = 0; i < 5; ++i) {
        const float z = (static_cast<float>(i) - 2) * 0.060f;
        put(parts, "steel", rod(basket + vec3(-bd * 0.88f, -bh + 0.0017f, z), basket + vec3(bd * 0.88f, -bh + 0.0017f, z), 0.0027f, 4));
    }
    put(parts, "cloth cream", box({0.17f, 0.10f, 0.22f}, 0.03f, 0.3f), glm::translate(mat4(1), basket + vec3(0, -0.055f, 0.01f)) * turn_y(8));
    put(parts, "chrome", turned({{0, -0.05f}, {0.030f, -0.035f}, {0.036f, 0.0f, true}, {0.032f, 0.004f, true}, {0, 0.012f}}, 16, 3, 1, 0.2f), glm::translate(mat4(1), neck + vec3(0.10f, 0.03f, 0)) * turn(-90, {0, 0, 1}));
    bar("chrome", neck + vec3(0.0f, 0.02f, 0), neck + vec3(0.07f, 0.03f, 0), 0.006f);
    put(parts, "lens red", turned({{0, 0, true}, {0.024f, 0, true}, {0.022f, 0.012f}, {0, 0.018f}}, 12, 2, 1, 0.2f), glm::translate(mat4(1), rear + vec3(-0.335f, 0.20f, 0)) * turn(75, {0, 0, 1}));
    bar("steel dark", crank + vec3(-0.10f, 0.0f, 0.03f), crank + vec3(-0.22f, -0.272f, 0.13f), 0.0065f);
    return file.mesh("bicycle", parts);
}

// ---- Machines ------------------------------------------------------------------

int air_conditioner()   // its back at z = 0, 0.80 m wide
{
    Parts parts;
    const float w = 0.80f, h = 0.56f, d = 0.29f, z = 0.05f + d / 2;
    put(parts, "enamel cream", rounded_box({w, h, d}, 0.014f, {1.0f, Grain::None, anywhere()}), at(0, 0, z));
    const mat4 fan = at(-0.13f, 0, z + d / 2) * turn(90, {1, 0, 0});
    put(parts, "soot", turned({{0.235f, 0.001f, true}, {0, 0.001f}}, 32, 1, 1, 0.5f), fan);
    for (int i = 0; i < 5; ++i) put(parts, "plastic dark", box({0.19f, 0.004f, 0.075f}, 0.001f), fan * turn_y(72.0f * static_cast<float>(i)) * at(0.115f, 0.006f, 0.02f) * turn(14, {1, 0, 0}));
    for (int i = 0; i < 7; ++i) put(parts, "enamel cream", ring(0.235f - 0.032f * static_cast<float>(i), i == 0 ? 0.007f : 0.0028f, 28, 5), fan * at(0, 0.022f, 0));
    for (int i = 0; i < 4; ++i) put(parts, "enamel cream", rod({0.03f, 0.022f, 0}, {0.236f, 0.018f, 0}, 0.004f, 5), fan * turn_y(45 + 90.0f * static_cast<float>(i)));
    for (int i = 0; i < 9; ++i) put(parts, "enamel cream", box({0.20f, 0.012f, 0.012f}, 0.002f), at(0.262f, 0.20f - 0.05f * static_cast<float>(i), z + d / 2 + 0.002f) * turn(25, {1, 0, 0}));
    for (float x : {-0.28f, 0.28f}) {
        put(parts, "rust", box({0.035f, 0.035f, 0.42f}, 0.003f), at(x, -h / 2 - 0.016f, 0.19f));
        put(parts, "rust", rod({x, -h / 2 - 0.02f, 0.36f}, {x, -h / 2 - 0.30f, 0.01f}, 0.012f, 5));
    }
    put(parts, "plastic pale", pipe({{0.39f, -0.10f, 0.12f}, {0.46f, -0.14f, 0.10f}, {0.47f, -0.35f, 0.05f}, {0.47f, -0.75f, 0.035f}}, 0.018f, 7, 4));
    return file.mesh("air conditioner", parts);
}

void vending_machine(const mat4& place)   // its back at z = 0
{
    Parts parts;
    const float w = 1.06f, h = 1.86f, d = 0.72f, face = d;
    // The case is a frame around the lit shelf.
    const auto xs = std::vector<float>{-w / 2, -w / 2 + 0.07f, w / 2 - 0.07f, w / 2}, ys = std::vector<float>{0, 0.86f, 1.76f, h};
    put(parts, "enamel red", rounded_box({w - 0.006f, h - 0.006f, d - 0.16f}, 0.015f, {1.2f, Grain::None, anywhere()}), at(0, h / 2, (d - 0.16f) / 2));
    put(parts, "enamel red", wall_panel(xs, ys, [](int i, int j) { return !(i == 1 && j == 1); }, 0.20f, 0.010f, 1.2f), at(0, 0, face - 0.10f));
    put(parts, "vending light", picture(w - 0.16f, 0.88f), at(0, 1.31f, face - 0.155f));
    static const char* const colors[] = {"plastic red", "plastic yellow", "plastic pale", "plastic teal", "plastic orange", "plastic dark"};
    for (int row = 0; row < 3; ++row) {
        const float y = 0.905f + 0.285f * static_cast<float>(row);
        put(parts, "plastic pale", box({w - 0.15f, 0.018f, 0.10f}, 0.002f), at(0, y, face - 0.095f));
        for (int i = 0; i < 9; ++i) {
            const char* color = colors[rng.next() % 6];
            const bool slim = (i + row) % 3 == 0;
            const float r = slim ? 0.024f : 0.031f, high = slim ? 0.17f : 0.13f;
            const mat4 spot = at(-0.40f + 0.10f * static_cast<float>(i), y + 0.009f, face - 0.085f);
            put(parts, color, turned({{0, 0.004f, true}, {r * 0.85f, 0, true}, {r, 0.010f}, {r, high - 0.014f, true}, {r * 0.82f, high, true}, {0, high - 0.004f}}, 12, 1, 1, 0.1f), spot);
            put(parts, colors[rng.next() % 3], turned({{r + 0.0005f, high * 0.35f, true}, {r + 0.0008f, high * 0.36f}, {r + 0.0008f, high * 0.66f}, {r + 0.0005f, high * 0.67f, true}}, 12, 1, 1, 0.1f), spot);
        }
        for (int i = 0; i < 9; ++i) put(parts, i % 4 == 1 ? "button red" : "button green", picture(0.045f, 0.012f), at(-0.40f + 0.10f * static_cast<float>(i), y - 0.001f, face - 0.0435f));
    }
    // Its sides: a picture as large as the machine, and a bent plate.
    for (float s : {-1.0f, 1.0f}) put(parts, "vending side", picture(d - 0.18f, h - 0.10f), at(s * (w / 2 - 0.0015f), h / 2, (d - 0.16f) / 2) * turn_y(90.0f * s));
    // Lower half: slot, coin panel, flap.
    put(parts, "enamel white", box({0.60f, 0.28f, 0.012f}, 0.004f), at(-0.14f, 0.66f, face + 0.002f));
    put(parts, "signs", picture(0.24f, 0.24f, {0.752f, 0.752f}, {0.998f, 0.998f}), at(-0.28f, 0.66f, face + 0.0095f));
    put(parts, "steel", box({0.16f, 0.30f, 0.016f}, 0.004f), at(0.33f, 0.66f, face + 0.003f));
    put(parts, "soot", box({0.05f, 0.008f, 0.006f}, 0.001f), at(0.33f, 0.74f, face + 0.0105f));
    put(parts, "steel dark", box({0.70f, 0.20f, 0.02f}, 0.006f), at(-0.05f, 0.27f, face + 0.002f) * turn(-6, {1, 0, 0}));
    put(parts, "soot", box({w - 0.10f, 0.07f, d - 0.10f}, 0.004f), at(0, -0.02f, d / 2 - 0.02f));
    file.object("vending machine", parts, place);
}

// ---- Boxes, bottles, bins ----------------------------------------------------

int crate(const char* plastic, bool full)   // 0.42 x 0.30 x 0.28 m, for bottles
{
    Parts parts;
    const float w = 0.42f, d = 0.32f, h = 0.27f, t = 0.014f;
    const auto side = [&](float length) {
        const auto xs = steps(-length / 2, length / 2, 0.10f, {-length / 2 + 0.035f, length / 2 - 0.035f});
        const std::vector<float> ys = {0, 0.05f, 0.085f, 0.12f, 0.155f, 0.19f, h};
        return wall_panel(xs, ys, [&](int i, int j) { return i == 0 || i + 2 == static_cast<int>(xs.size()) || j % 2 == 0 || j == 5; }, t, 0.0025f, 0.8f);
    };
    for (float s : {0.0f, 180.0f}) put(parts, plastic, side(w), turn_y(s) * at(0, 0, d / 2 - t / 2));
    for (float s : {90.0f, 270.0f}) put(parts, plastic, side(d - 0.004f), turn_y(s) * at(0, 0.0008f, w / 2 - t / 2 - 0.0012f));
    put(parts, plastic, box({w - 0.02f, 0.012f, d - 0.02f}, 0.002f), at(0, 0.010f, 0));
    if (full) {
        for (int j = 0; j < 3; ++j) {
            for (int i = 0; i < 4; ++i) {
                const float r = 0.036f, hh = 0.29f;
                put(parts, (i * 3 + j) % 5 == 0 ? "glass green" : "glass brown", turned({{0, 0, true}, {r, 0, true}, {r, 0.17f}, {r * 0.4f, 0.235f}, {r * 0.38f, hh, true}, {0, hh}}, 9, 2, 1, 0.2f), at(-0.147f + 0.098f * static_cast<float>(i), 0.018f, -0.097f + 0.097f * static_cast<float>(j)));
            }
        }
    }
    return file.mesh(std::format("crate, {}{}", plastic, full ? ", full" : ""), parts);
}

void bin(const mat4& place, const char* plastic)   // two wheels, a lid
{
    Parts parts;
    MeshData body = rounded_box({0.56f, 0.86f, 0.62f}, 0.022f, {1.0f, Grain::None, anywhere()}, {1, 4, 1});
    for (Vertex& v : body.vertices) {
        const float k = 0.80f + 0.20f * std::clamp(v.position.y / 0.86f + 0.5f, 0.0f, 1.0f);
        v.position.x *= k, v.position.z = v.position.z * k + (1 - k) * -0.25f;
    }
    put(parts, plastic, body, at(0, 0.50f, 0));
    put(parts, plastic, box({0.59f, 0.045f, 0.67f}, 0.014f), at(0, 0.945f, 0.01f) * turn(2, {1, 0, 0}));
    put(parts, plastic, box({0.60f, 0.035f, 0.05f}, 0.010f), at(0, 0.90f, 0.325f));
    put(parts, plastic, rod({-0.24f, 0.93f, -0.37f}, {0.24f, 0.93f, -0.37f}, 0.014f, 8));
    for (float s : {-1.0f, 1.0f}) {
        put(parts, "rubber", turned({{0, -0.024f, true}, {0.09f, -0.024f, true}, {0.098f, -0.012f}, {0.098f, 0.012f}, {0.09f, 0.024f, true}, {0, 0.024f}}, 20, 1, 1, 0.3f), at(s * 0.255f, 0.098f, -0.28f) * turn(90, {0, 0, 1}));
        put(parts, plastic, box({0.03f, 0.05f, 0.10f}, 0.008f), at(s * 0.20f, 0.925f, -0.335f));
    }
    put(parts, "signs", picture(0.20f, 0.20f, {0.252f, 0.752f}, {0.498f, 0.998f}), at(0, 0.58f, 0.2995f) * turn(-4.2f, {1, 0, 0}));
    file.object("bin", parts, place);
}

void cardboard(const mat4& place, vec3 size, bool open)
{
    Parts parts;
    put(parts, "cardboard", rounded_box(size, 0.005f, {0.7f, Grain::None, anywhere()}), at(0, size.y / 2, 0));
    put(parts, "tape", box({0.05f, size.y + 0.0016f, size.z + 0.0016f}, 0.0055f), at(0, size.y / 2, 0));
    if (size.y > 0.1f) {   // printed on all four sides
        for (float s : {-1.0f, 1.0f}) {
            put(parts, "carton", picture(size.x - 0.012f, size.y - 0.012f), at(0, size.y / 2, s * (size.z / 2 + 0.0004f)) * turn_y(s > 0 ? 0.0f : 180.0f));
            put(parts, "carton", picture(size.z - 0.012f, size.y - 0.012f), at(s * (size.x / 2 + 0.0004f), size.y / 2, 0) * turn_y(90 * s));
        }
    }
    if (open) {
        for (float s : {-1.0f, 1.0f}) put(parts, "cardboard", box({size.x * 0.5f, 0.004f, size.z - 0.01f}, 0.0015f, 0.7f), at(s * (size.x / 2 + size.x * 0.17f), size.y + 0.05f, 0) * turn(-s * 32, {0, 0, 1}));
    }
    file.object("cardboard box", parts, place);
}

void crates_and_boxes()
{
    const int blue = crate("plastic blue", true), empty = crate("plastic blue", false), yellow = crate("plastic yellow", true), red = crate("plastic red", false);
    struct Spot {
        int mesh;
        float x, y, z, angle;
    };
    for (const Spot& s : {Spot{blue, 1.80f, kFoot, 2.92f, 88}, {yellow, 1.79f, kFoot + 0.272f, 2.93f, 92}, {empty, 1.80f, kFoot + 0.544f, 2.90f, 84}, {red, 1.77f, kFoot, 2.44f, 97}, {blue, 1.78f, kFoot + 0.272f, 2.45f, 90},
                          {yellow, 1.42f, 0.003f, 2.62f, 20},
                          {red, -1.95f, kFoot, -11.2f, 93}, {red, -1.96f, kFoot + 0.272f, -11.2f, 88}, {yellow, -1.94f, kFoot, -11.65f, 90}}) {
        file.node("crate", s.mesh, at(s.x, s.y, s.z) * turn_y(s.angle));
    }
    {
        const SpareChance spare;   // beside the bar's plants, and as dark as they are
        file.node("crate", crate("plastic green", true), at(-1.96f, kFoot, 0.16f) * turn_y(91));
    }
    cardboard(at(1.80f, kFoot + 0.8165f, 2.90f) * turn_y(88), {0.40f, 0.022f, 0.29f}, false);
    cardboard(at(1.93f, kFoot, 0.40f) * turn_y(4), {0.46f, 0.36f, 0.40f}, false);
    cardboard(at(1.95f, kFoot + 0.3615f, 0.43f) * turn_y(-9), {0.38f, 0.26f, 0.33f}, true);
    cardboard(at(1.92f, kFoot, -0.12f) * turn_y(-6), {0.40f, 0.30f, 0.44f}, false);
    cardboard(at(1.94f, kFoot, -11.9f) * turn_y(8), {0.50f, 0.40f, 0.42f}, false);
    bin(at(-1.92f, kFoot, -7.05f) * turn_y(90), "plastic green");
    bin(at(-1.90f, kFoot, -7.72f) * turn_y(86), "plastic green");
    bin(at(1.90f, kFoot, -15.3f) * turn_y(-88), "plastic dark");
}

// ---- A kitchen on two wheels: something warm before the cold window ------------

void cart(const mat4& place)   // 1.6 m wide, open towards +Z
{
    Parts parts;
    put(parts, "cedar", rounded_box({1.50f, 0.60f, 0.68f}, 0.006f, {1.13f, Grain::None, anywhere()}), at(0, 0.64f, 0));
    for (float x : {-0.73f, 0.0f, 0.73f}) put(parts, "wood dark", plank({0.06f, 0.63f, 0.71f}, 0.006f), at(x, 0.64f, 0));
    put(parts, "wood light", plank({1.70f, 0.045f, 0.92f}, 0.008f), at(0, 0.955f, 0.02f));
    for (float x : {-0.60f, 0.60f}) put(parts, "wood dark", rod({x, 0.36f, 0.27f}, {x, 0.0f, 0.30f}, 0.026f, 8));
    for (float s : {-1.0f, 1.0f}) {
        const mat4 wheel = at(s * 0.835f, 0.352f, -0.12f) * turn(90, {0, 0, 1});
        put(parts, "wood dark", ring(0.325f, 0.024f, 32, 7), wheel);
        put(parts, "steel dark", turned({{0, -0.05f, true}, {0.05f, -0.05f, true}, {0.05f, 0.05f, true}, {0, 0.05f}}, 14, 1, 1, 0.3f), wheel);
        for (int i = 0; i < 8; ++i) put(parts, "wood dark", rod({0, 0.0015f * static_cast<float>(i), 0.03f}, {0, 0, 0.315f}, 0.013f, 6), wheel * turn_y(45.0f * static_cast<float>(i)));
    }
    put(parts, "steel dark", rod({-0.80f, 0.352f, -0.12f}, {0.80f, 0.352f, -0.12f}, 0.018f, 8));
    // Posts, a frame, and a gable of striped cloth with a hanging edge.
    for (float x : {-0.74f, 0.74f}) {
        for (float z : {-0.33f, 0.36f}) put(parts, "wood dark", rod({x, 0.93f, z}, {x, 2.02f, z}, 0.020f, 8));
        put(parts, "wood dark", box({0.036f, 0.036f, 1.10f}, 0.004f), at(x, 2.02f, 0.015f));
    }
    for (float z : {-0.52f, 0.55f}) put(parts, "wood dark", box({1.66f, 0.034f, 0.034f}, 0.004f), at(0, 2.035f, z));
    put(parts, "wood dark", box({1.66f, 0.036f, 0.036f}, 0.004f), at(0, 2.325f, 0.015f));
    for (int i = 0; i < 9; ++i) {
        const float x0 = -0.86f + 1.72f * static_cast<float>(i) / 9, x1 = -0.86f + 1.72f * static_cast<float>(i + 1) / 9;
        const char* cloth = i % 2 ? "canopy cream" : "canopy red";
        for (float s : {-1.0f, 1.0f}) {
            put(parts, cloth, sheet(2, 10, [=](float u, float v) {   // from the ridge down over the edge
                const float down = 1 - v, x = s > 0 ? glm::mix(x0, x1, u) : glm::mix(x1, x0, u);
                const float slope = std::min(down / 0.80f, 1.0f), over = std::max(down - 0.80f, 0.0f) / 0.20f;
                const float round = over > 0.99f ? 0.030f * (4 * u * (1 - u)) : 0.0f;
                return vec3(x, 2.352f - 0.290f * slope - 0.018f * std::sin(slope * kPi) - 0.135f * over - round, 0.015f + s * (0.575f * slope + 0.010f * over));
            }, [=](float u, float v) { return vec2(glm::mix(x0, x1, u), v) * 2.0f; }), mat4(1), 50);
        }
    }
    put(parts, "steel dark", box({1.06f, 0.04f, 0.20f}, 0.005f), at(0, 2.005f, 0.05f));
    put(parts, "cart lamp", block({1.0f, 0.03f, 0.16f}), at(0, 1.975f, 0.05f));
    // Two pots, bowls, bottles.
    for (float x : {-0.42f, 0.02f}) {
        put(parts, "steel", turned({{0, 0, true}, {0.17f, 0, true}, {0.18f, 0.02f}, {0.18f, 0.20f, true}, {0.192f, 0.21f, true}, {0.175f, 0.212f, true}, {0.17f, 0.15f, true}, {0, 0.15f}}, 24, 1, 1, 0.5f), at(x, 0.9755f, -0.08f));
    }
    put(parts, "steel", turned({{0.178f, 0.0f, true}, {0.172f, 0.018f}, {0.06f, 0.040f}, {0, 0.042f}}, 24, 2, 1, 0.5f), at(-0.42f, 1.186f, -0.08f));
    put(parts, "wood dark", rod({-0.42f, 1.222f, -0.08f}, {-0.42f, 1.265f, -0.08f}, 0.018f, 9));
    for (int i = 0; i < 6; ++i) put(parts, i == 3 ? "porcelain blue" : "porcelain", turned({{0, 0.012f, true}, {0.032f, 0, true}, {0.034f, 0.014f, true}, {0.062f, 0.022f}, {0.078f, 0.050f, true}, {0.073f, 0.050f, true}, {0.055f, 0.022f}, {0, 0.018f}}, 16, 1, 1, 0.2f), at(0.42f, 0.9760f + 0.022f * static_cast<float>(i), -0.10f));
    for (int i = 0; i < 4; ++i) put(parts, i % 2 ? "glass brown" : "glass green", turned({{0, 0, true}, {0.030f, 0, true}, {0.030f, 0.13f}, {0.012f, 0.19f}, {0.012f, 0.235f, true}, {0, 0.235f}}, 10, 1, 1, 0.2f), at(0.60f + 0.075f * static_cast<float>(i % 2), 0.9755f, 0.10f - 0.09f * static_cast<float>(i)));
    for (float x : {-0.66f, 0.66f}) put(parts, "cable", rod({x, 1.95f, 0.56f}, {x, 2.03f, 0.56f}, 0.004f, 5));
    file.object("cart", parts, place);
    // What there is to eat, on a cloth under the counter's edge.
    parts.clear();
    put(parts, "cloth signs", sheet(16, 4, [](float u, float v) {
        const float loose = 1 - v;   // it swings a little where nothing holds it
        return vec3((u - 0.5f) * 0.62f, -0.47f * loose, loose * 0.012f * std::sin(u * 17 + 0.6f));
    }, [](float u, float v) { return vec2(glm::mix(0.256f, 0.494f, u), glm::mix(0.494f, 0.256f, v)); }), mat4(1), 60);
    sways("cart's cloth", file.mesh("cart's cloth", parts), place * at(0, 0.936f, 0.400f), {vec3(place[2]), 3, 4, 0, 9, true});
    for (vec3 p : {vec3(-0.40f, -0.002f, 0.90f), vec3(0.36f, -0.002f, 0.84f)}) file.node("stool", stool_mesh(), place * at(p.x, p.y, p.z) * turn_y(p.x * 70));
    for (float x : {-0.66f, 0.66f}) lantern(place * at(x, 1.945f, 0.56f) * turn_y(x * 40), 0.6f);
}

// ---- The one who lives here ------------------------------------------------------

void cat(const mat4& place)   // sits, looks along +Z, 0.38 m high
{
    const auto capsule = [](vec3 p, vec3 a, vec3 b, float ra, float rb) {
        const vec3 ab = b - a;
        const float t = std::clamp(glm::dot(p - a, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
        return glm::length(p - a - ab * t) - glm::mix(ra, rb, t);
    };
    const auto egg = [](vec3 p, vec3 c, vec3 r) {
        const float k = glm::length((p - c) / r);
        return (k - 1) * std::min({r.x, r.y, r.z});
    };
    const auto both = [](float a, float b, float soft) {   // a union without a crease
        const float h = std::max(soft - std::abs(a - b), 0.0f) / soft;
        return std::min(a, b) - h * h * soft * 0.25f;
    };
    const vec3 tail[] = {{0.0f, 0.025f, -0.135f}, {0.055f, 0.017f, -0.155f}, {0.110f, 0.016f, -0.115f}, {0.130f, 0.015f, -0.045f}, {0.115f, 0.015f, 0.030f}, {0.080f, 0.016f, 0.085f}};
    // Three pieces: the head turns within the collar, the end of the tail about its fourth point.
    const vec3 collar(0, 0.254f, 0.036f), neck = vec3(turn(24, {1, 0, 0}) * glm::vec4(0, 1, 0, 0)), joint = tail[3];
    const auto tail_piece = [&](vec3 q, int i, float thinner) { return capsule(q, tail[i], tail[i + 1], 0.0135f - 0.0005f * static_cast<float>(i) - thinner, 0.0130f - 0.0005f * static_cast<float>(i) - thinner); };
    const auto body = [&](vec3 q) {
        const vec3 p(std::abs(q.x), q.y, q.z);   // but for the tail, both sides are alike
        float d = egg(p, {0, 0.090f, -0.058f}, {0.082f, 0.088f, 0.095f});
        d = both(d, capsule(p, {0, 0.11f, -0.045f}, {0, 0.240f, 0.028f}, 0.078f, 0.053f), 0.05f);
        d = both(d, egg(p, {0, 0.195f, 0.042f}, {0.045f, 0.055f, 0.042f}), 0.03f);
        d = both(d, egg(p, {0.060f, 0.062f, -0.022f}, {0.034f, 0.060f, 0.070f}), 0.02f);              // thighs
        d = both(d, capsule(p, {0.027f, 0.18f, 0.050f}, {0.024f, 0.018f, 0.082f}, 0.022f, 0.0145f), 0.018f);   // front legs
        d = both(d, egg(p, {0.024f, 0.0135f, 0.096f}, {0.0165f, 0.0125f, 0.022f}), 0.010f);
        d = both(d, egg(p, {0.056f, 0.0135f, 0.050f}, {0.0165f, 0.0130f, 0.034f}), 0.010f);
        for (int i = 0; i < 3; ++i) d = both(d, tail_piece(q, i, 0), i ? 0.004f : 0.02f);
        return std::max(d, glm::dot(q - collar, neck) - 0.004f);
    };
    const mat4 facing = turn_y(24) * turn(4, {0, 0, 1});   // the head, turned a little and tilted
    const auto head = [&](vec3 from_collar) {
        const vec3 q = from_collar + collar, t = vec3(glm::inverse(facing) * glm::vec4(q - vec3(0, 0.300f, 0.056f), 0)), h(std::abs(t.x), t.y, t.z);
        float d = egg(h, vec3(0), {0.054f, 0.046f, 0.048f});
        d = both(d, egg(h, {0.012f, -0.014f, 0.040f}, {0.019f, 0.014f, 0.017f}), 0.012f);
        d = both(d, egg(h, {0.026f, -0.012f, 0.020f}, {0.024f, 0.020f, 0.024f}), 0.012f);
        d = both(d, capsule(h, {0.030f, 0.030f, -0.004f}, {0.040f, 0.070f, -0.006f}, 0.018f, 0.0045f), 0.008f);
        d = std::max(d, -both(1.0f, capsule(h, {0.032f, 0.044f, 0.013f}, {0.040f, 0.066f, 0.004f}, 0.009f, 0.003f), 0.002f));
        d = both(d, glm::length(q - vec3(0, 0.240f, 0.028f)) - 0.0525f, 0.022f);   // the neck: round, so that it may turn
        return std::max(d, -glm::dot(from_collar, neck) - 0.004f);
    };
    Parts parts;
    put(parts, "fur", grown(body, {-0.12f, -0.012f, -0.19f}, {0.16f, 0.31f, 0.14f}, 0.0058f), mat4(1), 85);
    put(parts, "cloth red", ring(0.0500f, 0.0042f, 28, 7), at(collar.x, collar.y, collar.z) * turn(24, {1, 0, 0}));
    file.object("cat", parts, place);
    parts.clear();
    put(parts, "fur", grown(head, {-0.10f, -0.05f, -0.09f}, {0.10f, 0.15f, 0.12f}, 0.0058f), mat4(1), 85);
    const mat4 face = at(-collar.x, -collar.y, -collar.z) * at(0, 0.300f, 0.056f) * facing;
    for (float s : {-1.0f, 1.0f}) put(parts, "cat's eye", turned({{0, -0.0075f}, {0.0065f, -0.004f}, {0.0080f, 0}, {0.0065f, 0.004f}, {0, 0.0055f}}, 12, 1, 1, 0.1f), face * at(s * 0.0215f, 0.009f, 0.0395f) * turn_y(s * 22) * turn(82, {1, 0, 0}));
    turns("cat's head", file.mesh("cat's head", parts), place * at(collar.x, collar.y, collar.z), neck,
          {{0, 0}, {5, 0}, {6.2f, -15}, {11, -15}, {12.5f, 7}, {17.5f, 7}, {18.5f, 3}, {25, 3}, {26.2f, 13}, {29, 13}, {31, 0}});
    parts.clear();
    put(parts, "fur", grown([&](vec3 q) { return both(tail_piece(q + joint, 3, 0.0003f), tail_piece(q + joint, 4, 0.0003f), 0.004f); }, {-0.09f, -0.03f, -0.03f}, {0.03f, 0.03f, 0.16f}, 0.0058f), mat4(1), 85);
    turns("cat's tail", file.mesh("cat's tail", parts), place * at(joint.x, joint.y, joint.z), {0, 1, 0},
          {{0, 0}, {3, 0}, {3.6f, 14}, {4.3f, -3}, {5, 0}, {11, 0}, {11.7f, 18}, {12.5f, 3}, {13.1f, 11}, {14, 0}, {23, 0}});
}

// ---- Stairs, pole, pipes, wires -----------------------------------------------

void stairs(const mat4& place)   // along x, from 6.55 up to a landing at 3.2 m
{
    Parts parts;
    const float x0 = 6.62f, x1 = 9.12f, top = 3.18f, foot = kFoot, in = 0.06f, out = 0.86f, mid = (in + out) / 2;
    const int count = 15;
    const vec3 run(x1 - x0, top - foot, 0), dir = glm::normalize(run);
    const float angle = glm::degrees(std::atan2(run.y, run.x));
    for (float z : {in, out}) put(parts, "stair paint", box({glm::length(run) + 0.12f, 0.20f, 0.035f}, 0.004f), at((x0 + x1) / 2, (foot + top) / 2 - 0.03f, z) * turn(angle, {0, 0, 1}));
    for (int i = 0; i < count; ++i) {
        const float t = (static_cast<float>(i) + 0.75f) / static_cast<float>(count);
        put(parts, "tread", box({0.23f, 0.028f, out - in - 0.03f}, 0.003f, 0.5f), at(x0 + run.x * t, foot + run.y * t, mid));
    }
    put(parts, "tread", box({1.42f, 0.04f, out - in + 0.04f}, 0.004f, 0.5f), at(9.80f, top, mid));
    put(parts, "stair paint", box({1.44f, 0.12f, 0.04f}, 0.004f), at(9.80f, top - 0.06f, out + 0.02f));
    for (float x : {9.15f, 10.45f}) put(parts, "stair paint", box({0.04f, 0.115f, out - in + 0.02f}, 0.004f), at(x, top - 0.06f, mid));
    for (float x : {9.25f, 10.35f}) put(parts, "stair paint", rod({x, top - 0.10f, out - 0.03f}, {x, top - 0.75f, 0.0f}, 0.020f, 7));
    // Railings: posts, a hand rail, two thin rails.
    const auto rail = [&](vec3 a, vec3 b, int posts) {
        for (int i = 0; i <= posts; ++i) {
            const vec3 p = glm::mix(a, b, static_cast<float>(i) / static_cast<float>(posts));
            put(parts, "stair paint", rod(p, p + vec3(0, 1.0f, 0), 0.015f, 7));
        }
        put(parts, "stair paint", rod(a + vec3(0, 1.0f, 0) - glm::normalize(b - a) * 0.02f, b + vec3(0, 1.0f, 0) + glm::normalize(b - a) * 0.02f, 0.021f, 8));
        for (float y : {0.35f, 0.68f}) put(parts, "stair paint", rod(a + vec3(0, y, 0), b + vec3(0, y, 0), 0.009f, 6));
    };
    rail({x0 + 0.1f, foot + 0.12f, out}, {x1 - 0.02f, top + 0.012f, out}, 5);
    rail({9.16f, top - 0.01f, out + 0.02f}, {10.47f, top - 0.01f, out + 0.02f}, 3);
    rail({10.471f, top + 0.003f, out - 0.05f}, {10.471f, top + 0.003f, in}, 1);
    file.object("iron stairs", parts, place);
}

void wire(Parts& parts, vec3 a, vec3 b, float sag, float radius, const char* material = "cable", int pieces = 14)
{
    std::vector<vec3> path;
    for (int i = 0; i <= pieces; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(pieces);
        path.push_back(glm::mix(a, b, t) - vec3(0, sag * 4 * t * (1 - t), 0));
    }
    put(parts, material, tube(path, [=](float) { return radius; }, 5, false));
}

void pole()
{
    const vec3 foot(1.62f, 0, -12.15f);
    Parts parts;
    put(parts, "concrete pole", turned({{0.150f, -0.1f, true}, {0.135f, 3.0f}, {0.115f, 6.0f}, {0.095f, 9.0f, true}, {0, 9.0f}}, 20, 4, 1, 2.4f), at(foot.x, 0, foot.z));
    for (float y : {7.75f, 8.35f}) {
        put(parts, "rust", box({1.7f, 0.08f, 0.08f}, 0.005f), at(foot.x - 0.35f, y, foot.z + 0.12f));
        for (float x : {-1.1f, -0.75f, 0.1f, 0.42f}) put(parts, "porcelain", turned({{0, 0, true}, {0.03f, 0, true}, {0.05f, 0.03f}, {0.03f, 0.05f}, {0.045f, 0.08f}, {0.025f, 0.11f}, {0, 0.12f}}, 12, 2, 1, 0.2f), at(foot.x + x, y + 0.036f, foot.z + 0.12f));
    }
    // A transformer: a drum with cooling ribs.
    const mat4 drum = at(foot.x - 0.38f, 6.15f, foot.z + 0.02f);
    put(parts, "enamel grey", turned({{0, 0, true}, {0.24f, 0, true}, {0.25f, 0.02f}, {0.25f, 0.74f}, {0.235f, 0.78f, true}, {0, 0.80f}}, 28, 2, 1, 1.0f), drum);
    for (int i = 0; i < 18; ++i) put(parts, "enamel grey", box({0.012f, 0.56f, 0.07f}, 0.003f), drum * turn_y(20.0f * static_cast<float>(i)) * at(0, 0.38f, 0.275f));
    for (float x : {-0.1f, 0.1f}) put(parts, "porcelain", turned({{0.03f, 0, true}, {0.045f, 0.03f}, {0.028f, 0.06f}, {0.04f, 0.09f}, {0.02f, 0.14f}, {0, 0.15f}}, 12, 2, 1, 0.2f), drum * at(x, 0.79f, 0));
    for (float y : {0.12f, 0.64f}) put(parts, "rust", box({0.34f, 0.05f, 0.06f}, 0.004f), drum * at(0.30f, y, 0));
    // Boxes, a band of posters' worth of straps, step irons.
    put(parts, "enamel grey", box({0.28f, 0.42f, 0.18f}, 0.010f), at(foot.x, 2.15f, foot.z + 0.20f));
    put(parts, "enamel cream", box({0.22f, 0.30f, 0.15f}, 0.010f), at(foot.x - 0.02f, 3.55f, foot.z + 0.18f));
    for (float y : {1.98f, 2.32f, 3.55f, 5.4f}) put(parts, "steel", turned({{0.142f, 0, true}, {0.146f, 0.002f}, {0.146f, 0.024f}, {0.142f, 0.026f, true}}, 20, 1, 1, 0.5f), at(foot.x, y, foot.z));
    for (int i = 0; i < 9; ++i) put(parts, "steel", rod({foot.x + (i % 2 ? 0.08f : -0.08f), 4.2f + 0.40f * static_cast<float>(i), foot.z}, {foot.x + (i % 2 ? 0.27f : -0.27f), 4.2f + 0.40f * static_cast<float>(i), foot.z}, 0.010f, 6));
    put(parts, "plastic yellow", turned({{0.150f, 0, true}, {0.152f, 0.002f}, {0.148f, 1.3f}, {0.144f, 1.302f, true}}, 20, 1, 1, 0.5f), at(foot.x, 0.25f, foot.z));
    file.object("pole", parts);

    parts.clear();
    // Along the lane, over the camera, and to the houses.
    for (int i = 0; i < 4; ++i) {
        const float x = foot.x + (i < 2 ? -1.1f + 0.35f * static_cast<float>(i) : 0.1f + 0.32f * static_cast<float>(i - 2)), y = i % 2 ? 7.90f : 8.50f;
        wire(parts, {x, y, foot.z + 0.12f}, {x - 0.5f, y - 0.6f, kNearEnd + 0.1f}, 0.55f + 0.1f * static_cast<float>(i), 0.009f, "cable", 24);
        wire(parts, {x, y, foot.z + 0.12f}, {x - 1.6f + 0.5f * static_cast<float>(i), y - 0.9f, kFarWall}, 0.35f, 0.009f, "cable", 14);
    }
    const vec3 knot(foot.x - 0.05f, 6.95f, foot.z + 0.15f);
    for (const vec3& to : {vec3(-2.28f, 6.2f, -13.7f), vec3(-2.18f, 7.0f, -8.9f), vec3(2.2f, 6.1f, -9.0f), vec3(-2.3f, 6.6f, -5.9f), vec3(2.2f, 6.3f, -2.4f), vec3(-2.36f, 5.6f, -15.2f), vec3(2.2f, 5.8f, -15.0f)}) {
        wire(parts, knot + vec3(rng.in(-0.06f, 0.06f), rng.in(-0.2f, 0.2f), 0), to, rng.in(0.15f, 0.45f), rng.in(0.006f, 0.011f), "cable", 16);
    }
    for (int i = 0; i < 5; ++i) {   // slack loops at the pole
        const float a = rng.in(0, 360), r = rng.in(0.16f, 0.26f);
        put(parts, "cable", ring(r, 0.007f, 22, 5), at(foot.x, 5.55f + rng.in(-0.1f, 0.25f), foot.z + 0.12f) * turn_y(a * 0.1f) * turn(80 + rng.in(-12, 12), {1, 0, 0}));
    }
    // Across, from house to house.
    for (const auto& [a, b, sag] : {std::tuple{vec3(-2.2f, 5.9f, 1.6f), vec3(2.2f, 5.4f, -0.9f), 0.35f}, {vec3(-2.2f, 5.75f, 1.55f), vec3(2.2f, 6.1f, 2.0f), 0.28f}, {vec3(-2.32f, 5.4f, -3.4f), vec3(2.2f, 5.9f, -3.0f), 0.30f}, {vec3(-2.32f, 5.45f, -3.3f), vec3(2.3f, 5.65f, -5.6f), 0.42f}}) {
        wire(parts, a, b, sag, 0.008f);
    }
    file.object("wires", parts);
}

void pipes()
{
    Parts parts;
    const auto downpipe = [&](int side, float z, float top, float setback, const char* material) {
        const mat4 w = on_wall(side, z, 0, setback);
        put(parts, material, pipe({{0, top, 0.10f}, {0, 0.42f, 0.10f}, {0, 0.30f, 0.12f}, {0, 0.22f, 0.24f}}, 0.048f, 12, 3), w);
        for (float y = 1.1f; y < top; y += 1.9f) {
            put(parts, "steel dark", turned({{0.040f, 0, true}, {0.056f, 0.003f}, {0.056f, 0.035f}, {0.040f, 0.038f, true}}, 14, 1, 1, 0.5f), w * at(0, y, 0.10f));
            put(parts, "steel dark", box({0.03f, 0.03f, 0.09f}, 0.004f), w * at(0, y + 0.02f, 0.03f));
        }
    };
    downpipe(-1, -0.55f, 9.2f, 0.0f, "enamel grey");
    downpipe(-1, -6.48f, 7.5f, 0.02f, "rust");
    downpipe(-1, -11.12f, 8.4f, 0.02f, "enamel grey");
    downpipe(1, -3.72f, 8.6f, 0.0f, "rust");
    downpipe(1, -9.72f, 7.5f, 0.0f, "enamel grey");
    downpipe(1, 1.32f, 8.6f, 0.0f, "enamel grey");
    // Bundles along the walls.
    for (int i = 0; i < 4; ++i) {
        const float y = 3.12f + 0.045f * static_cast<float>(i);
        wire(parts, {-2.165f, y, 5.8f}, {-2.165f, y + 0.02f, -0.70f}, 0.035f + 0.01f * static_cast<float>(i), 0.010f + 0.002f * static_cast<float>(i % 2), "cable", 20);
        wire(parts, {2.165f, y + 0.18f, 5.8f}, {2.165f, y + 0.15f, -3.65f}, 0.045f + 0.012f * static_cast<float>(i), 0.010f, "cable", 24);
    }
    // Conduits to the meters, and the meters.
    const mat4 wall = on_wall(-1, 0);   // x = -z
    for (int i = 0; i < 2; ++i) {
        const float x = -0.42f + 0.36f * static_cast<float>(i);
        put(parts, "enamel grey", rounded_box({0.27f, 0.38f, 0.14f}, 0.016f, {0.8f, Grain::None, anywhere()}), wall * at(x, 1.72f, 0.09f));
        put(parts, "porcelain", turned({{0, 0, true}, {0.085f, 0, true}, {0.080f, 0.016f, true}, {0, 0.017f}}, 22, 1, 1, 0.3f), wall * at(x, 1.78f, 0.158f) * turn(90, {1, 0, 0}));
        put(parts, "signs", picture(0.12f, 0.06f, {0.262f, 0.90f}, {0.488f, 0.99f}), wall * at(x, 1.62f, 0.1615f));
        put(parts, "steel", pipe({{x, 1.90f, 0.09f}, {x, 2.9f, 0.05f}, {x + 0.03f, 3.10f, 0.045f}}, 0.013f, 7), wall);
        put(parts, "steel", pipe({{x, 1.54f, 0.09f}, {x, 0.95f, 0.06f}, {x, 0.12f, 0.05f}}, 0.013f, 7), wall);
    }
    put(parts, "enamel grey", rounded_box({0.62f, 0.92f, 0.22f}, 0.012f, {1.0f, Grain::None, anywhere()}), wall * at(-2.95f, 1.60f, 0.115f));
    put(parts, "steel dark", box({0.012f, 0.86f, 0.008f}, 0.002f), wall * at(-2.95f, 1.60f, 0.2265f));
    put(parts, "signs", picture(0.17f, 0.17f, {0.002f, 0.752f}, {0.248f, 0.998f}), wall * at(-3.09f, 1.82f, 0.2265f));
    put(parts, "steel", pipe({{-2.95f, 2.04f, 0.10f}, {-2.95f, 2.8f, 0.06f}, {-2.93f, 3.08f, 0.05f}}, 0.022f, 8), wall);
    // The tiled house: a gas pipe over the door, a letter box, two plates.
    const mat4 tiles = on_wall(1, 0);   // x = z
    put(parts, "enamel grey", pipe({{-9.95f, 3.4f, 0.06f}, {-9.95f, 2.62f, 0.06f}, {-10.05f, 2.52f, 0.06f}, {-11.75f, 2.52f, 0.06f}, {-11.85f, 2.42f, 0.06f}, {-11.85f, 0.12f, 0.06f}}, 0.022f, 9, 4), tiles);
    put(parts, "enamel red", rounded_box({0.27f, 0.36f, 0.13f}, 0.014f, {0.8f, Grain::None, anywhere()}), tiles * at(-9.90f, 1.30f, 0.068f));
    put(parts, "soot", box({0.19f, 0.016f, 0.010f}, 0.002f), tiles * at(-9.90f, 1.41f, 0.132f));
    put(parts, "signs", picture(0.13f, 0.13f, {0.502f, 0.752f}, {0.748f, 0.998f}), tiles * at(-9.90f, 1.27f, 0.1335f));
    put(parts, "signs", picture(0.16f, 0.16f, {0.752f, 0.752f}, {0.998f, 0.998f}), tiles * at(-10.38f, 2.24f, 0.012f));
    // What the bar has today, in chalk.
    const SpareChance spare;
    const mat4 board = wall * at(0.335f, 1.66f, 0.018f) * turn(-1.2f, {0, 0, 1});
    put(parts, "menu", picture(0.40f, 0.64f), board * at(0, 0, 0.0095f));
    put(parts, "wood dark", box({0.41f, 0.65f, 0.018f}, 0.002f), board);
    for (float s : {-1.0f, 1.0f}) {
        put(parts, "wood light", box({0.032f, 0.71f, 0.030f}, 0.004f), board * at(s * 0.212f, 0, 0.004f));
        put(parts, "wood light", box({0.400f, 0.032f, 0.026f}, 0.004f), board * at(0, s * 0.334f, 0.004f));
    }
    file.object("pipes and meters", parts);
}

void posters()
{
    Parts parts;
    const mat4 left = on_wall(-1, 0), right = on_wall(1, 0);
    const auto poster = [&](const mat4& wall, float x, float y, int k, float lean) {
        const float u = static_cast<float>(k) * 0.25f;
        MeshData sheet_of_paper = sheet(6, 8, [&](float a, float b) {   // corners that come off
            const vec2 c = glm::abs(vec2(a, b) - 0.5f) * 2.0f;
            const float loose = std::pow(c.x * c.y, 6.0f) * 0.022f * (a > 0.5f == b > 0.5f ? 1.0f : 0.35f);
            return vec3((a - 0.5f) * 0.50f, (b - 0.5f) * 0.72f, loose + 0.002f * noise3({a * 4, b * 5, static_cast<float>(k)}, 71));
        }, [=](float a, float b) { return vec2(glm::mix(u + 0.002f, u + 0.248f, a), 1 - b); });
        put(parts, "posters", sheet_of_paper, wall * at(x, y, 0.010f + 0.0022f * static_cast<float>(parts.size() % 5)) * turn(lean, {0, 0, 1}));
    };
    poster(left, -2.32f, 1.72f, 0, 0.8f);
    poster(left, -1.78f, 1.70f, 2, -1.1f);
    poster(left, -1.23f, 1.74f, 1, 0.5f);
    poster(left, -0.68f, 1.69f, 3, 1.6f);
    poster(right, -0.25f, 1.80f, 3, -0.9f);
    poster(right, -0.80f, 1.83f, 1, 1.0f);
    poster(right, 0.32f, 1.78f, 2, 0.7f);
    poster(right, -10.27f, 1.72f, 0, -0.7f);
    poster(right, -12.10f, 1.66f, 1, 1.3f);
    const mat4 corner = on_wall(-1, 0, 0, 0.16f);
    for (int i = 0; i < 4; ++i) poster(corner, 12.45f + 0.56f * static_cast<float>(i), 1.70f + rng.in(-0.03f, 0.03f), (i * 3 + 2) % 4, rng.in(-1.5f, 1.5f));
    file.object("posters", parts);
}

// ---- Growing and fallen things -------------------------------------------------

void plants()
{
    // Broad leaves on arching stems, two sizes of pot.
    MeshData leaf = finish(sheet(4, 7, [](float u, float v) {
        const float x = (u - 0.5f) * 2, wide = std::sin(kPi * std::pow(0.02f + 0.96f * v, 0.72f)) * 0.052f;
        return vec3(x * wide, 0.05f * v - 0.16f * v * v + 0.020f * x * x, 0.27f * v);
    }, [](float u, float v) { return vec2(u, v) * 0.5f; }), 80);
    for (size_t i = 0; i < leaf.indices.size(); i += 3) {
        const auto& p = leaf.vertices;
        if (glm::cross(p[leaf.indices[i + 1]].position - p[leaf.indices[i]].position, p[leaf.indices[i + 2]].position - p[leaf.indices[i]].position).y < 0) std::swap(leaf.indices[i + 1], leaf.indices[i + 2]);
    }
    const auto plant = [&](const char* name, float pot, int stems, float high) {
        Parts parts;
        put(parts, "clay", turned({{0, 0, true}, {pot * 0.72f, 0, true}, {pot * 0.95f, pot * 1.5f, true}, {pot * 1.04f, pot * 1.5f, true}, {pot * 1.04f, pot * 1.75f, true}, {pot * 0.92f, pot * 1.75f, true}, {pot * 0.88f, pot * 1.55f, true}, {0, pot * 1.55f}}, 24, 1, 1, 0.5f));
        for (int i = 0; i < stems; ++i) {
            const float a = static_cast<float>(i) * 2.399f, tall = high * rng.in(0.45f, 1.0f), out = tall * rng.in(0.25f, 0.55f);
            const vec3 d(std::sin(a), 0, std::cos(a));
            const vec3 end = d * out + vec3(0, pot * 1.55f + tall, 0);
            put(parts, "stem", pipe({d * 0.02f + vec3(0, pot * 1.4f, 0), d * out * 0.35f + vec3(0, pot * 1.55f + tall * 0.6f, 0), end}, 0.0035f, 5, 4));
            for (int k = 0; k < 3; ++k) {
                const float t = 0.55f + 0.225f * static_cast<float>(k);
                const vec3 p = glm::mix(vec3(0, pot * 1.55f, 0), end, t) + vec3(0, 0.06f * std::sin(t * kPi), 0);
                put(parts, "leaf", leaf, glm::translate(mat4(1), p) * turn_y(glm::degrees(a) + (k == 0 ? -70.0f : k == 1 ? 60.0f : 0.0f) + rng.in(-15, 15)) * turn(rng.in(-25, 15), {1, 0, 0}) * glm::scale(mat4(1), vec3(rng.in(0.7f, 1.1f))), 80);
            }
        }
        return file.mesh(name, parts);
    };
    const int large = plant("tall plant", 0.17f, 15, 0.95f), small = plant("small plant", 0.11f, 11, 0.45f);
    file.node("plant", large, at(-2.0f, kFoot, -0.98f));
    file.node("plant", small, at(-1.98f, kFoot, -0.62f) * turn_y(60));
    file.node("plant", large, at(1.98f, kFoot, -9.32f) * turn_y(130));
    file.node("plant", small, at(1.96f, kFoot, -4.35f) * turn_y(200));
    file.node("plant", small, at(1.93f, kFoot, -4.75f) * turn_y(20) * glm::scale(mat4(1), vec3(1.25f)));

    // Yellow leaves, washed together where water stands.
    MeshData fan = sheet(6, 3, [](float u, float v) {
        const float a = (u - 0.5f) * 2.1f, notch = 1 - 0.16f * std::exp(-std::pow((u - 0.5f) * 14, 2.0f)), r = (0.006f + 0.034f * v) * (v > 0.9f ? notch : 1.0f);
        return vec3(std::sin(a) * r, 0.0035f * std::sin(u * 9) * v + 0.004f * v * v, -std::cos(a) * r);
    }, [](float u, float v) { return vec2(u, v) * 0.1f; });
    Parts parts;
    put(parts, "leaf yellow", fan, mat4(1), 80);
    put(parts, "leaf yellow", tube({vec3(0, 0.002f, 0.030f), vec3(0, 0.0025f, -0.005f)}, [](float) { return 0.0009f; }, 3, false));
    const int yellow = file.mesh("yellow leaf", parts);
    int placed = 0;
    for (int tries = 0; tries < 4000 && placed < 190; ++tries) {
        const float x = rng.in(-1.82f, 1.82f), z = 5.8f - 18.0f * std::pow(rng.unit(), 1.25f);
        const Wet w = wet_ground(x, z);
        const float shore = std::exp(-std::pow((w.height + 6.0f) / 2.5f, 2.0f));   // most at the water's edge
        if (rng.unit() > 0.06f + 0.85f * shore) continue;
        file.node("yellow leaf", yellow, at(x, 0.0015f, z) * turn_y(rng.in(0, 360)) * turn(rng.in(-3, 3), {1, 0, 0}) * glm::scale(mat4(1), vec3(rng.in(0.75f, 1.35f))));
        ++placed;
    }
}

}   // namespace

void things()
{
    umbrellas();
    const int bike = bicycle();
    file.node("bicycle", bike, at(-1.66f, 0, 2.55f) * turn_y(92) * turn(-9.5f, {1, 0, 0}));
    file.node("bicycle", bike, at(0.55f, 0, -20.15f) * turn_y(3) * turn(7.0f, {1, 0, 0}));   // dark against the lit window at the end
    cart(at(-0.95f, 0, -18.55f) * turn_y(9));
    const int cooler = air_conditioner();
    struct Spot {
        int side;
        float z, y, setback;
    };
    for (const Spot& s : {Spot{1, 0.35f, 5.55f, 0}, Spot{1, -0.9f, 2.95f, 0}, Spot{1, -2.7f, 5.75f, 0}, Spot{-1, 2.1f, 4.0f, 0}, Spot{-1, -3.4f, 5.35f, 0.12f}, Spot{-1, -9.2f, 6.1f, 0.02f}, Spot{1, -7.2f, 5.55f, 0.10f}, Spot{1, -12.6f, 4.2f, 0}, Spot{1, -12.6f, 5.1f, 0}, Spot{1, -12.6f, 6.0f, 0}, Spot{-1, -13.75f, 5.35f, 0.16f}, Spot{-1, -13.75f, 2.75f, 0.16f}}) {
        file.node("air conditioner", cooler, on_wall(s.side, s.z, s.y, s.setback));
    }
    vending_machine(on_wall(1, -2.15f, kFoot) * at(0, 0, 0.03f));
    crates_and_boxes();
    cat(at(1.76f, kFoot + 0.8395f, 2.88f) * turn_y(-64));   // on top of the crates, watching whoever comes
    stairs(on_wall(-1, 0, 0, 0.02f));
    pole();
    pipes();
    posters();
    plants();
}

}   // namespace alley
