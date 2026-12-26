// The small things. A street in which people sell and live is full of paper: opening hours, prices, a lost cat, a concert that was last week. Stickers
// where a hand rests, what is left of older ones, a bicycle against the wall, and in the gutter what nobody picks up.
//
// All of it has chances of its own, told from the place where it is, so that nothing else in the town moves when something is added here.
#include "../night_alley/ink.h"
#include "town.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace town {

using alley::glyph, alley::ink, alley::brushed;

namespace {

// ---- One sheet of prints -------------------------------------------------------------------
// 2048 x 1024: two rows of eight notices, a row of sixteen stickers, two of sixteen slips with prices, and a strip of plain papers.

constexpr int kSheetWide = 2048, kSheetHigh = 1024;
constexpr int kNotices = 16, kStickers = 16, kSlips = 32, kPlain = 16;
constexpr float kNoticeRow = 362, kStickerTop = 724, kSlipTop = 852, kPlainTop = 980;

vec2 on_sheet(float x, float y) { return {x / kSheetWide, y / kSheetHigh}; }
uint32_t mixed(uint32_t a, uint32_t b) { return static_cast<uint32_t>(Rng(static_cast<uint64_t>(a) * 7919 + b).next()); }

struct Ink {
    vec3 paper, mark, loud;
};
constexpr Ink kInks[] = {{{0.70f, 0.68f, 0.62f}, {0.030f, 0.032f, 0.045f}, {0.45f, 0.030f, 0.022f}}, {{0.72f, 0.71f, 0.68f}, {0.025f, 0.055f, 0.19f}, {0.50f, 0.035f, 0.025f}},
                         {{0.68f, 0.50f, 0.075f}, {0.055f, 0.020f, 0.014f}, {0.46f, 0.030f, 0.020f}}, {{0.70f, 0.66f, 0.54f}, {0.040f, 0.030f, 0.026f}, {0.030f, 0.19f, 0.12f}},
                         {{0.66f, 0.44f, 0.42f}, {0.10f, 0.022f, 0.045f}, {0.42f, 0.035f, 0.080f}}, {{0.46f, 0.60f, 0.62f}, {0.020f, 0.050f, 0.10f}, {0.022f, 0.10f, 0.24f}}};

// A line of small writing, or what one takes for it from two metres: letters of `size` metres between x0 and x1, with gaps between words.
float writing(vec2 p, float y, float x0, float x1, float size, uint32_t seed, float pixel, float width = 0.17f)
{
    if (std::abs(p.y - y) > size * 0.62f || p.x < x0 || p.x > x1) return 0;
    const float each = size * 1.12f;
    const int i = static_cast<int>((p.x - x0) / each);
    if (x0 + each * static_cast<float>(i + 1) > x1) return 0;
    const uint32_t what = mixed(seed, static_cast<uint32_t>(i));
    if (what % 6 == 0) return 0;
    return ink(glyph(static_cast<int>(what / 7 % 14)), (p - vec2(x0 + each * (static_cast<float>(i) + 0.5f), y)) / size, width, std::max(pixel / size * 0.7f, 0.015f));
}
float inside(vec2 p, vec2 middle, vec2 half, float soft) { const vec2 d = glm::abs(p - middle) - half; return 1 - ramp(-soft, soft, std::max(d.x, d.y)); }
float disc_at(vec2 p, vec2 middle, float r, float soft) { return 1 - ramp(r - soft, r + soft, glm::length(p - middle)); }

// 21 cm x 29.7 cm; p in metres from its middle.
vec3 notice(int k, vec2 p)
{
    constexpr float pixel = 0.21f / 256;
    const uint32_t seed = 3100 + 40 * static_cast<uint32_t>(k);
    const Ink& i = kInks[static_cast<size_t>((k * 5 + k / 8) % 6)];
    vec3 c = i.paper;
    const auto mark = [&](float much, vec3 colour) { c = glm::mix(c, colour, saturate(much)); };
    const auto line = [&](float y, float x0, float x1, float size, uint32_t more, float width = 0.17f) { return writing(p, y, x0, x1, size, seed + more, pixel, width); };
    switch (k % 8) {
    case 0:         // when it is open: seven days, the last in red
        mark(inside(p, {0, 0.118f}, {0.105f, 0.030f}, pixel), i.loud);
        mark(line(0.118f, -0.082f, 0.090f, 0.032f, 1, 0.19f), i.paper);
        for (int row = 0; row < 7; ++row) {
            const float y = 0.062f - 0.0275f * static_cast<float>(row);
            mark(std::max(line(y, -0.088f, -0.050f, 0.016f, 2 + static_cast<uint32_t>(row)), line(y, -0.025f, 0.090f, 0.0145f, 12 + static_cast<uint32_t>(row))), row == 6 ? i.loud : i.mark);
            mark(0.5f * inside(p, {0, y - 0.0135f}, {0.090f, 0.0004f}, pixel), i.mark);
        }
        break;
    case 1:         // prices
        mark(line(0.115f, -0.090f, 0.090f, 0.034f, 1, 0.20f), i.mark);
        mark(inside(p, {0, 0.090f}, {0.090f, 0.0012f}, pixel), i.loud);
        for (int row = 0; row < 8; ++row) {
            const float y = 0.066f - 0.0245f * static_cast<float>(row);
            mark(line(y, -0.090f, 0.012f, 0.0135f, 2 + static_cast<uint32_t>(row)), i.mark);
            mark(line(y, 0.036f, 0.092f, 0.0165f, 12 + static_cast<uint32_t>(row), 0.21f), i.loud);
        }
        break;
    case 2:         // cheap, today only
        c = k < 8 ? vec3(0.66f, 0.46f, 0.030f) : i.loud;
        for (int n = 0; n < 2; ++n) mark(ink(glyph(static_cast<int>(mixed(seed, static_cast<uint32_t>(n)) % 14)), (p - vec2(-0.049f + 0.098f * static_cast<float>(n), 0.055f)) / 0.088f, 0.21f, 0.012f), k < 8 ? i.loud : vec3(0.72f, 0.70f, 0.62f));
        mark(inside(p, {0, -0.068f}, {0.092f, 0.036f}, pixel), k < 8 ? vec3(0.45f, 0.028f, 0.020f) : vec3(0.66f, 0.48f, 0.040f));
        mark(line(-0.068f, -0.078f, 0.092f, 0.048f, 3, 0.20f), k < 8 ? vec3(0.72f, 0.70f, 0.64f) : vec3(0.05f, 0.02f, 0.015f));
        mark(line(-0.126f, -0.085f, 0.090f, 0.016f, 4), vec3(0.05f, 0.03f, 0.02f));
        break;
    case 3:         // somebody has written it by hand, on squared paper
        c = vec3(0.70f, 0.70f, 0.66f);
        mark(0.35f * std::max(ramp(0.44f, 0.49f, std::abs(glm::fract(p.x / 0.010f) - 0.5f)), ramp(0.44f, 0.49f, std::abs(glm::fract(p.y / 0.010f) - 0.5f))), vec3(0.32f, 0.42f, 0.55f));
        for (int row = 0; row < 6; ++row) {
            const float y = 0.105f - 0.038f * static_cast<float>(row) + 0.10f * p.x * 0.35f + 0.0015f * std::sin(p.x * 60 + static_cast<float>(row));
            const float to = row == 5 ? 0.0f : 0.070f + 0.020f * static_cast<float>(mixed(seed, 50 + static_cast<uint32_t>(row)) % 100) / 100;
            mark(0.92f * writing(p, y, -0.088f, to, row == 0 ? 0.031f : 0.022f, seed + 20 + static_cast<uint32_t>(row), pixel, 0.11f), k < 8 ? vec3(0.020f, 0.035f, 0.16f) : vec3(0.36f, 0.028f, 0.022f));
        }
        break;
    case 4: {       // has anybody seen this cat? At the foot strips with a number, some torn off already
        c = vec3(0.70f, 0.69f, 0.66f);
        mark(line(0.123f, -0.088f, 0.092f, 0.033f, 1, 0.21f), vec3(0.44f, 0.028f, 0.020f));
        const vec2 q = (p - vec2(0, 0.032f)) / 0.055f;
        mark(inside(q, {0, 0}, {1.35f, 1.12f}, 0.02f), glm::mix(vec3(0.19f, 0.21f, 0.22f), vec3(0.36f, 0.36f, 0.33f), saturate(0.5f + 0.4f * q.y)));
        const float body = glm::length((q - vec2(0.12f, -0.62f)) * vec2(1.35f, 0.95f)) - 0.62f, head = glm::length(q - vec2(-0.12f, 0.20f)) - 0.40f;
        const auto ear = [&](float x) { const vec2 e = q - vec2(x, 0.50f); return std::max(std::abs(e.x) * 1.7f + e.y * 0.8f - 0.24f, -e.y - 0.12f); };
        if (q.y > -1.12f) mark(1 - ramp(-0.02f, 0.02f, std::min({body, head, ear(-0.36f), ear(0.12f)})), k < 8 ? vec3(0.028f, 0.026f, 0.025f) : vec3(0.42f, 0.24f, 0.09f));
        for (const float x : {-0.27f, 0.03f}) mark(1 - ramp(0.045f, 0.065f, glm::length((q - vec2(x, 0.24f)) * vec2(1, 1.3f))), vec3(0.55f, 0.52f, 0.10f));
        for (int row = 0; row < 3; ++row) mark(line(-0.052f - 0.0165f * static_cast<float>(row), -0.088f, 0.085f, 0.0115f, 4 + static_cast<uint32_t>(row)), vec3(0.03f));
        if (p.y < -0.102f) {
            const float strip = (p.x + 0.105f) / 0.0263f;
            const int n = static_cast<int>(strip);
            if (mixed(seed, 90 + static_cast<uint32_t>(n)) % 3 == 0) c = vec3(0.16f, 0.155f, 0.15f);        // gone
            else mark(writing({p.y, -(p.x + 0.105f - 0.0263f * (static_cast<float>(n) + 0.5f))}, 0, -0.146f, -0.106f, 0.0095f, seed + 30, pixel), vec3(0.03f));
            mark(1 - ramp(0.02f, 0.05f, std::abs(strip - std::round(strip))), vec3(0.30f));
        }
        break;
    }
    case 5: {       // music
        const vec3 dark = k < 8 ? vec3(0.030f, 0.022f, 0.060f) : vec3(0.10f, 0.020f, 0.016f), light = k < 8 ? vec3(0.62f, 0.30f, 0.05f) : vec3(0.58f, 0.52f, 0.36f);
        c = dark;
        const float r = glm::length(p - vec2(0, 0.028f));
        mark(1 - ramp(0.074f - pixel, 0.074f + pixel, r), light);
        mark((1 - ramp(0.060f, 0.0605f, r)) * ramp(-0.2f, 0.2f, std::sin(r * 1500)), dark);
        mark(1 - ramp(0.021f, 0.0215f, r), k < 8 ? vec3(0.46f, 0.030f, 0.040f) : vec3(0.020f, 0.13f, 0.16f));
        mark(line(-0.085f, -0.092f, 0.095f, 0.042f, 2, 0.20f), vec3(0.70f, 0.66f, 0.56f));
        mark(line(-0.126f, -0.085f, 0.090f, 0.015f, 3), light);
        break;
    }
    case 6:         // what is not allowed here
        c = vec3(0.71f, 0.71f, 0.69f);
        mark(inside(p, {0, 0.122f}, {0.105f, 0.0265f}, pixel), k < 8 ? vec3(0.025f, 0.10f, 0.30f) : vec3(0.030f, 0.17f, 0.10f));
        mark(line(0.122f, -0.080f, 0.090f, 0.029f, 1, 0.19f), vec3(0.71f));
        for (int n = 0; n < 4; ++n) {
            const vec2 at(-0.050f + 0.100f * static_cast<float>(n % 2), 0.045f - 0.095f * static_cast<float>(n / 2)), q = p - at;
            mark(ink(glyph(static_cast<int>(mixed(seed, 60 + static_cast<uint32_t>(n)) % 14)), q / 0.044f, 0.17f, 0.03f), vec3(0.03f));
            mark(std::max(1 - ramp(0.0032f, 0.0042f, std::abs(glm::length(q) - 0.033f)), (1 - ramp(0.0032f, 0.0042f, std::abs(q.x - q.y) * 0.7071f)) * (1 - ramp(0.033f, 0.034f, glm::length(q)))), vec3(0.47f, 0.028f, 0.020f));
        }
        for (int row = 0; row < 2; ++row) mark(line(-0.110f - 0.0185f * static_cast<float>(row), -0.088f, 0.088f, 0.0125f, 9 + static_cast<uint32_t>(row)), vec3(0.03f));
        break;
    default: {      // a room to let
        c = i.paper;
        mark(1 - ramp(0.0030f, 0.0042f, std::abs(std::max(std::abs(p.x) - 0.095f, std::abs(p.y) - 0.138f))), i.loud);
        const vec2 q = p - vec2(0, 0.050f);
        const float roof = std::abs(std::abs(q.x) * 0.55f + q.y - 0.062f) * 0.876f, walls = std::abs(std::max(std::abs(q.x) - 0.048f, std::abs(q.y + 0.005f) - 0.034f));
        mark(std::max((1 - ramp(0.0028f, 0.0038f, roof)) * (std::abs(q.x) < 0.068f && q.y > 0.018f ? 1.0f : 0.0f), 1 - ramp(0.0022f, 0.0032f, walls)), i.mark);
        for (const float x : {-0.022f, 0.022f}) mark(inside(q, {x, 0.004f}, {0.011f, 0.012f}, pixel), i.mark);
        mark(line(-0.032f, -0.085f, 0.090f, 0.030f, 2, 0.20f), i.loud);
        for (int row = 0; row < 4; ++row) mark(line(-0.066f - 0.0175f * static_cast<float>(row), -0.082f, 0.082f, 0.0118f, 3 + static_cast<uint32_t>(row)), i.mark);
    }
    }
    return c;
}
vec3 sticker(int k, vec2 p)         // 1 wide, round or nearly
{
    const Ink& i = kInks[static_cast<size_t>(k % 6)];
    const vec3 ground = k % 3 == 0 ? i.loud : k % 3 == 1 ? i.mark * 1.6f : i.paper, mark = k % 3 == 2 ? i.loud : vec3(0.70f, 0.67f, 0.58f);
    const auto drawing = k % 5 == 0 ? alley::fish_picture() : k % 5 == 1 ? glyph(k) : k % 5 == 2 ? alley::umbrella_picture() : k % 5 == 3 ? alley::bowl_picture() : glyph(k + 3);
    const float ring = 1 - ramp(0.018f, 0.030f, std::abs(glm::length(p) - 0.42f));
    return glm::mix(ground, mark, std::max(ink(drawing, p / 0.62f, 0.13f, 0.02f), ring));
}
vec3 slip(int k, vec2 p)            // 2 x 1: a number that one can read from the kerb, and what it is for
{
    static constexpr vec3 grounds[] = {{0.72f, 0.71f, 0.67f}, {0.68f, 0.50f, 0.055f}, {0.72f, 0.71f, 0.67f}, {0.46f, 0.030f, 0.022f}};
    const vec3 ground = grounds[k % 4], mark = k % 4 == 3 ? vec3(0.70f, 0.66f, 0.40f) : k % 4 == 0 ? vec3(0.46f, 0.028f, 0.020f) : vec3(0.040f, 0.026f, 0.024f);
    float much = 0;
    const int digits = 2 + k % 2;
    for (int n = 0; n < digits; ++n) much = std::max(much, ink(glyph(static_cast<int>(mixed(4000 + static_cast<uint32_t>(k), static_cast<uint32_t>(n)) % 14)), (p - vec2(-0.5f * 0.62f * static_cast<float>(digits - 1) + 0.62f * static_cast<float>(n), 0.10f)) / 0.62f, 0.18f, 0.03f));
    much = std::max(much, 0.9f * inside(p, {0, -0.36f}, {0.70f, 0.035f}, 0.02f) * ramp(-0.4f, 0.0f, noise2(vec2(p.x * 22, 0.5f), 0, 0, 4100 + static_cast<uint32_t>(k))));
    much = std::max(much, 1 - ramp(0.012f, 0.028f, std::abs(std::max(std::abs(p.x) - 0.93f, std::abs(p.y) - 0.43f))));
    return glm::mix(ground, mark, much);
}
constexpr vec3 kPapers[kPlain] = {{0.62f, 0.60f, 0.54f}, {0.55f, 0.51f, 0.42f}, {0.48f, 0.47f, 0.44f}, {0.40f, 0.36f, 0.28f}, {0.56f, 0.44f, 0.22f}, {0.50f, 0.36f, 0.33f}, {0.36f, 0.42f, 0.44f}, {0.60f, 0.59f, 0.57f},
                                  {0.44f, 0.34f, 0.20f}, {0.66f, 0.65f, 0.62f}, {0.30f, 0.27f, 0.23f}, {0.30f, 0.055f, 0.045f}, {0.050f, 0.10f, 0.22f}, {0.58f, 0.57f, 0.52f}, {0.52f, 0.46f, 0.36f}, {0.64f, 0.62f, 0.56f}};

// ---- Paper as a shape -----------------------------------------------------------------------

struct Rect {
    vec2 middle, half;
};
struct Print {
    vec2 size, corner, opposite;        // metres; on the sheet
    bool round = false;
};
Print a_notice(int k) { const float x = 256.0f * static_cast<float>(k % 8), y = kNoticeRow * static_cast<float>(k / 8); return {{0.21f, 0.297f}, on_sheet(x + 1.5f, y + 1.5f), on_sheet(x + 254.5f, y + kNoticeRow - 1.5f)}; }
Print a_sticker(int k) { const float x = 128.0f * static_cast<float>(k); return {{0.075f, 0.075f}, on_sheet(x + 5, kStickerTop + 5), on_sheet(x + 123, kStickerTop + 123), true}; }
Print a_slip(int k) { const float x = 128.0f * static_cast<float>(k % 16), y = kSlipTop + 64.0f * static_cast<float>(k / 16); return {{0.145f, 0.0725f}, on_sheet(x + 1, y + 1), on_sheet(x + 127, y + 63)}; }

// What sticks lies a little above the next: its corners have let go, one more than the others.
MeshData paper(const Print& what, float scale, Rng& own, bool flat)
{
    const vec2 size = what.size * scale;
    if (what.round) {
        MeshData m;
        constexpr int kSides = 14;
        for (int i = 0; i <= kSides; ++i) {
            const float a = 2 * kPi * static_cast<float>(i) / kSides;
            const vec2 p = i == 0 ? vec2(0) : vec2(std::cos(a), std::sin(a));
            m.vertices.push_back({{p.x * size.x / 2, p.y * size.y / 2, 0}, {0, 0, 1}, glm::mix(what.corner, what.opposite, vec2(0.5f + 0.5f * p.x, 0.5f - 0.5f * p.y))});
        }
        for (int i = 1; i <= kSides; ++i) for (const int at : {0, i, i % kSides + 1}) m.indices.push_back(static_cast<uint32_t>(at));
        return m;
    }
    if (flat) return picture(size.x, size.y, what.corner, what.opposite);
    const float lift[2][2] = {{own.in(0, 0.004f), own.in(0, 0.004f)}, {own.in(0.001f, 0.014f), own.in(0.001f, 0.014f)}};
    return sheet(3, 3, [=](float u, float v) {
        const float up = lift[0][0] * u * v + lift[0][1] * (1 - u) * v + lift[1][0] * u * (1 - v) + lift[1][1] * (1 - u) * (1 - v), edge = std::pow(std::abs(2 * v - 1), 2.0f) * std::pow(std::abs(2 * u - 1), 1.5f);
        return vec3((u - 0.5f) * size.x, (v - 0.5f) * size.y, 0.0006f + up * edge);
    }, [=](float u, float v) { return glm::mix(what.corner, what.opposite, vec2(u, 1 - v)); });
}
// What stays on a wall when somebody has torn a paper off: its corners, mostly.
MeshData torn(vec2 half, int plain, Rng& own)
{
    MeshData m;
    const vec2 uv = on_sheet(128.0f * static_cast<float>(plain) + 64, kPlainTop + 22);
    const auto vertex = [&](vec2 p) { m.vertices.push_back({{p.x, p.y, 0}, {0, 0, 1}, uv + p * 0.05f}); };
    constexpr int kSides = 9;
    vertex({0, 0});
    for (int i = 0; i < kSides; ++i) {
        const float a = 2 * kPi * static_cast<float>(i) / kSides, far_out = own.in(0.45f, 1.0f);
        vertex(vec2(std::cos(a), std::sin(a)) * half * far_out);
    }
    for (int i = 1; i <= kSides; ++i) for (const int at : {0, i, i % kSides + 1}) m.indices.push_back(static_cast<uint32_t>(at));
    return m;
}

// ---- Where it goes --------------------------------------------------------------------------

// A flat place, seen from the street: x along the front, y up, `z` out of the wall. Paper does not lie on paper unless it is old.
struct Board {
    vec2 low, high;
    float z;
    bool glass;
    std::vector<Rect> taken = {};
    bool room(vec2 middle, vec2 half)
    {
        if (middle.x - half.x < low.x || middle.x + half.x > high.x || middle.y - half.y < low.y || middle.y + half.y > high.y) return false;
        if (std::ranges::any_of(taken, [&](const Rect& r) { const vec2 d = glm::abs(r.middle - middle) - r.half - half; return std::max(d.x, d.y) < 0.012f; })) return false;
        taken.push_back({middle, half});
        return true;
    }
};
struct Hand {               // somebody who puts papers up
    Parts& parts;
    Rng& own;
    int layer = 0;

    void put_up(const Print& what, const Board& board, vec2 middle, float scale, float askew, bool taped)
    {
        const char* material = board.glass ? "prints on glass" : "prints";
        const mat4 here = at(middle.x, middle.y, board.z + 0.0004f * static_cast<float>(++layer % 5)) * turn(askew, {0, 0, 1});
        put(parts, material, paper(what, scale, own, board.glass), here);
        if (!taped) return;
        const vec2 half = what.size * scale / 2.0f;
        for (const float s : {-1.0f, 1.0f}) put(parts, "tape", picture(0.045f, 0.018f), here * at(s * (half.x - 0.006f), half.y - 0.004f, 0.0052f + 0.0003f * static_cast<float>(layer) + (s > 0 ? 0.00015f : 0.0f)) * turn(s * own.in(25, 60), {0, 0, 1}));
    }
    // Tries a few places near the height at which one reads.
    bool somewhere(const Print& what, Board& board, float scale, float height, float spread, bool taped)
    {
        const vec2 half = what.size * scale / 2.0f + 0.004f;
        for (int tries = 0; tries < 14; ++tries) {
            const vec2 middle(own.in(board.low.x + half.x, std::max(board.high.x - half.x, board.low.x + half.x + 0.001f)), height + own.in(-spread, spread));
            if (!board.room(middle, half)) continue;
            put_up(what, board, middle, scale, own.in(-1, 1) * (board.glass ? 1.2f : 3.0f), taped);
            return true;
        }
        return false;
    }
    int any(int count) { return static_cast<int>(own.next() % static_cast<uint32_t>(count)); }
};

// The glass of a shop, or its door: hours where one looks for them, prices in a row, one loud paper, stickers low by the door.
void on_glass(Hand& hand, std::vector<Board>& panes, size_t door)
{
    Board& at_door = panes[door];
    hand.somewhere(a_notice(hand.any(2) * 8), at_door, 1.0f, 1.52f, 0.05f, true);
    hand.somewhere(a_notice(6 + 8 * hand.any(2)), at_door, 0.7f, 1.18f, 0.08f, true);
    for (int i = 0; i < 4; ++i) hand.somewhere(a_sticker(hand.any(kStickers)), at_door, hand.own.in(0.8f, 1.3f), 1.02f, 0.16f, false);
    for (size_t i = 0; i < panes.size(); ++i) {
        if (i == door) continue;
        Board& pane = panes[i];
        // A row of slips along the lower edge, as even as somebody in a hurry gets it.
        const int kind = hand.any(4);
        const float row = pane.low.y + 0.10f;
        for (float x = pane.low.x + 0.14f; x < pane.high.x - 0.10f; x += 0.235f) {
            if (hand.own.unit() < 0.12f) continue;
            const vec2 middle(x + hand.own.in(-0.012f, 0.012f), row + hand.own.in(-0.008f, 0.008f));
            if (pane.room(middle, {0.078f, 0.042f})) hand.put_up(a_slip(kind + 4 * hand.any(8)), pane, middle, 1, hand.own.in(-1.5f, 1.5f), false);
        }
        hand.somewhere(a_notice(2 + 8 * hand.any(2)), pane, hand.own.in(1.25f, 1.6f), 1.62f, 0.20f, true);
        hand.somewhere(a_notice(1 + 8 * hand.any(2)), pane, 1.0f, 1.52f, 0.16f, true);
        if (hand.any(3)) hand.somewhere(a_notice(3 + hand.any(5) + 8 * hand.any(2)), pane, 1.0f, 1.46f, 0.20f, true);
        for (int n = hand.any(3); n > 0; --n) hand.somewhere(a_sticker(hand.any(kStickers)), pane, 1.1f, 1.16f, 0.12f, false);
    }
}
// A bare wall: what has been put up there without asking, and what is left of it.
void on_wall(Hand& hand, Board& wall)
{
    const float wide = wall.high.x - wall.low.x;
    const int count = std::clamp(static_cast<int>(wide / 0.34f), 1, 6);
    for (int i = 0; i < count; ++i) {
        const vec2 half = vec2(hand.own.in(0.07f, 0.11f), hand.own.in(0.09f, 0.15f));
        const vec2 middle(hand.own.in(wall.low.x + half.x, wall.high.x - half.x), hand.own.in(1.15f, 1.85f));
        put(hand.parts, "prints", torn(half, hand.any(11), hand.own), at(middle.x, middle.y, wall.z + 0.0002f * static_cast<float>(i)));
    }
    for (int i = 0; i < (count + 1) / 2 + 1; ++i) hand.somewhere(a_notice(3 + hand.any(3) + 8 * hand.any(2)), wall, hand.own.in(0.9f, 1.2f), 1.55f, 0.25f, i % 2 == 0);
    if (hand.any(2)) hand.somewhere(a_notice(7 + 8 * hand.any(2)), wall, 1.0f, 1.5f, 0.2f, true);
    for (int i = 0; i < 2 + hand.any(3); ++i) hand.somewhere(a_sticker(hand.any(kStickers)), wall, hand.own.in(0.8f, 1.4f), 1.35f, 0.35f, false);
}

// ---- In the gutter ------------------------------------------------------------------------------

constexpr int kLitter = 6;
int litter(int kind)
{
    return once(std::format("litter {}", kind), [&](Parts& parts) {
        Rng own(9100 + static_cast<uint64_t>(kind));
        const auto lying = [&](const MeshData& mesh, const char* material, vec2 where, float angle, float up) { put(parts, material, mesh, at(where.x, up, where.y) * turn_y(angle) * turn(90, {0, 0, 1})); };
        const auto scrap = [&](vec2 where, float size, int plain) {     // paper that was wet and has dried
            const vec2 uv = on_sheet(128.0f * static_cast<float>(plain) + 64, kPlainTop + 22);
            const float a = own.in(0, 360), high = size * own.in(0.10f, 0.28f), wave = own.in(0, 6);
            put(parts, "prints", sheet(4, 4, [=](float u, float v) { return vec3((u - 0.5f) * size, 0.003f + high * (0.5f + 0.5f * std::sin(5 * u + 3 * v + wave)) * std::abs(u - 0.4f), (0.5f - v) * size * 0.8f); }, [=](float u, float v) { return uv + vec2(u, v) * 0.004f; }), at(where.x, 0, where.y) * turn_y(a));
        };
        const auto ends = [&](int count, float spread) {
            for (int i = 0; i < count; ++i) {
                const mat4 here = at(own.in(-spread, spread), 0.0042f, own.in(-0.05f, 0.05f)) * turn_y(own.in(0, 360));
                put(parts, "porcelain", rod({-0.011f, 0, 0}, {0.004f, 0, 0}, 0.0038f, 5), here), put(parts, "plastic orange", rod({0.004f, 0, 0}, {0.016f, 0, 0}, 0.0039f, 5), here);
            }
        };
        const auto leaves = [&](int count, float spread) {
            for (int i = 0; i < count; ++i) put(parts, "leaf yellow", picture(0.045f, 0.035f), at(own.in(-spread, spread), own.in(0.002f, 0.010f), own.in(-0.06f, 0.06f)) * turn_y(own.in(0, 360)) * turn(-90 + own.in(-22, 22), {1, 0, 0}));
        };
        switch (kind) {
        case 0: lying(alley::can(3, 0.031f, 0.115f, 10), "cans", {-0.05f, 0}, 25, 0.031f), leaves(5, 0.25f); break;
        case 1: scrap({0, 0}, 0.13f, 0), ends(4, 0.22f); break;
        case 2:         // a bottle that somebody has not finished
            lying(turned({{0, 0, true}, {0.030f, 0.003f, true}, {0.032f, 0.05f}, {0.030f, 0.12f}, {0.013f, 0.165f}, {0.013f, 0.18f, true}, {0, 0.18f}}, 10, 2, 1, 0.2f), "glass green", {0.04f, 0.01f}, -14, 0.032f), leaves(3, 0.2f);
            break;
        case 3: leaves(16, 0.42f), ends(2, 0.3f); break;
        case 4:         // a paper cup, trodden on
            put(parts, "porcelain", moved(turned({{0, 0, true}, {0.028f, 0, true}, {0.040f, 0.095f, true}, {0.037f, 0.093f, true}, {0.026f, 0.004f, true}, {0, 0.004f}}, 12, 1, 1, 0.2f), glm::scale(mat4(1), vec3(1, 1, 0.55f))), at(0, 0.017f, 0) * turn_y(60) * turn(90, {0, 0, 1}));
            scrap({0.16f, 0.02f}, 0.07f, 13), ends(3, 0.2f);
            break;
        default: lying(alley::can(1, 0.031f, 0.115f, 10), "cans", {0.10f, 0.01f}, 70, 0.031f), scrap({-0.10f, 0}, 0.10f, 4), ends(5, 0.3f);
        }
    });
}

bool wanted(vec2 where) { return glm::distance(where, vec2(33.3f, -49.3f)) < 5; }       // the trial: one front

}   // namespace

// ---- What others call ---------------------------------------------------------------------------

void small_pictures()
{
    save_color("town_prints.jpg", kSheetWide, kSheetHigh, [](int px, int py) {
        const float x = static_cast<float>(px) + 0.5f, y = static_cast<float>(py) + 0.5f;
        vec3 c;
        if (y < kStickerTop) {
            const int column = static_cast<int>(x / 256), row = static_cast<int>(y / kNoticeRow);
            const vec2 q(x / 256 - static_cast<float>(column), y / kNoticeRow - static_cast<float>(row));
            c = notice(column + 8 * row, (vec2(0.5f, 0.5f) - vec2(1 - q.x, q.y)) * vec2(0.21f, 0.297f));
        } else if (y < kSlipTop) {
            const int k = static_cast<int>(x / 128);
            c = sticker(k, {x / 128 - static_cast<float>(k) - 0.5f, 0.5f - (y - kStickerTop) / 128});
        } else if (y < kPlainTop) {
            const int k = static_cast<int>(x / 128), row = static_cast<int>((y - kSlipTop) / 64);
            c = slip(k + 16 * row, {(x / 128 - static_cast<float>(k) - 0.5f) * 2, 0.5f - ((y - kSlipTop) / 64 - static_cast<float>(row))});
        } else {
            c = kPapers[static_cast<int>(x / 128)] * (1 + 0.10f * fbm2(vec2(x, y) * 0.03f, 0, 0, 4, 4300));
        }
        // Sun and damp: nothing that hangs outside stays quite even.
        return glm::clamp(c * (1 + 0.09f * fbm2(vec2(x, y) * 0.011f, 0, 0, 5, 4301)), vec3(0.018f), vec3(0.67f));
    }, 91);          // above 90 the colours keep their full size: no bright seams around red letters
}
void small_materials()
{
    ModelFile& f = file();
    f.years["prints"] = {0.55f, 0.18f};
    f.porosity["prints"] = 0.8f;
    f.material({.name = "prints", .roughness = 0.75f, .base = "town_prints.jpg", .both_sides = true});
    f.material(thin({.name = "prints on glass", .roughness = 0.6f, .base = "town_prints.jpg", .both_sides = true}, 0.25f));      // by night the shop shines through
}

void dress_front(const mat4& place, Shop shop, int variant, float width)
{
    if (!wanted({place[3].x, place[3].z})) return;
    const int mesh = once(std::format("small things: {} {}", static_cast<int>(shop), variant), [&](Parts& parts) {
        Rng own(7000 + 100 * static_cast<uint64_t>(shop) + static_cast<uint64_t>(variant));
        Hand hand{parts, own};
        if (shop == Shop::Laundry) {
            std::vector<Board> panes = {{{-2.12f, 0.92f}, {-0.60f, 2.10f}, -0.1105f, true}, {{-0.50f, 0.90f}, {0.50f, 1.90f}, -0.1105f, true}, {{0.60f, 0.92f}, {2.12f, 2.10f}, -0.1105f, true}};
            panes[0].taken.push_back({{-1.35f, 1.75f}, {0.17f, 0.17f}});       // the fish is there already
            on_glass(hand, panes, 1);
        }
    });
    (void)width;
    file().node("small things", mesh, place);
}
void dress_wall(const mat4& place, float x0, float x1, int number)
{
    if (!wanted({place[3].x, place[3].z}) || x1 - x0 < 0.35f) return;
    const float wide = std::floor((x1 - x0 - 0.10f) * 5) / 5;
    const int mesh = once(std::format("small things on {:.1f} m of wall, {}", wide, number % 3), [&](Parts& parts) {
        Rng own(7900 + static_cast<uint64_t>(wide * 10) * 10 + static_cast<uint64_t>(number % 3));
        Hand hand{parts, own};
        Board wall{{-wide / 2, 0.75f}, {wide / 2, 2.0f}, 0.0015f, false};
        on_wall(hand, wall);
    });
    file().node("small things", mesh, place * at((x0 + x1) / 2, 0, 0));
}

void small_things_in_the_street()
{
    // A bicycle by the laundry, leaning against the wall as in the lane; its owner sits inside.
    file().node("bicycle", lane_mesh("bicycle"), at(33.72f, kPave, -48.62f) * turn_y(91) * turn(-9, {1, 0, 0}));
    file().node("signboard", signboard(1, false), at(33.98f, kPave, -50.75f) * turn_y(78));
    Rng own(9400);
    for (float z = -45.2f; z > -53.5f; z -= own.in(0.7f, 1.5f)) file().node("litter", litter(static_cast<int>(own.next() % kLitter)), at(35.27f + own.in(0, 0.10f), 0, z) * turn_y(90 + own.in(-14, 14) + (own.next() % 2 ? 180.0f : 0.0f)));
}

}   // namespace town
