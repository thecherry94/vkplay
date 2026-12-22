// The ground, kerbs and gratings, and the ends of the streets.
#include "alley.h"

#include <algorithm>
#include <cmath>

namespace alley {

using glm::mat4, glm::vec2, glm::vec3;

namespace {

void grounds()
{
    // u across the lane, v along it; the cross street shows the same picture turned.
    file.object("lane ground", {{"asphalt", finish(sheet(2, 8, [](float u, float v) { return vec3((u - 0.5f) * kGroundWide, 0, kNearEnd - v * kGroundLong); },
                                                         [](float u, float v) { return vec2(u, 1 - v); }))}});
    file.object("cross street ground", {{"asphalt", finish(sheet(8, 2, [](float u, float v) { return vec3((u - 0.5f) * 2 * kCross, 0, kMouth - v * (kMouth - kFarWall)); },
                                                                 [](float u, float v) { return vec2(v, 1 - u); }))}});
}

// Kerb stones and the paved strip behind them, from `length` stones in a row along x.
void kerb(Parts& parts, float length, const mat4& place, float behind)
{
    for (float x = 0; x < length;) {
        const float w = std::min(rng.in(0.75f, 1.05f), length - x);
        if (w < 0.1f) break;
        const float high = kFoot - 0.005f + rng.in(-0.002f, 0.002f);
        MeshData stone = rounded_box({w - 0.008f, 0.30f, 0.16f}, 0.016f, {2.0f, Grain::None, anywhere()}, {4, 1, 1});
        displace(stone, [](vec3 p) { return vec3(0, 0.003f * noise3(p * 7.0f, 21), 0.003f * noise3(p * 7.0f, 22)); });
        put(parts, "kerb", stone, place * at(x + w / 2, high - 0.15f, rng.in(-0.003f, 0.003f)));
        put(parts, "paving", box({w - 0.010f, 0.20f, behind}, 0.008f, 2.0f), place * at(x + w / 2, high - 0.102f + rng.in(-0.001f, 0.001f), -0.085f - behind / 2) * turn(rng.in(-0.3f, 0.3f), {1, 0, 0}));
        x += w;
    }
}

void kerbs()
{
    Parts parts;
    const float x = 1.90f, long_side = kNearEnd - kMouth;
    kerb(parts, long_side, at(x, 0, kMouth) * turn_y(-90), 0.85f);
    kerb(parts, long_side, at(-x, 0, kNearEnd) * turn_y(90), 0.85f);
    file.object("lane kerbs", parts);
    parts.clear();
    kerb(parts, 2 * kCross, at(-kCross, 0, kFarWall + 0.75f), 0.85f);
    kerb(parts, kCross - x - 0.085f, at(kCross, 0, kMouth - 0.35f) * turn_y(180), 0.26f);
    kerb(parts, kCross - x - 0.085f, at(-x - 0.085f, 0, kMouth - 0.35f) * turn_y(180), 0.26f);
    // Setts where the two pictures of the ground meet.
    for (int row = 0; row < 2; ++row) {
        for (float at_x = -1.80f; at_x < 1.80f;) {
            const float w = std::min(rng.in(0.17f, 0.24f), 1.81f - at_x);
            if (w < 0.06f) break;
            put(parts, "kerb", box({w - 0.008f, 0.14f, 0.13f}, 0.014f, 2.0f), at(at_x + w / 2, -0.062f + rng.in(-0.002f, 0.002f), kMouth - 0.07f + 0.138f * static_cast<float>(row)));
            at_x += w;
        }
    }
    file.object("cross street kerbs", parts);
}

void iron_in_the_ground()
{
    Parts parts;
    // A cover: rings and studs.
    put(parts, "cast iron", turned({{0.345f, -0.03f, true}, {0.345f, 0.007f, true}, {0.325f, 0.010f, true}, {0.312f, 0.010f, true}, {0.308f, 0.004f, true}, {0, 0.004f}}, 40, 1, 4, 0.5f), at(0, 0, 0), 30);
    put(parts, "cast iron", turned({{0.235f, 0.003f, true}, {0.232f, 0.010f, true}, {0.208f, 0.010f, true}, {0.205f, 0.003f, true}}, 36, 1, 4, 0.5f), at(0, 0, 0), 30);
    for (int k = 0; k < 3; ++k) {
        const float r = k == 0 ? 0.272f : k == 1 ? 0.165f : 0.075f;
        const int count = k == 0 ? 26 : k == 1 ? 14 : 6;
        for (int i = 0; i < count; ++i) put(parts, "cast iron", box({0.026f, 0.014f, 0.040f}, 0.003f, 0.5f), turn_y(static_cast<float>(i) * 360.0f / static_cast<float>(count)) * at(0, 0.003f, r));
    }
    const int cover = file.mesh("cover", parts);
    file.node("cover", cover, at(-0.62f, 0, -2.55f) * turn_y(20));
    file.node("cover", cover, at(0.55f, 0, -9.0f) * turn_y(65));
    // A drain in the gutter: a frame, bars, darkness between them.
    parts.clear();
    put(parts, "soot", box({0.355f, 0.02f, 0.515f}, 0.002f), at(0, -0.0075f, 0));
    for (float x : {-0.185f, 0.185f}) put(parts, "cast iron", box({0.03f, 0.04f, 0.57f}, 0.003f, 0.5f), at(x, -0.006f, 0));
    for (float z : {-0.265f, 0.265f}) put(parts, "cast iron", box({0.36f, 0.039f, 0.03f}, 0.003f, 0.5f), at(0, -0.006f, z));
    for (int i = 0; i < 9; ++i) put(parts, "cast iron", box({0.35f, 0.022f, 0.026f}, 0.003f, 0.5f), at(0, 0.002f, -0.216f + 0.054f * static_cast<float>(i)));
    const int drain = file.mesh("drain", parts);
    file.node("drain", drain, at(1.60f, 0, 0.55f));
    file.node("drain", drain, at(1.60f, 0, -6.9f));
    file.node("drain", drain, at(-1.60f, 0, -10.2f));
}

}   // namespace

void street()
{
    grounds();
    kerbs();
    iron_in_the_ground();
}

}   // namespace alley
