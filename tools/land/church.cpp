// The middle of the hamlet: a church of plastered stone with its yard, and the square before it, where the track meets the road.
#include "home.h"
#include "plants.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace land {

namespace {

mat4 at(float x, float y, float z) { return glm::translate(mat4(1), {x, y, z}); }
mat4 turn_by(float degrees) { return glm::rotate(mat4(1), glm::radians(degrees), vec3(0, 1, 0)); }

// Up on the left, over a point, and down on the right (arch_bay in mesh_builder.h).
std::vector<vec2> pointed(float half, float foot, float spring)
{
    std::vector<vec2> arch;
    for (int i = 0; i <= 3; ++i) arch.push_back({-half, glm::mix(foot, spring, static_cast<float>(i) / 3)});
    for (int i = 1; i <= 6; ++i) { const float a = kPi - kPi / 3 * static_cast<float>(i) / 6; arch.push_back({half + 2 * half * std::cos(a), spring + 2 * half * std::sin(a)}); }
    for (size_t i = arch.size() - 1; i-- > 0;) arch.push_back({-arch[i].x, arch[i].y});
    return arch;
}

// Such an opening in a piece of wall `wide` x `high`, its front at z = 0. arch_bay cuts off the two upper corners, so there is a stone in each, a hair further back.
void opening(Kit& kit, float half, float foot, float spring, float wide, float high, float thick, float bevel, float back = 0)
{
    const float w = wide / 2 + 0.03f, top = high + 0.03f, front = back - 0.003f;
    kit.add("sandstone", moved(finish(arch_bay(pointed(half, foot, spring), spring, w, top, 1, thick, bevel, 1.5f), 40), at(0, 0, back - thick / 2)));
    for (const float s : {-1.0f, 1.0f}) kit.add("sandstone", bar({std::min(s * (half + bevel), s * w), spring, back - thick}, {std::max(s * (half + bevel), s * w), top, front}, 0, false));
    kit.add("sandstone", bar({-w, spring + 1.733f * half + bevel, back - thick}, {w, top, front}, 0, false));
}

// ---- Parts --------------------------------------------------------------------------------------------------------------

constexpr vec2 kLight(1.5f, 4.4f), kPortal(2.3f, 3.75f), kBells(1.5f, 2.7f);        // holes

// Two lancets below a fork of stone, glazed with small panes in lead, of which no two lie quite in one plane.
int church_window()
{
    return once("church window", [](Kit& kit) {
        constexpr float kHalf = 0.58f, kSpring = 3.0f;
        opening(kit, kHalf, 0.14f, kSpring, kLight.x, kLight.y, 0.34f, 0.035f, 0.025f);
        kit.add("sandstone", bar({-kLight.x / 2, -0.10f, -0.32f}, {kLight.x / 2, 0.15f, 0.09f}, 0.02f, false));
        kit.add("sandstone", bar({-0.045f, 0.12f, -0.25f}, {0.045f, kSpring + 0.02f, -0.12f}, 0.012f, false));
        for (const float s : {-1.0f, 1.0f}) {
            const std::vector<vec3> fork = curve({{0, kSpring - 0.03f, -0.185f}, {s * 0.05f, kSpring + 0.26f, -0.185f}, {s * 0.17f, kSpring + 0.50f, -0.185f}, {s * 0.35f, kSpring + 0.72f, -0.185f}}, 2);
            for (size_t i = 0; i + 1 < fork.size(); ++i) kit.add("sandstone", beam(fork[i], fork[i + 1] + 0.1f * (fork[i + 1] - fork[i]), 0.10f, 0.085f));
        }
        Rng rng(8850);
        MeshData glass, lead;
        constexpr int kAcross = 8, kUp = 22;
        const auto corner = [](int i, int j) { return vec2(glm::mix(-0.60f, 0.60f, static_cast<float>(i) / kAcross), glm::mix(0.12f, 4.10f, static_cast<float>(j) / kUp)); };
        for (int j = 0; j < kUp; ++j) {
            for (int i = 0; i < kAcross; ++i) {
                const vec2 a = corner(i, j), b = corner(i + 1, j + 1);
                const vec3 p[4] = {{a.x, a.y, -0.21f}, {b.x, a.y, -0.21f}, {b.x, b.y, -0.21f}, {a.x, b.y, -0.21f}};
                const vec2 t[4] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}};
                MeshData one;
                face(one, p, t);
                for (Vertex& v : one.vertices) v.normal = glm::normalize(vec3(rng.in(-0.022f, 0.022f), rng.in(-0.022f, 0.022f), 1));
                for (size_t k = 0; k < 4; ++k) one.vertices[k].normal = one.vertices[0].normal;
                append(glass, one);
            }
        }
        for (int i = 1; i < kAcross; ++i) append(lead, bar({corner(i, 0).x - 0.005f, 0.12f, -0.213f}, {corner(i, 0).x + 0.005f, 4.1f, -0.202f}, 0, false));
        for (int j = 1; j < kUp; ++j) append(lead, bar({-0.60f, corner(0, j).y - 0.005f, -0.213f}, {0.60f, corner(0, j).y + 0.005f, -0.202f}, 0, false));
        kit.add("church glass", glass), kit.add("iron", lead);
    });
}

// Two steps, a doorway whose stones stand back twice, and two wings of oak with long straps.
int church_door()
{
    return once("church door", [](Kit& kit) {
        constexpr float kSpring = 2.0f;
        opening(kit, 0.86f, 0, kSpring, kPortal.x, kPortal.y, 0.30f, 0.05f, 0.04f);
        kit.add("sandstone", moved(finish(arch_bay(pointed(0.72f, 0, kSpring), kSpring, kPortal.x / 2, kPortal.y - 0.1f, 1, 0.24f, 0.05f, 1.5f), 40), at(0, 0, -0.36f)));
        for (const float s : {-1.0f, 1.0f}) {
            for (int i = 0; i < 5; ++i) { const float a = 0.005f + 0.155f * static_cast<float>(i); kit.add("oak", bar({std::min(s * a, s * (a + 0.150f)), 0.02f, -0.50f}, {std::max(s * a, s * (a + 0.150f)), 3.4f, -0.455f + 0.002f * static_cast<float>(i % 2)})); }
            for (const float y : {0.35f, 1.15f, 1.95f}) {
                kit.add("iron", bar({std::min(s * 0.10f, s * 0.74f), y, -0.455f}, {std::max(s * 0.10f, s * 0.74f), y + 0.05f, -0.445f}, 0, false));
                kit.add("iron", bar({std::min(s * 0.09f, s * 0.17f), y - 0.035f, -0.455f}, {std::max(s * 0.09f, s * 0.17f), y + 0.085f, -0.446f}, 0, false));
            }
        }
        kit.add("iron", bar({-0.85f, 0, -0.56f}, {0.85f, 3.45f, -0.52f}, 0, false));         // no daylight between its boards
        kit.add("iron", pipe({{0.10f, 1.02f, -0.45f}, {0.10f, 1.02f, -0.41f}, {0.14f, 0.96f, -0.40f}, {0.10f, 0.90f, -0.40f}, {0.06f, 0.96f, -0.40f}, {0.10f, 1.02f, -0.405f}}, 0.008f, 5));
        kit.add("sandstone", bar({-1.35f, -0.17f, -0.55f}, {1.35f, 0, 0.55f}, 0.014f, false)), kit.add("sandstone", bar({-1.65f, -0.9f, -0.2f}, {1.65f, -0.17f, 0.90f}, 0.014f, false));
    });
}

// Slats before the bells: sound gets out, and no rain in.
int bell_window()
{
    return once("bell window", [](Kit& kit) {
        constexpr float kSpring = 1.55f;
        opening(kit, 0.55f, 0.10f, kSpring, kBells.x, kBells.y, 0.30f, 0.03f, 0.025f);
        kit.add("sandstone", bar({-kBells.x / 2, -0.08f, -0.28f}, {kBells.x / 2, 0.11f, 0.08f}, 0.018f, false));
        for (float y = 0.20f; y < 2.45f; y += 0.19f) kit.add("wood grey", moved(bar({-0.56f, -0.11f, -0.009f}, {0.56f, 0.11f, 0.009f}), at(0, y, -0.20f) * glm::rotate(mat4(1), 0.75f, vec3(1, 0, 0))));
        kit.add("iron", bar({-0.62f, 0, -0.45f}, {0.62f, 2.55f, -0.40f}, 0, false));
    });
}

int buttress()                              // its back at z = 0, 0.6 m wide
{
    return once("buttress", [](Kit& kit) {
        Rng rng(8855);
        kit.add("sandstone", bar({-0.36f, -1.4f, -0.1f}, {0.36f, 0.55f, 1.02f}, 0.014f, false));
        for (float y = 0.55f; y < 5.49f;) {                 // course by course, no two quite the same
            const float end = y < 2.7f ? 2.75f : 5.5f, high = end - y < 0.55f ? end - y : rng.in(0.32f, 0.44f), out = rng.in(-0.008f, 0.008f), wide = (y < 2.7f ? 0.30f : 0.28f) + out;
            kit.add("sandstone", bar({-wide, y, -0.1f}, {wide, y + high - 0.004f, (y < 2.7f ? 0.92f : 0.55f) + out}, 0.010f, false));
            y += high;
        }
        for (const vec3 cap : {vec3(0.92f, 2.75f, 0.36f), vec3(0.55f, 5.5f, 0.34f)}) {        // slabs that lean against the wall
            const vec3 low(0, cap.y - 0.02f, cap.x + 0.07f), high(0, cap.y + 0.52f, cap.x - 0.42f);
            kit.add("sandstone", beam(low, high, 2 * cap.z, 0.10f, 0.012f));
            const vec3 x(cap.z - 0.06f, 0, 0);
            for (const float s : {-1.0f, 1.0f}) {
                MeshData side;
                const vec3 a = low + s * x - vec3(0, 0.05f, 0.05f), b = vec3(s * x.x, low.y - 0.05f, high.z - 0.02f), c = high + s * x - vec3(0, 0.06f, 0);
                if (s > 0) triangle(side, a, b, c, {0, 0}, {0.3f, 0}, {0.3f, -0.4f}); else triangle(side, b, a, c, {0, 0}, {0.3f, 0}, {0, -0.4f});
                flat_normals(side);
                kit.add("sandstone", side);
            }
        }
    });
}

int clock_face()
{
    return once("clock", [](Kit& kit) {
        const mat4 upright = glm::rotate(mat4(1), kPi / 2, vec3(1, 0, 0));
        kit.add("enamel", finish(::turned({{0.92f, 0, true}, {0.92f, 0.05f, true}, {0, 0.05f, true}}, 36, 1, 1, 1), 40), upright);
        kit.add("iron", finish(::turned({{0.98f, 0, true}, {0.98f, 0.075f, true}, {0.91f, 0.075f, true}, {0.91f, 0.04f, true}}, 36, 1, 1, 1), 40), upright);
        for (int i = 0; i < 12; ++i) kit.add("iron", bar({-0.022f, 0.66f, 0.052f}, {0.022f, i % 3 ? 0.80f : 0.86f, 0.056f}, 0, false), glm::rotate(mat4(1), kPi / 6 * static_cast<float>(i), vec3(0, 0, 1)));
        // Ten past four, about when the light is as it is.
        kit.add("brass", bar({-0.030f, -0.10f, 0.070f}, {0.030f, 0.48f, 0.078f}, 0, false), glm::rotate(mat4(1), -kPi / 6 * 4.17f, vec3(0, 0, 1)));
        kit.add("brass", bar({-0.020f, -0.14f, 0.084f}, {0.020f, 0.74f, 0.091f}, 0, false), glm::rotate(mat4(1), -kPi / 3, vec3(0, 0, 1)));
        kit.add("brass", finish(::turned({{0.05f, 0, true}, {0.05f, 0.105f, true}, {0, 0.11f}}, 12, 1, 1, 1), 40), upright);
    });
}

int weathercock()
{
    return once("weathercock", [](Kit& kit) {
        kit.add("iron", pipe({{0, -0.6f, 0}, {0, 1.9f, 0}}, 0.022f, 6));
        kit.add("brass", finish(::turned({{0, 0.10f}, {0.13f, 0.16f}, {0.18f, 0.28f}, {0.13f, 0.40f}, {0, 0.46f}}, 16, 2, 1, 1)));
        for (const float s : {-1.0f, 1.0f}) kit.add("brass", pipe({{0, 0.95f, 0}, {s * 0.42f, 0.95f, 0}}, 0.012f, 5)), kit.add("brass", pipe({{0, 0.95f, 0}, {0, 0.95f, s * 0.42f}}, 0.012f, 5));
        constexpr vec2 line[] = {{0.42f, 1.62f}, {0.33f, 1.72f}, {0.26f, 1.86f}, {0.18f, 1.80f}, {0.12f, 1.62f}, {0.0f, 1.55f}, {-0.16f, 1.62f}, {-0.30f, 1.88f}, {-0.46f, 1.92f}, {-0.54f, 1.74f}, {-0.44f, 1.52f}, {-0.24f, 1.34f}, {-0.02f, 1.26f}, {0.16f, 1.34f}, {0.28f, 1.52f}};
        MeshData cock;
        const vec2 middle(-0.02f, 1.48f);
        for (size_t i = 0; i < std::size(line); ++i) {
            const vec2 a = line[i], b = line[(i + 1) % std::size(line)];
            for (const float s : {-1.0f, 1.0f}) triangle(cock, {middle, 0.006f * s}, {s > 0 ? b : a, 0.006f * s}, {s > 0 ? a : b, 0.006f * s}, {}, {}, {});
        }
        flat_normals(cock);
        kit.add("brass", cock);
    });
}

int gravestone(int which)                   // its back at z = 0, a bed of 1.7 m before it
{
    return once(std::format("gravestone {}", which % 4), [&](Kit& kit) {
        Rng rng(8860 + static_cast<uint64_t>(which % 4));
        const char* stone = which % 4 == 1 ? "granite" : "sandstone";
        kit.add(stone, bar({-0.42f, -0.3f, 0}, {0.42f, 0.16f, 0.30f}, 0.012f, false));
        if (which % 4 == 0) kit.add(stone, finish(arch_bay({{-0.001f, 0.1f}, {0, 0.11f}, {0.001f, 0.1f}}, 0.1f, 0.33f, 1.02f, 1, 0.15f, 0.0f, 1.5f), 30), at(0, 0, 0.14f)), kit.add(stone, bar({-0.33f, 0.15f, 0.07f}, {0.33f, 1.0f, 0.21f}, 0.03f, false));
        if (which % 4 == 1) kit.add(stone, bar({-0.36f, 0.15f, 0.06f}, {0.36f, 0.88f, 0.22f}, 0.008f, false));
        if (which % 4 == 2) kit.add(stone, bar({-0.075f, 0.15f, 0.08f}, {0.075f, 1.32f, 0.21f}, 0.012f, false)), kit.add(stone, bar({-0.34f, 0.86f, 0.085f}, {0.34f, 1.01f, 0.205f}, 0.012f, false));
        if (which % 4 == 3) kit.add("iron", pipe({{0, 0.1f, 0.15f}, {0, 1.35f, 0.15f}}, 0.020f, 6)), kit.add("iron", pipe({{-0.36f, 0.98f, 0.15f}, {0.36f, 0.98f, 0.15f}}, 0.018f, 6)), kit.add("iron", pipe(curve({{-0.2f, 0.98f, 0.15f}, {0, 1.18f, 0.15f}, {0.2f, 0.98f, 0.15f}, {0, 0.78f, 0.15f}, {-0.2f, 0.98f, 0.15f}}, 4), 0.010f, 5));
        for (const float s : {-1.0f, 1.0f}) kit.add(stone, bar({s * 0.42f - 0.05f, -0.2f, 0.3f}, {s * 0.42f + 0.05f, 0.09f, 1.9f}, 0.01f, false));
        kit.add(stone, bar({-0.47f, -0.2f, 1.85f}, {0.47f, 0.09f, 1.95f}, 0.01f, false));
        kit.add("pot soil", bar({-0.38f, -0.2f, 0.3f}, {0.38f, 0.055f, 1.86f}, 0, false));
        MeshData low;                       // what covers it, and something that flowers
        for (int i = 0; i < 5; ++i) { const float size = rng.in(0.65f, 1.0f); append(low, moved(clump(rng.unit() < 0.7f ? Clump::Clover : Clump::Turf, rng.next() % 5), at(rng.in(-0.25f, 0.25f), 0.05f, 0.5f + 0.27f * static_cast<float>(i)) * turn_by(rng.in(0, 360)) * glm::scale(mat4(1), vec3(size)))); }
        kit.add("meadow", low);
    });
}

int iron_gate()                             // of two wings between two pillars, 1.9 m from one to the other
{
    return once("iron gate", [](Kit& kit) {
        for (const float s : {-1.0f, 1.0f}) {
            kit.add("sandstone", bar({s * 1.18f - 0.23f, -0.6f, -0.23f}, {s * 1.18f + 0.23f, 1.62f, 0.23f}, 0.016f, false)), kit.add("sandstone", bar({s * 1.18f - 0.29f, 1.62f, -0.29f}, {s * 1.18f + 0.29f, 1.75f, 0.29f}, 0.02f, false));
            kit.add("sandstone", finish(::turned({{0.13f, 1.74f, true}, {0.08f, 1.79f}, {0.14f, 1.85f}, {0.17f, 1.95f}, {0.14f, 2.05f}, {0.08f, 2.105f}, {0, 2.12f}}, 28, 4, 1, 1)), at(s * 1.18f, 0, 0));
            const mat4 hung = at(s * 0.94f, 0, 0) * turn_by(s > 0 ? 82.0f : -74.0f) * at(-s * 0.94f, 0, 0);      // both stand open, to the inside
            MeshData wing;
            for (const float y : {0.12f, 0.95f, 1.12f}) append(wing, bar({std::min(s * 0.03f, s * 0.94f), y, -0.012f}, {std::max(s * 0.03f, s * 0.94f), y + 0.035f, 0.012f}, 0, false));
            for (int i = 0; i < 8; ++i) { const float x = s * (0.05f + 0.122f * static_cast<float>(i)); append(wing, bar({x - 0.009f, 0.10f, -0.009f}, {x + 0.009f, 1.32f + 0.10f * std::sin(0.4f * static_cast<float>(i)), 0.009f}, 0, false)); }
            kit.add("iron", wing, hung);
        }
    });
}

// ---- The square ----------------------------------------------------------------------------------------------------------

int round_bench()                           // around a trunk of up to 1.1 m
{
    return once("round bench", [](Kit& kit) {
        for (int i = 0; i < 8; ++i) {
            const mat4 side = turn_by(45.0f * static_cast<float>(i));
            const float w = std::tan(kPi / 8);
            for (int k = 0; k < 4; ++k) { const float r = 0.86f + 0.115f * static_cast<float>(k); kit.add("wood brown", bar({-w * r, 0.42f, r - 0.052f}, {w * r, 0.455f, r + 0.052f}), side); }
            kit.add("wood brown", bar({-0.04f, -0.1f, 0.82f}, {0.04f, 0.42f, 1.24f}, 0.006f), side * turn_by(22.5f));
            kit.add("wood brown", moved(bar({-w * 0.80f, -0.05f, -0.014f}, {w * 0.80f, 0.05f, 0.014f}), at(0, 0.78f, 0.77f) * glm::rotate(mat4(1), -0.12f, vec3(1, 0, 0))), side);
            kit.add("wood brown", beam({0, 0.42f, 0.90f}, {0, 0.86f, 0.80f}, 0.07f, 0.04f), side * turn_by(22.5f));
        }
    });
}

int trough()                                // 2.6 m along X, its post at z = 0; water runs since anybody can remember
{
    return once("trough", [](Kit& kit) {
        constexpr float kX = 1.3f, kZ = 0.42f, kHigh = 0.58f;
        const auto wall_of = [&](vec3 low, vec3 high) { kit.add("sandstone", bar(low, high, 0.03f, false)); };
        const mat4 moved_out = at(0, 0, 0.62f);
        Kit basin;
        basin.add("sandstone", bar({-kX, -0.3f, -kZ}, {kX, kHigh, -kZ + 0.13f}, 0.03f, false)), basin.add("sandstone", bar({-kX, -0.3f, kZ - 0.13f}, {kX, kHigh, kZ}, 0.03f, false));
        basin.add("sandstone", bar({-kX, -0.3f, -kZ + 0.1f}, {-kX + 0.14f, kHigh, kZ - 0.1f}, 0.03f, false)), basin.add("sandstone", bar({kX - 0.14f, -0.3f, -kZ + 0.1f}, {kX, kHigh, kZ - 0.1f}, 0.03f, false));
        basin.add("water", bar({-kX + 0.1f, 0.1f, -kZ + 0.1f}, {kX - 0.1f, kHigh - 0.09f, kZ - 0.1f}, 0, false));
        for (const Part& p : basin.parts) kit.add(p.material.c_str(), p.mesh, moved_out);
        wall_of({-0.17f, -0.5f, -0.17f}, {0.17f, 1.45f, 0.17f}), wall_of({-0.23f, 1.45f, -0.23f}, {0.23f, 1.56f, 0.23f});
        kit.add("iron", pipe({{0, 1.02f, 0.10f}, {0, 1.02f, 0.44f}, {0, 0.99f, 0.50f}}, 0.022f, 8));
        MeshData jet = tube(curve({{0, 0.985f, 0.505f}, {0, 0.90f, 0.545f}, {0, 0.72f, 0.590f}, {0, 0.47f, 0.625f}}, 5), [](float t) { return 0.012f * (1.0f - 0.35f * t) * (1 + 0.12f * std::sin(23 * t)); }, 8, false);
        kit.add("running water", finish(jet));
        kit.add("sandstone", bar({-0.5f, -0.4f, 1.05f}, {0.5f, 0.03f, 1.7f}, 0.02f, false));
    });
}

int notice_board()
{
    return once("notice board", [](Kit& kit) {
        for (const float x : {-0.68f, 0.68f}) kit.add("wood brown", bar({x - 0.05f, -0.5f, -0.05f}, {x + 0.05f, 2.05f, 0.05f}, 0.006f));
        kit.add("wood brown", bar({-0.63f, 0.95f, -0.03f}, {0.63f, 1.90f, 0.01f}));
        for (const float s : {-1.0f, 1.0f}) kit.add("wood brown", beam({-0.85f, 2.18f, 0}, {0.85f, 2.18f, 0}, 0.30f, 0.022f), at(0, 0, 0) * glm::translate(mat4(1), {0, 2.18f, 0}) * glm::rotate(mat4(1), s * 0.45f, vec3(1, 0, 0)) * glm::translate(mat4(1), {0, -2.18f, s * 0.14f}));
        Rng rng(8870);
        // Sheets of paper: grey lines on them, but nothing to read.
        for (const vec3 sheet_at : {vec3(-0.40f, 1.45f, 0.21f), vec3(-0.02f, 1.52f, 0.15f), vec3(0.33f, 1.38f, 0.21f), vec3(0.02f, 1.14f, 0.12f)}) {
            const float w = sheet_at.z * 0.7f, h = sheet_at.z;
            const mat4 hung = at(sheet_at.x, sheet_at.y, 0.013f) * glm::rotate(mat4(1), rng.in(-0.04f, 0.04f), vec3(0, 0, 1));
            kit.add("enamel", bar({-w, -h, 0}, {w, h, 0.002f}, 0, false), hung);
            for (float y = h * 0.72f; y > -h * 0.8f; y -= 0.028f) if (rng.unit() < 0.85f) kit.add("zinc", bar({-w * 0.8f, y, 0.002f}, {w * rng.in(0.1f, 0.8f), y + 0.007f, 0.003f}, 0, false), hung);
        }
    });
}

int bus_shelter()                           // 3.4 x 1.6 m, open towards +Z
{
    return once("bus shelter", [](Kit& kit) {
        constexpr float kX = 1.7f, kZ = 0.8f;
        for (const float x : {-kX, kX}) for (const float z : {-kZ, kZ}) kit.add("wood brown", bar({x - 0.06f, -0.4f, z - 0.06f}, {x + 0.06f, z > 0 ? 2.45f : 2.20f, z + 0.06f}, 0.006f));
        for (int i = 0; i < 12; ++i) {
            const float y = 0.12f + 0.165f * static_cast<float>(i);
            kit.add("wood brown", bar({-kX, y, -kZ - 0.012f}, {kX, y + 0.158f, -kZ + 0.012f}));
            if (y < 1.1f || y > 1.9f) for (const float x : {-kX, kX}) kit.add("wood brown", bar({x - 0.012f, y, -kZ}, {x + 0.012f, y + 0.158f, kZ}));
        }
        const vec3 low(0, 2.27f, -kZ - 0.3f), high(0, 2.60f, kZ + 0.35f);
        for (const float x : {-kX, 0.0f, kX}) kit.add("wood brown", beam(low + vec3(x, -0.07f, 0), high + vec3(x, -0.07f, 0), 0.07f, 0.12f));
        MeshData roof;
        const int rows = 10;
        for (int r = 0; r < rows; ++r) {
            const vec3 a = glm::mix(low, high, static_cast<float>(r) / rows), b = glm::mix(low, high, static_cast<float>(r + 1) / rows), x(kX + 0.25f, 0, 0), up(0, 0.022f, 0);
            const float v = 0.3f - static_cast<float>(r) / 16;
            const vec3 top[4] = {a + x + 2.0f * up, a - x + 2.0f * up, b - x + up, b + x + up}, rise[4] = {a + x, a - x, a - x + 2.0f * up, a + x + 2.0f * up}, below[4] = {a - x, a + x, b + x, b - x};
            const vec2 t[4] = {{0, v}, {1.4f, v}, {1.4f, v - 1.0f / 16}, {0, v - 1.0f / 16}};
            face(roof, top, t), face(roof, rise, t), face(roof, below, t);
        }
        kit.add("roof brown", roof);
        for (const float x : {-kX - 0.26f, kX + 0.26f}) kit.add("wood brown", beam(low + vec3(x, 0, 0), high + vec3(x, 0, 0), 0.025f, 0.13f));
        for (int i = 0; i < 3; ++i) kit.add("wood brown", bar({-kX + 0.05f, 0.44f, -kZ + 0.10f + 0.13f * static_cast<float>(i)}, {kX - 0.05f, 0.475f, -kZ + 0.22f + 0.13f * static_cast<float>(i)}));
        for (const float x : {-1.2f, 0.0f, 1.2f}) kit.add("wood brown", bar({x - 0.04f, 0, -kZ}, {x + 0.04f, 0.44f, -kZ + 0.44f}));
        kit.add("concrete", bar({-kX - 0.2f, -0.4f, -kZ - 0.2f}, {kX + 0.2f, 0.06f, kZ + 0.25f}, 0.01f, false));
    });
}

int stop_sign()
{
    return once("stop sign", [](Kit& kit) {
        const mat4 upright = at(0, 2.45f, 0.03f) * glm::rotate(mat4(1), kPi / 2, vec3(1, 0, 0));
        kit.add("zinc", pipe({{0, -0.4f, 0}, {0, 2.72f, 0}}, 0.030f, 8));
        kit.add("enamel yellow", finish(::turned({{0.225f, 0, true}, {0.225f, 0.012f, true}, {0, 0.012f, true}}, 28, 1, 1, 1), 40), upright);
        kit.add("enamel green", finish(::turned({{0, 0, true}, {0.225f, 0, true}}, 28, 1, 1, 1), 40), upright), kit.add("enamel green", finish(::turned({{0.225f, 0.013f, true}, {0.185f, 0.0135f, true}}, 28, 1, 1, 1), 40), upright);
        kit.add("zinc", bar({-0.17f, 1.35f, 0.03f}, {0.17f, 1.80f, 0.05f}, 0.004f, false)), kit.add("enamel", bar({-0.145f, 1.375f, 0.05f}, {0.145f, 1.775f, 0.053f}, 0, false));
        for (int i = 0; i < 11; ++i) kit.add("zinc", bar({-0.12f, 1.41f + 0.03f * static_cast<float>(i), 0.053f}, {0.02f + 0.012f * static_cast<float>(i * 5 % 9), 1.417f + 0.03f * static_cast<float>(i), 0.054f}, 0, false));
    });
}

// ---- The building ------------------------------------------------------------------------------------------------------------

// Blocks at a corner, long and short in turn, a finger proud of the plaster. `x`, `z`: the corner; the walls go away from it to -sign.
void quoins(Kit& kit, Rng& rng, vec2 corner, vec2 sign, float low, float high)
{
    for (float y = low; y < high - 0.1f;) {
        const float tall = std::min(rng.in(0.33f, 0.42f), high - y);
        const bool along = static_cast<int>(std::lround((y - low) / 0.375f)) % 2 == 0;
        const vec2 size = along ? vec2(0.56f, 0.32f) : vec2(0.32f, 0.56f), out = corner + 0.018f * sign, in = corner - size * sign;
        kit.add("sandstone", bar({std::min(out.x, in.x), y + 0.003f, std::min(out.y, in.y)}, {std::max(out.x, in.x), y + tall - 0.003f, std::max(out.y, in.y)}, 0, false));
        y += tall;
    }
}

}   // namespace

// book-begin: church
// Its plan, seen from its middle: X along the nave to the choir in the east, Z to the south.
constexpr float kNaveX = 9, kNaveZ = 4.8f, kNaveHigh = 7.5f, kNaveSteep = 1.35f, kChoirX = 14.5f, kChoirZ = 3.4f, kChoirHigh = 6.0f, kChoirSteep = 1.30f, kTowerX = -11.7f, kTowerHalf = 2.7f, kTowerHigh = 19;

void build_church(const Spot& s)
{
    Rng rng(8840);
    Kit kit;
    const auto flat = [](float high) { return [high](float) { return high + 0.02f; }; };
    const auto gable = [](float half, float eaves, float steep) { return [=](float x) { return eaves + steep * (half - std::abs(x)) + 0.02f; }; };
    // A wall that looks where `turn` says, its middle at (x, z); what is in its holes.
    struct In { int mesh; const char* name; Hole hole; };
    const auto side = [&](vec2 middle, float turn, float half, const std::function<float(float)>& top, const std::vector<In>& in) {
        std::vector<Hole> holes;
        for (const In& i : in) {
            holes.push_back(i.hole);
            const vec3 off = turned(turn) * vec3(i.hole.x, i.hole.y, 0);
            stand(i.name, i.mesh, s.place(vec3(middle.x, 0, middle.y) + off, turn));
        }
        const mat4 by = at(middle.x, 0, middle.y) * turn_by(turn);
        kit.add("wall white", wall(half, -0.04f, top, holes, 1.8f, {rng.unit(), rng.unit()}), by);
        // The foot of the wall is open where there is a door.
        float from = -half;
        for (const In& i : in) {
            if (i.hole.y > 0) continue;
            const float to = i.hole.x - i.hole.w / 2;
            plinth(kit, rng, (to - from) / 2, -1.4f, 0.55f, by * at((from + to) / 2, 0, 0));
            from = i.hole.x + i.hole.w / 2;
        }
        plinth(kit, rng, (half - from) / 2, -1.4f, 0.55f, by * at((from + half) / 2, 0, 0));
    };
    const auto light = [&](float x, float y) { return In{church_window(), "church window", {x, y, kLight.x, kLight.y}}; };
    // The nave, with its door on the side of the sun, and the choir.
    side({0, kNaveZ}, 0, kNaveX, flat(kNaveHigh), {{church_door(), "church door", {-6.6f, 0, kPortal.x, kPortal.y}}, light(-2.2f, 1.9f), light(2.2f, 1.9f), light(6.6f, 1.9f)});
    side({0, -kNaveZ}, 180, kNaveX, flat(kNaveHigh), {light(-6.6f, 1.9f), light(-2.2f, 1.9f), light(2.2f, 1.9f), light(6.6f, 1.9f)});
    side({kNaveX, 0}, 90, kNaveZ, gable(kNaveZ, kNaveHigh, kNaveSteep), {}), side({-kNaveX, 0}, -90, kNaveZ, gable(kNaveZ, kNaveHigh, kNaveSteep), {});
    const float choir = (kNaveX + kChoirX) / 2, choir_half = (kChoirX - kNaveX) / 2;
    side({choir, kChoirZ}, 0, choir_half, flat(kChoirHigh), {light(0.2f, 1.3f)}), side({choir, -kChoirZ}, 180, choir_half, flat(kChoirHigh), {light(-0.2f, 1.3f)});
    side({kChoirX, 0}, 90, kChoirZ, gable(kChoirZ, kChoirHigh, kChoirSteep), {light(0, 1.5f)});
    // The tower.
    for (int k = 0; k < 4; ++k) {
        const float turn = 90.0f * static_cast<float>(k), a = glm::radians(turn);
        std::vector<In> in = {{bell_window(), "bell window", {0, 14.9f, kBells.x, kBells.y}}};
        side(vec2(kTowerX, 0) + kTowerHalf * vec2(std::sin(a), std::cos(a)), turn, kTowerHalf, flat(kTowerHigh), in);
        const mat4 by = at(kTowerX, 0, 0) * turn_by(turn) * at(0, 0, kTowerHalf);
        const vec3 on = turned(turn) * vec3(0, 12.35f, kTowerHalf + 0.01f);
        if (k != 1) stand("clock", clock_face(), s.place(vec3(kTowerX, 0, 0) + on, turn));
        for (const vec2 band : {vec2(6.7f, 0.16f), vec2(10.7f, 0.16f), vec2(14.2f, 0.18f), vec2(kTowerHigh - 0.35f, 0.35f)}) kit.add("sandstone", bar({-kTowerHalf - 0.07f, band.x, -0.12f}, {kTowerHalf + 0.07f, band.x + band.y, 0.07f}, 0, false), by);
        if (k != 1) for (const float y : {4.2f, 8.6f}) {               // slits, dark behind
            kit.add("sandstone", bar({-0.30f, y - 0.14f, -0.05f}, {0.30f, y + 1.24f, 0.018f}, 0, false), by), kit.add("iron", bar({-0.13f, y, 0.0f}, {0.13f, y + 1.1f, 0.0205f}, 0, false), by);
        }
    }
    for (const float x : {-1.0f, 1.0f}) for (const float z : {-1.0f, 1.0f}) quoins(kit, rng, {kTowerX + x * kTowerHalf, z * kTowerHalf}, {x, z}, 0.55f, kTowerHigh - 0.35f);
    for (const float z : {-1.0f, 1.0f}) quoins(kit, rng, {kNaveX, z * kNaveZ}, {1, z}, 0.55f, kNaveHigh), quoins(kit, rng, {kChoirX, z * kChoirZ}, {1, z}, 0.55f, kChoirHigh);
    for (const float z : {-1.0f, 1.0f}) {
        for (const float x : {-4.4f, 0.0f, 4.4f}) stand("buttress", buttress(), s.place({x, 0, z * kNaveZ}, z > 0 ? 0.0f : 180.0f));
    }
    // Roofs of slate, and the spire: four sides that begin flat, so that the rain is thrown clear of the walls.
    constexpr float kSlate = 0;                 // slates are so thin that their rows are painted: with teeth like those of tiles the sun drew a moire on this roof
    const RoofShape nave = {2 * kNaveX, 2 * kNaveZ, kNaveHigh, kNaveSteep, 0.50f, 0.18f, kSlate}, over_choir = {2 * choir_half, 2 * kChoirZ, kChoirHigh, kChoirSteep, 0.50f, 0.18f, kSlate};
    kit.add("roof slate", tiles(nave, 8841));
    under_roof(kit, nave, "wood brown");
    Kit small;
    small.add("roof slate", tiles(over_choir, 8842));
    under_roof(small, over_choir, "wood brown");
    for (const Part& p : small.parts) kit.add(p.material.c_str(), p.mesh, at(choir, 0, 0));
    along_the_roof(s, nave, "roof slate", 8841, {{-8.5f, 1}, {8.5f, 1}, {-8.5f, -1}});
    along_the_roof({s.world({choir, 0, 0}), s.turn}, over_choir, "roof slate", 8842, {{2.3f, 1}});
    MeshData spire;
    constexpr float kTip = 34;
    const auto half_at = [](float y) { const float up = (y - kTowerHigh) / (kTip - kTowerHigh); return 2.18f * (1 - up) + 0.04f + 0.86f * std::exp(-9.5f * up); };
    int row = 0;
    for (float y = kTowerHigh - 0.05f; y < kTip; ++row) {
        const float next = std::min(y + 0.21f, kTip), a = half_at(y) + kSlate, b = half_at(next);
        for (int k = 0; k < 4; ++k) {
            const auto on = [&](float x, float h, float out) { return vec3(kTowerX, h, 0) + turned(90.0f * static_cast<float>(k)) * vec3(x, 0, out); };
            const float v = 1 - static_cast<float>(row) / 16, u = 0.31f * static_cast<float>(k);
            const vec3 p[4] = {on(-a, y, a), on(a, y, a), on(b, next, b), on(-b, next, b)}, q[4] = {on(-a, y + 0.004f, a - 0.05f), on(a, y + 0.004f, a - 0.05f), p[1], p[0]};
            const vec2 t[4] = {{u - a / 2.7f, v}, {u + a / 2.7f, v}, {u + b / 2.7f, v - 1.0f / 16}, {u - b / 2.7f, v - 1.0f / 16}};
            face(spire, p, t), face(spire, q, t);
        }
        y = next;
    }
    kit.add("roof slate", spire);
    kit.add("wood brown", bar({kTowerX - kTowerHalf - 0.28f, kTowerHigh - 0.08f, -kTowerHalf - 0.28f}, {kTowerX + kTowerHalf + 0.28f, kTowerHigh - 0.03f, kTowerHalf + 0.28f}, 0, false));
    stand("church", file().mesh("church", kit.parts), {.at = s.at, .turn = turned(s.turn)});
    stand("weathercock", weathercock(), s.place({kTowerX, kTip, 0}, 40));
}
// book-end: church

int churchyard_thing(int which) { return which < 4 ? gravestone(which) : iron_gate(); }
int square_thing(int which)
{
    switch (which) {
        case 0: return round_bench();
        case 1: return trough();
        case 2: return notice_board();
        case 3: return bus_shelter();
        default: return stop_sign();
    }
}

}   // namespace land
