// The town's own pictures and materials. Most walls are the lane's photographs in another colour. New are the signs, painted
// and lit from behind, what one sees in windows, roof tiles, two streets and the stones of the square.
//
// A street's picture comes again every 11.2 m, and the eye finds what repeats in puddles first. So there are two of them,
// and the plan turns and changes them (streets.cpp).
#include "../night_alley/ink.h"
#include "town.h"

#include <format>

namespace town {

using alley::brushed, alley::glyph, alley::ink, alley::Photo, alley::rows, alley::Strokes, alley::to_segment;
using glm::vec4;

namespace {

constexpr float kTau = 2 * kPi;

// ---- Things to draw on signs, in a square of size 1 -------------------------------

std::vector<vec2> ring_of(vec2 middle, vec2 radius, float from = 0, float to = 360, int pieces = 14)
{
    std::vector<vec2> s;
    for (int i = 0; i <= pieces; ++i) {
        const float a = glm::radians(from + (to - from) * static_cast<float>(i) / static_cast<float>(pieces));
        s.push_back(middle + radius * vec2(std::cos(a), std::sin(a)));
    }
    return s;
}

Strokes sketch(int number)
{
    switch (number % 10) {
    case 0: return {ring_of({-0.04f, -0.08f}, {0.28f, 0.26f}, 180, 360), {{-0.32f, -0.08f}, {0.24f, -0.08f}}, ring_of({0.28f, -0.16f}, {0.11f, 0.09f}, -100, 100), {{-0.36f, -0.40f}, {0.30f, -0.40f}}, {{-0.12f, 0.06f}, {-0.06f, 0.18f}, {-0.14f, 0.28f}, {-0.08f, 0.40f}}, {{0.06f, 0.06f}, {0.12f, 0.18f}, {0.04f, 0.28f}, {0.10f, 0.40f}}};   // a cup
    case 1: return {ring_of({0, 0}, {0.42f, 0.42f}), ring_of({0, 0}, {0.27f, 0.27f}), {{-0.24f, -0.02f}, {-0.10f, 0.06f}, {0.06f, -0.04f}, {0.24f, 0.04f}}};                                                              // a drum of washing
    case 2: return {{{-0.44f, -0.30f}, {-0.44f, 0.30f}, {-0.02f, 0.22f}, {0.44f, 0.30f}, {0.44f, -0.30f}, {-0.02f, -0.38f}, {-0.44f, -0.30f}}, {{-0.02f, 0.22f}, {-0.02f, -0.38f}}, {{-0.34f, 0.12f}, {-0.12f, 0.08f}}, {{0.12f, 0.08f}, {0.34f, 0.12f}}, {{-0.34f, -0.04f}, {-0.12f, -0.08f}}, {{0.12f, -0.08f}, {0.34f, -0.04f}}};   // a book
    case 3: return {{{0, -0.44f}, {0, 0.10f}}, ring_of({0, 0.08f}, {0.36f, 0.34f}, 200, -20), {{-0.34f, -0.04f}, {0.34f, -0.04f}}, {{-0.16f, -0.44f}, {0.16f, -0.44f}}};                                                     // a lamp
    case 4: return {ring_of({-0.24f, 0}, {0.18f, 0.18f}), {{-0.06f, 0}, {0.44f, 0}, {0.44f, -0.14f}}, {{0.28f, 0}, {0.28f, -0.12f}}};                                                                                       // a key
    case 5: return {{{-0.30f, -0.42f}, {0.02f, -0.02f}, {0.34f, 0.42f}}, ring_of({0.02f, 0.04f}, {0.40f, 0.30f}, 205, 40), ring_of({0.0f, 0.0f}, {0.40f, 0.30f}, 225, 395), {{-0.08f, -0.14f}, {0.18f, -0.16f}}, {{0.06f, 0.04f}, {0.04f, 0.26f}}};   // a leaf
    case 6: return {ring_of({0, -0.06f}, {0.34f, 0.32f}, 50, 310), ring_of({0.0f, 0.18f}, {0.30f, 0.16f}), {{0, 0.34f}, {0, 0.46f}}, {{-0.22f, -0.12f}, {0.22f, -0.12f}}};                                                // a pot
    case 7: return {{{-0.42f, -0.36f}, {0, 0.40f}, {0.42f, -0.36f}, {-0.42f, -0.36f}}, {{-0.21f, 0.02f}, {0.21f, 0.02f}}, ring_of({0, -0.18f}, {0.09f, 0.09f})};                                                               // a hill with a sun in it
    case 8: return {ring_of({-0.17f, 0.17f}, {0.16f, 0.16f}), ring_of({0.17f, 0.17f}, {0.16f, 0.16f}), ring_of({-0.17f, -0.17f}, {0.16f, 0.16f}), ring_of({0.17f, -0.17f}, {0.16f, 0.16f}), ring_of({0, 0}, {0.07f, 0.07f})};   // a blossom
    default: return alley::fish_picture();
    }
}

struct Paint {
    vec3 ground, mark;
};
// Grounds that light shines through, and what is written on them.
constexpr Paint kLit[] = {
    {{0.98f, 0.92f, 0.78f}, {0.45f, 0.02f, 0.01f}}, {{0.95f, 0.09f, 0.04f}, {1.0f, 0.93f, 0.80f}}, {{0.98f, 0.66f, 0.10f}, {0.05f, 0.02f, 0.01f}}, {{0.05f, 0.42f, 0.30f}, {0.95f, 0.95f, 0.75f}},
    {{0.06f, 0.24f, 0.75f}, {0.95f, 0.97f, 1.0f}},  {{0.95f, 0.30f, 0.50f}, {1.0f, 0.95f, 0.92f}},  {{0.88f, 0.97f, 1.0f}, {0.02f, 0.10f, 0.35f}},  {{0.98f, 0.42f, 0.07f}, {1.0f, 0.95f, 0.80f}},
    {{0.96f, 0.95f, 0.88f}, {0.02f, 0.30f, 0.12f}}, {{0.55f, 0.03f, 0.05f}, {1.0f, 0.80f, 0.30f}},  {{0.99f, 0.85f, 0.35f}, {0.60f, 0.03f, 0.02f}}, {{0.10f, 0.60f, 0.65f}, {0.98f, 0.98f, 0.90f}},
    {{0.97f, 0.97f, 0.97f}, {0.75f, 0.04f, 0.05f}}, {{0.30f, 0.10f, 0.55f}, {1.0f, 0.85f, 0.95f}},  {{0.98f, 0.98f, 0.92f}, {0.05f, 0.05f, 0.06f}}, {{0.02f, 0.05f, 0.14f}, {0.60f, 0.95f, 1.0f}}};

// q in the sign, x to the right and y down, both 0 .. 1; tall: 1 : 4, otherwise 4 : 1.
vec3 lit_sign(int number, vec2 q)
{
    const bool tall = number < kUprights;
    const Paint& p = kLit[number];
    vec3 c = p.ground;
    const vec2 metric = tall ? vec2(q.x, q.y * 4) : vec2(q.x * 4, q.y);      // in units of the short side
    float mark = 0;
    const int letters = tall ? 3 : 4;
    for (int i = 0; i < letters; ++i) {   // a picture first, or last
        const bool last = number % 3 == 1;
        const float at = 0.56f + 0.96f * static_cast<float>(last ? i : i + 1) + (tall ? 0 : -0.46f + 0.02f);
        const vec2 middle = tall ? vec2(0.5f, at) : vec2(at + 0.0f, 0.5f);
        const vec2 cell = metric - middle;
        if (!tall && i == 3) continue;
        mark = std::max(mark, ink(glyph(number * 5 + i * 3 + 1), vec2(cell.x, -cell.y) * 1.32f, 0.125f));
    }
    const float at = number % 3 == 1 ? 3.45f : 0.55f;
    const vec2 cell = metric - (tall ? vec2(0.5f, at) : vec2(at, 0.5f));
    if (number % 2) {                      // the picture stands in a disc of the other colour
        mark = std::max(mark, 1 - ramp(0.40f, 0.415f, glm::length(cell)));
        mark *= 1 - ink(sketch(number), vec2(cell.x, -cell.y) * 1.75f, 0.085f);
    } else {
        mark = std::max(mark, ink(sketch(number), vec2(cell.x, -cell.y) * 1.25f, 0.085f));
    }
    const float edge = std::min({metric.x, metric.y, (tall ? 1.0f : 4.0f) - metric.x, (tall ? 4.0f : 1.0f) - metric.y});
    if (number % 4 == 2) mark = std::max(mark, ramp(0.0f, 0.008f, 0.014f - std::abs(edge - 0.045f)));
    c = glm::mix(c, p.mark, mark);
    // Tubes behind the sheet; one of them is getting old. Dirt that rain has washed into the corners.
    const float across = tall ? q.x : q.y, along = tall ? q.y : q.x;
    const float tubes = 0.80f + 0.22f * std::exp(-std::pow((std::abs(across - 0.5f) - 0.2f) * 7.0f, 2.0f));
    const float old = number % 5 == 3 ? 0.55f + 0.45f * ramp(0.35f, 0.75f, along) : 1.0f;
    const float dirt = 1 - 0.40f * ramp(0.10f, 0.0f, edge) - 0.16f * ramp(-0.1f, 0.5f, fbm2(metric * 2.3f, 0, 0, 5, 700 + static_cast<uint32_t>(number)));
    return c * tubes * old * dirt;
}

void lit_signs()   // above: eight tall ones side by side; below: two columns of four wide ones
{
    constexpr int n = 2048;
    std::vector<uint8_t> rgba(static_cast<size_t>(n) * n * 4);
    rows(n, [&](int y) {
        for (int x = 0; x < n; ++x) {
            const vec2 p = (vec2(x, y) + 0.5f) / static_cast<float>(n);
            vec3 c;
            if (p.y < 0.5f) {
                const int k = std::min(static_cast<int>(p.x * 8), 7);
                c = lit_sign(k, {p.x * 8 - static_cast<float>(k), p.y * 2});
            } else {
                const int column = p.x < 0.5f ? 0 : 1, row = std::min(static_cast<int>((p.y - 0.5f) * 8), 3);
                c = lit_sign(8 + column + 2 * row, {p.x * 2 - static_cast<float>(column), (p.y - 0.5f) * 8 - static_cast<float>(row)});
            }
            uint8_t* to = &rgba[(static_cast<size_t>(y) * n + x) * 4];
            to[0] = byte(to_srgb(c.r)), to[1] = byte(to_srgb(c.g)), to[2] = byte(to_srgb(c.b)), to[3] = 255;
        }
    });
    save("town_signs_light.jpg", n, n, rgba, 86);
}

constexpr Paint kPainted[] = {{{0.30f, 0.17f, 0.08f}, {0.02f, 0.018f, 0.016f}}, {{0.030f, 0.10f, 0.085f}, {0.58f, 0.42f, 0.15f}}, {{0.030f, 0.045f, 0.12f}, {0.60f, 0.57f, 0.50f}}, {{0.45f, 0.045f, 0.03f}, {0.60f, 0.55f, 0.45f}},
                              {{0.55f, 0.52f, 0.44f}, {0.05f, 0.09f, 0.22f}}, {{0.52f, 0.33f, 0.05f}, {0.10f, 0.02f, 0.02f}},      {{0.10f, 0.06f, 0.045f}, {0.62f, 0.55f, 0.42f}}, {{0.05f, 0.19f, 0.21f}, {0.60f, 0.52f, 0.32f}}};

void painted_boards()   // two columns of four
{
    constexpr int w = 2048, h = 1024;
    std::vector<uint8_t> rgba(static_cast<size_t>(w) * h * 4);
    rows(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
            const vec2 p((static_cast<float>(x) + 0.5f) / w, (static_cast<float>(y) + 0.5f) / h);
            const int column = p.x < 0.5f ? 0 : 1, row = std::min(static_cast<int>(p.y * 4), 3), k = column + 2 * row;
            const vec2 q((p.x * 2 - static_cast<float>(column)) * 4, p.y * 4 - static_cast<float>(row));      // 4 x 1
            const float worn = fbm2(q * 3.1f, 0, 0, 6, 720 + static_cast<uint32_t>(k)), fibre = noise2(vec2(q.x * 2.0f, q.y * 60.0f), 0, 0, 730 + static_cast<uint32_t>(k));
            const Paint& paint = kPainted[k];
            vec3 c = paint.ground * (1 + 0.35f * worn + (k == 0 || k == 6 ? 0.22f * fibre : 0.05f * fibre));
            float mark = 0;
            for (int i = 0; i < 4; ++i) mark = std::max(mark, brushed(glyph(k * 3 + i * 5 + 2), vec2(q.x - 1.30f - 0.72f * static_cast<float>(i), 0.5f - q.y) * 1.55f, 0.15f, 740 + static_cast<uint32_t>(k * 4 + i)));
            const vec2 cell(q.x - 0.55f, 0.5f - q.y);
            mark = std::max(mark, k % 2 ? ink(sketch(k + 3), cell * 1.35f, 0.075f) : std::max(1 - ramp(0.355f, 0.37f, glm::length(cell)) - ink(sketch(k + 3), cell * 1.9f, 0.09f), 0.0f));
            const float edge = std::min({q.x, q.y, 4 - q.x, 1 - q.y});
            mark = std::max(mark, 0.8f * ramp(0.0f, 0.006f, 0.012f - std::abs(edge - 0.05f)));
            mark *= 1 - ramp(0.28f, 0.48f, worn + 0.15f * fibre);
            c = glm::mix(c, paint.mark, mark);
            const float runs = ramp(0.42f, 0.70f, noise2(vec2(q.x * 13.0f, q.y * 0.9f), 0, 0, 760 + static_cast<uint32_t>(k)));      // rust from the nails, washed down
            c = glm::mix(c, vec3(0.13f, 0.055f, 0.025f), 0.45f * runs * ramp(0.05f, 0.4f, q.y));
            c = glm::max(c, vec3(0.020f));
            uint8_t* to = &rgba[(static_cast<size_t>(y) * w + x) * 4];
            to[0] = byte(to_srgb(c.r)), to[1] = byte(to_srgb(c.g)), to[2] = byte(to_srgb(c.b)), to[3] = 255;
        }
    });
    save("town_boards_base.jpg", w, h, rgba, 86);
}

// Sixteen windows from outside, as light: curtains, papers, blinds, and shadows of what stands behind them.
// The first four are for rooms where nobody is; the same picture is their colour then.
vec3 window_light(int k, vec2 q)
{
    const auto lamp = [&](vec2 at, float narrow) { return 0.25f + 0.75f * std::exp(-narrow * glm::dot(q - at, q - at)); };
    const auto folds = [&](float count, float deep, uint32_t seed) { return 1 - deep + deep * (0.5f + 0.5f * std::sin(q.x * count * kTau + 3.5f * noise2(vec2(q.x * 5, q.y * 0.8f), 0, 0, seed))); };
    const auto shade = [&](float distance, float soft = 0.02f) { return 1 - ramp(0.0f, soft, distance); };      // 1 inside
    const auto body = [&](vec2 at, vec2 half) { const vec2 d = glm::abs(q - at) - half; return std::max(d.x, d.y); };
    const vec3 warm(1.0f, 0.66f, 0.33f), paper(1.0f, 0.74f, 0.42f), cold(0.62f, 0.90f, 1.0f), green(0.72f, 1.0f, 0.70f);
    switch (k) {
    case 0: return vec3(0.75f, 0.70f, 0.62f) * folds(8, 0.55f, 801);
    case 1: {
        const float open = std::abs(q.x - 0.55f + 0.05f * noise2({q.y * 2, 0.3f}, 0, 0, 802));
        return open < 0.17f + 0.05f * q.y ? vec3(0.04f) : vec3(0.42f, 0.30f, 0.26f) * folds(7, 0.6f, 803);
    }
    case 2: return vec3(0.60f, 0.62f, 0.60f) * (std::fmod(q.y * 20, 1.0f) < 0.28f ? 0.25f : 0.95f);
    case 3: return q.y < 0.62f ? vec3(0.62f, 0.56f, 0.42f) * (0.9f + 0.1f * noise2(q * 40.0f, 0, 0, 804)) : vec3(0.05f);
    case 4: {   // paper on a lattice, a branch before it
        const vec2 grid = glm::abs(glm::fract(q * vec2(4, 5)) - 0.5f);
        const float bars = std::max(ramp(0.455f, 0.475f, grid.x), ramp(0.445f, 0.47f, grid.y));
        float branch = shade(to_segment(q, {0.95f, 0.95f}, {0.45f, 0.42f}) - 0.008f);
        for (int i = 0; i < 12; ++i) {
            const float t = static_cast<float>(i) / 12;
            const vec2 at = glm::mix(vec2(0.9f, 0.9f), vec2(0.42f, 0.38f), t) + 0.07f * vec2(std::sin(static_cast<float>(i) * 2.4f), std::cos(static_cast<float>(i) * 1.9f));
            branch = std::max(branch, shade(glm::length((q - at) * vec2(1, 1.7f)) - 0.036f));
        }
        return paper * lamp({0.4f, 0.35f}, 2.2f) * (1 - 0.82f * bars) * (1 - 0.6f * branch);
    }
    case 5: {   // frosted glass, bottles on the sill
        float dark = 0;
        for (int i = 0; i < 7; ++i) {
            const float x = 0.10f + 0.13f * static_cast<float>(i), high = 0.16f + 0.05f * static_cast<float>((i * 5) % 4);
            dark = std::max(dark, 0.7f * shade(body({x, 1 - high / 2}, {0.030f + 0.006f * static_cast<float>(i % 3), high / 2}), 0.05f));
        }
        return green * lamp({0.6f, 0.2f}, 1.6f) * (1 - dark) * (0.94f + 0.06f * noise2(q * 50.0f, 0, 0, 805));
    }
    case 6: {   // a curtain, and a plant between it and the lamp
        float dark = shade(std::abs(q.x - 0.32f - 0.04f * std::sin(q.y * 6)) - 0.006f) * ramp(0.35f, 0.4f, q.y);
        for (int i = 0; i < 11; ++i) {
            const float a = static_cast<float>(i) * 2.4f;
            const vec2 at(0.32f + 0.13f * std::cos(a), 0.40f + 0.035f * static_cast<float>(i)), d = q - at;
            const vec2 along = glm::normalize(vec2(std::cos(a), 0.5f * std::sin(a) - 0.3f));
            dark = std::max(dark, shade(std::hypot(glm::dot(d, along) / 0.085f, (d.x * along.y - d.y * along.x) / 0.024f) - 0.9f, 0.4f));
        }
        return warm * lamp({0.6f, 0.3f}, 2.6f) * folds(9, 0.22f, 806) * (1 - 0.72f * dark);
    }
    case 7: {   // washing on a line in the room
        float dark = 0;
        for (int i = 0; i < 4; ++i) {
            const float x = 0.16f + 0.23f * static_cast<float>(i), low = 0.52f + 0.08f * static_cast<float>((i * 3) % 4);
            dark = std::max(dark, 0.62f * shade(body({x, (0.20f + low) / 2}, {0.075f, (low - 0.20f) / 2}) + 0.012f * std::sin(q.y * 30), 0.03f));
            if (i % 2) dark = std::max(dark, 0.62f * shade(body({x, 0.27f}, {0.105f, 0.045f}), 0.03f));
        }
        return warm * lamp({0.5f, 0.1f}, 1.8f) * (1 - dark);
    }
    case 8: return cold * vec3(0.55f, 0.75f, 1.0f) * lamp({0.7f, 0.75f}, 5.0f) * folds(7, 0.30f, 807) * 0.8f;        // only the television is on
    case 9: {   // a kitchen: things on hooks behind ribbed glass
        float dark = 0;
        for (int i = 0; i < 5; ++i) {
            const float x = 0.15f + 0.17f * static_cast<float>(i);
            dark = std::max(dark, 0.6f * std::max(shade(std::abs(q.x - x) - 0.010f) * ramp(0.42f, 0.40f, q.y), shade(glm::length(q - vec2(x, 0.46f)) - 0.05f - 0.012f * static_cast<float>(i % 3), 0.04f)));
        }
        return vec3(0.86f, 1.0f, 0.82f) * lamp({0.3f, 0.15f}, 1.2f) * (1 - dark) * (0.88f + 0.12f * std::sin(q.x * 160));
    }
    case 10: return vec3(1.0f, 0.20f, 0.09f) * lamp({0.45f, 0.35f}, 3.0f) * folds(10, 0.40f, 808);
    case 11: {  // large flowers on the curtain
        const vec2 cell = glm::floor(q * 4.0f + vec2(0, 0.5f) * std::fmod(std::floor(q.x * 4), 2.0f)), in = glm::fract(q * 4.0f + vec2(0, 0.5f) * std::fmod(std::floor(q.x * 4), 2.0f)) - 0.5f;
        const float petals = 0.26f + 0.08f * std::cos(5 * std::atan2(in.y, in.x) + cell.x);
        return glm::mix(vec3(1.0f, 0.72f, 0.45f), vec3(0.85f, 0.28f, 0.16f), shade(glm::length(in) - petals, 0.04f)) * lamp({0.5f, 0.3f}, 2.4f) * folds(6, 0.25f, 809);
    }
    case 12: {  // shelves full of books and boxes
        float dark = 0;
        for (int row = 0; row < 4; ++row) {
            const float y = 0.22f + 0.24f * static_cast<float>(row);
            dark = std::max(dark, shade(std::abs(q.y - y) - 0.012f));
            const float slot = q.x * 17 + static_cast<float>(row) * 3.3f, high = 0.10f + 0.09f * (0.5f + 0.5f * noise2({std::floor(slot) * 3.7f, static_cast<float>(row)}, 0, 0, 810));
            if (noise2({std::floor(slot) * 1.3f, 9.0f + static_cast<float>(row)}, 0, 0, 811) > -0.3f && glm::fract(slot) > 0.08f) dark = std::max(dark, 0.75f * shade(std::max(q.y - y, y - high - q.y)));
        }
        return vec3(1.0f, 0.80f, 0.55f) * lamp({0.5f, 0.05f}, 1.0f) * (1 - 0.85f * dark);
    }
    case 13: return warm * (0.18f + 0.95f * std::exp(-14.0f * glm::dot(q - vec2(0.62f, 0.52f), q - vec2(0.62f, 0.52f)))) * folds(8, 0.15f, 812);      // one small lamp
    case 14: {  // a blind that lost its order
        const float tilt = q.y + 0.05f * (q.x - 0.5f) * ramp(0.4f, 0.8f, q.y);
        const float gap = std::fmod(tilt * 18, 1.0f) < (q.y > 0.55f && q.y < 0.68f ? 0.75f : 0.30f) ? 1.0f : 0.42f;
        return cold * gap * lamp({0.5f, 0.2f}, 0.9f);
    }
    default: {  // an office after hours: papers stuck to the glass
        float dark = 0;
        for (int i = 0; i < 6; ++i) dark = std::max(dark, 0.55f * shade(body({0.16f + 0.27f * static_cast<float>(i % 3), 0.34f + 0.36f * static_cast<float>(i / 3)}, {0.075f, 0.12f - 0.02f * static_cast<float>(i % 2)})));
        return vec3(0.85f, 1.0f, 0.95f) * (0.65f + 0.35f * ramp(0.5f, 0.0f, q.y)) * (1 - dark);
    }
    }
}

void windows()
{
    constexpr int n = 1024;
    save_color("town_windows_light.jpg", n, n, [](int x, int y) {
        const vec2 p = (vec2(x, y) + 0.5f) / static_cast<float>(n) * 4.0f;
        const int k = static_cast<int>(p.x) + 4 * static_cast<int>(p.y);
        return glm::clamp(window_light(k, glm::fract(p)), vec3(0.021f), vec3(1));
    }, 88);
}

// Roof tiles, 16 by 16 of them on 4.32 m x 4.48 m: no two alike, moss where it stays wet. Their shape is real (roofs.cpp).
void roof_tiles()
{
    constexpr int n = 1024;
    const auto tile_at = [](int x, int y) { return Rng(static_cast<uint64_t>(x / 64) * 131 + static_cast<uint64_t>(y / 64) * 977 + 5); };
    const auto moss = [](int x, int y) { return ramp(0.12f, 0.5f, fbm2(vec2(x, y) * (6.0f / n), 6, 6, 6, 821)); };
    save_color("town_tiles_base.jpg", n, n, [&](int x, int y) {
        Rng own = tile_at(x, y);
        const float shade = own.in(0.72f, 1.18f), stain = fbm2(vec2(x, y) * (24.0f / n), 24, 24, 4, 822);
        const vec3 fired = vec3(0.36f, 0.38f, 0.40f) * shade * (1 + 0.35f * stain) * (own.unit() < 0.06f ? 1.5f : 1.0f);
        const float edge = ramp(8.0f, 0.0f, static_cast<float>(63 - y % 64));
        return glm::mix(fired, vec3(0.13f, 0.16f, 0.07f), 0.55f * moss(x, y)) * (1 - 0.45f * edge);
    }, 84);
    save_orm("town_tiles_orm.jpg", n, n, [&](int x, int y) {
        Rng own = tile_at(x, y);
        own.next();
        return vec3(1, std::clamp(own.in(0.34f, 0.52f) + 0.40f * moss(x, y), 0.32f, 0.95f), 0);
    });
}

// ---- Streets ------------------------------------------------------------------------

struct Hollow {
    vec2 middle, size;
    float depth;
};
// Puddles as in the lane (night_alley/textures.cpp, wet_ground), but whatever is painted here goes on at the other end.
struct StreetPicture {
    float wide, high;                                   // metres
    std::vector<Hollow> hollows;
    uint32_t seed;
    float level = -5.5f;
    float noise(vec2 p, float cells_per_metre, uint32_t more) const
    {
        const int across = static_cast<int>(std::lround(wide * cells_per_metre)), along = static_cast<int>(std::lround(high * cells_per_metre));
        return noise2(p / vec2(wide, high) * vec2(across, along), across, along, seed + more);
    }
    float clouds(vec2 p, float cells_per_metre, int octaves, uint32_t more) const
    {
        const int across = std::max(static_cast<int>(std::lround(wide * cells_per_metre)), 1), along = std::max(static_cast<int>(std::lround(high * cells_per_metre)), 1);
        return fbm2(p / vec2(wide, high) * vec2(across, along), across, along, octaves, seed + more);
    }
    float height(vec2 p) const                          // millimetres
    {
        float h = 7.0f * noise(p, 0.9f, 1) + 4.0f * noise(p, 2.3f, 2) + 1.8f * noise(p, 6.1f, 3);
        for (const Hollow& k : hollows) {
            vec2 d = glm::abs(p - k.middle);
            d = glm::min(d, vec2(wide, high) - d) / k.size;
            h -= k.depth * std::exp(-glm::dot(d, d) * 1.1f);
        }
        return h;
    }
};
std::vector<Hollow> scattered(float wide, float high, int count, uint64_t seed, float gutter)
{
    std::vector<Hollow> all;
    Rng own(seed);
    for (int i = 0; i < count; ++i) {
        const float size = own.in(0.35f, 1.15f);
        all.push_back({{own.in(0, wide), own.in(0, high)}, {size * own.in(0.6f, 1.0f), size * own.in(0.8f, 1.5f)}, own.in(8, 13)});
    }
    for (int i = 0; gutter > 0 && i < 7; ++i) all.push_back({{wide / 2 + (i % 2 ? gutter : -gutter) * own.in(0.96f, 1.02f), high * (static_cast<float>(i) + own.in(0, 0.8f)) / 7}, {0.24f, own.in(0.7f, 1.4f)}, 12});
    return all;
}

// How a street's picture comes about from three things at each place: the height of its stones in millimetres, its colour, and how rough it is where it is damp.
struct Ground {
    float stone;
    vec3 color;
    float rough;
};
void ground_picture(const std::string& name, int w, int h, const StreetPicture& street, const std::function<Ground(vec2)>& at, int quality)
{
    const float pixel = street.wide * 1000 / static_cast<float>(w), pixel_long = street.high * 1000 / static_cast<float>(h);
    std::vector<float> height(static_cast<size_t>(w) * h), under(height.size()), stones(height.size());
    const auto place = [&](int x, int y) { return vec2((static_cast<float>(x) + 0.5f) / static_cast<float>(w) * street.wide, (static_cast<float>(y) + 0.5f) / static_cast<float>(h) * street.high); };
    rows(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
            const vec2 p = place(x, y);
            const size_t i = static_cast<size_t>(y) * w + x;
            stones[i] = at(p).stone;
            const float top = street.height(p) + stones[i], depth = street.level - top;
            under[i] = depth;
            height[i] = depth > 0 ? street.level : top - 0.9f * (1 - std::exp(-(top - street.level) / 0.9f)) * 0.35f;
        }
    });
    const auto at_pixel = [&](int x, int y) { return height[static_cast<size_t>((y + h) % h) * w + (x + w) % w]; };
    std::vector<uint8_t> normal(height.size() * 4), base(normal.size()), orm(normal.size());
    rows(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
            const size_t i = static_cast<size_t>(y) * w + x;
            const vec2 p = place(x, y);
            const Ground g = at(p);
            const vec3 n = glm::normalize(vec3(-(at_pixel(x + 1, y) - at_pixel(x - 1, y)) / (2 * pixel), (at_pixel(x, y + 1) - at_pixel(x, y - 1)) / (2 * pixel_long), 1));
            const float depth = under[i], water = ramp(-0.15f, 0.35f, depth);
            vec3 c = g.color * (1 - 0.45f * ramp(0.05f, 0.5f, street.clouds(p, 0.8f, 5, 22)));
            c = glm::max(glm::mix(c, c * 0.45f + vec3(0.010f, 0.009f, 0.007f), water), vec3(0.012f));
            const float low = saturate(0.5f - stones[i] * 0.22f);
            const float rough = glm::mix(std::clamp(g.rough + 0.12f * street.clouds(p, 2.5f, 4, 24), 0.32f, 0.70f), 0.05f, ramp(0.0f, 0.12f, depth));      // water or damp stone, nothing between
            const uint8_t colors[] = {byte(to_srgb(c.r)), byte(to_srgb(c.g)), byte(to_srgb(c.b)), 255};
            const uint8_t normals[] = {byte(n.x * 0.5f + 0.5f), byte(n.y * 0.5f + 0.5f), byte(n.z * 0.5f + 0.5f), 255};
            const uint8_t others[] = {byte(glm::mix(1.0f - 0.35f * low, 1.0f, water)), byte(rough), 0, 255};
            std::copy_n(colors, 4, &base[i * 4]), std::copy_n(normals, 4, &normal[i * 4]), std::copy_n(others, 4, &orm[i * 4]);
        }
    });
    save((name + "_base.jpg").c_str(), w, h, base, quality);
    save((name + "_normal.jpg").c_str(), w, h, normal, quality + 4);
    save((name + "_orm.jpg").c_str(), w, h, orm, quality);
}

bool streets(const std::filesystem::path& sources)
{
    Photo color, relief;
    if (!color.read(sources / "asphalt_02_diff_2k.jpg") || !relief.read(sources / "asphalt_02_disp_2k.jpg")) return false;
    for (int k = 0; k < 2; ++k) {
        const StreetPicture street{kRoadWide, kRoadLong, scattered(kRoadWide, kRoadLong, k ? 9 : 11, 31 + static_cast<uint64_t>(k), k ? 1.75f : 2.62f), 900 + 100 * static_cast<uint32_t>(k)};
        ground_picture(k ? "town_road_b" : "town_road_a", 2048, 4096, street, [&](vec2 p) {
            // The photograph is laid down twice across and four times along, and shifted between the two pictures.
            const vec2 on = p / 2.8f + vec2(0.37f, 0.61f) * static_cast<float>(k);
            // Repairs: a trench along the street in one, two square patches in the other.
            const float wobble = 0.03f * street.noise(p, 3.0f, 11);
            const float patch = k ? std::max(ramp(0, 0.015f, 0.55f - std::max(std::abs(p.x - 1.9f), std::abs(p.y - 3.1f) - 0.3f) + wobble), ramp(0, 0.015f, 0.42f - std::max(std::abs(p.x - 3.6f), std::abs(p.y - 8.4f)) + wobble))
                                  : ramp(0, 0.015f, 0.34f - std::abs(p.x - 3.9f + wobble));
            const float stone = (relief.at(on).r - 0.5f) * glm::mix(5.2f, 2.4f, patch) + 0.5f * street.noise(p, 90, 4) + 1.4f * patch;
            const vec4 raw = color.at(on);
            vec3 c = glm::mix(vec3(to_linear(raw.r), to_linear(raw.g), to_linear(raw.b)), vec3(0.042f, 0.042f, 0.045f), 0.72f * patch);
            // White lines beside the pavements, worn; in the second picture a crossing, too.
            const float x = p.x - kRoadWide / 2;
            float line = ramp(0, 0.006f, 0.05f - std::abs(std::abs(x) - 2.38f));
            if (k && p.y > 9.0f && p.y < 11.0f) line = std::max(ramp(0, 0.01f, 0.23f - std::abs(glm::fract(x / 0.90f + 0.5f) - 0.5f) * 0.90f) * ramp(2.45f, 2.40f, std::abs(x)), 0.0f);
            line *= ramp(-0.14f, 0.20f, street.clouds(p, 5, 5, 21) + 0.05f * stone);
            c = glm::mix(c, vec3(0.42f, 0.41f, 0.36f), 0.75f * line * (1 - patch));
            const float low = saturate(0.5f - stone * 0.22f);
            return Ground{stone, c * 0.46f, glm::mix(0.52f, 0.34f, low)};
        }, 80);
    }
    return true;
}

// The square: setts in arches, as somebody lays them who stands in the middle and reaches around.
void setts()
{
    constexpr float size = kSettsWide;
    const StreetPicture square{size, size, scattered(size, size, 26, 77, 0), 1200};
    ground_picture("town_setts", 2048, 2048, square, [&](vec2 p) {
        constexpr float fan = size / 8, stone_size = fan / 11;        // eight fans side by side, eleven rows in each
        const float column = std::floor(p.x / fan), x = (p.x / fan - column - 0.5f) * fan, shift = std::fmod(column, 2.0f) * fan / 2;
        const float bow = std::sqrt(std::max(fan * fan * 0.52f - x * x, 0.0f)), v = p.y + shift + bow;
        const float row = std::floor(v / stone_size), across = std::asin(std::clamp(x / (fan * 0.7212f), -1.0f, 1.0f)) * fan * 0.7212f / stone_size + 0.5f * std::fmod(std::abs(row), 2.0f);
        const vec2 in = glm::abs(vec2(glm::fract(across), glm::fract(v / stone_size)) - 0.5f);
        const float rows_in_all = std::round(size / stone_size), row_here = std::fmod(std::fmod(row, rows_in_all) + rows_in_all, rows_in_all);
        Rng own(static_cast<uint64_t>(std::lround(std::floor(across) + 50 + 200 * row_here + 40000 * column)) + 9);
        const float joint = ramp(0.36f, 0.47f, std::max(in.x, in.y) + 0.04f * square.noise(p, 18, 6)), tall = own.in(-1.2f, 1.2f), tone = own.in(0.65f, 1.35f);
        const float grain = square.noise(p, 60, 7);
        const vec3 c = glm::mix(vec3(0.105f, 0.100f, 0.098f) * tone * (1 + 0.2f * grain) * (own.unit() < 0.15f ? vec3(1.25f, 0.95f, 0.80f) : vec3(1)), vec3(0.030f, 0.030f, 0.026f), joint);
        return Ground{tall + 0.5f * grain - 6.5f * joint, c * 0.8f, glm::mix(0.36f, 0.56f, joint)};
    }, 80);
}

// Houses so far away that nobody can tell whether they are there: their windows, and their walls.
void far_walls()
{
    constexpr int n = 1024;                             // 24 m x 24 m: 8 floors with 12 windows each
    const auto lit = [](int column, int row) { Rng own(static_cast<uint64_t>(row * 12 + column) * 7 + 3); return std::pair{own.unit(), own.unit()}; };
    save_color("town_far_light.jpg", n, n, [&](int x, int y) {
        const vec2 p = (vec2(x, y) + 0.5f) / static_cast<float>(n) * vec2(12, 8), q = glm::fract(p);
        const auto [chance, tone] = lit(static_cast<int>(p.x), static_cast<int>(p.y));
        if (chance > 0.24f || std::abs(q.x - 0.5f) > 0.30f || std::abs(q.y - 0.5f) > 0.24f) return vec3(0);
        const vec3 c = tone < 0.6f ? vec3(1.0f, 0.62f, 0.28f) : tone < 0.85f ? vec3(0.75f, 0.95f, 1.0f) : vec3(1.0f, 0.30f, 0.14f);
        return c * (0.35f + 0.65f * tone) * (std::abs(q.x - 0.5f) < 0.02f ? 0.3f : 1.0f);
    }, 84);
    save_color("town_far_base.jpg", n, n, [](int x, int y) {
        const vec2 p = (vec2(x, y) + 0.5f) / static_cast<float>(n) * vec2(12, 8), q = glm::fract(p);
        const bool glass = std::abs(q.x - 0.5f) < 0.30f && std::abs(q.y - 0.5f) < 0.24f;
        const float stain = fbm2(vec2(x, y) * (8.0f / n), 8, 8, 6, 861);
        return glass ? vec3(0.03f, 0.034f, 0.04f) : vec3(0.16f, 0.155f, 0.15f) * (1 + 0.5f * stain) * (q.y > 0.93f ? 0.6f : 1.0f);
    }, 84);
}

Material tinted(const char* name, const std::string& photo, vec3 tint, float roughness = 0.8f, float metallic = 0, float relief = 1)
{
    static std::vector<std::unique_ptr<std::string>> names;     // Material only points at them
    const auto keep = [&](const char* part) { names.push_back(std::make_unique<std::string>(photo + part)); return names.back()->c_str(); };
    return {.name = name, .color = tint, .roughness = roughness, .metallic = metallic, .base = keep("_base.jpg"), .normal = keep("_normal.jpg"), .orm = keep("_orm.jpg"), .normal_scale = relief};
}

}   // namespace

MeshData sign_picture(int number, float width, float height)
{
    constexpr float in = 0.0015f;
    if (number < kUprights) {
        const float u = static_cast<float>(number) / 8;
        return picture(width, height, {u + in, in}, {u + 0.125f - in, 0.5f - in});
    }
    const int k = (number - kUprights) % kLongSigns;
    const vec2 corner(0.5f * static_cast<float>(k % 2), 0.5f + 0.125f * static_cast<float>(k / 2));
    return picture(width, height, corner + in, corner + vec2(0.5f, 0.125f) - in);
}
MeshData board_picture(int number, float width, float height)
{
    const int k = number % kBoards;
    const vec2 corner(0.5f * static_cast<float>(k % 2), 0.25f * static_cast<float>(k / 2));
    return picture(width, height, corner + 0.002f, corner + vec2(0.5f, 0.25f) - 0.002f);
}
MeshData window_picture(int number, float width, float height)
{
    const vec2 corner(0.25f * static_cast<float>(number % 4), 0.25f * static_cast<float>(number / 4));
    return picture(width, height, corner + 0.003f, corner + 0.247f);
}

void materials()
{
    ModelFile& f = file();
    for (const auto& [name, much] : std::initializer_list<std::pair<const char*, float>>{{"road a", 0.9f}, {"road b", 0.9f}, {"setts", 0.8f}, {"yard", 0.9f}, {"slabs", 0.8f}, {"plaster ochre", 1.0f}, {"plaster rose", 1.0f}, {"plaster grey", 1.0f},
             {"render dark", 1.0f}, {"render green", 1.0f}, {"render cream", 1.0f}, {"concrete light", 0.8f}, {"concrete dark", 0.8f}, {"brick brown", 0.9f}, {"cedar dark", 0.8f}, {"cedar grey", 0.8f}, {"roof green", 0.3f}, {"roof grey", 0.6f},
             {"roof tiles", 0.4f}, {"roof tiles blue", 0.2f}, {"roof tiles brown", 0.5f}, {"boards", 0.5f}, {"bark", 0.9f}, {"cloth white", 0.8f}, {"cloth blue", 0.8f}}) f.porosity[name] = much;
    f.grain["road a"] = f.grain["road b"] = 0.008f;
    f.material(tinted("road a", "town_road_a", vec3(1), 1));
    f.material(tinted("road b", "town_road_b", vec3(1), 1));
    f.material(tinted("setts", "town_setts", vec3(1), 1));
    f.material(tinted("yard", "concrete", vec3(0.45f), 0.6f));
    f.material(tinted("slabs", "concrete", vec3(0.62f, 0.60f, 0.58f), 0.42f, 0, 0.8f));
    f.material(tinted("plaster ochre", "plaster", vec3(1.25f, 0.95f, 0.55f), 0.75f));
    f.material(tinted("plaster rose", "plaster", vec3(1.25f, 0.78f, 0.68f), 0.75f));
    f.material(tinted("plaster grey", "plaster", vec3(0.62f, 0.68f, 0.72f), 0.75f));
    f.material(tinted("render dark", "render", vec3(0.24f, 0.25f, 0.27f), 0.8f));
    f.material(tinted("render green", "render", vec3(0.34f, 0.46f, 0.40f), 0.8f));
    f.material(tinted("render cream", "render", vec3(0.82f, 0.74f, 0.58f), 0.8f));
    f.material(tinted("concrete light", "concrete", vec3(1.35f, 1.32f, 1.25f), 0.75f));
    f.material(tinted("concrete dark", "concrete", vec3(0.50f, 0.52f, 0.55f), 0.70f));
    f.material(tinted("brick brown", "brick_dark", vec3(1.5f, 1.15f, 0.85f), 0.70f));
    f.material(tinted("tiles cream", "tiles", vec3(0.98f, 0.90f, 0.72f), 0.7f));
    f.material(tinted("tiles brown", "tiles", vec3(0.48f, 0.27f, 0.16f), 0.6f));
    f.material(tinted("tiles blue", "tiles", vec3(0.24f, 0.38f, 0.58f), 0.6f));
    f.material(tinted("tiles white", "tiles", vec3(1.15f), 0.7f));
    f.material(tinted("cedar dark", "cedar", vec3(0.42f, 0.34f, 0.28f), 0.75f));
    f.material(tinted("cedar grey", "cedar", vec3(0.80f, 0.88f, 0.92f), 0.85f));
    f.material(tinted("iron blue", "iron_sheet", vec3(0.40f, 0.62f, 0.85f), 0.7f, 0.4f));
    f.material(tinted("iron green", "iron_sheet", vec3(0.45f, 0.72f, 0.52f), 0.7f, 0.4f));
    f.material(tinted("iron red", "iron_sheet", vec3(1.25f, 0.42f, 0.28f), 0.7f, 0.3f));
    f.material(tinted("shutter green", "shutter", vec3(0.50f, 0.90f, 0.62f), 0.7f, 0.5f));
    f.material(tinted("shutter cream", "shutter", vec3(1.8f, 1.6f, 1.2f), 0.7f, 0.3f));
    f.material(tinted("roof green", "concrete", vec3(0.36f, 0.85f, 0.66f), 0.42f, 0, 0.5f));      // the paint that keeps flat roofs dry
    f.material(tinted("roof grey", "concrete", vec3(0.75f), 0.5f));
    for (const auto& [name, tint] : {std::pair{"roof tiles", vec3(0.62f, 0.66f, 0.72f)}, {"roof tiles blue", vec3(0.22f, 0.42f, 0.72f)}, {"roof tiles brown", vec3(0.90f, 0.46f, 0.26f)}}) {
        f.material({.name = name, .color = tint, .roughness = 0.75f, .base = "town_tiles_base.jpg", .orm = "town_tiles_orm.jpg", .both_sides = true});
    }
    f.material({.name = "boards", .roughness = 0.5f, .base = "town_boards_base.jpg"});
    f.material({.name = "far walls", .roughness = 0.6f, .base = "town_far_base.jpg", .emissive = vec3(1.4f), .light = "town_far_light.jpg", .sheltered = true});
    f.material({.name = "far roofs", .color = vec3(0.10f, 0.11f, 0.12f), .roughness = 0.45f, .sheltered = true});
    f.material({.name = "far ground", .color = vec3(0.04f), .roughness = 0.6f, .sheltered = true});
    f.material({.name = "bark", .color = vec3(0.30f, 0.26f, 0.22f), .roughness = 0.85f, .base = "rust_base.jpg", .normal = "rust_normal.jpg"});
    // Glass with something behind it, seen from outside where nobody is at home.
    f.material({.name = "window unlit", .color = vec3(0.16f, 0.17f, 0.19f), .roughness = 0.06f, .base = "town_windows_light.jpg"});
    const auto lamp = [&](const char* name, vec3 light, const char* picture = nullptr, vec3 color = vec3(0.35f), float roughness = 0.4f) { f.material({.name = name, .color = color, .roughness = roughness, .emissive = light, .light = picture}); };
    lamp("window lit", vec3(1.35f, 1.30f, 1.20f), "town_windows_light.jpg", vec3(0.05f), 0.08f);
    lamp("window bright", vec3(2.3f, 2.2f, 2.0f), "town_windows_light.jpg", vec3(0.05f), 0.08f);
    lamp("sign lit", vec3(2.2f), "town_signs_light.jpg", vec3(0.25f), 0.25f);
    lamp("sign lit cold", vec3(1.7f, 2.2f, 2.8f), "town_signs_light.jpg", vec3(0.25f), 0.25f);
    lamp("glow pink", vec3(10.0f, 1.3f, 4.6f));
    lamp("glow violet", vec3(4.2f, 1.6f, 11.0f));
    lamp("glow green", vec3(1.0f, 8.5f, 1.9f));
    lamp("glow white", vec3(8.0f, 7.6f, 6.6f));
    lamp("room warm", vec3(9.0f, 5.6f, 2.8f));
    lamp("room cold", vec3(5.6f, 7.4f, 7.4f));
    lamp("shop white", vec3(6.4f, 6.9f, 6.6f));
    lamp("street lamp", vec3(20.0f, 13.0f, 6.6f));
    lamp("street lamp cold", vec3(11.0f, 15.0f, 14.5f));
    lamp("globe warm", vec3(5.2f, 3.0f, 1.35f));
    lamp("globe amber", vec3(5.0f, 1.9f, 0.35f));
    lamp("globe rose", vec3(4.6f, 1.2f, 0.9f));
    lamp("globe teal", vec3(0.7f, 3.6f, 3.0f));
    lamp("screen", vec3(1.6f, 2.0f, 2.6f), "town_windows_light.jpg");
    lamp("warning lamp", vec3(9.0f, 0.30f, 0.12f));
    for (const auto& [name, tint] : {std::pair{"cloth white", vec3(0.62f, 0.60f, 0.55f)}, {"cloth blue", vec3(0.045f, 0.085f, 0.24f)}}) f.material({.name = name, .color = tint, .roughness = 0.85f, .both_sides = true});
    for (const auto& [name, tint] : {std::pair{"awning red", vec3(0.45f, 0.035f, 0.025f)}, {"awning green", vec3(0.03f, 0.17f, 0.09f)}, {"awning blue", vec3(0.03f, 0.10f, 0.27f)}, {"awning cream", vec3(0.58f, 0.52f, 0.40f)}, {"awning orange", vec3(0.55f, 0.20f, 0.03f)}}) {
        f.material({.name = name, .color = tint, .roughness = 0.75f, .normal = "drops_normal.jpg", .orm = "drops_orm.jpg", .both_sides = true});
    }
    f.material({.name = "ginkgo", .color = vec3(0.62f, 0.42f, 0.045f), .roughness = 0.42f, .both_sides = true});
}

bool write_textures(const std::filesystem::path& sources, const std::filesystem::path& out)
{
    paint_into(out);
    lit_signs();
    painted_boards();
    windows();
    roof_tiles();
    far_walls();
    setts();
    return streets(sources) && paint_ok();
}

}   // namespace town
