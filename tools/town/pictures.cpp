// The town's own pictures and materials. Most walls are the lane's photographs in another colour. New are the signs, painted
// and lit from behind, what one sees in windows, roof tiles, two streets and the stones of the square.
//
// A street's picture comes again every 11.2 m, and the eye finds what repeats in puddles first. So there are two of them,
// and the plan turns and changes them (streets.cpp).
#include "../night_alley/ink.h"
#include "town.h"

#include <stb_image_write.h>   // its code is compiled into image_io.cpp

#include <cstdio>
#include <format>
#include <fstream>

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

// The lane has 14 letters. A town needs more: ten new ones, and all of them the other way round.
Strokes letter(int number)
{
    static const std::vector<Strokes> more = {
        {{{-0.36f, 0.36f}, {0.36f, 0.36f}}, {{0, 0.36f}, {0, -0.40f}}, ring_of({0, -0.06f}, {0.30f, 0.20f}, 0, 180, 9)},
        {ring_of({-0.02f, 0.18f}, {0.26f, 0.22f}, 30, 330, 12), {{-0.02f, -0.04f}, {0.0f, -0.42f}, {0.34f, -0.30f}}, {{-0.34f, -0.24f}, {-0.16f, -0.24f}}},
        {{{-0.34f, 0.40f}, {-0.34f, -0.10f}, {0.34f, -0.10f}, {0.34f, 0.40f}}, {{0, 0.40f}, {0, -0.42f}}, {{-0.26f, -0.38f}, {0.26f, -0.38f}}},
        {{{-0.40f, 0.10f}, {0.40f, 0.10f}}, {{-0.22f, 0.40f}, {-0.30f, -0.40f}}, {{0.20f, 0.40f}, {0.24f, -0.40f}}, {{-0.30f, -0.18f}, {0.34f, -0.24f}}},
        {ring_of({0, 0}, {0.36f, 0.38f}, 60, 390, 14), {{-0.12f, 0.12f}, {0.14f, -0.14f}}},
        {{{0.0f, 0.44f}, {-0.36f, 0.06f}, {0.36f, 0.06f}}, {{-0.20f, 0.06f}, {-0.24f, -0.42f}}, {{0.18f, 0.06f}, {0.20f, -0.30f}, {0.38f, -0.40f}}},
        {{{-0.38f, 0.30f}, {0.10f, 0.40f}}, {{-0.38f, 0.02f}, {0.38f, 0.10f}}, {{0.02f, 0.38f}, {-0.06f, -0.42f}}, ring_of({0.22f, -0.24f}, {0.13f, 0.13f}, 0, 330, 9)},
        {ring_of({-0.18f, 0.20f}, {0.18f, 0.18f}, 0, 340, 10), ring_of({0.18f, -0.18f}, {0.20f, 0.20f}, 0, 340, 10), {{0.34f, 0.40f}, {-0.34f, -0.42f}}},
        {{{-0.30f, 0.42f}, {-0.30f, -0.20f}, {-0.10f, -0.40f}, {0.36f, -0.40f}}, {{-0.30f, 0.12f}, {0.22f, 0.22f}, {0.22f, -0.12f}}},
        {{{-0.40f, 0.36f}, {0.0f, 0.18f}, {0.40f, 0.36f}}, {{-0.40f, 0.08f}, {0.0f, -0.10f}, {0.40f, 0.08f}}, {{0, -0.10f}, {0, -0.44f}}, {{-0.2f, -0.44f}, {0.2f, -0.44f}}}};
    const int k = number % 48;
    Strokes s = k % 24 < 14 ? glyph(k % 24) : more[static_cast<size_t>(k % 24 - 14)];
    if (k >= 24) for (auto& stroke : s) for (vec2& p : stroke) p.x = -p.x;
    return s;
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

// p: along the sign from its top or its left end, 0 .. 4, and across it, 0 .. 1; in both directions one unit is its short side.
// How it is laid out, which letters it has and in which colours, all follow from its number.
vec3 lit_sign(int number, vec2 p, bool tall)
{
    const int plan = (tall ? number : number + 2) % 6;
    const Paint &paint = kLit[(number * 7 + number / 16 * 3) % 16], &other = kLit[(number * 5 + 9) % 16];
    // From a place on the sign into the square of a letter, whose middle is `at` along it; `size`: of the square.
    const auto cell = [&](float at, float size) { const vec2 d = tall ? vec2(p.y - 0.5f, at - p.x) : vec2(p.x - at, 0.5f - p.y); return d / size; };
    const auto words = [&](float from, float to, int count, float width) {
        float most = 0;
        const float each = (to - from) / static_cast<float>(count), size = std::min(each * 0.95f, 0.78f);
        for (int i = 0; i < count; ++i) most = std::max(most, ink(letter(number * 5 + i * 11 + 1), cell(from + each * (static_cast<float>(i) + 0.5f), size), width));
        return most;
    };
    const auto disc = [&](float at, float r) { return 1 - ramp(r - 0.008f, r + 0.008f, glm::length(cell(at, 1))); };
    const auto drawn = [&](float at, float size) { return ink(sketch(number * 3 + 1), cell(at, size), 0.085f); };
    const float edge = std::min({p.x, p.y, 4 - p.x, 1 - p.y});
    vec3 c = paint.ground;
    switch (plan) {
    case 0: c = glm::mix(c, paint.mark, std::max(drawn(0.55f, 0.78f), words(1.02f, 3.92f, 3, 0.125f))); break;                       // a picture, then the name
    case 1: c = glm::mix(c, paint.mark, words(0.10f, 3.90f, 4, 0.125f)); break;                                                     // only the name
    case 2: c = glm::mix(c, paint.mark, std::max(std::max(disc(3.45f, 0.41f) - drawn(3.45f, 0.56f), 0.0f), words(0.08f, 2.95f, 3, 0.13f))); break;      // the picture in a disc at the end
    case 3:                                                                                                                         // two colours
        if (p.x < 1.0f) c = glm::mix(other.ground, other.mark, drawn(0.5f, 0.76f));
        else c = glm::mix(c, paint.mark, words(1.08f, 3.92f, 4, 0.14f));
        break;
    case 4: c = glm::mix(c, paint.mark, std::max({words(0.55f, 3.45f, 3, 0.125f), ramp(0.46f, 0.45f, p.x) * ramp(0.10f, 0.11f, p.x), ramp(3.54f, 3.55f, p.x) * ramp(3.90f, 3.89f, p.x)})); break;    // bars above and below
    default: c = glm::mix(c, paint.mark, std::max(words(0.10f, 2.35f, 2, 0.13f), drawn(3.15f, 0.92f))); break;                       // a large picture
    }
    if (number % 4 == 2) c = glm::mix(c, paint.mark, ramp(0.0f, 0.008f, 0.014f - std::abs(edge - 0.045f)));
    // Tubes behind the sheet; one of them is getting old. Dirt that rain has washed into the corners.
    const float tubes = 0.80f + 0.22f * std::exp(-std::pow((std::abs(p.y - 0.5f) - 0.2f) * 7.0f, 2.0f));
    const float old = number % 7 == 3 ? 0.50f + 0.50f * ramp(1.4f, 3.0f, p.x) : 1.0f;
    const float dirt = 1 - 0.40f * ramp(0.10f, 0.0f, edge) - 0.16f * ramp(-0.1f, 0.5f, fbm2(p * 2.3f, 0, 0, 5, 700 + static_cast<uint32_t>(number)));
    return c * tubes * old * dirt;
}

void lit_signs()   // the upper half: tall ones, three rows of twelve; the lower half: two columns of eight wide ones
{
    constexpr int w = 2048, h = 4096;
    std::vector<uint8_t> rgba(static_cast<size_t>(w) * h * 4);
    rows(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
            const vec2 p((static_cast<float>(x) + 0.5f) / w, (static_cast<float>(y) + 0.5f) / h * 2);
            vec3 c;
            if (p.y < 1) {
                const vec2 at = p * vec2(12, 3), in = glm::fract(at);
                c = lit_sign(static_cast<int>(at.x) + 12 * static_cast<int>(at.y), {in.y * 4, in.x}, true);
            } else {
                const vec2 at = (p - vec2(0, 1)) * vec2(2, 8), in = glm::fract(at);
                c = lit_sign(static_cast<int>(at.x) + 2 * static_cast<int>(at.y), {in.x * 4, in.y}, false);
            }
            uint8_t* to = &rgba[(static_cast<size_t>(y) * w + x) * 4];
            to[0] = byte(to_srgb(c.r)), to[1] = byte(to_srgb(c.g)), to[2] = byte(to_srgb(c.b)), to[3] = 255;
        }
    });
    save("town_signs_light.jpg", w, h, rgba, 84);
}

constexpr Paint kPainted[] = {{{0.30f, 0.17f, 0.08f}, {0.02f, 0.018f, 0.016f}}, {{0.030f, 0.10f, 0.085f}, {0.58f, 0.42f, 0.15f}}, {{0.030f, 0.045f, 0.12f}, {0.60f, 0.57f, 0.50f}}, {{0.45f, 0.045f, 0.03f}, {0.60f, 0.55f, 0.45f}},
                              {{0.55f, 0.52f, 0.44f}, {0.05f, 0.09f, 0.22f}}, {{0.52f, 0.33f, 0.05f}, {0.10f, 0.02f, 0.02f}},      {{0.10f, 0.06f, 0.045f}, {0.62f, 0.55f, 0.42f}}, {{0.05f, 0.19f, 0.21f}, {0.60f, 0.52f, 0.32f}}};

void painted_boards()   // two columns of eight
{
    constexpr int w = 2048, h = 2048;
    std::vector<uint8_t> rgba(static_cast<size_t>(w) * h * 4);
    rows(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
            const vec2 p((static_cast<float>(x) + 0.5f) / w, (static_cast<float>(y) + 0.5f) / h);
            const int column = p.x < 0.5f ? 0 : 1, row = std::min(static_cast<int>(p.y * 8), 7), k = column + 2 * row;
            const vec2 q((p.x * 2 - static_cast<float>(column)) * 4, p.y * 8 - static_cast<float>(row));      // 4 x 1
            const float worn = fbm2(q * 3.1f, 0, 0, 6, 720 + static_cast<uint32_t>(k)), fibre = noise2(vec2(q.x * 2.0f, q.y * 60.0f), 0, 0, 730 + static_cast<uint32_t>(k));
            const Paint& paint = kPainted[k % 8];
            const bool wood = k % 8 == 0 || k % 8 == 6;
            vec3 c = paint.ground * (k < 8 ? 1.0f : 0.72f) * (1 + 0.35f * worn + (wood ? 0.22f * fibre : 0.05f * fibre));
            float mark = 0;
            const float left = k < 8 ? 1.30f : 0.52f;           // the picture stands before the name, or after it
            for (int i = 0; i < 4; ++i) mark = std::max(mark, brushed(letter(k * 7 + i * 13 + 2), vec2(q.x - left - 0.72f * static_cast<float>(i), 0.5f - q.y) * 1.55f, 0.15f, 740 + static_cast<uint32_t>(k * 4 + i)));
            const vec2 cell(q.x - (k < 8 ? 0.55f : 3.45f), 0.5f - q.y);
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

// Smooth plaster that was painted once, 2.8 m wide: fine grains, cracks filled up, and what rain has washed down from every
// ledge in thirty years. White, so that it takes any colour.
void stucco()
{
    constexpr int n = 1024;
    const auto at = [](int x, int y, float cells) { return vec2(x, y) * (cells / n); };
    const auto streaks = [&](int x, int y) {        // long and thin, fading downwards
        const float thin = noise2(vec2(static_cast<float>(x) * 42.0f / n, static_cast<float>(y) * 2.0f / n), 42, 2, 901), wide = noise2(vec2(static_cast<float>(x) * 11.0f / n, static_cast<float>(y) * 1.0f / n), 11, 1, 902);
        return ramp(0.05f, 0.75f, 0.6f * thin + 0.7f * wide);
    };
    const auto patch = [&](int x, int y) { return ramp(0.22f, 0.26f, fbm2(at(x, y, 3), 3, 3, 6, 903)); };       // painted over, in a tone of its own
    // Cracks: thin lines where a slow noise is 0, in a few places only, and each comes to an end. How far a pixel is from the line follows
    // from the noise and how steep it is there; without that they get wide wherever it is flat, like lines of a thick pen.
    const auto line = [&](float x, float y) { return fbm2(vec2(x, y) * (3.0f / n), 3, 3, 5, 904); };
    const auto crack = [&](int x, int y) {
        const float fx = static_cast<float>(x), fy = static_cast<float>(y), here = line(fx, fy);
        const float steep = glm::length(vec2(line(fx + 1, fy) - line(fx - 1, fy), line(fx, fy + 1) - line(fx, fy - 1))) * 0.5f;
        const float away = std::abs(here) / std::max(steep, 0.0025f), wide = 0.35f + 0.55f * (0.5f + 0.5f * noise2(at(x, y, 23), 23, 23, 911));   // pixels
        const float there = ramp(0.38f, 0.52f, noise2(at(x, y, 4), 4, 4, 905) + 0.25f * noise2(at(x, y, 31), 31, 31, 912));
        return ramp(wide + 0.7f, wide, away) * there;
    };
    save_color("town_stucco_base.jpg", n, n, [&](int x, int y) {
        const float cloud = fbm2(at(x, y, 5), 5, 5, 6, 906), s = streaks(x, y);
        vec3 c = vec3(0.46f) * (1 + 0.22f * cloud) * (patch(x, y) > 0.5f ? vec3(0.86f, 0.90f, 0.92f) : vec3(1));
        c = glm::mix(c, vec3(0.105f, 0.095f, 0.080f), 0.42f * s);      // those below sills are drawn by the renderer (base/ages.h)
        return glm::mix(c, vec3(0.030f), 0.85f * crack(x, y));
    }, 84);
    const Field height(n, n, [&](float u, float v) {        // millimetres
        const int x = static_cast<int>(u * n), y = static_cast<int>(v * n);
        return 0.9f * noise2(at(x, y, 170), 170, 170, 907) + 0.5f * noise2(at(x, y, 90), 90, 90, 908) + 2.2f * fbm2(at(x, y, 6), 6, 6, 4, 909) + 0.7f * patch(x, y) - 1.6f * crack(x, y);
    });
    save_normal("town_stucco_normal.jpg", height, 2800.0f / n, 86);
    save_orm("town_stucco_orm.jpg", n, n, [&](int x, int y) { return vec3(1 - 0.4f * crack(x, y), 0.62f + 0.14f * fbm2(at(x, y, 9), 9, 9, 4, 910) + 0.16f * streaks(x, y), 0); });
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
    float seam = 0;                                     // so far from both ends it turns into what all pictures have there; 0: it meets only itself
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
    // 1 at an end, 0 further in; its border is ragged, or a puddle would end in a straight line after all, only elsewhere.
    float at_end(vec2 p) const
    {
        const float away = std::min(p.y, high - p.y);
        return away >= seam ? 0.0f : 1 - ramp(0.02f, 1.0f, away / seam + 0.45f * noise(p, 1.6f, 31) * ramp(0.0f, 0.4f, away));
    }
    float height(vec2 p) const                          // millimetres
    {
        float h = 7.0f * noise(p, 0.9f, 1) + 4.0f * noise(p, 2.3f, 2) + 1.8f * noise(p, 6.1f, 3);
        for (const Hollow& k : hollows) {
            vec2 d = glm::abs(p - k.middle);
            d = glm::min(d, vec2(wide, high) - d) / k.size;
            h -= k.depth * std::exp(-glm::dot(d, d) * 1.1f);
        }
        return glm::mix(h, 1.0f, at_end(p));            // dry
    }
};
// inside: no hollow reaches over an end.
std::vector<Hollow> scattered(float wide, float high, int count, uint64_t seed, float gutter, bool inside = false)
{
    std::vector<Hollow> all;
    Rng own(seed);
    for (int i = 0; i < count; ++i) {
        const float size = own.in(0.35f, 1.15f);
        all.push_back({{own.in(0, wide), own.in(0, high)}, {size * own.in(0.6f, 1.0f), size * own.in(0.8f, 1.5f)}, own.in(8, 13)});
    }
    for (int i = 0; gutter > 0 && i < 7; ++i) all.push_back({{wide / 2 + (i % 2 ? gutter : -gutter) * own.in(0.96f, 1.02f), high * (static_cast<float>(i) + own.in(0, 0.8f)) / 7}, {0.24f, own.in(0.7f, 1.4f)}, 12});
    if (inside) for (Hollow& k : all) k.middle.y = std::clamp(k.middle.y, 1.35f * k.size.y, high - 1.35f * k.size.y);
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
            vec3 c = g.color * (1 - 0.45f * glm::mix(ramp(0.05f, 0.5f, street.clouds(p, 0.8f, 5, 22)), 0.22f, street.at_end(p)));       // the mean of it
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
    save((name + "_normal.jpg").c_str(), w, h, normal, quality - 10);        // no eye finds these two worse; in the colours it sees less than 70 at once
    save((name + "_orm.jpg").c_str(), w, h, orm, quality - 14);
}

bool streets(const std::filesystem::path& sources)
{
    Photo color, relief;
    if (!color.read(sources / "asphalt_02_diff_2k.jpg") || !relief.read(sources / "asphalt_02_disp_2k.jpg")) return false;
    for (int k = 0; k < 2; ++k) {
        const StreetPicture street{kRoadWide, kRoadLong, scattered(kRoadWide, kRoadLong, k ? 9 : 11, 31 + static_cast<uint64_t>(k), k ? 1.75f : 2.62f, true), 900 + 100 * static_cast<uint32_t>(k), 1.1f};
        ground_picture(k ? "town_road_b" : "town_road_a", 2048, 4096, street, [&](vec2 p) {
            // The photograph is laid down twice across and four times along, and shifted between the two pictures.
            const vec2 on = p / 2.8f + vec2(0.37f, 0.61f) * static_cast<float>(k);
            // Repairs: a trench along the street in one, two square patches in the other.
            const float wobble = 0.03f * street.noise(p, 3.0f, 11);
            const float patch = k ? std::max(ramp(0, 0.015f, 0.55f - std::max(std::abs(p.x - 1.9f), std::abs(p.y - 3.1f) - 0.3f) + wobble), ramp(0, 0.015f, 0.42f - std::max(std::abs(p.x - 3.6f), std::abs(p.y - 8.4f)) + wobble))
                                  : ramp(0, 0.015f, std::min(0.34f - std::abs(p.x - 3.9f + wobble), std::min(p.y, kRoadLong - p.y) - 1.3f + wobble));      // it ends before the picture does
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
        }, 74);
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
        if (chance > 0.12f || std::abs(q.x - 0.5f) > 0.30f || std::abs(q.y - 0.5f) > 0.24f) return vec3(0);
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

// Things on shelves. Above: two rows of sixteen backs of books; below: four rows of eight packets. The lowest 1/16 of each is
// bare, for the sides of the box.
void goods_sheet()
{
    constexpr int n = 1024;
    static constexpr vec3 inks[] = {{0.62f, 0.56f, 0.42f}, {0.03f, 0.03f, 0.04f}, {0.60f, 0.40f, 0.08f}, {0.55f, 0.55f, 0.55f}, {0.45f, 0.04f, 0.03f}};
    const auto dye = [](Rng& own) {
        static constexpr vec3 dyes[] = {{0.40f, 0.040f, 0.030f}, {0.030f, 0.085f, 0.24f}, {0.035f, 0.17f, 0.10f}, {0.50f, 0.42f, 0.27f}, {0.55f, 0.27f, 0.035f}, {0.16f, 0.045f, 0.13f},
                                        {0.055f, 0.050f, 0.050f}, {0.10f, 0.25f, 0.28f}, {0.24f, 0.10f, 0.045f}, {0.56f, 0.52f, 0.44f}, {0.50f, 0.10f, 0.14f}, {0.30f, 0.33f, 0.36f}};
        return dyes[own.next() % 12] * own.in(0.65f, 1.15f);
    };
    save_color("town_goods_base.jpg", n, n, [&](int x, int y) {
        const vec2 p = (vec2(x, y) + 0.5f) / static_cast<float>(n);
        const bool book = p.y < 0.5f;
        const vec2 at = book ? p * vec2(16, 4) : (p - vec2(0, 0.5f)) * vec2(8, 8), q = glm::fract(at);
        const int number = book ? static_cast<int>(at.x) + 16 * static_cast<int>(at.y) : 32 + static_cast<int>(at.x) + 8 * static_cast<int>(at.y);
        Rng own(static_cast<uint64_t>(number) * 37 + 11);
        vec3 c = dye(own);
        const vec3 second = dye(own), mark = inks[own.next() % 5];
        const int plan = static_cast<int>(own.next() % 4), first = static_cast<int>(own.next() % 48);
        if (q.y > 0.94f) return c;
        if (book) {     // 1 : 4; the title runs down the back
            const vec2 m(q.x, q.y * 4);
            if (plan == 0 && (m.y < 0.55f || m.y > 3.3f)) c = second;
            if (plan == 1) c = glm::mix(c, mark, ramp(0, 0.02f, 0.03f - std::min(std::abs(m.y - 0.45f), std::abs(m.y - 3.1f))));
            if (plan == 2 && std::abs(m.y - 1.2f) < 0.55f && std::abs(m.x - 0.5f) < 0.36f) c = second;
            for (int i = 0; i < 3 + plan % 2; ++i) c = glm::mix(c, mark, ink(letter(first + i * 5), vec2(m.x - 0.5f, 0.95f + 0.60f * static_cast<float>(i) - m.y) * 1.75f, 0.16f, 0.06f));
            return c * (0.55f + 0.45f * std::sin(kPi * std::clamp(q.x, 0.04f, 0.96f))) * (0.9f + 0.15f * noise2(vec2(x, y) * 0.12f, 0, 0, 871));      // the back is round
        }
        if (plan == 0) c = q.y < 0.36f ? second : c;
        if (plan == 1) c = glm::mix(c, second, ramp(0.01f, 0.0f, glm::length(q - vec2(0.5f, 0.42f)) - 0.30f));
        if (plan == 2) c = glm::mix(c, second, ramp(0.01f, 0.0f, std::abs(q.y - 0.30f - 0.25f * q.x) - 0.10f));
        c = glm::mix(c, mark, ink(plan % 2 ? sketch(first) : letter(first), vec2(q.x - 0.5f, 0.42f - q.y) * 2.1f, 0.11f, 0.03f));
        for (int i = 0; i < 4; ++i) c = glm::mix(c, mark, ink(letter(first + 7 + i * 3), vec2(q.x - 0.20f - 0.20f * static_cast<float>(i), 0.80f - q.y) * 6.0f, 0.15f, 0.06f));
        return c;
    }, 88);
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
    constexpr vec2 in(0.0010f, 0.0005f);
    if (number < kUprights) {
        const vec2 size(1.0f / 12, 0.5f / 3), corner = size * vec2(number % 12, number / 12);
        return picture(width, height, corner + in, corner + size - in);
    }
    const int k = (number - kUprights) % kLongSigns;
    const vec2 size(0.5f, 0.0625f), corner = vec2(0, 0.5f) + size * vec2(k % 2, k / 2);
    return picture(width, height, corner + in, corner + size - in);
}
MeshData sign_ground(int number, float width, float height)
{
    const int k = (number - kUprights) % kLongSigns;
    const vec2 size(0.5f, 0.0625f), corner = vec2(0, 0.5f) + size * vec2(k % 2, k / 2);
    return picture(width, height, corner + size * vec2(0.977f, 0.01f), corner + size * vec2(0.984f, 0.99f));      // a strip that nothing is written on
}
MeshData board_picture(int number, float width, float height)
{
    const int k = number % kBoards;
    const vec2 corner(0.5f * static_cast<float>(k % 2), 0.125f * static_cast<float>(k / 2));
    return picture(width, height, corner + 0.0015f, corner + vec2(0.5f, 0.125f) - 0.0015f);
}
MeshData window_picture(int number, float width, float height)
{
    const vec2 corner(0.25f * static_cast<float>(number % 4), 0.25f * static_cast<float>(number / 4));
    return picture(width, height, corner + 0.003f, corner + 0.247f);
}

void materials()
{
    ModelFile& f = file();
    for (const auto& [name, much] : std::initializer_list<std::pair<const char*, float>>{{"road a", 0.9f}, {"road b", 0.9f}, {"setts", 0.8f}, {"yard", 0.9f}, {"slabs", 0.8f}, {"tarpaulin grey", 0.2f},
             {"render dark", 1.0f}, {"render cream", 1.0f}, {"concrete light", 0.8f}, {"concrete dark", 0.8f}, {"brick brown", 0.9f}, {"cedar dark", 0.8f}, {"cedar grey", 0.8f}, {"roof green", 0.3f}, {"roof grey", 0.6f},
             {"roof tiles", 0.4f}, {"roof tiles blue", 0.2f}, {"roof tiles brown", 0.5f}, {"boards", 0.5f}, {"bark", 0.9f}, {"cloth white", 0.8f}, {"cloth blue", 0.8f}, {"washing red", 0.8f}, {"washing teal", 0.8f}}) f.porosity[name] = much;
    f.grain["road a"] = f.grain["road b"] = 0.008f;
    // As in the lane (night_alley/materials.cpp). Painted plaster keeps more of its colour than cedar and sheet iron do: neighbours must stay different houses.
    for (const char* name : {"stucco white", "stucco grey", "stucco ochre", "stucco rose", "stucco green", "stucco blue"}) f.years[name] = {0.85f, 0.30f};
    for (const char* name : {"iron blue", "iron green", "iron red"}) f.years[name] = {0.75f, 0.45f, 0.60f};
    for (const char* name : {"shutter green", "shutter cream"}) f.years[name] = {0.75f, 0.35f, 0.60f};
    for (const char* name : {"render dark", "render cream"}) f.years[name] = {0.80f, 0.20f};
    for (const char* name : {"concrete light", "concrete dark"}) f.years[name] = {0.70f, 0.10f};
    for (const char* name : {"tiles cream", "tiles brown", "tiles blue"}) f.years[name] = {0.50f, 0.25f};
    for (const char* name : {"roof tiles", "roof tiles blue", "roof tiles brown", "roof green", "roof grey"}) f.years[name] = {0.55f, 0.25f};
    f.years.insert({{"brick brown", {0.45f, 0.20f}}, {"tiles white", {0.50f, 0.10f}}, {"cedar dark", {0.55f, 0.30f}}, {"cedar grey", {0.55f, 0.15f}}, {"boards", {0.50f, 0.15f}}});
    f.soft.insert({"ginkgo", "cloth white", "cloth blue", "washing red", "washing teal"});
    small_materials();
    f.material(tinted("road a", "town_road_a", vec3(1), 1));
    f.material(tinted("road b", "town_road_b", vec3(1), 1));
    f.material(tinted("setts", "town_setts", vec3(1), 1));
    f.material(tinted("yard", "concrete", vec3(0.45f), 0.6f));
    f.material(tinted("slabs", "concrete", vec3(0.62f, 0.60f, 0.58f), 0.42f, 0, 0.8f));
    for (const auto& [name, tint] : {std::pair{"stucco white", vec3(1.05f, 1.02f, 0.95f)}, {"stucco grey", vec3(0.56f, 0.58f, 0.60f)}, {"stucco ochre", vec3(1.05f, 0.72f, 0.32f)}, {"stucco rose", vec3(0.98f, 0.50f, 0.42f)}, {"stucco green", vec3(0.42f, 0.66f, 0.52f)}, {"stucco blue", vec3(0.38f, 0.56f, 0.74f)}}) {
        f.porosity[name] = 0.9f;
        f.material(tinted(name, "town_stucco", tint, 0.95f));
    }
    f.material(tinted("render dark", "render", vec3(0.24f, 0.25f, 0.27f), 0.8f));
    f.material(tinted("render cream", "render", vec3(0.82f, 0.74f, 0.58f), 0.8f));
    f.material(tinted("concrete light", "concrete", vec3(1.35f, 1.32f, 1.25f), 0.75f));
    f.material(tinted("concrete dark", "concrete", vec3(0.50f, 0.52f, 0.55f), 0.70f));
    f.material(tinted("brick brown", "brick_dark", vec3(1.25f, 0.98f, 0.74f), 0.70f));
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
    f.material({.name = "goods", .roughness = 0.42f, .base = "town_goods_base.jpg"});
    for (const auto& [name, tint] : {std::pair{"far walls", vec3(1)}, {"far walls ochre", vec3(1.0f, 0.80f, 0.55f)}, {"far walls brick", vec3(0.95f, 0.55f, 0.42f)}, {"far walls green", vec3(0.62f, 0.80f, 0.70f)}, {"far walls blue", vec3(0.55f, 0.68f, 0.90f)}})
        f.material({.name = name, .color = tint, .roughness = 0.6f, .base = "town_far_base.jpg", .emissive = vec3(1.0f), .light = "town_far_light.jpg", .sheltered = true});
    // A machine that sells drinks. Were the panel at its back as bright as in the lane, cans would be shadows before it.
    f.material({.name = "vending panel", .color = vec3(0.60f), .emissive = vec3(1.2f, 1.6f, 1.9f)});
    f.material({.name = "vending tube", .color = vec3(0.60f), .emissive = vec3(27.0f, 30.0f, 31.0f)});
    f.material({.name = "far roofs", .color = vec3(0.10f, 0.11f, 0.12f), .roughness = 0.45f, .sheltered = true});
    f.material({.name = "far ground", .color = vec3(0.04f), .roughness = 0.6f, .sheltered = true});
    f.material({.name = "bark", .color = vec3(0.30f, 0.26f, 0.22f), .roughness = 0.85f, .base = "rust_base.jpg", .normal = "rust_normal.jpg"});
    // Glass with something behind it, seen from outside where nobody is at home.
    f.material({.name = "window unlit", .color = vec3(0.16f, 0.17f, 0.19f), .roughness = 0.06f, .base = "town_windows_light.jpg"});
    const auto lamp = [&](const char* name, vec3 light) { f.material({.name = name, .color = vec3(0.35f), .roughness = 0.4f, .emissive = light}); };
    // Pictures that light shines through. By day nobody sees that light, but the picture.
    const auto shown = [&](const char* name, vec3 light, const char* picture, const char* paint, vec3 color, float roughness) { f.material({.name = name, .color = color, .roughness = roughness, .base = paint, .emissive = light, .light = picture}); };
    shown("window lit", vec3(1.35f, 1.30f, 1.20f), "town_windows_light.jpg", "town_windows_light.jpg", vec3(0.13f, 0.14f, 0.16f), 0.08f);
    shown("window bright", vec3(2.3f, 2.2f, 2.0f), "town_windows_light.jpg", "town_windows_light.jpg", vec3(0.13f, 0.14f, 0.16f), 0.08f);
    shown("sign lit", vec3(2.2f), "town_signs_light.jpg", "town_signs_light.jpg", alley::kSheet, 0.25f);
    shown("sign lit cold", vec3(1.7f, 2.2f, 2.8f), "town_signs_light.jpg", "town_signs_light.jpg", alley::kSheet, 0.25f);
    shown("paper lit", vec3(1.15f, 0.78f, 0.42f), "lantern_light.jpg", "lantern_base.jpg", vec3(0.75f), 0.8f);      // doors of paper
    lamp("glow pink", vec3(10.0f, 1.3f, 4.6f));
    lamp("glow violet", vec3(4.2f, 1.6f, 11.0f));
    lamp("glow green", vec3(1.0f, 8.5f, 1.9f));
    lamp("glow white", vec3(8.0f, 7.6f, 6.6f));
    lamp("glow honey", vec3(8.0f, 4.2f, 1.05f));        // the lane's "glow gold", which flickers with the loose contact of the bar's sign: see particles.txt
    lamp("room warm", vec3(9.0f, 5.6f, 2.8f));
    lamp("room cold", vec3(5.6f, 7.4f, 7.4f));
    lamp("shop white", vec3(6.4f, 6.9f, 6.6f));
    lamp("street lamp", vec3(20.0f, 13.0f, 6.6f));
    lamp("street lamp cold", vec3(11.0f, 15.0f, 14.5f));
    lamp("globe warm", vec3(5.2f, 3.0f, 1.35f));
    lamp("globe amber", vec3(5.0f, 1.9f, 0.35f));
    lamp("globe rose", vec3(4.6f, 1.2f, 0.9f));
    lamp("globe teal", vec3(0.7f, 3.6f, 3.0f));
    shown("screen", vec3(1.6f, 2.0f, 2.6f), "town_windows_light.jpg", "town_windows_light.jpg", vec3(0.06f), 0.08f);
    lamp("warning lamp", vec3(9.0f, 0.30f, 0.12f));
    for (const auto& [name, tint] : {std::pair{"cloth white", vec3(0.62f, 0.60f, 0.55f)}, {"cloth blue", vec3(0.045f, 0.085f, 0.24f)}, {"washing red", vec3(0.42f, 0.03f, 0.025f)}, {"washing teal", vec3(0.04f, 0.20f, 0.22f)}}) f.material(thin({.name = name, .color = tint, .roughness = 0.85f, .both_sides = true}, 0.35f));
    for (const auto& [name, tint] : {std::pair{"awning red", vec3(0.45f, 0.035f, 0.025f)}, {"awning green", vec3(0.03f, 0.17f, 0.09f)}, {"awning blue", vec3(0.03f, 0.10f, 0.27f)}, {"awning cream", vec3(0.58f, 0.52f, 0.40f)}, {"awning orange", vec3(0.55f, 0.20f, 0.03f)}}) {
        f.material(thin({.name = name, .color = tint, .roughness = 0.75f, .normal = "drops_normal.jpg", .orm = "drops_orm.jpg", .both_sides = true}, 0.25f));     // stronger cloth than that of an umbrella
    }
    for (const auto& [name, tint] : {std::pair{"tarpaulin blue", vec3(0.035f, 0.13f, 0.36f)}, {"tarpaulin green", vec3(0.045f, 0.16f, 0.095f)}, {"tarpaulin grey", vec3(0.30f, 0.31f, 0.31f)}}) f.material({.name = name, .color = tint, .roughness = 0.30f, .both_sides = true});
    for (const auto& [name, tint] : {std::pair{"sack dark", vec3(0.024f, 0.025f, 0.028f)}, {"sack pale", vec3(0.52f, 0.54f, 0.52f)}}) f.material({.name = name, .color = tint, .roughness = 0.22f, .both_sides = true});
    f.material({.name = "ginkgo", .color = vec3(0.62f, 0.42f, 0.045f), .roughness = 0.42f, .both_sides = true});
}

MeshData goods(int number, vec3 size)
{
    const int k = number % kGoods;
    const vec2 cell = k < kBooks ? vec2(1.0f / 16, 0.25f) : vec2(0.125f), corner = k < kBooks ? cell * vec2(k % 16, k / 16) : vec2(0, 0.5f) + cell * vec2(k % 8, k / 8 % 4);
    const vec2 plain = corner + cell * vec2(0.5f, 0.97f);
    MeshData all = picture(size.x, size.y, corner + cell * vec2(0.04f, 0.01f), corner + cell * vec2(0.96f, 0.93f));
    for (Vertex& v : all.vertices) v.position.z = size.z / 2;
    // Two sides, the top, the front: nobody sees the back of what stands on a shelf, or below it.
    append(all, moved(picture(size.z, size.y, plain, plain + 0.0004f), at(size.x / 2, 0, 0) * turn_y(90)));
    append(all, moved(picture(size.z, size.y, plain, plain + 0.0004f), at(-size.x / 2, 0, 0) * turn_y(-90)));
    append(all, moved(picture(size.x, size.z, plain, plain + 0.0004f), at(0, size.y / 2, 0) * turn(-90, {1, 0, 0})));
    return all;
}

// Low clouds that the town lights from below: the lane's sky with more light in it, and an end of the world that is hills and haze
// and not an edge. In the renderer's mapping (base/environment.h): the middle is -Z, the top +Y.
bool write_sky(const std::filesystem::path& out)
{
    constexpr int w = 256, h = 128;
    std::vector<float> rgb;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const float bearing = ((static_cast<float>(x) + 0.5f) / w - 0.5f) * 2 * kPi, down = (static_cast<float>(y) + 0.5f) / h * kPi;
            const vec3 d(std::sin(down) * std::sin(bearing), std::cos(down), -std::sin(down) * std::cos(bearing));
            const float up = std::max(d.y, 0.0f);
            const vec3 across = d / (up + 0.22f);       // clouds are a flat layer
            const float cloud = ramp(-0.35f, 0.45f, fbm2(vec2(across.x, across.z) * 1.1f + 7.0f, 0, 0, 6, 881)), torn = ramp(0.0f, 0.5f, fbm2(vec2(across.x, across.z) * 2.6f, 0, 0, 5, 882));
            const vec3 zenith = glm::mix(vec3(0.014f, 0.027f, 0.062f), vec3(0.052f, 0.064f, 0.105f), cloud) * (1 - 0.25f * torn);
            const vec3 low = glm::mix(vec3(0.050f, 0.050f, 0.075f), vec3(0.135f, 0.090f, 0.088f), cloud);
            const vec3 above = glm::mix(low, zenith, ramp(0.0f, 0.62f, std::pow(up, 0.75f)));
            const vec3 c = d.y < 0 ? glm::mix(vec3(0.040f, 0.037f, 0.050f), vec3(0.006f), ramp(0.0f, 0.25f, -d.y)) : glm::mix(vec3(0.040f, 0.037f, 0.050f), above, ramp(0.0f, 0.07f, d.y));
            for (int k = 0; k < 3; ++k) rgb.push_back(c[k]);
        }
    }
    std::vector<uint8_t> bytes;
    stbi_write_hdr_to_func([](void* to, void* data, int size) {
        const auto* from = static_cast<uint8_t*>(data);
        auto* list = static_cast<std::vector<uint8_t>*>(to);
        list->insert(list->end(), from, from + size);
    }, &bytes, w, h, 3, rgb.data());
    std::ofstream file(out / "town_sky.hdr", std::ios::binary);
    file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    file.close();
    if (!file) std::printf("cannot write the sky\n");
    return static_cast<bool>(file);
}

// `sources` empty: all but the streets, which are made of photographs.
bool write_textures(const std::filesystem::path& sources, const std::filesystem::path& out)
{
    paint_into(out);
    lit_signs();
    painted_boards();
    windows();
    goods_sheet();
    stucco();
    roof_tiles();
    far_walls();
    setts();
    small_pictures();
    return (sources.empty() || streets(sources)) && paint_ok();
}

}   // namespace town
