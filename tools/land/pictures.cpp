// The colours of the land, all calculated. What a leaf reflects and lets through comes from measurements (plants.md): mature leaves reflect
// 3, 9 and hardly 1 per cent of red, green and blue as scattered light and let 6, 12 and 0 through. The renderer divides one colour into the two.
#include "land.h"

#include "../paint.h"

#include <cmath>

namespace land {

namespace {

// From the stalk (x = 0) to the tip (1), y from -0.5 to 0.5.
vec3 lime_leaf(int picture, float x, float y)
{
    static constexpr vec3 greens[] = {{0.066f, 0.190f, 0.022f}, {0.080f, 0.215f, 0.026f}, {0.055f, 0.165f, 0.020f}, {0.098f, 0.225f, 0.024f}};
    const vec2 at(x * 9 + 31.0f * static_cast<float>(picture), y * 9);
    vec3 c = greens[picture] * (1 + 0.22f * noise3(vec3(at * 0.7f, 1)) + 0.10f * noise3(vec3(at * 3.0f, 2)));
    // Veins: one along the middle, the others leave it at an angle and bend towards the tip.
    const float side = std::abs(y), along = x - 0.75f * side - 0.35f * side * side, apart = 0.115f;
    const float off = std::abs(along / apart - std::round(along / apart)) * apart, fine = std::abs(noise3(vec3(at * 5.0f, 3)));
    const float vein = std::max(ramp(0.012f, 0.004f, side), 0.75f * ramp(0.007f, 0.002f, off) * ramp(0.5f, 0.3f, side));
    c = glm::mix(c, vec3(0.135f, 0.270f, 0.050f), 0.75f * vein + 0.12f * ramp(0.10f, 0.0f, fine));
    const float spot = noise3(vec3(at * 1.7f, 4 + static_cast<float>(picture)));                  // no leaf stays without a spot
    return glm::mix(c, vec3(0.16f, 0.10f, 0.03f), ramp(0.62f, 0.72f, spot));
}

constexpr vec3 kGreenWood(0.10f, 0.12f, 0.045f);

void leaves(const char* name)
{
    constexpr int kSize = 1024;
    save_color(name, kSize, kSize, [](int px, int py) {
        const float u = (static_cast<float>(px) + 0.5f) / kSize * 2, v = (static_cast<float>(py) + 0.5f) / kSize * 2;
        const int column = static_cast<int>(u), row = static_cast<int>(v);
        const float x = (u - static_cast<float>(column) - 0.04f) / 0.92f, y = (v - static_cast<float>(row) - 0.5f) / 0.94f;
        if (x < 0.02f && std::abs(y) > 0.40f) return kGreenWood;        // for stems
        return lime_leaf(row * 2 + column, x, y);
    }, 95);
}

// Upper half: 32 blades from root to tip, side by side. Lower half: 16 colours from dark to light, in the order of Swatch in meadow.cpp.
void meadow_colours(const char* name)
{
    static constexpr vec3 swatches[16] = {
        {0.72f, 0.72f, 0.66f}, {0.78f, 0.56f, 0.015f}, {0.70f, 0.36f, 0.010f}, {0.52f, 0.13f, 0.27f}, {0.38f, 0.10f, 0.36f}, {0.13f, 0.09f, 0.42f},     // petals
        {0.13f, 0.23f, 0.045f}, {0.40f, 0.31f, 0.13f}, {0.26f, 0.17f, 0.145f}, {0.42f, 0.33f, 0.17f}, {0.20f, 0.25f, 0.085f}, {0.12f, 0.19f, 0.05f},    // stalks and heads
        {0.10f, 0.20f, 0.03f}, {0.10f, 0.20f, 0.03f}, {0.10f, 0.20f, 0.03f}, {0.10f, 0.20f, 0.03f}};
    constexpr int kWide = 256, kHigh = 512;
    save_color(name, kWide, kHigh, [](int px, int py) {
        const float t = static_cast<float>(py) / kHigh * 2;
        if (t >= 1) return swatches[px * 16 / kWide] * (0.62f + 0.42f * (t - 1));
        const int blade = px * 32 / kWide;
        Rng rng(static_cast<uint64_t>(blade) + 5);
        const float warm = rng.in(0, 1), light = rng.in(0.80f, 1.22f), from = rng.in(0.55f, 1.3f);
        vec3 c = light * glm::mix(vec3(0.070f, 0.180f, 0.034f), vec3(0.150f, 0.240f, 0.036f), warm);
        c = glm::mix(vec3(0.17f, 0.19f, 0.075f), c, ramp(0.0f, 0.35f, t));                      // pale where no light gets to it
        c = glm::mix(c, vec3(0.42f, 0.33f, 0.13f), 0.8f * ramp(from, from + 0.25f, t));         // some tips are dry
        if (blade >= 28) c = glm::mix(vec3(0.27f, 0.20f, 0.09f), vec3(0.47f, 0.37f, 0.17f), t) * light;
        return c;
    }, 97);
}

void bark()
{
    // Long ridges that part and meet again, with furrows between them: lines of a noise that is drawn out along the trunk.
    constexpr int kSize = 1024;
    const Field height(kSize, kSize, [](float u, float v) {
        const float bend = 0.55f * noise2({u * 6, v * 3}, 6, 3, 71) + 0.2f * noise2({u * 14, v * 9}, 14, 9, 72);
        const float furrow = std::abs(noise2({u * 18 + bend, v * 3 + 0.3f * bend}, 18, 3, 73)), ridge = ramp(0.02f, 0.34f, furrow);
        const float plates = std::abs(noise2({u * 20 + bend, v * 11}, 20, 11, 74));
        return ridge * (0.72f + 0.28f * ramp(0.02f, 0.12f, plates)) + 0.12f * fbm2({u * 64, v * 40}, 64, 40, 3, 75);
    });
    save_color("land_bark.jpg", kSize, kSize, [&](int x, int y) {
        const float h = height.at(x, y), u = static_cast<float>(x) / kSize, v = static_cast<float>(y) / kSize;
        vec3 c = glm::mix(vec3(0.045f, 0.034f, 0.026f), vec3(0.205f, 0.170f, 0.135f), ramp(0.05f, 0.95f, h));
        c *= 1 + 0.25f * fbm2({u * 9, v * 9}, 9, 9, 4, 76);
        const float moss = ramp(0.12f, 0.42f, fbm2({u * 5, v * 4}, 5, 4, 4, 77)) * ramp(0.25f, 0.7f, h);
        return glm::mix(c, vec3(0.125f, 0.150f, 0.075f), 0.55f * moss);
    });
    save_normal("land_bark_n.png", Field(kSize, kSize, [&](float u, float v) { return 0.016f * height.at(static_cast<int>(u * kSize), static_cast<int>(v * kSize)); }), 1.0f / kSize);
    save_orm("land_bark_orm.jpg", kSize, kSize, [&](int x, int y) { return vec3(1 - 0.7f * hollow(height, x, y, 10, 0.6f), 0.92f - 0.12f * height.at(x, y), 0); });
}

}   // namespace

void materials()
{
    ModelFile& f = file();
    f.porosity["bark"] = 0.8f, f.porosity["soil"] = 1;
    f.material({.name = "bark", .base = "land_bark.jpg", .normal = "land_bark_n.png", .orm = "land_bark_orm.jpg"});
    f.material({.name = "lime leaves", .roughness = 0.46f, .base = "land_lime.jpg", .both_sides = true});
    f.material({.name = "meadow", .roughness = 0.52f, .base = "land_meadow.png", .both_sides = true});
    f.material({.name = "soil", .color = vec3(0.10f, 0.085f, 0.045f)});
}

bool write_pictures(const std::filesystem::path& out)
{
    paint_into(out);
    leaves("land_lime.jpg");
    meadow_colours("land_meadow.png");
    bark();
    return paint_ok();
}

// A shoot seen from above, for the trial of leaves as pictures with holes.
bool write_card(const std::filesystem::path& out, const MeshData& shoot, vec2 low, vec2 high)
{
    paint_into(out);
    constexpr int kSize = 512;
    std::vector<uint8_t> rgba(static_cast<size_t>(kSize) * kSize * 4, 0);
    std::vector<float> top(static_cast<size_t>(kSize) * kSize, -1e9f);
    for (size_t i = 0; i < rgba.size(); i += 4) rgba[i] = 72, rgba[i + 1] = 118, rgba[i + 2] = 40;
    for (size_t i = 0; i < shoot.indices.size(); i += 3) {
        const Vertex* corner[3];
        vec2 p[3];
        for (size_t k = 0; k < 3; ++k) {
            corner[k] = &shoot.vertices[shoot.indices[i + k]];
            p[k] = (vec2(corner[k]->position.x, corner[k]->position.z) - low) / (high - low) * static_cast<float>(kSize);
        }
        const auto across = [](vec2 a, vec2 b) { return a.x * b.y - a.y * b.x; };
        const float area = across(p[1] - p[0], p[2] - p[0]);
        if (std::abs(area) < 1e-6f) continue;
        const vec2 lo = glm::min(p[0], glm::min(p[1], p[2])), hi = glm::max(p[0], glm::max(p[1], p[2]));
        for (int y = std::max(static_cast<int>(lo.y), 0); y <= std::min(static_cast<int>(hi.y), kSize - 1); ++y) {
            for (int x = std::max(static_cast<int>(lo.x), 0); x <= std::min(static_cast<int>(hi.x), kSize - 1); ++x) {
                const vec2 at(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
                const float b = across(at - p[0], p[2] - p[0]) / area, c = across(p[1] - p[0], at - p[0]) / area;
                if (b < 0 || c < 0 || b + c > 1) continue;
                const auto mix = [&](auto v) { return v(*corner[0]) * (1 - b - c) + v(*corner[1]) * b + v(*corner[2]) * c; };
                const float high_up = mix([](const Vertex& v) { return v.position.y; });
                const size_t pixel = static_cast<size_t>(y) * kSize + static_cast<size_t>(x);
                if (high_up < top[pixel]) continue;
                top[pixel] = high_up;
                const vec2 uv = 2.0f * mix([](const Vertex& v) { return v.uv; });
                const int column = std::min(static_cast<int>(uv.x), 1), row = std::min(static_cast<int>(uv.y), 1);
                const vec3 color = uv.x < 0.02f ? kGreenWood : lime_leaf(row * 2 + column, (uv.x - static_cast<float>(column) - 0.04f) / 0.92f, (uv.y - static_cast<float>(row) - 0.5f) / 0.94f);
                for (int k = 0; k < 3; ++k) rgba[4 * pixel + static_cast<size_t>(k)] = byte(to_srgb(color[k]));
                rgba[4 * pixel + 3] = 255;
            }
        }
    }
    save("land_shoot.png", kSize, kSize, rgba);
    return paint_ok();
}

}   // namespace land
