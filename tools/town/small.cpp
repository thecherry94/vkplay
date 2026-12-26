// The small things. A street in which people sell and live is full of paper: opening hours, prices, a lost cat, a concert that was last week. Stickers
// where a hand rests, what is left of older ones, a bicycle against the wall, and in the gutter what nobody picks up.
//
// All of it has chances of its own, told from the place where it is, so that nothing else in the town moves when something is added here.
#include "../night_alley/ink.h"
#include "../people_ways.h"
#include "town.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace town {

using alley::block, alley::glyph, alley::ink, alley::brushed;

namespace {

// ---- One sheet of prints -------------------------------------------------------------------
// 2048 x 1024: three rows of twelve notices, a row of sixteen stickers, two of sixteen slips with prices, and a strip of plain papers.

constexpr int kSheetWide = 2048, kSheetHigh = 1024;
constexpr int kNotices = 36, kKinds = 8, kStickers = 16, kSlips = 32, kPlain = 16;      // notice k is of kind k % 8
constexpr float kNoticeWide = 170, kNoticeRow = 241, kStickerTop = 724, kSlipTop = 852, kPlainTop = 980;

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
alley::Strokes ring_of_letters(int n)       // squares, one in the other, each a little turned
{
    std::vector<vec2> s;
    for (int i = 0; i <= 4; ++i) { const float a = glm::radians(45.0f + 90.0f * static_cast<float>(i) + 13.0f * static_cast<float>(n)); s.push_back(0.52f * vec2(std::cos(a), std::sin(a))); }
    return {s};
}
float inside(vec2 p, vec2 middle, vec2 half, float soft) { const vec2 d = glm::abs(p - middle) - half; return 1 - ramp(-soft, soft, std::max(d.x, d.y)); }
float disc_at(vec2 p, vec2 middle, float r, float soft) { return 1 - ramp(r - soft, r + soft, glm::length(p - middle)); }

// 21 cm x 29.7 cm; p in metres from its middle.
vec3 notice(int k, vec2 p)
{
    constexpr float pixel = 0.21f / kNoticeWide;
    const uint32_t seed = 3100 + 40 * static_cast<uint32_t>(k);
    const Ink& i = kInks[static_cast<size_t>((k * 5 + k / 8) % 6)];
    const int turn_of = k / kKinds;             // the first of its kind, the second, ...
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
    case 2: {       // cheap, today only
        static constexpr vec3 grounds[] = {{0.66f, 0.46f, 0.030f}, {0.030f, 0.19f, 0.12f}, {0.46f, 0.030f, 0.024f}, {0.62f, 0.60f, 0.54f}, {0.030f, 0.085f, 0.28f}};
        const bool dark_on_light = turn_of == 0 || turn_of == 3;
        c = grounds[turn_of];
        for (int n = 0; n < 2; ++n) mark(ink(glyph(static_cast<int>(mixed(seed, static_cast<uint32_t>(n)) % 14)), (p - vec2(-0.049f + 0.098f * static_cast<float>(n), 0.055f)) / 0.088f, 0.21f, 0.012f), dark_on_light ? i.loud : vec3(0.67f, 0.65f, 0.58f));
        mark(inside(p, {0, -0.068f}, {0.092f, 0.036f}, pixel), dark_on_light ? vec3(0.45f, 0.028f, 0.020f) : vec3(0.64f, 0.46f, 0.040f));
        mark(line(-0.068f, -0.078f, 0.092f, 0.048f, 3, 0.20f), dark_on_light ? vec3(0.67f, 0.65f, 0.60f) : vec3(0.05f, 0.02f, 0.015f));
        mark(line(-0.126f, -0.085f, 0.090f, 0.016f, 4), dark_on_light ? vec3(0.05f, 0.03f, 0.02f) : vec3(0.62f, 0.60f, 0.52f));
        break;
    }
    case 3:         // somebody has written it by hand, on squared paper
        c = vec3(0.70f, 0.70f, 0.66f);
        mark(0.35f * std::max(ramp(0.44f, 0.49f, std::abs(glm::fract(p.x / 0.010f) - 0.5f)), ramp(0.44f, 0.49f, std::abs(glm::fract(p.y / 0.010f) - 0.5f))), vec3(0.32f, 0.42f, 0.55f));
        for (int row = 0; row < 6; ++row) {
            const float y = 0.105f - 0.038f * static_cast<float>(row) + 0.10f * p.x * 0.35f + 0.0015f * std::sin(p.x * 60 + static_cast<float>(row));
            const float to = row == 5 ? 0.0f : 0.070f + 0.020f * static_cast<float>(mixed(seed, 50 + static_cast<uint32_t>(row)) % 100) / 100;
            mark(0.92f * writing(p, y, -0.088f, to, row == 0 ? 0.031f : 0.022f, seed + 20 + static_cast<uint32_t>(row), pixel, 0.11f), turn_of % 3 == 0 ? vec3(0.020f, 0.035f, 0.16f) : turn_of % 3 == 1 ? vec3(0.36f, 0.028f, 0.022f) : vec3(0.030f));
        }
        break;
    case 4: {       // has anybody seen this cat? At the foot strips with a number, some torn off already
        c = vec3(0.70f, 0.69f, 0.66f);
        mark(line(0.123f, -0.088f, 0.092f, 0.033f, 1, 0.21f), vec3(0.44f, 0.028f, 0.020f));
        const vec2 q = (p - vec2(0, 0.032f)) / 0.055f;
        mark(inside(q, {0, 0}, {1.35f, 1.12f}, 0.02f), glm::mix(vec3(0.19f, 0.21f, 0.22f), vec3(0.36f, 0.36f, 0.33f), saturate(0.5f + 0.4f * q.y)));
        const float body = glm::length((q - vec2(0.12f, -0.62f)) * vec2(1.35f, 0.95f)) - 0.62f, head = glm::length(q - vec2(-0.12f, 0.20f)) - 0.40f;
        const auto ear = [&](float x) { const vec2 e = q - vec2(x, 0.50f); return std::max(std::abs(e.x) * 1.7f + e.y * 0.8f - 0.24f, -e.y - 0.12f); };
        if (q.y > -1.12f) mark(1 - ramp(-0.02f, 0.02f, std::min({body, head, ear(-0.36f), ear(0.12f)})), std::array<vec3, 4>{vec3(0.028f, 0.026f, 0.025f), {0.42f, 0.24f, 0.09f}, {0.56f, 0.55f, 0.52f}, {0.15f, 0.13f, 0.12f}}[static_cast<size_t>(turn_of % 4)]);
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
        static constexpr vec3 darks[] = {{0.030f, 0.022f, 0.060f}, {0.10f, 0.020f, 0.016f}, {0.020f, 0.060f, 0.055f}, {0.60f, 0.57f, 0.48f}}, lights[] = {{0.62f, 0.30f, 0.05f}, {0.58f, 0.52f, 0.36f}, {0.62f, 0.60f, 0.52f}, {0.36f, 0.028f, 0.030f}};
        const vec3 dark = darks[turn_of % 4], light = lights[turn_of % 4];
        c = dark;
        if (turn_of % 2) {          // not a record but a face behind a horn
            for (int n = 0; n < 3; ++n) mark(ink(ring_of_letters(n), (p - vec2(0, 0.040f)) / (0.150f - 0.030f * static_cast<float>(n)), 0.055f, 0.02f), light);
            mark(ink(glyph(static_cast<int>(mixed(seed, 77) % 14)), (p - vec2(0, 0.040f)) / 0.075f, 0.20f, 0.015f), light);
            mark(line(-0.085f, -0.092f, 0.095f, 0.042f, 2, 0.20f), light), mark(line(-0.126f, -0.085f, 0.090f, 0.015f, 3), light);
            break;
        }
        const float r = glm::length(p - vec2(0, 0.028f));
        mark(1 - ramp(0.074f - pixel, 0.074f + pixel, r), light);
        mark((1 - ramp(0.060f, 0.0605f, r)) * ramp(-0.2f, 0.2f, std::sin(r * 1500)), dark);
        mark(1 - ramp(0.021f, 0.0215f, r), turn_of == 0 ? vec3(0.46f, 0.030f, 0.040f) : vec3(0.020f, 0.13f, 0.16f));
        mark(line(-0.085f, -0.092f, 0.095f, 0.042f, 2, 0.20f), vec3(0.70f, 0.66f, 0.56f));
        mark(line(-0.126f, -0.085f, 0.090f, 0.015f, 3), light);
        break;
    }
    case 6:         // what is not allowed here
        c = vec3(0.71f, 0.71f, 0.69f);
        mark(inside(p, {0, 0.122f}, {0.105f, 0.0265f}, pixel), std::array<vec3, 3>{vec3(0.025f, 0.10f, 0.30f), {0.030f, 0.17f, 0.10f}, {0.44f, 0.028f, 0.022f}}[static_cast<size_t>(turn_of % 3)]);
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

// ---- Flags: their measures

constexpr int kFlags = 8;
constexpr float kFlagSways = 0.16f;     // its foot is taken along by 20 cm in the strongest gust (base/sway.h)
constexpr float kFlagWide = 0.45f, kFlagHigh = 1.50f, kFlagTop = 2.16f;

// ---- Paper as a shape -----------------------------------------------------------------------

struct Rect {
    vec2 middle, half;
};
struct Print {
    vec2 size, corner, opposite;        // metres; on the sheet
    bool round = false;
};
Print a_notice(int k) { const float x = kNoticeWide * static_cast<float>(k % 12), y = kNoticeRow * static_cast<float>(k / 12); return {{0.21f, 0.297f}, on_sheet(x + 1.5f, y + 1.5f), on_sheet(x + kNoticeWide - 1.5f, y + kNoticeRow - 1.5f)}; }
Print a_sticker(int k) { const float x = 128.0f * static_cast<float>(k); return {{0.075f, 0.075f}, on_sheet(x + 5, kStickerTop + 5), on_sheet(x + 123, kStickerTop + 123), true}; }
Print a_slip(int k) { const float x = 128.0f * static_cast<float>(k % 16), y = kSlipTop + 64.0f * static_cast<float>(k / 16); return {{0.145f, 0.0725f}, on_sheet(x + 1, y + 1), on_sheet(x + 127, y + 63)}; }

// What sticks lies a little above the next. loose: how far one of its lower corners, or without tape an upper one, stands off; 0: glued down.
MeshData paper(const Print& what, float scale, Rng& own, float loose, bool taped)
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
    if (loose <= 0) return picture(size.x, size.y, what.corner, what.opposite);
    const bool left = own.next() % 2, below = own.next() % 4 != 0 || taped;
    const float slack = own.in(0.001f, 0.005f);
    return sheet(3, 3, [=](float u, float v) {
        const float a = left ? 1 - u : u, b = below ? 1 - v : v;
        return vec3((u - 0.5f) * size.x, (v - 0.5f) * size.y, 0.0006f + loose * std::pow(saturate((a + b - 0.9f) / 1.1f), 1.7f) + slack * u * (1 - u) * 4 * v * (1 - v));
    }, [=](float u, float v) { return glm::mix(what.corner, what.opposite, vec2(u, 1 - v)); });
}
// What stays on a wall when somebody has torn a paper off: a corner of it, with two edges that are straight and one that is not, or its upper edge.
MeshData torn(vec2 half, int plain, Rng& own)
{
    MeshData m;
    const vec2 uv = on_sheet(128.0f * static_cast<float>(plain) + 64, kPlainTop + 22);
    const bool strip = own.next() % 3 == 0, left = own.next() % 2, up = strip || own.next() % 4;
    constexpr int kTears = 7;
    const auto vertex = [&](vec2 p) { m.vertices.push_back({{left ? p.x : -p.x, up ? p.y : -p.y, 0}, {0, 0, 1}, uv + p * 0.05f}); };
    // Two rows: along the edge that stayed, and along the tear.
    for (int i = 0; i <= kTears; ++i) {
        const float u = static_cast<float>(i) / kTears, deep = strip ? 0.45f : 1.9f * std::pow(1 - u, 1.4f);
        const float x = (2 * u - 1) * half.x;
        vertex({x, half.y}), vertex({x, half.y * (1 - std::clamp(deep * own.in(0.70f, 1.15f), 0.03f, 1.95f))});
    }
    for (uint32_t i = 0; i < kTears; ++i) for (const uint32_t at : {0u, 1u, 2u, 2u, 1u, 3u}) m.indices.push_back(2 * i + at);
    if (left != up) for (size_t i = 0; i < m.indices.size(); i += 3) std::swap(m.indices[i + 1], m.indices[i + 2]);
    return m;
}

// ---- Which print hangs where ----------------------------------------------------------------

// book-begin: no-print-twice
// Whoever walks there remembers a print as well as a sign. So no print hangs twice within 15 m, and two that look alike, two cats or two concerts, not side by side.
struct Hung {
    int print;
    vec2 where;
};
std::vector<Hung> hung;
constexpr float kPrintsApart = 15.4f, kKindsApart = 2.5f;
using Kinds = std::initializer_list<int>;
constexpr Kinds kOfShops = {0, 1, 2, 6}, kOfWalls = {3, 4, 5, 7, 6};
int fresh_notice(vec2 where, Kinds kinds, Rng& own)        // -1: none is left here
{
    const int from = static_cast<int>(own.next() % kNotices);
    for (int i = 0; i < kNotices; ++i) {
        const int k = (from + i * 7) % kNotices;
        if (std::ranges::find(kinds, k % kKinds) == kinds.end()) continue;
        if (std::ranges::any_of(hung, [&](const Hung& h) { const float apart = glm::distance(h.where, where); return (h.print == k && apart < kPrintsApart) || (h.print % kKinds == k % kKinds && apart < kKindsApart); })) continue;
        hung.push_back({k, where});
        return k;
    }
    return -1;
}
// book-end: no-print-twice

// ---- Where it goes --------------------------------------------------------------------------

// A flat place, seen from the street: x along the front, y up, `z` out of the wall.
struct Board {
    vec2 low, high;
    float z;
    bool glass;
    std::vector<Rect> taken = {};
    // lap: so many metres of it may lie on what hangs there already.
    bool room(vec2 middle, vec2 half, float lap = -0.012f)
    {
        if (middle.x - half.x < low.x || middle.x + half.x > high.x || middle.y - half.y < low.y || middle.y + half.y > high.y) return false;
        if (std::ranges::any_of(taken, [&](const Rect& r) { const vec2 d = glm::abs(r.middle - middle) - r.half - half; return std::max(d.x, d.y) < -lap; })) return false;
        taken.push_back({middle, half});
        return true;
    }
};
struct Way {                // how somebody puts a paper up
    float scale = 1, height = 1.55f, spread = 0.2f;
    float loose = 0, lap = -0.012f;
    bool taped = false, old = false;
};
struct Hand {               // somebody who puts papers up
    Parts& parts;
    Rng& own;
    mat4 place;             // of the front, in the town
    int layer = 0;

    int any(int count) { return static_cast<int>(own.next() % static_cast<uint32_t>(count)); }
    bool coin(float share) { return own.unit() < share; }
    float crooked(bool glass) { return coin(0.12f) ? own.in(-9, 9) : own.in(-1, 1) * (glass ? 2.0f : 3.5f); }
    vec2 in_town(vec2 on_board) const { const glm::vec4 p = place * glm::vec4(on_board, 0, 1); return {p.x, p.z}; }

    void put_up(const Print& what, const Board& board, vec2 middle, const Way& way, float askew)
    {
        const char* material = board.glass ? "prints on glass" : way.old ? "prints bleached" : "prints";
        const mat4 here = at(middle.x, middle.y, board.z + 0.0006f * static_cast<float>(++layer)) * turn(askew, {0, 0, 1});
        put(parts, material, paper(what, way.scale, own, board.glass ? 0.0f : way.loose, way.taped), here);
        if (!way.taped) return;
        const vec2 half = what.size * way.scale / 2.0f;
        const float over = !board.glass && way.loose > 0 ? 0.0015f : 0.0003f;       // between two layers, never level with one
        for (const float s : {-1.0f, 1.0f}) if (!coin(0.12f)) put(parts, "tape", picture(own.in(0.035f, 0.055f), 0.018f), here * at(s * (half.x - own.in(0, 0.012f)), half.y - own.in(0, 0.010f), over) * turn(s * own.in(15, 65), {0, 0, 1}));
    }
    // Tries a few places near the height at which one reads.
    bool find(Board& board, vec2 half, const Way& way, vec2& middle)
    {
        for (int tries = 0; tries < 16; ++tries) {
            middle = {own.in(board.low.x + half.x, std::max(board.high.x - half.x, board.low.x + half.x + 0.001f)), way.height + 0.5f * (own.in(-1, 1) + own.in(-1, 1)) * way.spread};
            if (board.room(middle, half, way.lap)) return true;
        }
        return false;
    }
    void notice(Board& board, Kinds kinds, const Way& way)
    {
        vec2 middle;
        if (!find(board, a_notice(0).size * way.scale / 2.0f, way, middle)) return;
        if (const int k = fresh_notice(in_town(middle), kinds, own); k >= 0) put_up(a_notice(k), board, middle, way, crooked(board.glass));
        else board.taken.pop_back();
    }
    void small(Board& board, const Print& what, const Way& way)
    {
        vec2 middle;
        if (find(board, what.size * way.scale / 2.0f, way, middle)) put_up(what, board, middle, way, what.round ? own.in(-40, 40) : crooked(board.glass));
    }
    void rest(Board& board, const Way& way)         // of what somebody has torn off
    {
        const vec2 half(own.in(0.06f, 0.11f), own.in(0.07f, 0.15f));
        vec2 middle;
        if (find(board, half, {.height = way.height, .spread = way.spread, .lap = 0.2f}, middle)) put(parts, "prints bleached", torn(half, any(11), own), at(middle.x, middle.y, board.z + 0.0006f * static_cast<float>(++layer)));
    }
};

// The glass of a shop, or its door: hours where one looks for them, prices along the lower edge, one loud paper, stickers by the door. By somebody in a hurry.
void on_glass(Hand& hand, std::vector<Board>& panes, size_t door)
{
    Board& at_door = panes[door];
    hand.notice(at_door, {0}, {.height = 1.50f, .spread = 0.12f, .taped = true});
    if (hand.coin(0.7f)) hand.notice(at_door, {6}, {.scale = 0.7f, .height = 1.18f, .spread = 0.10f, .taped = true});
    for (int i = 1 + hand.any(5); i > 0; --i) hand.small(at_door, a_sticker(hand.any(kStickers)), {.scale = hand.own.in(0.7f, 1.4f), .height = 1.04f, .spread = 0.30f});
    for (size_t i = 0; i < panes.size(); ++i) {
        if (i == door) continue;
        Board& pane = panes[i];
        const int kind = hand.any(4);
        const float row = pane.low.y + hand.own.in(0.08f, 0.16f), slope = hand.own.in(-0.012f, 0.012f), full = hand.own.in(0.55f, 0.95f);
        for (float x = pane.low.x + 0.12f; x < pane.high.x - 0.10f; x += hand.own.in(0.165f, 0.30f)) {
            if (!hand.coin(full)) continue;
            const vec2 middle(x, row + slope * (x - pane.low.x) + hand.own.in(-0.014f, 0.014f));
            if (pane.room(middle, {0.076f, 0.040f}, 0.004f)) hand.put_up(a_slip((hand.coin(0.8f) ? kind : hand.any(4)) + 4 * hand.any(8)), pane, middle, {}, hand.crooked(true));
        }
        if (hand.coin(0.8f)) hand.notice(pane, {2}, {.scale = hand.own.in(1.1f, 1.7f), .height = 1.62f, .spread = 0.35f, .taped = true});
        if (hand.coin(0.8f)) hand.notice(pane, {1}, {.height = 1.52f, .spread = 0.25f, .taped = true});
        for (int n = hand.any(3); n > 0; --n) hand.notice(pane, {3, 4, 5, 7}, {.scale = hand.own.in(0.75f, 1.05f), .height = 1.45f, .spread = 0.40f, .lap = 0.03f, .taped = true});
        for (int n = hand.any(4); n > 0; --n) hand.small(pane, a_sticker(hand.any(kStickers)), {.scale = hand.own.in(0.8f, 1.3f), .height = 1.20f, .spread = 0.35f});
    }
}
// A bare wall: what has been put up there without asking. Many stay clean, and somewhere it has become the place for it. more: shutters are down for years.
void on_wall(Hand& hand, Board& wall, float more = 0)
{
    const float wide = wall.high.x - wall.low.x, chance = hand.own.unit() + more;
    const auto any_way = [&] { return Way{.scale = hand.own.in(0.75f, 1.2f), .height = 1.55f, .spread = 0.42f, .loose = hand.coin(0.35f) ? hand.own.in(0.018f, 0.045f) : hand.own.in(0.001f, 0.008f), .taped = hand.coin(0.5f)}; };
    const auto stickers = [&](int count) { for (; count > 0; --count) hand.small(wall, a_sticker(hand.any(kStickers)), {.scale = hand.own.in(0.6f, 1.5f), .height = 1.35f, .spread = 0.55f}); };
    if (chance < 0.35f) return;
    if (chance > 0.92f && wide > 0.75f) {               // layer over layer, around a place that somebody chose once
        const float height = hand.own.in(1.40f, 1.60f);
        for (int i = 0; i < 4; ++i) hand.rest(wall, {.height = height, .spread = 0.45f});
        for (int i = 0; i < 5; ++i) hand.notice(wall, kOfWalls, {.scale = hand.own.in(0.8f, 1.2f), .height = height, .spread = 0.40f, .lap = 0.13f, .old = true});
        for (int i = 0; i < 5; ++i) hand.notice(wall, kOfWalls, {.scale = hand.own.in(0.8f, 1.1f), .height = height, .spread = 0.42f, .lap = 0.08f, .taped = hand.coin(0.5f)});
        for (int i = 0; i < 4; ++i) hand.small(wall, a_slip(hand.any(kSlips)), {.scale = hand.own.in(0.8f, 1.1f), .height = height, .spread = 0.50f, .lap = 0.03f, .old = hand.coin(0.5f)});
        stickers(6);
        return;
    }
    const bool some = chance > 0.72f && wide > 0.5f;
    for (int i = some ? 3 : hand.any(3); i > 0; --i) hand.rest(wall, {.height = 1.5f, .spread = 0.45f});
    if (some) for (int i = 0; i < 2; ++i) hand.notice(wall, kOfWalls, {.scale = hand.own.in(0.8f, 1.1f), .height = 1.52f, .spread = 0.35f, .lap = 0.02f, .old = true});
    for (int i = some ? 3 + hand.any(2) : 1 + hand.any(2); i > 0; --i) hand.notice(wall, kOfWalls, any_way());
    stickers(some ? 2 + hand.any(4) : hand.any(4));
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
            // Of a ginkgo, as in the lane: fans with a notch. They lie closest where the first has got stuck.
            for (int i = 0; i < count; ++i) {
                const float out = own.in(-1, 1), large = own.in(0.026f, 0.042f), curl = own.in(0.001f, 0.010f), wide = own.in(1.7f, 2.3f);
                const mat4 here = at(out * std::abs(out) * spread, 0.0022f + 0.0007f * static_cast<float>(i), own.in(-0.075f, 0.055f)) * turn_y(own.in(0, 360)) * turn(own.in(-7, 7), {1, 0, 0});
                put(parts, i % 5 == 4 ? "leaf brown" : "leaf yellow", sheet(6, 1, [=](float u, float v) {
                    const float a = (u - 0.5f) * wide, r = v * large * (1 - 0.22f * std::exp(-std::pow((u - 0.5f) * 9, 2.0f)));
                    return vec3(std::sin(a) * r, curl * v * (0.4f + std::abs(u - 0.5f)), -std::cos(a) * r);
                }, [](float u, float v) { return vec2(u, v); }), here, 80);
                put(parts, "stem", rod({0, 0.0006f, 0}, {0.004f, 0.0006f, large * 0.75f}, 0.0007f, 3), here);
            }
        };
        switch (kind) {
        case 0: lying(alley::can(3, 0.031f, 0.115f, 10), "cans", {-0.05f, 0}, 25, 0.031f), leaves(5, 0.25f); break;
        case 1: scrap({0, 0}, 0.13f, 0), ends(4, 0.22f); break;
        case 2:         // a bottle that somebody has not finished
            lying(turned({{0, 0, true}, {0.030f, 0.003f, true}, {0.032f, 0.05f}, {0.030f, 0.12f}, {0.013f, 0.165f}, {0.013f, 0.18f, true}, {0, 0.18f}}, 10, 2, 1, 0.2f), "glass green", {0.04f, 0.01f}, -14, 0.032f), leaves(3, 0.2f);
            break;
        case 3: leaves(13, 0.50f), ends(2, 0.3f); break;
        case 4:         // a paper cup, trodden on
            put(parts, "porcelain", moved(turned({{0, 0, true}, {0.028f, 0, true}, {0.040f, 0.095f, true}, {0.037f, 0.093f, true}, {0.026f, 0.004f, true}, {0, 0.004f}}, 12, 1, 1, 0.2f), glm::scale(mat4(1), vec3(1, 1, 0.55f))), at(0, 0.017f, 0) * turn_y(60) * turn(90, {0, 0, 1}));
            scrap({0.16f, 0.02f}, 0.07f, 13), ends(3, 0.2f);
            break;
        default: lying(alley::can(1, 0.031f, 0.115f, 10), "cans", {0.10f, 0.01f}, 70, 0.031f), scrap({-0.10f, 0}, 0.10f, 4), ends(5, 0.3f);
        }
    });
}

// ---- On the pavement ------------------------------------------------------------------------------

int flag_pole()             // a foot full of water, a rod, and an arm above that holds the cloth
{
    return once("flag pole", [](Parts& parts) {
        put(parts, "plastic pale", rounded_box({0.34f, 0.11f, 0.34f}, 0.02f, {1.0f, Grain::None, {0.3f, 0.6f}}), at(0, 0.055f, 0));
        put(parts, "porcelain", rod({0, 0.10f, 0}, {0, kFlagTop + 0.05f, 0}, 0.0115f, 8));
        put(parts, "porcelain", rod({-0.012f, kFlagTop + 0.012f, 0}, {kFlagWide + 0.03f, kFlagTop + 0.012f, 0}, 0.007f, 6));
    });
}
int flag_cloth(int kind)    // hangs from y = 0 down, turned over: what hangs is an axis that points to the ground (base/sway.h)
{
    return once(std::format("flag {}", kind), [&](Parts& parts) {
        const float u = 0.125f * static_cast<float>(kind), wave = 1.3f * static_cast<float>(kind);
        put(parts, "flags", sheet(4, 9, [=](float a, float b) {
            const float down = 1 - b, bow = 0.020f * down * std::sin(3.0f * down + 2.2f * a + wave) + 0.010f * std::sin(6.5f * a + wave) * down;
            return vec3(0.012f + a * kFlagWide, down * kFlagHigh, bow);
        }, [=](float a, float b) { return vec2(u + 0.004f + 0.117f * a, 0.996f - 0.992f * b); }), mat4(1), 80);
        for (int i = 0; i < 2; ++i) put(parts, "porcelain", block({0.030f, 0.024f, 0.004f}), at(0.003f, 0.08f + 0.22f * static_cast<float>(i), 0));      // loops around the rod; the lower ones came off long ago, so its foot can swing
    });
}
// Stickers around a concrete pole, above its yellow sleeve, one over the other.
int pole_stickers(int kind, vec2 where)
{
    return once(std::format("stickers around a pole, {}", kind), [&](Parts& parts) {
        Rng own(9700 + static_cast<uint64_t>(kind));
        const auto around = [&](const Print& what, float scale, float angle, float y, float out) {
            const vec2 size = what.size * scale;
            const float r = 0.1424f + out, turn_by = size.x / r;
            put(parts, "prints", sheet(14, 1, [=](float u, float v) { const float a = glm::radians(angle) + (u - 0.5f) * turn_by; return vec3(r * std::sin(a), y + (v - 0.5f) * size.y, r * std::cos(a)); }, [=](float u, float v) { return glm::mix(what.corner, what.opposite, vec2(u, 1 - v)); }), mat4(1), 80);
        };
        float out = 0.0004f;
        for (int i = static_cast<int>(own.next() % 4); i > 0; --i) if (const int k = fresh_notice(where, kOfWalls, own); k >= 0) around(a_notice(k), own.in(0.75f, 1.0f), own.in(0, 360), own.in(1.74f, 2.05f), out += 0.0009f);
        for (int i = 1 + static_cast<int>(own.next() % 5); i > 0; --i) around(a_slip(static_cast<int>(own.next() % kSlips)), own.in(0.6f, 0.9f), own.in(0, 360), own.in(1.62f, 2.15f), out += 0.0009f);
    });
}

// ---- What has been waiting for a place ------------------------------------------------------------

struct ShopFront {
    mat4 place;
    Shop shop;
    int variant;
    float width;
};
std::vector<ShopFront> fronts;
// What stays free: the kerb before the workshop in the long street, the pavement behind it and a metre of its floor. Somebody unloads there. x from .. to, z from .. to.
constexpr float kKept[][4] = {{40.0f, 43.8f, -70.0f, -66.0f}};

std::vector<PeopleWay> ways;
constexpr float kElbows = 0.35f, kFaces = 0.50f;       // metres that somebody needs on each side; that cloth in the wind keeps away from them
bool is_free(vec2 where, float radius)
{
    if (std::ranges::any_of(ways, [&](const PeopleWay& way) { return distance_to(way, where) < radius + kElbows; })) return false;
    if (std::ranges::any_of(standing, [&](const vec3& s) { return glm::distance(vec2(s), where) < s.z + radius; })) return false;
    return std::ranges::none_of(kKept, [&](const auto& k) { return where.x > k[0] - radius && where.x < k[1] + radius && where.y > k[2] - radius && where.y < k[3] + radius; });
}
// Puts it down if nothing is there. x: along the front, z: out from the wall.
bool put_down(const char* name, int mesh, const mat4& front_place, float x, float z, float angle, float radius, const mat4& more = mat4(1), float reach = 0)       // reach: how far cloth hangs out along its x axis
{
    const mat4 here = front_place * at(x, kPave, z) * turn_y(angle) * more;
    const vec2 where(here[3].x, here[3].z);
    if (!is_free(where, radius)) return false;
    for (float along = 0; along <= reach; along += 0.05f) {
        const glm::vec4 cloth = here * glm::vec4(along, 0, 0, 1);
        if (std::ranges::any_of(ways, [&](const PeopleWay& way) { return distance_to(way, {cloth.x, cloth.z}) < kFaces; })) return false;
    }
    standing.push_back({where, radius});
    file().node(name, mesh, here);
    return true;
}

}   // namespace

std::vector<vec3> standing, posts;

// ---- What others call ---------------------------------------------------------------------------

bool read_people(const std::filesystem::path& file) { return ways_of_people(file, ways); }

void small_pictures()
{
    save_color("town_prints.jpg", kSheetWide, kSheetHigh, [](int px, int py) {
        const float x = static_cast<float>(px) + 0.5f, y = static_cast<float>(py) + 0.5f;
        vec3 c;
        if (y < kStickerTop) {
            const int column = std::min(static_cast<int>(x / kNoticeWide), 11), row = std::min(static_cast<int>(y / kNoticeRow), 2);
            const vec2 q(x / kNoticeWide - static_cast<float>(column), y / kNoticeRow - static_cast<float>(row));
            c = notice(column + 12 * row, (vec2(0.5f, 0.5f) - vec2(1 - q.x, q.y)) * vec2(0.21f, 0.297f));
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
    // Eight flags side by side, each 45 cm x 1.5 m: a name from top to bottom, a picture above or below it.
    save_color("town_flags.jpg", 1024, 512, [](int px, int py) {
        const int k = px / 128;
        const vec2 p(((static_cast<float>(px) + 0.5f) / 128 - static_cast<float>(k) - 0.5f) * kFlagWide, (0.5f - (static_cast<float>(py) + 0.5f) / 512) * kFlagHigh);     // metres from the middle
        const Ink& i = kInks[static_cast<size_t>(k * 5 % 6)];
        const vec3 ground = k % 4 == 1 ? i.mark * 1.5f + 0.02f : k % 4 == 3 ? i.paper : i.loud * 1.15f, light = k % 4 == 3 ? i.loud : vec3(0.68f, 0.65f, 0.56f);
        vec3 c = ground;
        const bool picture_above = k % 2 == 0;
        const float at_picture = picture_above ? 0.53f : -0.53f, first = picture_above ? 0.18f : 0.52f;
        const float disc = 1 - ramp(0.168f, 0.172f, glm::length(p - vec2(0, at_picture)));
        const auto drawing = k % 4 == 0 ? alley::bowl_picture() : k % 4 == 1 ? alley::fish_picture() : k % 4 == 2 ? alley::umbrella_picture() : glyph(3 * k);
        c = glm::mix(c, glm::mix(light, ground, ink(drawing, (p - vec2(0, at_picture)) / 0.25f, 0.10f, 0.02f)), disc);
        for (int n = 0; n < 3; ++n) c = glm::mix(c, light, ink(glyph(k * 5 + n * 4 + 1), (p - vec2(0, first - 0.345f * static_cast<float>(n))) / 0.33f, 0.17f, 0.012f));
        c = glm::mix(c, light, (1 - ramp(0.006f, 0.009f, std::abs(std::abs(p.y) - 0.722f))));
        // The sun has been at its upper part.
        return glm::clamp(glm::mix(c, vec3(glm::dot(c, vec3(0.3f, 0.6f, 0.1f))), 0.16f + 0.10f * p.y) * (1 + 0.07f * fbm2(vec2(px, py) * 0.02f, 0, 0, 4, 4400)), vec3(0.018f), vec3(0.67f));
    }, 91);
}
void small_materials()
{
    ModelFile& f = file();
    // The sun takes the colour of paper within a summer.
    f.years["prints"] = {0.45f, 0.10f}, f.years["prints bleached"] = {0.90f, 0.80f};
    f.porosity["prints"] = f.porosity["prints bleached"] = 0.8f;
    f.material({.name = "prints bleached", .color = vec3(1.0f, 0.97f, 0.90f), .roughness = 0.85f, .base = "town_prints.jpg", .both_sides = true});
    f.material({.name = "prints", .roughness = 0.75f, .base = "town_prints.jpg", .both_sides = true});
    f.material(thin({.name = "flags", .roughness = 0.85f, .base = "town_flags.jpg", .both_sides = true}, 0.30f));
    f.soft.insert({"flags", "leaf brown"});
    f.material({.name = "leaf brown", .color = vec3(0.20f, 0.105f, 0.035f), .roughness = 0.6f, .both_sides = true});
    f.material(thin({.name = "prints on glass", .roughness = 0.6f, .base = "town_prints.jpg", .both_sides = true}, 0.25f));      // by night the shop shines through
}

namespace {
// Each front and each wall has papers of its own.
void hang_up(const std::string& name, const mat4& place, uint64_t seed, const std::function<void(Hand&)>& put_up)
{
    Parts parts;
    Rng own(seed);
    Hand hand{parts, own, place};
    put_up(hand);
    if (!parts.empty()) file().node("small things", once(name, [&](Parts& all) { all = parts; }), place);
}
}   // namespace

void dress_front(const mat4& place, Shop shop, int variant, float width)
{
    fronts.push_back({place, shop, variant, width});
    const float s = variant % 2 ? -1.0f : 1.0f;             // as in fronts.cpp: which way round the shop is
    const auto things = [&](const std::function<void(Hand&)>& put_up) { hang_up(std::format("small things, front {}", fronts.size()), place, 30000 + fronts.size(), put_up); };
    constexpr float pane = -0.1105f;
    switch (shop) {
    case Shop::Laundry:
        things([&](Hand& hand) {
            std::vector<Board> panes = {{{-2.12f, 0.92f}, {-0.60f, 2.10f}, pane, true}, {{-0.50f, 0.90f}, {0.50f, 1.90f}, pane, true}, {{0.60f, 0.92f}, {2.12f, 2.10f}, pane, true}};
            panes[0].taken.push_back({{-1.35f, 1.75f}, {0.17f, 0.17f}});       // the fish is there already
            on_glass(hand, panes, 1);
        });
        break;
    case Shop::Chemist:
        things([&](Hand& hand) {
            std::vector<Board> panes = {{{-2.42f, 0.92f}, {-1.00f, 2.15f}, pane, true}, {{-0.90f, 0.90f}, {-0.16f, 1.90f}, pane, true}, {{0.16f, 0.90f}, {0.90f, 1.20f}, pane, true}, {{1.00f, 0.92f}, {2.42f, 2.15f}, pane, true}};
            panes[0].taken.push_back({{-1.70f, 1.55f}, {0.24f, 0.33f}}), panes[3].taken.push_back({{1.72f, 1.50f}, {0.24f, 0.33f}});
            on_glass(hand, panes, 1);
        });
        break;
    case Shop::Lamps:       // its window is for the lamps
        things([&](Hand& hand) {
            std::vector<Board> panes = {{{0.56f, 0.90f}, {1.72f, 1.85f}, pane, true}};
            on_glass(hand, panes, 0);
        });
        break;
    case Shop::Noodles: things([&](Hand& hand) { Board below{{-s * 0.88f - 0.93f, 0.18f}, {-s * 0.88f + 0.93f, 0.94f}, -0.0185f, false};
                for (int i = 1 + hand.any(3); i > 0; --i) hand.notice(below, {1, 2, 0}, {.scale = hand.own.in(0.8f, 1.05f), .height = 0.60f, .spread = 0.18f, .loose = hand.own.in(0.002f, 0.02f), .taped = true});
                if (hand.coin(0.5f)) hand.small(below, a_sticker(hand.any(kStickers)), {.height = 0.55f, .spread = 0.3f}); }); break;
    case Shop::Tea: things([&](Hand& hand) { Board below{{-s * 0.74f - 1.28f, 0.14f}, {-s * 0.74f + 1.28f, 0.60f}, -0.0385f, false};
                hand.notice(below, {1}, {.scale = 0.9f, .height = 0.37f, .spread = 0.06f, .loose = 0.004f, .taped = true}); }); break;
    case Shop::Shutter: things([&](Hand& hand) { Board down{{-1.35f, 0.75f}, {1.35f, 2.05f}, -0.1285f, false};
                on_wall(hand, down, 0.15f); }); break;
    case Shop::ShutterPair:
        things([&](Hand& hand) { for (const float side : {-1.0f, 1.0f}) {
                Board down{{side * 0.86f - 0.70f, 0.75f}, {side * 0.86f + 0.70f, 2.0f}, -0.1285f, false};
                on_wall(hand, down, 0.10f);
            } });
        break;
    case Shop::Door: things([&](Hand& hand) { Board leaf{{-0.33f, 1.24f}, {0.30f, 1.86f}, -0.1305f, false};
                if (hand.coin(0.5f)) hand.notice(leaf, {6, 3}, {.scale = 0.62f, .height = 1.60f, .spread = 0.12f, .loose = hand.own.in(0.001f, 0.02f), .taped = true});
                for (int i = hand.any(4); i > 0; --i) hand.small(leaf, a_sticker(hand.any(kStickers)), {.scale = hand.own.in(0.7f, 1.3f), .height = 1.5f, .spread = 0.35f}); }); break;
    case Shop::Books:       // what a box costs, on each box
        things([&](Hand& hand) { for (int i = 0; i < 4; ++i) hand.put_up(a_slip(1 + 4 * hand.any(8)), {{-2, 0}, {2, 2}, 0.5445f, false}, {-1.35f + 0.90f * static_cast<float>(i) + hand.own.in(-0.2f, 0.2f), 0.795f}, {.scale = 0.95f}, hand.crooked(false)); });
        break;
    case Shop::Grocer:      // loud papers on a string below the lintel
        things([&](Hand& hand) {
            put(hand.parts, "cable", rod({-2.1f, 2.40f, 0.03f}, {2.1f, 2.40f, 0.03f}, 0.0025f, 4));
            for (int i = 0; i < 9; ++i) {
                if (hand.any(6) == 0) continue;
                const float x = -1.85f + 0.462f * static_cast<float>(i) + hand.own.in(-0.05f, 0.05f);
                const int loud = i % 3 == 1 ? fresh_notice(hand.in_town({x, 0}), {2}, hand.own) : -1;
                const Print what = loud >= 0 ? a_notice(loud) : a_slip(hand.any(kSlips));
                const float scale = loud >= 0 ? hand.own.in(1.0f, 1.3f) : hand.own.in(1.5f, 2.0f);
                hand.put_up(what, {{-3, 0}, {3, 3}, 0.034f, false}, {x, 2.392f - what.size.y * scale / 2}, {.scale = scale}, hand.own.in(-2.5f, 2.5f));
            }
        });
        break;
    case Shop::Garage: things([&](Hand& hand) { Board above{{-1.85f, 2.10f}, {1.85f, 2.66f}, -0.1485f, false};
                hand.notice(above, {0, 6}, {.height = 2.36f, .spread = 0.1f, .loose = 0.003f});
                for (int i = 2 + hand.any(3); i > 0; --i) hand.small(above, a_sticker(hand.any(kStickers)), {.scale = hand.own.in(0.9f, 1.8f), .height = 2.35f, .spread = 0.3f}); }); break;
    case Shop::Bar: things([&](Hand& hand) { Board beside{{-0.64f, 1.05f}, {-0.33f, 1.85f}, -0.1735f, false};
                if (hand.coin(0.6f)) hand.notice(beside, {5, 0}, {.scale = 0.9f, .height = 1.55f, .spread = 0.15f, .loose = 0.006f, .taped = true});
                for (int i = hand.any(4); i > 0; --i) hand.small(beside, a_sticker(hand.any(kStickers)), {.scale = hand.own.in(0.7f, 1.2f), .height = 1.35f, .spread = 0.3f}); }); break;
    case Shop::Stairs:      // what the people in the flats have to know, on the wall opposite their letter boxes
        things([&](Hand& hand) {
            for (int i = hand.any(4) - 1; i >= 0; --i) if (const int k = fresh_notice(hand.in_town({0.8f, 0}), {6, 7, 3}, hand.own); k >= 0) put(hand.parts, "prints", paper(a_notice(k), 1.0f, hand.own, hand.own.in(0.001f, 0.03f), false), at(0.845f, 1.52f + hand.own.in(-0.10f, 0.10f), -0.32f - 0.27f * static_cast<float>(i)) * turn_y(-90) * turn(hand.crooked(false), {0, 0, 1}));
        });
        break;
    default: break;
    }
}
void dress_wall(const mat4& place, float x0, float x1)
{
    static uint64_t walls = 0;
    ++walls;
    if (x1 - x0 < 0.35f) return;
    const float half = std::min((x1 - x0) / 2 - 0.06f, 1.4f);
    hang_up(std::format("small things, wall {}", walls), place * at((x0 + x1) / 2, 0, 0), 40000 + walls, [&](Hand& hand) {
        Board wall{{-half, 0.75f}, {half, 2.15f}, 0.0015f, false};
        on_wall(hand, wall);
    });
}

void small_things_in_the_street()
{
    Rng own(9400);
    const auto coin = [&](float share) { return own.unit() < share; };
    // Before the shops: a flag or two of its own, out where one sees them from afar, and what there is to eat today.
    std::vector<std::vector<Place>> hanging(kFlags);
    int number = 0;
    for (size_t which = 0; which < fronts.size(); ++which) {
        const ShopFront& f = fronts[which];
        own = Rng(20000 + which);           // what changes at one front changes nothing at the next
        const bool sells = f.shop == Shop::Noodles || f.shop == Shop::Grocer || f.shop == Shop::Laundry || f.shop == Shop::Tea || f.shop == Shop::Arcade || f.shop == Shop::Chemist || f.shop == Shop::Lamps || f.shop == Shop::Books;
        if (sells && coin(0.75f)) {
            const int kind = number++ * 3 % kFlags;
            const float side = coin(0.5f) ? 1.0f : -1.0f;
            for (int i = 0; i < 1 + static_cast<int>(coin(0.6f)); ++i) {
                const float x = side * (f.width / 2 - 0.15f - 0.75f * static_cast<float>(i)), angle = own.in(68, 88);       // so that who walks along the street can read it, and the gust, which comes along the street, meets the cloth
                if (!put_down("flag pole", flag_pole(), f.place, x, 1.35f, angle, 0.22f, mat4(1), kFlagWide + 0.03f)) continue;
                const mat4 top = f.place * at(x, kPave + kFlagTop, 1.35f) * turn_y(angle) * turn(180, {1, 0, 0});
                hanging[static_cast<size_t>(kind)].push_back({vec3(top[3]), glm::quat_cast(glm::mat3(top)), vec3(1)});
            }
        }
        const bool eats = f.shop == Shop::Noodles || f.shop == Shop::Tea || f.shop == Shop::Bar;
        if (eats && coin(0.8f)) for (const float side : {1.0f, -1.0f}) if (put_down("signboard", signboard(1, false), f.place, side * (f.width / 2 - 0.35f), 0.74f, own.in(-22, 22), 0.36f)) break;
        // Bicycles where somebody could have left them: before a shutter that is down, by the stairs to the flats, by the laundry.
        const bool closed = f.shop == Shop::Shutter || f.shop == Shop::ShutterPair;
        if ((closed && coin(0.6f)) || (f.shop == Shop::Laundry && coin(0.9f)) || (f.shop == Shop::Stairs && coin(0.35f))) {
            const float x = f.shop == Shop::Stairs ? f.width / 2 + 0.75f : own.in(-0.5f, 0.5f);
            if (put_down("bicycle", lane_mesh("bicycle"), f.place, x, f.shop == Shop::Stairs ? 0.36f : 0.27f, coin(0.5f) ? own.in(-3, 3) : 180 + own.in(-3, 3), 0.86f, turn(-9, {1, 0, 0})) && closed && coin(0.5f))
                file().node("bicycle", lane_mesh("bicycle"), f.place * at(x + 0.22f, kPave, 0.66f) * turn_y(own.in(-4, 4)) * turn(-8, {1, 0, 0}));
        }
    }
    own = Rng(9500);
    for (int kind = 0; kind < kFlags; ++kind) if (!hanging[static_cast<size_t>(kind)].empty()) file().many("flags", flag_cloth(kind), hanging[static_cast<size_t>(kind)], kFlagSways);
    for (size_t i = 0; i < posts.size(); ++i) if (own.next() % 4) file().node("stickers", pole_stickers(static_cast<int>(i), vec2(posts[i])), at(posts[i].x, kPave, posts[i].y) * turn_y(posts[i].z));
    // Along the kerbs. More of it by the drains, where the water leaves it.
    const auto along = [&](vec2 from, vec2 to, float apart) {
        const float length = glm::distance(from, to), angle = glm::degrees(std::atan2(from.x - to.x, from.y - to.y)) + 90;
        for (float d = own.in(0, apart); d < length; d += own.in(0.4f, 1.6f) * apart) {
            const vec2 p = glm::mix(from, to, d / length);
            file().node("litter", litter(static_cast<int>(own.next() % kLitter)), at(p.x, 0, p.y) * turn_y(angle + own.in(-10, 10) + (own.next() % 2 ? 180.0f : 0.0f)) * at(0, 0, 0));
        }
    };
    for (const auto& [from, to] : {std::pair{-38.0f, -91.5f}, {-98.5f, -196.0f}}) along({35.29f, from}, {35.29f, to}, 2.4f);
    along({40.71f, -38}, {40.71f, -196}, 2.4f);
    along({34, -92.95f}, {-43, -92.95f}, 4.5f), along({-43, -97.05f}, {34, -97.05f}, 4.5f);
    along({-44.95f, -24}, {-44.95f, -91}, 4.5f), along({-49.05f, 14}, {-49.05f, -90}, 4.5f);
    along({12, -20.55f}, {23, -20.55f}, 3.5f), along({-12, -16.95f}, {-43, -16.95f}, 4.5f);
    for (float z = -48; z > -196; z -= 17) for (const float x : {35.45f, 40.55f}) file().node("litter", litter(3), at(x, 0, z + (x > 38 ? 7.0f : 0.0f) + 0.42f) * turn_y(90 + own.in(-20, 20)));
}

}   // namespace town
