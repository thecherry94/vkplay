// The lane's pictures. The ground is painted as a whole, so that no puddle comes
// twice: 2.7 mm per pixel across the lane and 5.4 mm along it, where it is seen
// foreshortened. Everything else repeats or shares a sheet.
#include "../paint.h"
#include "alley.h"

#include "base/image_io.h"

#include <stb_image_write.h>   // its code is compiled into image_io.cpp

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <thread>

namespace alley {

using glm::vec2, glm::vec3, glm::vec4;
namespace fs = std::filesystem;

namespace {

using Strokes = std::vector<std::vector<vec2>>;

float to_segment(vec2 p, vec2 a, vec2 b)
{
    const vec2 d = b - a;
    return glm::length(p - a - d * saturate(glm::dot(p - a, d) / std::max(glm::dot(d, d), 1e-9f)));
}
// 1 on the strokes, 0 beside them. p in the strokes' square, x right, y up.
float ink(const Strokes& strokes, vec2 p, float width, float soft = 0.015f)
{
    if (std::max(std::abs(p.x), std::abs(p.y)) > 0.62f) return 0;
    float nearest = 1e9f;
    for (const auto& s : strokes) {
        for (size_t i = 0; i + 1 < s.size(); ++i) nearest = std::min(nearest, to_segment(p, s[i], s[i + 1]));
    }
    return 1 - ramp(width * 0.5f - soft, width * 0.5f + soft, nearest);
}
// Brushed letters: the ink thins out here and there.
float brushed(const Strokes& strokes, vec2 p, float width, uint32_t seed)
{
    const float uneven = 0.02f * noise2(p * 9.0f, 0, 0, seed);
    return ink(strokes, p + vec2(uneven, -uneven), width * (1 + 0.35f * noise2(p * 3.0f, 0, 0, seed + 1)));
}

// Splits the rows of a picture among a few threads.
void rows(int count, const std::function<void(int)>& work)
{
    constexpr int n = 6;
    std::vector<std::thread> threads;
    for (int t = 0; t < n; ++t) {
        threads.emplace_back([&, t] {
            for (int y = t; y < count; y += n) work(y);
        });
    }
    for (std::thread& t : threads) t.join();
}

// A downloaded picture as light, repeated in both directions.
struct Photo {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
    bool read(const fs::path& from)
    {
        uint32_t width = 0, height = 0;
        if (!read_image(from, width, height, rgba)) return false;
        w = static_cast<int>(width), h = static_cast<int>(height);
        return true;
    }
    vec4 texel(int x, int y) const
    {
        const uint8_t* p = &rgba[(static_cast<size_t>((y % h + h) % h) * w + (x % w + w) % w) * 4];
        return vec4(p[0], p[1], p[2], p[3]) / 255.0f;
    }
    vec4 at(vec2 uv) const   // stored values, interpolated
    {
        const vec2 p = uv * vec2(w, h) - 0.5f, low = glm::floor(p), f = p - low;
        const int x = static_cast<int>(low.x), y = static_cast<int>(low.y);
        return glm::mix(glm::mix(texel(x, y), texel(x + 1, y), f.x), glm::mix(texel(x, y + 1), texel(x + 1, y + 1), f.x), f.y);
    }
};

// ---- The ground -------------------------------------------------------------

// Hollows where the lane's water gathers: middle, size, depth in millimetres.
struct Hollow {
    vec2 middle, size;
    float depth;
};
constexpr Hollow kHollows[] = {
    {{-0.15f, 1.75f}, {1.10f, 1.15f}, 13}, {{0.75f, 2.6f}, {0.60f, 0.8f}, 8},   {{-0.55f, -0.7f}, {0.75f, 1.25f}, 11},
    {{0.95f, -1.6f}, {0.60f, 0.95f}, 10},  {{-0.35f, -3.9f}, {0.95f, 1.0f}, 11}, {{0.75f, -6.0f}, {0.85f, 1.35f}, 12},
    {{-0.7f, -8.3f}, {0.8f, 1.2f}, 11},    {{0.45f, -10.9f}, {0.9f, 1.3f}, 12},  {{-0.5f, -13.6f}, {1.1f, 1.1f}, 12},
    {{0.5f, 4.6f}, {1.0f, 0.7f}, 10},
    // Narrow ones in the gutters, and in the ruts of delivery vans.
    {{-1.60f, 3.0f}, {0.30f, 1.3f}, 13},   {{1.64f, 1.45f}, {0.30f, 0.9f}, 13},  {{-1.62f, 0.1f}, {0.30f, 0.9f}, 12}, {{1.58f, -1.0f}, {0.30f, 0.9f}, 12},
    {{1.18f, 3.7f}, {0.17f, 0.9f}, 9},     {{-1.02f, 3.6f}, {0.18f, 0.9f}, 9},  {{0.98f, 0.25f}, {0.15f, 0.8f}, 8},  {{1.64f, -5.2f}, {0.28f, 1.2f}, 11},
    {{-1.60f, -8.4f}, {0.28f, 1.1f}, 11},  {{-1.30f, -12.0f}, {0.30f, 1.0f}, 10}, {{0.05f, -9.4f}, {0.95f, 1.25f}, 12}};
constexpr float kWaterLevel = -5.5f;
// Drops still fall here, from wires and air conditioners: rings on the water.
constexpr vec3 kDrips[] = {{0.42f, 1.25f, 0.34f}, {-0.72f, 2.15f, 0.26f}, {-0.40f, -1.05f, 0.30f}, {0.8f, -5.7f, 0.3f}, {0.3f, -11.0f, 0.3f}};

}   // namespace

// book-begin: wet-ground
Wet wet_ground(float x, float z)
{
    const vec2 p(x, z);
    float h = 7.0f * noise2(p * 0.9f, 0, 0, 301) + 4.0f * noise2(p * 2.3f, 0, 0, 302) + 1.8f * noise2(p * 6.1f, 0, 0, 303);
    h -= 4.0f * ramp(1.55f, 1.85f, std::abs(x));   // gutters along the kerbs
    for (const Hollow& k : kHollows) {
        const vec2 d = (p - k.middle) / k.size;
        h -= k.depth * std::exp(-glm::dot(d, d) * 1.1f);
    }
    return {h, ramp(0.0f, 1.2f, kWaterLevel - h)};
}
// book-end: wet-ground

namespace {

bool ground(const fs::path& sources)
{
    constexpr int w = 2048, h = 4096;
    constexpr float pixel = kGroundWide * 1000 / w, pixel_long = kGroundLong * 1000 / h;   // millimetres
    Photo color, relief;
    if (!color.read(sources / "asphalt_02_diff_2k.jpg") || !relief.read(sources / "asphalt_02_disp_2k.jpg")) return false;
    const auto place = [](int x, int y) {
        return vec2((static_cast<float>(x) + 0.5f) / w * kGroundWide - kGroundWide / 2, (static_cast<float>(y) + 0.5f) / h * kGroundLong + kMouth);
    };
    std::vector<float> height(static_cast<size_t>(w) * h), under(height.size()), stones(height.size());
    rows(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
            const vec2 p = place(x, y);
            const size_t i = static_cast<size_t>(y) * w + x;
            // A repaired trench crosses the lane; finer, and a little higher.
            const float trench = ramp(0.0f, 0.015f, 0.42f - std::abs(p.y + 2.65f + 0.03f * noise2(vec2(p.x * 2, 1.5f), 0, 0, 311))) * ramp(-0.35f, -0.33f, p.x);
            const float stone = (relief.at(p / 3.0f).r - 0.5f) * glm::mix(5.2f, 2.6f, trench) + 0.5f * noise2(p * 90.0f, 0, 0, 304);
            const float top = wet_ground(p.x, p.y).height + stone + 1.6f * trench;
            float depth = kWaterLevel - top, water = depth;
            for (const vec3& d : kDrips) {   // rings on the water
                const float r = glm::distance(p, vec2(d.x, d.y));
                if (r < d.z) water += 0.055f * std::sin(r * 210.0f) * (1 - r / d.z) * ramp(0.0f, 1.0f, depth);
            }
            stones[i] = stone;
            under[i] = depth;
            // Water covers what lies lower; a thin film rounds off the rest.
            const float film = 0.9f;
            height[i] = depth > 0 ? kWaterLevel + (water - depth) : top - film * (1 - std::exp(-(top - kWaterLevel) / film)) * 0.35f;
        }
    });
    const auto at_pixel = [&](int x, int y) { return height[static_cast<size_t>(std::clamp(y, 0, h - 1)) * w + std::clamp(x, 0, w - 1)]; };
    std::vector<uint8_t> normal(height.size() * 4), base(normal.size()), orm(normal.size());
    rows(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
            const size_t i = static_cast<size_t>(y) * w + x;
            const vec2 p = place(x, y);
            const vec3 n = glm::normalize(vec3(-(at_pixel(x + 1, y) - at_pixel(x - 1, y)) / (2 * pixel), (at_pixel(x, y + 1) - at_pixel(x, y - 1)) / (2 * pixel_long), 1));
            const float depth = under[i], water = ramp(-0.15f, 0.35f, depth);
            const float trench = ramp(0.0f, 0.015f, 0.42f - std::abs(p.y + 2.65f + 0.03f * noise2(vec2(p.x * 2, 1.5f), 0, 0, 311))) * ramp(-0.35f, -0.33f, p.x);
            vec3 c = vec3(color.at(p / 3.0f));
            c = vec3(to_linear(c.r), to_linear(c.g), to_linear(c.b));
            c = glm::mix(c, vec3(0.045f, 0.045f, 0.048f), 0.7f * trench);
            // Lines, once white, along both sides.
            const float line = ramp(0.0f, 0.006f, 0.045f - std::abs(std::abs(p.x) - 1.50f)) * ramp(-0.10f, 0.22f, fbm2(p * 5.0f, 0, 0, 5, 321) + 0.05f * stones[i]);
            c = glm::mix(c, vec3(0.42f, 0.41f, 0.36f), 0.75f * line * (1 - trench));
            const float stain = 1 - 0.45f * ramp(0.05f, 0.5f, fbm2(p * 0.8f, 0, 0, 5, 322));
            // Under the bar's canopy the rain did not reach.
            const float dry = ramp(-1.25f, -1.60f, p.x + 0.10f * noise2(p * 4.0f, 0, 0, 323)) * ramp(-6.4f, -5.9f, p.y) * ramp(-0.6f, -1.0f, p.y);
            c *= stain * glm::mix(0.46f, 0.85f, dry);
            c = glm::mix(c, c * 0.45f + vec3(0.010f, 0.009f, 0.007f), water);
            const float low = saturate(0.5f - stones[i] * 0.22f);   // between the stones the film is thicker
            // book-begin: two-kinds
            // Two kinds of surface and nothing between them: water, which the renderer follows like
            // a mirror (roughness below 0.1), and damp stone (0.32 and more).
            float rough = glm::mix(0.52f, 0.34f, low) + 0.12f * fbm2(p * 2.5f, 0, 0, 4, 324);
            rough = glm::mix(std::clamp(rough, 0.32f, 0.70f), 0.80f, dry);
            rough = glm::mix(rough, 0.05f, ramp(0.0f, 0.12f, depth));
            // book-end: two-kinds
            const uint8_t colors[] = {byte(to_srgb(std::max(c.r, 0.012f))), byte(to_srgb(std::max(c.g, 0.012f))), byte(to_srgb(std::max(c.b, 0.012f))), 255};
            const uint8_t normals[] = {byte(n.x * 0.5f + 0.5f), byte(n.y * 0.5f + 0.5f), byte(n.z * 0.5f + 0.5f), 255};
            const uint8_t others[] = {byte(glm::mix(1.0f - 0.35f * low, 1.0f, water)), byte(rough), 0, 255};
            std::copy_n(colors, 4, &base[i * 4]), std::copy_n(normals, 4, &normal[i * 4]), std::copy_n(others, 4, &orm[i * 4]);
        }
    });
    save("ground_base.jpg", w, h, base, 82);
    save("ground_normal.jpg", w, h, normal, 88);
    save("ground_orm.jpg", w, h, orm, 84);
    return true;
}

// ---- Rain on smooth things --------------------------------------------------

void drops()   // 0.25 m wide; heights in millimetres
{
    constexpr int n = 512;
    constexpr float size = 250.0f;
    struct Drop {
        vec2 at;
        float radius, stretch;
    };
    std::vector<Drop> all;
    Rng dice(77);
    for (int i = 0; i < 900; ++i) {
        const float r = 0.8f + 3.4f * std::pow(dice.unit(), 3.5f);
        const vec2 p(dice.in(0, size), dice.in(0, size));
        bool free = true;
        for (const Drop& d : all) {
            const vec2 apart = glm::abs(p - d.at);
            free = free && glm::length(glm::min(apart, size - apart)) > (r + d.radius) * 1.05f;
        }
        if (free) all.push_back({p, r, dice.in(1.0f, 1.35f)});
    }
    std::vector<float> h(static_cast<size_t>(n) * n, 0.0f);
    for (const Drop& d : all) {
        const int reach = static_cast<int>(d.radius * 1.5f / size * n) + 2, cx = static_cast<int>(d.at.x / size * n), cy = static_cast<int>(d.at.y / size * n);
        for (int y = cy - reach; y <= cy + reach; ++y) {
            for (int x = cx - reach; x <= cx + reach; ++x) {
                const vec2 q = (vec2(x, y) + 0.5f) / static_cast<float>(n) * size - d.at;
                const float r = glm::length(vec2(q.x, q.y / d.stretch)) / d.radius;
                if (r < 1) h[static_cast<size_t>((y + n) % n) * n + (x + n) % n] = d.radius * 0.42f * std::sqrt(1 - r * r);
            }
        }
    }
    const Field height(n, n, [&](float u, float v) { return h[static_cast<size_t>(v * n) * n + static_cast<size_t>(u * n)]; });
    save_normal("drops_normal.jpg", height, size / n, 92);
    save_orm("drops_orm.jpg", n, n, [&](int x, int y) {
        const float film = ramp(-0.2f, 0.4f, fbm2(vec2(x, y) * (4.0f / n), 4, 4, 4, 331));
        return vec3(1, height.at(x, y) > 0 ? 0.10f : 0.42f - 0.16f * film, 1);
    });
}

// Years of dust and wiping, for everything made of plastic, cardboard or clay:
// 1 m wide, as a factor on the colour.
void grime()
{
    constexpr int n = 1024;
    const auto dirt = [](vec2 p) {
        const float cloud = ramp(-0.10f, 0.45f, fbm2(p * 4.0f, 4, 4, 6, 335));
        const float scuff = ramp(0.35f, 0.65f, noise2(vec2(p.x * 7.0f, p.y * 90.0f) + 0.0f, 7, 90, 336)) * ramp(0.0f, 0.4f, noise2(p * 5.0f, 5, 5, 337));
        const float specks = ramp(0.50f, 0.62f, noise2(p * 70.0f, 70, 70, 338));
        return vec3(cloud, scuff, specks);
    };
    save_color("grime_base.jpg", n, n, [&](int x, int y) {
        const vec3 d = dirt(vec2(x, y) / static_cast<float>(n));
        return glm::mix(vec3(0.95f), vec3(0.42f, 0.36f, 0.29f), 0.75f * d.x) * (1 - 0.35f * d.z) + vec3(0.04f) * d.y;
    }, 84);
    save_orm("grime_orm.jpg", n, n, [&](int x, int y) {
        const vec3 d = dirt(vec2(x, y) / static_cast<float>(n));
        return vec3(1, 0.55f + 0.35f * d.x + 0.15f * d.y, 1);
    });
}

// One side of a cardboard box: print, a strip of tape, corners gone soft in the rain.
void carton()
{
    constexpr int w = 512, h = 512;
    save_color("carton_base.jpg", w, h, [](int x, int y) {
        const vec2 p((static_cast<float>(x) + 0.5f) / w - 0.5f, (0.5f - (static_cast<float>(y) + 0.5f) / h) * 0.75f);   // the box is 1 wide
        const float stain = fbm2(p * 5.0f, 0, 0, 5, 461);
        vec3 c = vec3(0.37f, 0.245f, 0.135f) * (1 + 0.25f * stain + 0.04f * std::sin(p.y * 420.0f));
        const vec3 print(0.055f, 0.030f, 0.026f);
        const float worn = ramp(-0.35f, 0.05f, fbm2(p * 24.0f, 0, 0, 4, 462) + 0.15f);
        float mark = ink(umbrella_picture(), (p - vec2(-0.27f, -0.02f)) / 0.27f, 0.055f);
        for (int i = 0; i < 4; ++i) mark = std::max(mark, ink(glyph(i * 5 + 1), (p - vec2(0.09f + 0.105f * static_cast<float>(i), 0.06f)) / 0.115f, 0.13f));
        mark = std::max(mark, 1 - ramp(0.003f, 0.006f, std::abs(std::max(std::abs(p.x - 0.25f) / 0.21f, std::abs(p.y + 0.10f) / 0.055f) - 1) * 0.055f));
        for (int i = 0; i < 5; ++i) mark = std::max(mark, ink(glyph(i * 3 + 2), (p - vec2(0.105f + 0.07f * static_cast<float>(i), -0.10f)) / 0.062f, 0.13f, 0.03f));
        c = glm::mix(c, print, 0.85f * mark * worn);
        const float tape = ramp(0.0f, 0.004f, 0.052f - std::abs(p.x + 0.005f * std::sin(p.y * 9))) * ramp(0.20f, 0.21f, p.y + 0.012f * noise2(vec2(p.x * 60.0f, 0.5f), 0, 0, 463));
        c = glm::mix(c, vec3(0.44f, 0.33f, 0.20f), 0.8f * tape);
        const float edge = std::min(0.5f - std::abs(p.x), 0.375f - std::abs(p.y)), soaked = ramp(0.12f, -0.02f, p.y + 0.375f + 0.10f * noise2(p * 6.0f, 0, 0, 464));
        return c * (1 - 0.45f * soaked) * (0.78f + 0.22f * ramp(0.0f, 0.03f, edge));
    }, 86);
}

// The vending machine's side: waves, a moon, a can that never existed.
void vending_side()
{
    constexpr int w = 256, h = 1024;
    save_color("vending_side.jpg", w, h, [](int x, int y) {
        const vec2 p(((static_cast<float>(x) + 0.5f) / w - 0.5f) * 0.54f, (0.5f - (static_cast<float>(y) + 0.5f) / h) * 1.76f);   // metres from the middle
        vec3 c = glm::mix(vec3(0.42f, 0.030f, 0.020f), vec3(0.50f, 0.085f, 0.022f), saturate(p.y + 0.5f));
        const vec3 cream(0.60f, 0.52f, 0.38f);
        c = glm::mix(c, cream, 1 - ramp(0.170f, 0.173f, glm::length(p - vec2(0.02f, 0.42f))));
        c = glm::mix(c, vec3(0.42f, 0.030f, 0.020f), ink(glyph(9), (p - vec2(0.02f, 0.42f)) / 0.24f, 0.12f));
        for (int k = 0; k < 4; ++k) {
            const float line = -0.20f - 0.15f * static_cast<float>(k) + 0.030f * std::sin(p.x * 16 + static_cast<float>(k) * 1.1f);
            c = glm::mix(c, k % 2 ? vec3(0.03f, 0.14f, 0.17f) : cream, ramp(0.0f, 0.004f, 0.030f - std::abs(p.y - line)));
        }
        for (int i = 0; i < 3; ++i) c = glm::mix(c, cream, brushed(glyph(i * 4 + 3), (p - vec2(-0.13f + 0.14f * static_cast<float>(i), 0.09f)) / 0.115f, 0.14f, 440 + static_cast<uint32_t>(i)));
        const float worn = fbm2(p * 9.0f, 0, 0, 5, 445);
        c = glm::mix(c, c * 0.45f, ramp(0.05f, 0.5f, worn) * (0.4f + 0.6f * ramp(-0.2f, -0.85f, p.y)));
        const float scratch = ramp(0.60f, 0.66f, noise2(vec2(p.x * 24.0f + p.y * 9.0f, p.y * 5.0f), 0, 0, 446)) * ramp(0.1f, 0.4f, worn);
        c = glm::mix(c, vec3(0.38f, 0.36f, 0.33f), 0.6f * scratch);
        // Two panels with rivets along the gap between them, and one at the edge.
        const float gap = std::min(std::abs(p.y + 0.66f), std::abs(p.x - 0.235f));
        c = glm::mix(c, vec3(0.012f), 1 - ramp(0.0018f, 0.0032f, gap));
        const vec2 rivet((p.x / 0.09f - std::floor(p.x / 0.09f) - 0.5f) * 0.09f, std::abs(p.y + 0.66f) - 0.022f);
        if (p.x < 0.22f) c = glm::mix(c, vec3(0.30f, 0.27f, 0.25f), 1 - ramp(0.0042f, 0.0052f, glm::length(rivet)));
        // A notice somebody glued on, half torn off.
        const vec2 note = (p - vec2(0.115f, -0.34f)) / vec2(0.075f, 0.055f);
        if (std::max(std::abs(note.x), std::abs(note.y)) < 1 && note.x + note.y + 0.35f * noise2(p * 40.0f, 0, 0, 447) < 0.75f) {
            c = vec3(0.50f, 0.48f, 0.40f) * (0.8f + 0.3f * worn);
            if (note.y > 0.25f) c = glm::mix(c, vec3(0.06f, 0.05f, 0.05f), brushed(glyph(2 + 3 * static_cast<int>(std::floor((note.x + 1) * 2))), vec2(((note.x + 1) * 2 - std::floor((note.x + 1) * 2)) - 0.5f, (note.y - 0.62f) * 1.1f) * 1.3f, 0.14f, 448));
            else if (std::fmod(std::abs(note.y) * 5, 1.0f) < 0.35f) c *= 0.45f;
        }
        return c;
    }, 88);
}

// ---- Signs, posters, cloths -------------------------------------------------

float grid_letters(vec2 uv, int count, int first, float width, uint32_t seed)   // a row of letters filling 0..1
{
    const float x = uv.x * static_cast<float>(count);
    const int k = std::clamp(static_cast<int>(x), 0, count - 1);
    return brushed(glyph(first + k * 5), vec2(x - static_cast<float>(k) - 0.5f, 0.5f - uv.y) * 1.30f, width, seed + static_cast<uint32_t>(k));
}

// One sheet: v 0 .. 1/4 the mender's board; 1/4 .. 1/2 four cloths for the
// bar's door; 1/2 .. 3/4 eight wooden plaques; 3/4 .. 1 four small plates.
void sign_sheet()
{
    constexpr int n = 1024;
    save_color("signs_base.jpg", n, n, [](int x, int y) {
        const vec2 p = (vec2(x, y) + 0.5f) / static_cast<float>(n);
        const float worn = fbm2(p * 14.0f, 14, 14, 5, 341);
        if (p.y < 0.25f) {
            const vec2 q(p.x, p.y * 4);
            vec3 c = vec3(0.025f, 0.075f, 0.065f) * (1 + 0.5f * worn);
            const float frame = ramp(0.0f, 0.02f, 0.045f - std::abs(std::min(std::min(q.x * 4, 4 - q.x * 4), std::min(q.y, 1 - q.y)) - 0.10f));
            float gold = frame * 0.8f;
            if (q.x > 0.15f && q.x < 0.85f) gold = std::max(gold, grid_letters({(q.x - 0.15f) / 0.70f, q.y}, 5, 1, 0.12f, 342));
            for (float side : {0.075f, 0.925f}) gold = std::max(gold, ink(umbrella_picture(), vec2((q.x - side) * 4, 0.5f - q.y) * 1.7f, 0.07f));
            gold *= 1 - ramp(0.25f, 0.45f, worn);
            return glm::mix(c, vec3(0.58f, 0.38f, 0.12f), gold);
        }
        if (p.y < 0.5f) {
            const int k = static_cast<int>(p.x * 4);
            const vec2 q(p.x * 4 - static_cast<float>(k) - 0.5f, 0.5f - (p.y * 4 - 1));
            const float thread = 0.93f + 0.07f * static_cast<float>((x + y) % 2);
            const Strokes picture = k == 1 ? bowl_picture() : glyph(k * 4 + 2);
            const float white = ink(picture, q * 1.45f, 0.10f, 0.03f);
            return glm::mix(vec3(0.026f, 0.034f, 0.085f) * (1 + 0.4f * worn), vec3(0.58f, 0.54f, 0.46f), white) * thread;
        }
        if (p.y < 0.75f) {
            const int k = static_cast<int>(p.x * 8);
            const vec2 q(p.x * 8 - static_cast<float>(k), p.y * 4 - 2);
            const float fibre = 0.5f + 0.5f * noise2(vec2(p.x * 260.0f, p.y * 9.0f), 0, 0, 343 + static_cast<uint32_t>(k));
            const vec3 c = glm::mix(vec3(0.46f, 0.31f, 0.16f), vec3(0.32f, 0.19f, 0.09f), fibre);
            float black = 0;
            for (int j = 0; j < 3; ++j) black = std::max(black, brushed(glyph(k * 3 + j * 5 + 1), vec2((q.x - 0.5f) * 1.15f, (0.21f + 0.29f * static_cast<float>(j) - q.y) * 2) * 1.75f, 0.17f, 350 + static_cast<uint32_t>(k * 4 + j)));
            return glm::mix(c, vec3(0.02f), black);
        }
        const int k = static_cast<int>(p.x * 4);
        const vec2 q(p.x * 4 - static_cast<float>(k) - 0.5f, 0.5f - (p.y * 4 - 3));
        static const vec3 ground_of[] = {{0.52f, 0.36f, 0.035f}, {0.50f, 0.50f, 0.47f}, {0.42f, 0.035f, 0.025f}, {0.06f, 0.16f, 0.34f}};
        static const vec3 ink_of[] = {{0.02f, 0.02f, 0.02f}, {0.03f, 0.05f, 0.16f}, {0.55f, 0.53f, 0.48f}, {0.55f, 0.55f, 0.52f}};
        const float edge = std::max(std::abs(q.x), std::abs(q.y));
        const float mark = std::max(ink(k == 1 ? fish_picture() : glyph(k * 3 + 1), q * 1.5f, 0.13f), ramp(0.0f, 0.01f, 0.012f - std::abs(edge - 0.44f)));
        return glm::mix(ground_of[k], ink_of[k], mark) * (1 - 0.6f * ramp(0.15f, 0.5f, worn));
    }, 88);
}

// Two signs lit from behind, side by side; bright grounds, dark letters.
void light_sheet()
{
    constexpr int w = 512, h = 1024;
    save_color("signs_light.jpg", w, h, [](int x, int y) {
        const vec2 p((static_cast<float>(x) + 0.5f) / w, (static_cast<float>(y) + 0.5f) / h);
        const bool right = p.x >= 0.5f;
        const vec2 q(p.x * 2 - (right ? 1.0f : 0.0f), p.y * 4);
        const int k = std::min(static_cast<int>(q.y), 3);
        const vec2 cell(q.x - 0.5f, 0.5f - (q.y - static_cast<float>(k)));
        const float letters = right && k == 0 ? ink(fish_picture(), cell * 1.35f, 0.09f) : ink(glyph(k * 3 + (right ? 4 : 0)), cell * 1.5f, 0.12f);
        // Two tubes behind the sheet, and dirt along its lower edge.
        const float tubes = 0.80f + 0.20f * std::exp(-std::pow((std::abs(q.x - 0.5f) - 0.2f) * 7.0f, 2.0f));
        const float dirt = 1 - 0.35f * ramp(0.90f, 1.0f, p.y) * (1 + fbm2(p * 20.0f, 0, 0, 3, 361)) - 0.10f * ramp(0.0f, 0.5f, fbm2(p * 9.0f, 0, 0, 5, 362));
        const vec3 light = right ? vec3(0.95f, 0.90f, 0.72f) : vec3(0.98f, 0.62f, 0.24f);
        const vec3 mark = right ? vec3(0.03f, 0.20f, 0.30f) : vec3(0.35f, 0.02f, 0.01f);
        return glm::mix(light, mark, letters) * tubes * dirt;
    }, 88);
}

// The shop across the street seen through frosted glass, 5.0 m x 2.5 m: lamps
// under the ceiling, shelves, and shapes that lost their edges.
void shop_front()
{
    constexpr int w = 1024, h = 512;
    save_color("front_light.jpg", w, h, [](int x, int y) {
        const vec2 p((static_cast<float>(x) + 0.5f) / w * 5.0f, (static_cast<float>(y) + 0.5f) / h * 2.5f);   // metres from the top left
        float light = 0.28f + 0.55f * std::exp(-std::pow((p.y - 0.15f) * 1.1f, 2.0f));
        for (int i = 0; i < 3; ++i) light += 0.35f * std::exp(-std::pow((p.x - 0.85f - 1.65f * static_cast<float>(i)) * 1.5f, 2.0f) - std::pow((p.y - 0.28f) * 9.0f, 2.0f));
        float shade = 0;
        for (int row = 0; row < 3; ++row) {   // what stands on the shelves behind
            const float board = 1.05f + 0.48f * static_cast<float>(row);
            shade = std::max(shade, 0.75f * (1 - ramp(0.015f, 0.050f, std::abs(p.y - board))));
            for (int i = 0; i < 17; ++i) {
                Rng dice(static_cast<uint64_t>(row * 40 + i + 5));
                const float at_x = 0.12f + 0.30f * static_cast<float>(i) + dice.in(-0.06f, 0.06f), high = dice.in(0.10f, 0.36f), wide = dice.in(0.035f, 0.095f);
                if (std::abs(at_x - 2.5f) < 0.55f) continue;   // the door
                shade = std::max(shade, dice.in(0.35f, 0.8f) * (1 - ramp(wide * 0.6f, wide * 1.4f, std::abs(p.x - at_x))) * ramp(board - high - 0.06f, board - high + 0.04f, p.y) * (1 - ramp(board - 0.02f, board + 0.03f, p.y)));
            }
        }
        light *= 1 - 0.8f * shade;
        const vec3 c = glm::mix(vec3(0.55f, 1.0f, 0.92f), vec3(1.0f, 0.95f, 0.80f), 0.6f * std::exp(-std::pow((p.y - 0.25f) * 3.0f, 2.0f)));
        return c * std::min(light, 1.0f) * (0.95f + 0.08f * noise2(p * 40.0f, 0, 0, 431));
    });
}

// A wall's lowest 0.8 m after rain: splashed and soaked, more at the bottom,
// with runs of water. `tile` is how many metres the photograph covers.
void wet_foot(const fs::path& photo, const std::string& to, float tile, const std::function<vec3(vec3)>& color)
{
    Photo base, orm;
    if (!base.read(fs::path(photo) += "_diff_1k.jpg") || !orm.read(fs::path(photo) += "_arm_1k.jpg")) return;
    const auto wet = [=](vec2 uv) {
        const float x = uv.x * tile, y = (1 - uv.y) * tile, n = std::round(tile * 3.0f);
        const float edge = 0.34f + 0.26f * noise2(vec2(uv.x * n, 0.5f), static_cast<int>(n), 0, 451) + 0.12f * noise2(vec2(uv.x * n * 3, y * 3), static_cast<int>(n) * 3, 0, 452);
        const float runs = ramp(0.35f, 0.65f, noise2(vec2(uv.x * n * 9, y * 0.8f + x * 0.0f), static_cast<int>(n) * 9, 0, 453)) * ramp(0.78f, 0.45f, y);
        return std::max(ramp(edge + 0.10f, edge - 0.10f, y), 0.8f * runs);
    };
    save_color((to + "_foot_base.jpg").c_str(), base.w, base.h, [&](int x, int y) {
        const vec4 c = base.texel(x, y);
        return color({to_linear(c.r), to_linear(c.g), to_linear(c.b)}) * (1 - 0.42f * wet((vec2(x, y) + 0.5f) / vec2(base.w, base.h)));
    }, 84);
    save_orm((to + "_foot_orm.jpg").c_str(), orm.w, orm.h, [&](int x, int y) {
        const vec4 c = orm.texel(x, y);
        return vec3(c.r, glm::mix(c.g, 0.30f + 0.12f * c.g, wet((vec2(x, y) + 0.5f) / vec2(orm.w, orm.h))), c.b);
    });
}

// An advertisement painted on the bricks long ago: the mender's umbrella in the
// rain, below it the word on the shop's board. Shares the wall's photographs.
void advert(const fs::path& photo, float tile, const std::function<vec3(vec3)>& color)
{
    Photo base, normal;
    if (!base.read(fs::path(photo) += "_diff_1k.jpg") || !normal.read(fs::path(photo) += "_nor_gl_1k.jpg")) return;
    const vec2 size(kAdvert.x1 - kAdvert.x0, kAdvert.y1 - kAdvert.y0);
    const auto on_bricks = [=](int x, int y, int n) {   // where the wall's own coordinates are here
        return vec2(kAdvert.x0 + (static_cast<float>(x) + 0.5f) / static_cast<float>(n) * size.x, -kAdvert.y1 + (static_cast<float>(y) + 0.5f) / static_cast<float>(n) * size.y) / tile;
    };
    constexpr int n = 2048;
    save_color("advert_base.jpg", n, n, [&](int x, int y) {
        const vec4 c = base.at(on_bricks(x, y, n));
        const vec3 raw(to_linear(c.r), to_linear(c.g), to_linear(c.b)), brick = color(raw);
        const vec2 p = (vec2(x, y) + 0.5f) / static_cast<float>(n) * size * vec2(1, -1) + vec2(-0.5f, 0.5f) * size;   // metres from the middle
        const float uneven = 0.012f * noise2(p * 7.0f, 0, 0, 461);
        const float edge = std::min(1.10f - std::abs(p.x), 0.98f - std::abs(p.y)) + uneven;   // from the field's border inwards
        if (edge < 0) return brick;
        const vec3 cream(0.40f, 0.335f, 0.215f), red(0.36f, 0.032f, 0.020f), green(0.030f, 0.095f, 0.080f);
        vec3 c2 = cream;
        // Rain in slanting strokes, but not below the umbrella.
        const vec2 q = (p - vec2(0, 0.24f)) / 1.12f + vec2(uneven, uneven) * 0.4f;   // the umbrella's square
        const vec2 r(p.x + 0.35f * p.y, p.y + 0.23f * std::floor((p.x + 0.35f * p.y) / 0.115f));
        const vec2 drop((r.x / 0.115f - std::floor(r.x / 0.115f) - 0.5f) * 0.115f, (r.y / 0.31f - std::floor(r.y / 0.31f) - 0.5f) * 0.31f);
        const bool dry = std::abs(q.x) < 0.52f && q.y < 0.10f;
        if (p.y > -0.28f && !dry) c2 = glm::mix(c2, green, 0.8f * (1 - ramp(0.006f, 0.010f, to_segment(drop, {0, -0.055f}, {0, 0.055f}))));
        const float canopy = glm::length((q - vec2(0, 0.02f)) / vec2(0.48f, 0.40f));
        if (q.y > 0.02f) c2 = glm::mix(c2, red, ramp(1.0f, 0.98f, canopy));
        const float line = ink(umbrella_picture(), q, 0.022f, 0.005f);
        c2 = glm::mix(c2, q.y > 0.03f && canopy < 0.97f ? cream : green, line);
        if (std::abs(p.x) < 0.95f && std::abs(p.y + 0.62f) < 0.23f) c2 = glm::mix(c2, green, grid_letters({p.x / 1.90f + 0.5f, 0.5f - (p.y + 0.62f) / 0.44f}, 5, 1, 0.15f, 462));
        c2 = glm::mix(c2, green, ramp(0.0f, 0.004f, 0.012f - std::abs(edge - 0.055f)));
        // Paint keeps the shades of the bricks below it, and is gone in patches, first near the ground.
        const float shade = std::clamp((raw.r + raw.g + raw.b) / 3 / 0.12f, 0.35f, 1.35f);
        const float patches = fbm2(p * 2.6f, 0, 0, 6, 463) + 0.35f * noise2(p * 38.0f, 0, 0, 464) - 0.16f * ramp(-0.35f, -1.0f, p.y);
        const float cover = 0.86f * ramp(-0.42f, -0.02f, patches) * ramp(0.0f, 0.02f, edge);
        return glm::mix(brick, c2 * (0.35f + 0.65f * shade), cover);
    }, 84);
    constexpr int half = 1024;
    save_color("advert_normal.jpg", half, half, [&](int x, int y) {
        vec3 sum(0);
        for (int k = 0; k < 4; ++k) sum += vec3(normal.at(on_bricks(2 * x + k % 2, 2 * y + k / 2, n))) * 2.0f - 1.0f;
        const vec3 s = glm::normalize(sum) * 0.5f + 0.5f;
        return vec3(to_linear(s.x), to_linear(s.y), to_linear(s.z));   // save_color stores sRGB; the numbers themselves must arrive
    }, 88);
}

vec3 weathered(vec3 c, vec2 p, uint32_t seed)
{
    const float faded = fbm2(p * 5.0f, 0, 0, 5, seed), scratch = noise2(vec2(p.x * 160.0f, p.y * 14.0f), 0, 0, seed + 9);
    c = glm::mix(c, vec3(0.40f, 0.37f, 0.32f), 0.25f * ramp(0.0f, 0.5f, faded) + 0.35f * ramp(0.55f, 0.75f, scratch));
    return c * (0.85f + 0.3f * faded);
}

void posters()   // four side by side, each 0.50 m x 0.72 m
{
    constexpr int w = 2048, h = 1024;
    save_color("posters_base.jpg", w, h, [](int x, int y) {
        const float px = (static_cast<float>(x) + 0.5f) / w * 4;
        const int k = static_cast<int>(px);
        const vec2 p((px - static_cast<float>(k) - 0.5f) * 0.50f, (0.5f - (static_cast<float>(y) + 0.5f) / h) * 0.72f);   // metres from the middle
        vec3 c;
        const auto letters = [&](vec2 middle, float size, int number, float width) { return brushed(glyph(number), (p - middle) / size, width, 371 + static_cast<uint32_t>(number)); };
        if (k == 0) {   // night of the moon: an umbrella before a large disc
            const float moon = 1 - ramp(0.150f, 0.152f, glm::length(p - vec2(0, 0.07f)));
            c = glm::mix(vec3(0.016f, 0.030f, 0.085f), vec3(0.62f, 0.52f, 0.33f), moon);
            c = glm::mix(c, vec3(0.45f, 0.035f, 0.02f), 1 - ramp(0.0f, 0.002f, std::max(glm::length((p - vec2(0, 0.0f)) / vec2(1, 0.75f)) - 0.105f, -(p.y - 0.0f))));
            c = glm::mix(c, vec3(0.02f), ink({{{0, 0.10f}, {0, -0.13f}}}, p, 0.006f, 0.001f));
            for (int i = 0; i < 4; ++i) c = glm::mix(c, vec3(0.60f, 0.54f, 0.42f), letters({-0.165f + 0.11f * static_cast<float>(i), -0.26f}, 0.10f, i * 4 + 3, 0.11f));
            const float rain = ramp(0.80f, 0.86f, noise2(vec2((p.x + p.y * 0.25f) * 260.0f, p.y * 14.0f), 0, 0, 381) + 0.35f);
            c = glm::mix(c, vec3(0.30f, 0.38f, 0.50f), 0.5f * rain * (1 - moon));
        } else if (k == 1) {   // rays and a fish
            const float a = std::atan2(p.y + 0.02f, p.x), rays = std::sin(a * 14);
            c = glm::mix(vec3(0.46f, 0.055f, 0.03f), vec3(0.58f, 0.40f, 0.10f), ramp(-0.05f, 0.05f, rays));
            c = glm::mix(c, vec3(0.60f, 0.55f, 0.45f), 1 - ramp(0.130f, 0.132f, glm::length(p - vec2(0, -0.02f))));
            c = glm::mix(c, vec3(0.02f, 0.07f, 0.12f), ink(fish_picture(), (p - vec2(0, -0.02f)) / 0.22f, 0.07f));
            if (p.y > 0.21f) c = glm::mix(vec3(0.03f, 0.03f, 0.04f), vec3(0.60f, 0.52f, 0.38f), std::max(letters({-0.12f, 0.285f}, 0.12f, 6, 0.13f), std::max(letters({0.0f, 0.285f}, 0.12f, 9, 0.13f), letters({0.12f, 0.285f}, 0.12f, 0, 0.13f))));
        } else if (k == 2) {   // umbrellas from above
            c = vec3(0.56f, 0.51f, 0.41f);
            const vec2 cell = glm::floor(p / 0.125f + vec2(0.5f, 0.0f)), q = p - (cell + vec2(0, 0.5f)) * 0.125f;
            static const vec3 cloth[] = {{0.45f, 0.06f, 0.03f}, {0.04f, 0.20f, 0.24f}, {0.55f, 0.33f, 0.05f}, {0.16f, 0.05f, 0.15f}};
            const int kind = ((static_cast<int>(cell.x) * 3 + static_cast<int>(cell.y) * 5) % 4 + 4) % 4;
            const float a = std::atan2(q.y, q.x) + static_cast<float>(kind) * 0.3f, r = glm::length(q) * (1 + 0.035f * (1 - std::abs(std::cos(a * 4))));
            if (p.y > -0.24f && p.y < 0.26f) c = glm::mix(cloth[kind] * (std::cos(a * 4) * std::sin(a * 4) > 0 ? 1.0f : 0.72f), c, ramp(0.050f, 0.0515f, r));
            for (int i = 0; i < 5; ++i) c = glm::mix(c, vec3(0.03f, 0.03f, 0.05f), letters({-0.18f + 0.09f * static_cast<float>(i), -0.30f}, 0.075f, i * 3 + 2, 0.12f));
        } else {   // the bar: a bowl, its steam, a lamp
            c = glm::mix(vec3(0.02f, 0.10f, 0.105f), vec3(0.015f, 0.045f, 0.06f), saturate(p.y + 0.5f));
            c = glm::mix(c, vec3(0.60f, 0.30f, 0.05f), 1 - ramp(0.165f, 0.167f, glm::length(p - vec2(0.03f, 0.10f))));
            c = glm::mix(c, vec3(0.58f, 0.55f, 0.48f), ink(bowl_picture(), (p - vec2(-0.02f, -0.04f)) / 0.33f, 0.065f));
            for (int i = 0; i < 3; ++i) c = glm::mix(c, vec3(0.58f, 0.50f, 0.36f), letters({0.20f, 0.27f - 0.10f * static_cast<float>(i)}, 0.085f, i * 5 + 8, 0.13f));
        }
        const float to_edge = std::min(0.25f - std::abs(p.x), 0.36f - std::abs(p.y));
        if (to_edge < 0.012f) c = vec3(0.50f, 0.47f, 0.40f);
        return weathered(c, p * 3.0f + static_cast<float>(k) * 7.0f, 391);
    }, 84);
}

// The bar's slate, 0.40 m x 0.64 m: a bowl, four dishes with their prices.
void menu()
{
    constexpr int w = 512, h = 1024;
    save_color("menu_base.jpg", w, h, [](int x, int y) {
        const vec2 p(((static_cast<float>(x) + 0.5f) / w - 0.5f) * 0.40f, (0.5f - (static_cast<float>(y) + 0.5f) / h) * 0.64f);   // metres from the middle
        const float wiped = fbm2(vec2(p.x * 9.0f + p.y * 4.0f, p.y * 15.0f), 0, 0, 5, 471), dust = noise2(p * 420.0f, 0, 0, 472);
        const vec3 slate = vec3(0.022f, 0.030f, 0.027f) + vec3(0.035f) * ramp(-0.1f, 0.6f, wiped);
        static const vec3 chalks[] = {{0.62f, 0.60f, 0.54f}, {0.62f, 0.46f, 0.12f}, {0.62f, 0.60f, 0.54f}, {0.60f, 0.24f, 0.20f}};
        float chalk = ink(bowl_picture(), (p - vec2(0, 0.195f)) / 0.20f, 0.045f, 0.012f);
        vec3 color = chalks[0];
        chalk = std::max(chalk, 1 - ramp(0.0016f, 0.0028f, std::max(std::abs(p.y - 0.075f + 0.004f * std::sin(p.x * 30)), std::abs(p.x) - 0.155f)));
        for (int row = 0; row < 4; ++row) {
            const float middle = 0.022f - 0.086f * static_cast<float>(row);
            if (std::abs(p.y - middle) > 0.043f) continue;
            color = chalks[row];
            for (int i = 0; i < 3; ++i) chalk = std::max(chalk, brushed(glyph(row * 3 + i * 5 + 2), (p - vec2(-0.140f + 0.062f * static_cast<float>(i), middle)) / 0.066f, 0.11f, 473 + static_cast<uint32_t>(row * 3 + i)));
            if (p.x > 0.035f && p.x < 0.090f) chalk = std::max(chalk, 1 - ramp(0.0016f, 0.0026f, glm::length(vec2((p.x / 0.014f - std::floor(p.x / 0.014f) - 0.5f) * 0.014f, p.y - middle + 0.018f))));
            for (int i = 0; i < 2 + row % 3; ++i) chalk = std::max(chalk, 1 - ramp(0.0018f, 0.0032f, to_segment(p, {0.108f + 0.014f * static_cast<float>(i), middle - 0.020f}, {0.112f + 0.014f * static_cast<float>(i), middle + 0.020f})));
        }
        return glm::mix(slate, color, chalk * (0.62f + 0.38f * ramp(-0.5f, 0.2f, dust)));
    }, 88);
}

void windows()   // four lit windows in one sheet: curtain, paper and plant, blind, lamp shade
{
    constexpr int n = 512;
    save_color("windows_light.jpg", n, n, [](int x, int y) {
        const vec2 p = (vec2(x, y) + 0.5f) / static_cast<float>(n) * 2.0f;
        const int k = (p.x >= 1 ? 1 : 0) + (p.y >= 1 ? 2 : 0);
        const vec2 q(p.x - std::floor(p.x), p.y - std::floor(p.y));
        const float glow = 0.35f + 0.65f * std::exp(-3.0f * glm::dot(q - vec2(0.45f, 0.30f), q - vec2(0.45f, 0.30f)));
        float light = glow;
        if (k == 0) light *= 0.72f + 0.28f * std::sin(q.x * 58.0f + 4.0f * noise2(vec2(q.x * 5, q.y * 0.7f), 0, 0, 401));
        if (k == 1) {   // leaves against paper
            const float stem = 1 - ramp(0.006f, 0.016f, std::abs(q.x - 0.68f - 0.05f * std::sin(q.y * 5)));
            float shade = q.y > 0.35f ? stem : 0;
            for (int i = 0; i < 9; ++i) {
                const float a = static_cast<float>(i) * 2.4f, reach = 0.10f + 0.015f * static_cast<float>(i % 3);
                const vec2 m(0.68f + std::cos(a) * reach, 0.42f + 0.045f * static_cast<float>(i)), d = q - m, along(std::cos(a), std::sin(a) * 0.5f);
                const float u = glm::dot(d, glm::normalize(along)), v = d.x * along.y - d.y * along.x;
                shade = std::max(shade, 1 - ramp(0.8f, 1.2f, std::hypot(u / 0.085f, v / 0.022f)));
            }
            light = glow * (1 - 0.8f * shade);
        }
        if (k == 2) light *= std::fmod(q.y * 22, 1.0f) < 0.30f ? 0.35f : 0.95f;
        if (k == 3) light = 0.30f + 0.70f * std::exp(-9.0f * glm::dot(q - vec2(0.5f, 0.42f), q - vec2(0.5f, 0.42f)));
        return vec3(light, light * (0.62f + 0.10f * light), light * (0.28f + 0.12f * light));
    });
}

void lantern()   // once around and from top to bottom
{
    constexpr int w = 512, h = 256;
    save_color("lantern_light.jpg", w, h, [](int x, int y) {
        const float u = (static_cast<float>(x) + 0.5f) / w, v = (static_cast<float>(y) + 0.5f) / h;
        const float fibres = 0.92f + 0.14f * fbm2(vec2(u * 24.0f, v * 40.0f), 24, 0, 4, 411);
        const float rib = std::abs(std::fmod(v * 9.0f, 1.0f) - 0.5f) * 2;
        const float middle = 0.50f + 0.50f * std::exp(-std::pow((v - 0.55f) * 2.6f, 2.0f));
        const float side = std::fmod(u * 2, 1.0f) - 0.5f;
        const float letter = brushed(glyph(u < 0.5f ? 5 : 12), vec2(side * 2.6f, (0.5f - v) * 1.7f), 0.13f, 412);
        const float k = fibres * middle * (1 - 0.35f * ramp(0.86f, 0.98f, rib)) * (1 - 0.86f * letter);
        return vec3(k, k * (0.50f + 0.16f * middle), k * (0.20f + 0.12f * middle));
    });
}

}   // namespace

bool write_textures(const fs::path& sources, const fs::path& out)
{
    paint_into(out);
    const bool ok = ground(sources);
    drops();
    grime();
    vending_side();
    carton();
    sign_sheet();
    light_sheet();
    posters();
    menu();
    windows();
    shop_front();
    lantern();
    raincoat_pictures();
    struct Source {
        const char *from, *to;
        std::function<vec3(vec3)> color;
    };
    // Darker than in daylight photographs: the walls are wet.
    for (const Source& s : {Source{"brick_wall_10", "brick_dark", levels(0.05f, 0.105f, 0.9f, {1.10f, 0.98f, 0.92f}, 1.2f)},
                            Source{"red_brick_03", "brick_red", levels(0.12f, 0.12f, 1.0f, {1.08f, 0.96f, 0.90f}, 1.0f)},
                            Source{"concrete_wall_006", "concrete", levels(0.10f, 0.165f, 1.1f, {0.98f, 1.0f, 1.0f}, 0.8f)},
                            Source{"concrete_wall_003", "render", levels(0.42f, 0.38f, 1.3f, {1.0f, 0.98f, 0.93f}, 1.0f)},
                            Source{"damaged_plaster", "plaster", levels(0.24f, 0.21f, 1.15f, {1.0f, 0.99f, 0.95f}, 1.1f)},
                            Source{"long_white_tiles", "tiles", levels(0.50f, 0.36f, 1.2f, {0.96f, 1.0f, 0.98f}, 1.0f)},
                            Source{"black_painted_planks", "paint", levels(0.02f, 0.30f, 0.55f, {1.0f, 1.0f, 1.0f}, 0.2f)},
                            Source{"japanese_cedar_planks", "cedar", levels(0.22f, 0.13f, 1.0f, {1.05f, 0.95f, 0.85f}, 0.9f)},
                            Source{"painted_metal_shutter", "shutter", levels(0.25f, 0.20f, 1.1f, {1.0f, 1.0f, 1.0f}, 0.8f)},
                            Source{"worn_corrugated_iron", "iron_sheet", levels(0.25f, 0.18f, 1.1f, {1.0f, 1.0f, 1.0f}, 1.0f)},
                            Source{"green_metal_rust", "enamel", levels(0.045f, 0.50f, 0.8f, {1.0f, 1.0f, 1.0f}, 0.25f)},
                            Source{"rusty_metal_04", "rust", levels(0.10f, 0.09f, 1.0f, {1.05f, 0.98f, 0.92f}, 1.0f)},
                            Source{"metal_plate", "tread", levels(0.08f, 0.12f, 0.9f, {1.0f, 1.0f, 1.0f}, 0.7f)}}) {
        const std::string from = s.from, to = s.to;
        if (to == "render") grade(sources / (from + "_diff_1k.jpg"), "inside_base.jpg", levels(0.42f, 0.46f, 0.45f, {1.0f, 0.98f, 0.93f}, 0.8f));   // painted walls indoors: less stained
        grade(sources / (from + "_diff_1k.jpg"), (to + "_base.jpg").c_str(), s.color);
        if (const float tile = to == "brick_dark" ? 1.9f : to == "brick_red" ? 1.25f : to == "plaster" ? 2.6f : 0.0f; tile > 0) wet_foot(sources / from, to, tile, s.color);
        if (to == "brick_red") advert(sources / from, 1.25f, s.color);
        grade(sources / (from + "_nor_gl_1k.jpg"), (to + "_normal.jpg").c_str(), {});
        grade(sources / (from + "_arm_1k.jpg"), (to + "_orm.jpg").c_str(), {});
    }
    return ok && paint_ok();
}

// Low clouds after the rain, lit by a city from below. In the renderer's
// mapping (base/environment.h): the middle is -Z, the top +Y.
bool write_sky(const fs::path& out)
{
    constexpr int w = 256, h = 128;
    std::vector<float> rgb;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const float bearing = ((static_cast<float>(x) + 0.5f) / w - 0.5f) * 2 * kPi, down = (static_cast<float>(y) + 0.5f) / h * kPi;
            const vec3 d(std::sin(down) * std::sin(bearing), std::cos(down), -std::sin(down) * std::cos(bearing));
            const float up = std::max(d.y, 0.0f);
            const vec3 across = d / (up + 0.25f);   // clouds are a flat layer
            const float cloud = ramp(-0.35f, 0.45f, fbm2(vec2(across.x, across.z) * 0.9f + 3.0f, 0, 0, 5, 421));
            const float ahead = 0.5f + 0.5f * glm::dot(d, glm::normalize(vec3(0.25f, 0, -1)));
            const vec3 zenith = glm::mix(vec3(0.0100f, 0.0200f, 0.0480f), vec3(0.0300f, 0.0400f, 0.0700f), cloud);
            const vec3 low = vec3(0.075f, 0.052f, 0.056f) * (0.35f + 0.65f * ahead) * (0.6f + 0.6f * cloud);
            const vec3 c = d.y < 0 ? vec3(0.006f) : glm::mix(low, zenith, ramp(0.0f, 0.75f, std::pow(up, 0.7f)));
            for (int k = 0; k < 3; ++k) rgb.push_back(c[k]);
        }
    }
    std::vector<uint8_t> bytes;
    stbi_write_hdr_to_func([](void* to, void* data, int size) {
        const auto* from = static_cast<uint8_t*>(data);
        auto* list = static_cast<std::vector<uint8_t>*>(to);
        list->insert(list->end(), from, from + size);
    }, &bytes, w, h, 3, rgb.data());
    std::FILE* f = std::fopen((out / "night_sky.hdr").string().c_str(), "wb");
    const bool ok = f && std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    if (f) std::fclose(f);
    return ok;
}

}   // namespace alley
