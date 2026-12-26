// What one buys and what it comes in: cans with labels, and crates for bottles. What one knows a crate by, from two metres: the hole for the hand, the thick rim that the next one stands on, posts at the corners,
// a panel with a name on it. And no two in a stack have quite the same colour.
#include "alley.h"
#include "ink.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <string>

using glm::vec2, glm::vec3, glm::mat4;

namespace alley {

namespace {

constexpr float kWide = 0.42f, kDeep = 0.32f, kHigh = 0.27f, kThick = 0.012f;
constexpr float kRim = 0.026f;                           // high
constexpr float kUnevenPrint = 0.30f;                    // so much of the ink may be missing where the stamp has not pressed
constexpr float kPanelLow = 0.020f, kPanelHigh = 0.112f; // where the name stands

struct Colour {
    const char* name;
    vec3 fresh, old;                    // the sun has been at some of them
    vec3 print[2];
};
constexpr std::array<Colour, 4> kColours = {{
    {"red", {0.50f, 0.030f, 0.022f}, {0.47f, 0.060f, 0.042f}, {{0.68f, 0.64f, 0.56f}, {0.62f, 0.42f, 0.05f}}},
    {"yellow", {0.62f, 0.36f, 0.018f}, {0.58f, 0.40f, 0.075f}, {{0.40f, 0.030f, 0.022f}, {0.030f, 0.055f, 0.16f}}},
    {"blue", {0.022f, 0.075f, 0.30f}, {0.050f, 0.125f, 0.33f}, {{0.66f, 0.65f, 0.60f}, {0.60f, 0.50f, 0.12f}}},
    {"green", {0.020f, 0.115f, 0.055f}, {0.045f, 0.145f, 0.080f}, {{0.66f, 0.65f, 0.58f}, {0.62f, 0.44f, 0.06f}}},
}};

// One side of a crate, 0 .. 1 across and from the top down: what years in yards make of it. Dirt keeps where nobody wipes, below the rim, in the
// corners by the posts, around the panel; what sticks out is scuffed by the next crate.
struct Wear {
    float dirt, scuff, bright;
};
Wear wear_at(vec2 p)
{
    const vec2 at = p * vec2(kWide, kHigh);              // metres
    const auto below = [&](float edge, float reach) { return at.y < edge ? 0.0f : std::exp(-(at.y - edge) / reach); };
    const float cloud = fbm2(p * vec2(3, 2), 3, 2, 5, 471), fine = noise2(at * 900.0f, 0, 0, 472);
    const float post = std::min(std::abs(at.x - 0.043f), std::abs(kWide - 0.043f - at.x));
    float dirt = 0.62f * below(kRim, 0.010f) + 0.42f * std::exp(-post / 0.004f) + 0.50f * ramp(0.040f, 0.0f, kHigh - at.y) + 0.30f * std::exp(-std::abs(at.y - (kHigh - kPanelHigh)) / 0.003f);
    dirt = dirt * (0.75f + 0.8f * cloud) + 0.22f * ramp(0.05f, 0.5f, cloud) + 0.05f * fine;
    // Scuffs run along: dark ones of rubber and dirt, pale ones where the skin of the plastic is gone.
    const auto scratches = [&](float across, float along, uint32_t seed, float from) {
        return ramp(from, from + 0.12f, noise2(vec2(at.x * along, at.y * across), 0, 0, seed)) * ramp(0.05f, 0.45f, noise2(at * 34.0f, 0, 0, seed + 1));
    };
    const float rim = at.y < kRim || at.y > kHigh - 0.016f ? 1.0f : 0.45f;
    return {saturate(dirt), saturate(rim * (scratches(620, 26, 473, 0.42f) + 0.7f * scratches(410, 60, 475, 0.45f))), saturate(rim * scratches(760, 20, 477, 0.40f))};
}

// The sides as metres: 0 at the foot, the picture once around each side.
MeshData as_side(MeshData mesh, float length)
{
    for (Vertex& v : mesh.vertices) v.uv = {v.position.x / length + 0.5f, 1 - v.position.y / kHigh};
    return mesh;
}
MeshData plain_box(vec3 size, vec2 where = {0.5f, 0.25f})       // small parts take one place of the picture
{
    MeshData mesh = block(size);
    for (Vertex& v : mesh.vertices) v.uv = where + vec2(v.position.x, -v.position.y) * 0.3f;
    return mesh;
}

int crate_of(const Colour& colour, size_t row, bool old, bool full)
{
    Parts parts;
    const std::string body_name = std::format("crate {}{}", colour.name, old ? " old" : "");
    const char* body = body_name.c_str();
    constexpr float post = 0.043f, window_low = 0.122f, window_high = 0.206f;
    const MeshData front = as_side(wall_panel({-kWide / 2, -kWide / 2 + post, -0.011f, 0.011f, kWide / 2 - post, kWide / 2}, {0, window_low, window_high, kHigh}, [](int i, int j) { return !(j == 1 && (i == 1 || i == 3)); }, kThick, 0.0025f, 1), kWide);
    const float d = kDeep - 0.004f;
    const MeshData end = as_side(wall_panel({-d / 2, -0.056f, 0.056f, d / 2}, {0, 0.194f, 0.229f, kHigh}, [](int i, int j) { return !(j == 1 && i == 1); }, kThick, 0.0025f, 1), d);
    const auto around = [&](float s, bool long_side) { return long_side ? turn_y(s) * at(0, 0, kDeep / 2 - kThick / 2) : turn_y(s + 90) * at(0, 0.0008f, kWide / 2 - kThick / 2 - 0.0012f); };
    for (const float s : {0.0f, 180.0f}) {
        put(parts, body, front, around(s, true)), put(parts, body, end, around(s, false));
        for (const bool long_side : {true, false}) {
            const mat4 side = around(s, long_side) * at(0, 0, kThick / 2);       // its face
            const float length = long_side ? kWide + 0.012f : kDeep - 0.012f;
            put(parts, body, as_side(moved(rounded_box({length, kRim, 0.012f}, 0.003f, {1, Grain::None, {}}), at(0, kHigh - kRim / 2 + 0.001f, 0)), length), side * at(0, 0, 0.001f));
            put(parts, body, as_side(moved(rounded_box({length, 0.016f, 0.012f}, 0.003f, {1, Grain::None, {}}), at(0, 0.0085f, 0)), length), side * at(0, 0, -0.001f));
            const int ribs = static_cast<int>(length / 0.034f);
            for (int i = 0; i < ribs; ++i) put(parts, body, plain_box({0.0035f, 0.012f, 0.010f}, {0.3f, 0.16f}), side * at((static_cast<float>(i) - 0.5f * static_cast<float>(ribs - 1)) * 0.034f, kHigh - kRim - 0.0045f, 0.0004f));
            for (const float a : {-1.0f, 1.0f}) for (const float b : {0.012f, 0.031f}) put(parts, body, plain_box({0.0045f, kHigh - kRim - 0.012f, 0.008f}, {0.05f, 0.45f}), side * at(a * (length / 2 - 0.006f - b), (kHigh - kRim) / 2, -0.001f));
            // The panel: a flat field with a raised border, and the name printed on it.
            const float wide = long_side ? 0.286f : 0.196f, high = 0.0715f, middle = (kPanelLow + kPanelHigh) / 2;
            const float v = 0.125f * static_cast<float>(row), cut = 0.5f - 0.5f * wide / 0.286f;
            put(parts, "crate print", picture(wide, high, {cut, v + 0.002f}, {1 - cut, v + 0.123f}), side * at(0, middle, 0.0006f));
            for (const float up : {-1.0f, 1.0f}) put(parts, body, plain_box({wide + 0.010f, 0.004f, 0.005f}, {0.5f, 0.7f}), side * at(0, middle + up * (high / 2 + 0.002f), 0));
        }
    }
    put(parts, body, plain_box({kWide - 0.02f, 0.012f, kDeep - 0.02f}, {0.5f, 0.92f}), at(0, 0.010f, 0));
    for (const float x : {-0.098f, 0.0f, 0.098f}) put(parts, body, plain_box({0.0035f, 0.118f, kDeep - 0.026f}, {0.5f, 0.6f}), at(x, 0.074f, 0));
    for (const float z : {-0.0485f, 0.0485f}) put(parts, body, plain_box({kWide - 0.026f, 0.115f, 0.0035f}, {0.5f, 0.6f}), at(0, 0.0727f, z));
    if (full) {
        for (int j = 0; j < 3; ++j) {
            for (int i = 0; i < 4; ++i) {
                const float r = 0.036f, hh = 0.29f;
                put(parts, (i * 3 + j) % 5 == 0 ? "glass green" : "glass brown", turned({{0, 0, true}, {r, 0, true}, {r, 0.17f}, {r * 0.4f, 0.235f}, {r * 0.38f, hh, true}, {0, hh}}, 9, 2, 1, 0.2f), at(-0.147f + 0.098f * static_cast<float>(i), 0.018f, -0.097f + 0.097f * static_cast<float>(j)));
            }
        }
    }
    return file.mesh(std::format("crate, plastic {}{}{}", colour.name, old ? ", old" : "", full ? ", full" : ""), parts);
}

// Eight kinds of cans, each once around itself; what it is stands in the middle, which the can turns to whoever buys.
constexpr int kCans = 8;
struct Label {
    vec3 ground, band, mark;
};
constexpr std::array<Label, kCans> kLabels = {{{{0.46f, 0.020f, 0.016f}, {0.70f, 0.68f, 0.62f}, {0.70f, 0.68f, 0.62f}},  {{0.70f, 0.70f, 0.66f}, {0.020f, 0.11f, 0.34f}, {0.020f, 0.11f, 0.34f}},
                                               {{0.018f, 0.075f, 0.28f}, {0.62f, 0.50f, 0.10f}, {0.68f, 0.67f, 0.62f}}, {{0.60f, 0.36f, 0.020f}, {0.24f, 0.045f, 0.012f}, {0.10f, 0.022f, 0.010f}},
                                               {{0.030f, 0.17f, 0.065f}, {0.60f, 0.62f, 0.42f}, {0.66f, 0.67f, 0.55f}}, {{0.030f, 0.026f, 0.024f}, {0.42f, 0.27f, 0.08f}, {0.60f, 0.46f, 0.20f}},
                                               {{0.72f, 0.64f, 0.48f}, {0.42f, 0.10f, 0.030f}, {0.30f, 0.060f, 0.022f}}, {{0.55f, 0.13f, 0.22f}, {0.72f, 0.66f, 0.62f}, {0.72f, 0.70f, 0.66f}}}};

// Ink that a stamp has left: here a little more of it, there less.
float printed(float mark, vec2 metres, uint32_t seed) { return mark * (1 - kUnevenPrint * (0.5f + 0.5f * noise2(metres * 260.0f, 0, 0, seed)) - 0.5f * kUnevenPrint * (0.5f + 0.5f * noise2(metres * 900.0f, 0, 0, seed + 1))); }

}   // namespace

MeshData can(int kind, float radius, float high, int sides)
{
    MeshData mesh = moved(turned({{0, 0.004f, true}, {radius * 0.85f, 0, true}, {radius, 0.010f}, {radius, high - 0.014f, true}, {radius * 0.82f, high, true}, {0, high - 0.004f}}, sides, 1, 1, 1), turn_y(180));      // the picture begins at its back
    const vec2 cell(0.25f, 0.5f), corner = cell * vec2(kind % 4, kind / 4);
    for (Vertex& v : mesh.vertices) {
        const float r = glm::length(vec2(v.position.x, v.position.z));
        // Lid and bottom take the bare edge of the picture.
        const float up = r < radius * 0.9f ? (v.position.y > high / 2 ? 0.985f : 0.015f) : glm::mix(0.03f, 0.955f, v.position.y / high);
        v.uv = corner + cell * vec2(0.01f + 0.98f * v.uv.x, 1 - up);
    }
    return mesh;
}

int crate(const std::string& plastic, bool old, bool full)
{
    for (size_t i = 0; i < kColours.size(); ++i) if (plastic == kColours[i].name) return crate_of(kColours[i], 2 * i + (old ? 1 : 0), old, full);
    std::printf("no crate is %s\n", plastic.c_str());
    std::exit(1);
}

void crate_materials()
{
    for (const Colour& c : kColours) {
        for (const bool old : {false, true}) {
            const std::string name = std::format("crate {}{}", c.name, old ? " old" : "");
            file.years[name] = {old ? 0.70f : 0.45f, 0.04f};
            file.material({.name = name.c_str(), .color = old ? c.old : c.fresh, .roughness = 1, .base = "crate_base.jpg", .orm = "crate_orm.jpg"});
        }
    }
    file.material({.name = "cans", .roughness = 0.32f, .base = "cans_base.jpg"});
    file.years["crate print"] = {0.50f, 0.04f};
    file.material({.name = "crate print", .roughness = 0.5f, .base = "crate_print.jpg"});
}

void crate_pictures()
{
    constexpr int w = 512, h = 256;
    const auto at_pixel = [](int x, int y) { return vec2((static_cast<float>(x) + 0.5f) / w, (static_cast<float>(y) + 0.5f) / h); };
    save_color("crate_base.jpg", w, h, [&](int x, int y) {
        const Wear k = wear_at(at_pixel(x, y));
        return glm::mix(glm::mix(vec3(0.86f + 0.10f * k.bright), vec3(0.34f, 0.31f, 0.27f), 0.80f * k.dirt), vec3(0.30f), 0.62f * k.scuff);
    }, 88);
    save_orm("crate_orm.jpg", w, h, [&](int x, int y) {
        const Wear k = wear_at(at_pixel(x, y));
        return vec3(1 - 0.3f * k.dirt, std::clamp(0.40f + 0.34f * k.dirt + 0.22f * k.scuff + 0.16f * k.bright, 0.35f, 0.9f), 0);
    });
    // Eight names, for each colour one on fresh and one on old plastic.
    constexpr int n = 512;
    save_color("crate_print.jpg", n, n, [](int x, int y) {
        const vec2 p((static_cast<float>(x) + 0.5f) / n * 4, (static_cast<float>(y) + 0.5f) / n * 8);
        const int row = std::min(static_cast<int>(p.y), 7), k = row / 2, old = row % 2;
        const Colour& c = kColours[static_cast<size_t>(k)];
        const vec2 q(p.x, p.y - static_cast<float>(row));        // 4 x 1
        const auto square = [&](float middle, float size) { return vec2(q.x - middle, 0.5f - q.y) / size; };
        float mark = 0;
        if (old) {               // a name with a line above and below
            for (int i = 0; i < 4; ++i) mark = std::max(mark, ink(glyph(row * 5 + i * 3 + 1), square(0.83f + 0.78f * static_cast<float>(i), 0.74f), 0.19f));
            mark = std::max(mark, ramp(0.0f, 0.01f, 0.022f - std::abs(std::abs(q.y - 0.5f) - 0.43f)) * ramp(1.80f, 1.79f, std::abs(q.x - 2)));
        } else {                 // a picture in a disc, and a name
            const auto drawing = k == 0 ? fish_picture() : k == 1 ? bowl_picture() : k == 2 ? umbrella_picture() : glyph(9);
            const float disc = 1 - ramp(0.40f, 0.42f, glm::length(square(0.62f, 1)));
            mark = std::max(disc - ink(drawing, square(0.62f, 0.58f), 0.10f), 0.0f);
            for (int i = 0; i < 3; ++i) mark = std::max(mark, ink(glyph(row * 4 + i * 5 + 2), square(1.55f + 0.80f * static_cast<float>(i), 0.80f), 0.20f));
        }
        const vec2 metres = q * vec2(0.0715f);
        const float lost = ramp(0.22f, 0.40f, fbm2(metres * 42.0f, 0, 0, 5, 481 + static_cast<uint32_t>(row)) + (old ? 0.08f : -0.06f)), scratch = ramp(0.50f, 0.60f, noise2(vec2(metres.x * 24, metres.y * 700), 0, 0, 490 + static_cast<uint32_t>(row)));
        mark *= (1 - lost) * (1 - 0.8f * scratch);
        const float dirt = 0.18f * ramp(0.0f, 0.5f, fbm2(metres * 14.0f, 0, 0, 5, 498)) + 0.30f * ramp(0.08f, 0.0f, std::min(q.y, 1 - q.y));
        mark = printed(mark, metres, 499 + 2 * static_cast<uint32_t>(row));
        const vec3 ground = 0.86f * (old ? c.old : c.fresh);
        return glm::mix(glm::mix(ground, 0.88f * c.print[old], mark), vec3(0.10f, 0.09f, 0.075f), dirt);
    }, 88);
    constexpr int cw = 1024, ch = 512;                      // 25 cm around and 15 high: four pixels for a millimetre
    save_color("cans_base.jpg", cw, ch, [](int x, int y) {
        const vec2 p((static_cast<float>(x) + 0.5f) / cw * 4, (static_cast<float>(y) + 0.5f) / ch * 2);
        const int k = std::min(static_cast<int>(p.x), 3) + 4 * std::min(static_cast<int>(p.y), 1);
        const vec2 q = glm::fract(p);
        if (q.y < 0.045f || q.y > 0.965f) return vec3(0.56f, 0.57f, 0.58f);         // bare metal
        const Label& l = kLabels[static_cast<size_t>(k)];
        const vec2 front((q.x - 0.5f) * 0.195f, (0.5f - q.y) * 0.15f);              // metres, from the middle of what one sees
        vec3 c = l.ground * (1 + 0.10f * std::cos((q.x - 0.5f) * 6.2832f));
        const float wave = 0.010f * std::sin(q.x * 6.2832f * static_cast<float>(1 + k % 3) + static_cast<float>(k));
        const auto line = [&](float at, float thick) { return 1 - ramp(thick - 0.0006f, thick + 0.0006f, std::abs(front.y - at)); };
        if (k % 3 == 0) c = glm::mix(c, l.band, line(-0.034f + wave, 0.011f));
        else if (k % 3 == 1) c = glm::mix(c, l.band, std::max(line(0.050f, 0.004f), line(-0.050f, 0.007f)));
        else c = glm::mix(c, l.band, ramp(0.0f, 0.001f, front.y - 0.028f - 2.2f * wave));
        const float disc = 1 - ramp(0.0225f, 0.0232f, glm::length(front - vec2(0, 0.004f)));
        const auto drawing = k % 4 == 0 ? glyph(2 * k + 3) : k % 4 == 1 ? fish_picture() : k % 4 == 2 ? umbrella_picture() : bowl_picture();
        const float shape = ink(drawing, (front - vec2(0, 0.004f)) / (k % 2 ? 0.032f : 0.044f), 0.11f);
        c = k % 2 ? glm::mix(c, glm::mix(l.mark, l.ground, shape), disc) : glm::mix(c, l.mark, shape);
        for (int i = 0; i < 3; ++i) c = glm::mix(c, l.mark, ink(glyph(k * 3 + i * 4 + 1), (front - vec2(-0.016f + 0.016f * static_cast<float>(i), -0.0315f)) / 0.0145f, 0.16f, 0.04f));
        return glm::clamp(c, vec3(0.018f), vec3(0.70f));
    }, 91);
}

}   // namespace alley
