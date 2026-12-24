// Pictures for the showcase scene. A material's pictures are painted from one
// height field, so colour, relief, roughness and occlusion belong together.
#include "showcase_textures.h"

#include "mesh_builder.h"
#include "paint.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using glm::vec2, glm::vec3, glm::vec4;

namespace {

void limewash()   // 2.5 m wide; heights in millimetres
{
    constexpr int n = 1024;
    const Field coat(n, n, [](float u, float v) { return fbm2(vec2(u, v) * 3.0f, 3, 3, 5, 1); });
    // book-begin: brush
    // Brush marks: spots smeared along the way the brush went. Two coats, the second across the first, and neither
    // straight. (Noise stretched along the picture's edges shows its grid instead: lines at even distances, like linen.)
    const auto coat_of_paint = [](float across, uint32_t seed) {
        const Field spots(n, n, [&](float u, float v) { return fbm2(vec2(u, v) * 96.0f, 96, 96, 2, seed); });
        return Field(n, n, [spots, across, seed](float u, float v) {
            constexpr int reach = 34;   // pixels to both sides: marks 17 cm long
            float sum = spots.at(static_cast<int>(u * n), static_cast<int>(v * n));
            for (const float way : {-1.0f, 1.0f}) {
                vec2 p = vec2(u, v) * static_cast<float>(n);
                for (int i = 0; i < reach; ++i) {
                    const vec2 q = p / static_cast<float>(n);
                    const float angle = across + 0.9f * noise2(q * 3.0f, 3, 3, seed + 1) + 0.5f * noise2(q * 9.0f, 9, 9, seed + 2);
                    p += way * vec2(std::cos(angle), std::sin(angle));
                    sum += spots.at(static_cast<int>(std::floor(p.x)), static_cast<int>(std::floor(p.y)));
                }
            }
            return sum / (2 * reach + 1) * 3.0f;
        });
    };
    const Field lower = coat_of_paint(1.4f, 301), upper = coat_of_paint(0.2f, 311);
    const Field strokes(n, n, [&](float u, float v) {
        const int x = static_cast<int>(u * n), y = static_cast<int>(v * n);
        return glm::mix(lower.at(x, y), upper.at(x, y), ramp(-0.25f, 0.25f, noise2(vec2(u, v) * 5.0f, 5, 5, 321)));
    });
    // book-end: brush
    const Field height(n, n, [&](float u, float v) {
        const int x = static_cast<int>(u * n), y = static_cast<int>(v * n);
        const vec2 aside = 0.02f * vec2(noise2(vec2(u, v) * 9.0f, 9, 9, 331), noise2(vec2(u, v) * 9.0f, 9, 9, 332));   // or the pits lie in rows
        const float pits = noise2((vec2(u, v) + aside) * 70.0f, 70, 70, 12);
        const float crack = std::abs(fbm2(vec2(u, v) * 4.0f, 4, 4, 4, 31));
        const float cracked = ramp(0.05f, 0.30f, noise2(vec2(u, v) * 2.0f, 2, 2, 33));
        return coat.at(x, y) * 5.0f + strokes.at(x, y) * 0.55f + fbm2(vec2(u, v) * 40.0f, 40, 40, 3, 6) * 0.8f -
               1.8f * ramp(0.52f, 0.75f, pits) - 1.2f * cracked * (1 - ramp(0.0f, 0.012f, crack));
    });
    save_normal("limewash_normal.jpg", height, 2500.0f / n);
    save_color("limewash_base.jpg", n, n, [&](int x, int y) {
        const vec2 p(static_cast<float>(x) / n, static_cast<float>(y) / n);
        const float worn = ramp(0.02f, 0.40f, fbm2(p * 5.0f, 5, 5, 5, 21) + 0.35f * coat.at(x, y));
        const float drip = ramp(0.1f, 0.6f, noise2(vec2(p.x * 28.0f, p.y * 2.0f), 28, 2, 23)) * ramp(-0.2f, 0.4f, noise2(p * 3.0f, 3, 3, 24));
        vec3 c = glm::mix(vec3(0.70f, 0.64f, 0.55f), vec3(0.58f, 0.47f, 0.36f), worn * 0.75f);
        c *= 1.0f - 0.16f * drip + 0.10f * strokes.at(x, y);
        c *= 1.0f - 0.45f * hollow(height, x, y, 3, 1.5f);
        return c;
    });
    save_orm("limewash_orm.jpg", n, n, [&](int x, int y) {
        return vec3(1 - 0.5f * hollow(height, x, y, 4, 1.8f), 0.88f - 0.08f * strokes.at(x, y), 0);
    });
}

void glaze()   // 0.6 m wide, spread over several tiles
{
    constexpr int n = 512;
    const Field height(n, n, [](float u, float v) {
        const float pin = noise2(vec2(u, v) * 60.0f, 60, 60, 44);
        return fbm2(vec2(u, v) * 7.0f, 7, 7, 3, 41) * 1.1f - 0.35f * ramp(0.62f, 0.8f, pin);
    });
    save_normal("glaze_normal.jpg", height, 600.0f / n);
    save_color("glaze_base.jpg", n, n, [&](int x, int y) {
        // Glaze gathers in hollows and is darker there.
        const float k = 0.80f + 0.20f * saturate(0.5f + height.at(x, y) * 0.9f);
        const float cloud = 0.92f + 0.08f * fbm2(vec2(x, y) * (12.0f / n), 12, 12, 4, 46);
        return vec3(k * cloud);
    });
    save_orm("glaze_orm.jpg", n, n, [&](int x, int y) {
        const float dust = ramp(0.1f, 0.6f, fbm2(vec2(x, y) * (4.0f / n), 4, 4, 5, 47));
        return vec3(1, 0.12f + 0.28f * dust + 0.3f * hollow(height, x, y, 2, 0.4f), 0);
    });
}

void weave()   // 0.16 m wide, 128 threads each way
{
    constexpr int n = 512, threads = 64;
    const Field height(n, n, [](float u, float v) {
        const float a = u * threads, b = v * threads;
        const float thick_a = 1.0f + 0.35f * noise2(vec2(std::floor(a) + 0.5f, v * 5.0f), threads, 5, 51);
        const float thick_b = 1.0f + 0.35f * noise2(vec2(u * 5.0f, std::floor(b) + 0.5f), 5, threads, 52);
        const bool over = (static_cast<int>(a) + static_cast<int>(b)) % 2 == 0;
        const float ra = std::sin((a - std::floor(a)) * 3.14159f) * thick_a, rb = std::sin((b - std::floor(b)) * 3.14159f) * thick_b;
        return over ? std::max(ra, rb * 0.45f) : std::max(rb, ra * 0.45f);
    });
    save_normal("weave_normal.jpg", height, 8.0f);   // flatter than life: the light must not flicker
    save_color("weave_base.jpg", n, n, [&](int x, int y) {
        const float slub = fbm2(vec2(x * 16.0f, y * 3.0f) / static_cast<float>(n), 16, 3, 4, 53);
        return vec3(saturate((0.62f + 0.30f * height.at(x, y)) * (1.0f + 0.25f * slub)));
    });
    save_orm("weave_orm.jpg", n, n, [&](int x, int y) { return vec3(0.75f + 0.25f * saturate(height.at(x, y)), 0.92f, 0); });
}

// Indigo cloth, tied before dyeing: where the thread sat the cloth stayed
// white. Rings in offset rows, a border of folded triangles at both ends.
void tied_cloth()
{
    constexpr int w = 1024, h = 2048;   // 1.1 m x 2.2 m
    save_color("tied_cloth_base.jpg", w, h, [](int x, int y) {
        const vec2 m = vec2(x, y) * (1.1f / w);
        const vec2 warp = m + 0.006f * vec2(noise2(m * 22.0f, 0, 0, 61), noise2(m * 22.0f, 0, 0, 62));
        const float row_height = 0.19f, column = 0.22f;
        const float row = std::floor(warp.y / row_height);
        vec2 cell(warp.x / column + 0.5f * std::fmod(row, 2.0f), warp.y / row_height);
        const vec2 id = glm::floor(cell);
        cell = (cell - id - 0.5f) * vec2(column, row_height);
        Rng dice(static_cast<uint64_t>(id.x + 50) * 1000 + static_cast<uint64_t>(id.y + 50));
        const float size = dice.in(0.060f, 0.074f), angle = std::atan2(cell.y, cell.x);
        const float r = glm::length(cell) * (1 + 0.05f * std::sin(angle * 5 + dice.unit() * 6) + 0.03f * std::sin(angle * 9 + dice.unit() * 6));
        const float pleats = 0.5f + 0.5f * std::sin(angle * 28 + 3 * noise2(m * 30.0f, 0, 0, 63));
        float white = (1 - ramp(0.004f, 0.012f, std::abs(r - size))) * (0.55f + 0.45f * pleats);
        white = std::max(white, (1 - ramp(0.003f, 0.008f, std::abs(r - size * 0.55f))) * (0.35f + 0.5f * pleats));
        white = std::max(white, 1 - ramp(0.008f, 0.014f, r));
        const float from_end = std::min(m.y, 2.2f - m.y);
        if (from_end < 0.17f) {
            const float saw = std::abs(std::fmod(warp.x / 0.11f, 1.0f) - 0.5f) * 2;
            white = ramp(-0.10f, 0.10f, saw - (from_end - 0.04f) / 0.10f) * ramp(0.03f, 0.045f, from_end);
        }
        const float cloud = 0.5f + 0.5f * fbm2(m * 6.0f, 0, 0, 5, 64);
        const vec3 dark = glm::mix(vec3(0.018f, 0.045f, 0.16f), vec3(0.035f, 0.10f, 0.29f), cloud);
        const float thread = 0.94f + 0.06f * static_cast<float>((x / 2 + y / 2) % 2);
        return glm::mix(dark, vec3(0.62f, 0.66f, 0.70f), saturate(white)) * thread;
    });
}

// book-begin: hammer
// Blows of a round hammer fall anywhere, only not twice on the same spot. Each leaves the hollow of a ball, none quite
// like the next, and where hollows overlap the deeper one is left: that makes them round. (One blow in every square of a
// grid, however shifted, looks like bricks.)
void hammered_copper()   // 1 m wide; heights and lengths in millimetres
{
    constexpr int n = 1024;
    constexpr float wide = 1000, apart = 26, reach = 80;
    const auto between = [](vec2 a, vec2 b) {   // the picture repeats, so the short way may lead over its edge
        const vec2 d = glm::abs(a - b);
        return glm::min(d, wide - d);
    };
    struct Blow {
        vec2 at;
        float ball, up;   // the ball's radius; how much higher than the deepest it stopped
    };
    std::vector<Blow> blows;
    Rng dice(717);
    while (blows.size() < 700) {
        const float x = dice.in(0, wide), y = dice.in(0, wide), ball = dice.in(120, 220), up = dice.in(0, 0.5f);
        const bool free = std::none_of(blows.begin(), blows.end(), [&](const Blow& b) { return glm::length(between(b.at, vec2(x, y))) < apart; });
        if (free) blows.push_back({vec2(x, y), ball, up});
    }
    const Field height(n, n, [&](float u, float v) {
        // The lowest of all hollows, with ridges that are not quite sharp.
        constexpr float soft = 0.03f;
        double sum = 0;   // of numbers down to 1e-100
        for (const Blow& b : blows) {
            const vec2 d = between(b.at, vec2(u, v) * wide);
            if (d.x < reach && d.y < reach) sum += std::exp(static_cast<double>(-(b.up + glm::dot(d, d) / (2 * b.ball)) / soft));
        }
        return -soft * static_cast<float>(std::log(sum));
    });
    // book-end: hammer
    save_normal("copper_normal.jpg", height, wide / n, 92);
    const Field stain(n, n, [](float u, float v) {
        return ramp(-0.15f, 0.45f, fbm2(vec2(u, v) * 4.0f, 4, 4, 6, 71) + 0.25f * noise2(vec2(u * 22.0f, v * 2.0f), 22, 2, 72));
    });
    save_color("copper_base.jpg", n, n, [&](int x, int y) {   // measured copper, and copper gone brown
        return glm::mix(vec3(0.955f, 0.638f, 0.538f), vec3(0.60f, 0.27f, 0.15f), stain.at(x, y) * 0.9f);
    });
    save_orm("copper_orm.jpg", n, n, [&](int x, int y) {
        const float scuffs = saturate(fbm2(vec2(static_cast<float>(x) * 9.0f, static_cast<float>(y) * 70.0f) / static_cast<float>(n), 9, 70, 3, 73) + 0.1f);
        return vec3(1, 0.17f + 0.28f * stain.at(x, y) + 0.12f * scuffs, 1);
    });
}

void water()   // 1.2 m wide; slow ripples a millimetre high
{
    constexpr int n = 512;
    const Field height(n, n, [](float u, float v) {
        const float bend = 0.10f * noise2(vec2(u, v) * 2.0f, 2, 2, 81);
        return 0.93f * noise2(vec2((u + bend) * 5.0f, v * 7.0f), 5, 7, 82) + 0.20f * noise2(vec2(u * 15.0f, (v + bend) * 13.0f), 15, 13, 83);
    });
    save_normal("water_normal.jpg", height, 1200.0f / n / kWaterSteeper, 96);
}

// Left half: a large split leaf with holes. Right half: a small vine leaf.
// Tips point up, stems enter at the bottom centre.
void leaves()
{
    constexpr int w = 1024, h = 1024;
    const auto split_leaf = [](vec2 p, float& vein) {   // p.x -1 .. 1, p.y 0 stem .. 1 tip
        const float y = p.y, side = std::abs(p.x);
        if (y < 0.03f || y > 0.985f) return -1.0f;
        const float outline = 0.93f * std::pow(std::sin(3.14159f * std::pow(y, 0.62f)), 0.62f);
        float inside = outline - side;
        // Ribs run outwards and up; cuts lie between them.
        const float rib = (y - side * 0.34f) * 7.2f, between = std::abs(rib - std::floor(rib) - 0.5f);   // 0: midway
        vein = std::max(1 - ramp(0.0f, 0.016f, side), 0.8f * (1 - ramp(0.0f, 0.045f, 0.5f - between)) * ramp(0.0f, 0.02f, outline - side));
        const float t = side / std::max(outline, 0.01f);
        if (y > 0.14f && y < 0.93f) {
            const float cut = 0.055f + 0.25f * ramp(0.50f, 1.05f, t);
            if (t > 0.50f) inside = std::min(inside, (between - cut) * 0.25f);
            // Holes near the middle rib.
            const float hole = std::hypot((t - 0.27f) / 0.10f, between / 0.17f);
            inside = std::min(inside, (hole - 1) * 0.05f);
        }
        return inside;
    };
    const auto vine_leaf = [](vec2 p, float& vein) {   // heart-shaped, five points
        const vec2 c = p - vec2(0, 0.38f);
        const float r = glm::length(c * vec2(0.92f, 1.0f)), a = std::atan2(p.x, c.y);   // 0 points to the tip
        float reach = 0.33f + 0.18f * std::pow(std::abs(std::cos(a * 2.45f)), 1.6f) * (std::abs(a) < 2.4f ? 1.0f : 0.3f);
        reach += 0.09f * std::max(std::cos(a), 0.0f) + 0.012f * std::sin(a * 23);
        if (std::abs(a) > 2.6f) reach = glm::mix(reach, 0.16f, ramp(2.6f, 3.14f, std::abs(a)));
        const float to_vein = std::min({std::abs(std::sin(a)), std::abs(std::sin(std::abs(a) - 1.28f)), std::abs(std::sin(std::abs(a) - 2.3f))}) * r;
        vein = 1 - ramp(0.0f, 0.016f, to_vein);
        float inside = reach - r;
        if (p.y < 0.38f && p.y > 0.0f) inside = std::max(inside, 0.018f - std::abs(p.x));
        return inside;
    };
    std::vector<float> shape(static_cast<size_t>(w) * h), veins(shape.size());
    const auto place = [](int x, int y) {
        const bool right = x >= w / 2;
        return vec2((static_cast<float>(x % (w / 2)) + 0.5f) / (w / 2) * 2 - 1, right ? 1 - (static_cast<float>(y) + 0.5f) / (h / 2) : 1 - (static_cast<float>(y) + 0.5f) / h);
    };
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t i = static_cast<size_t>(y) * w + x;
            const vec2 p = place(x, y);
            shape[i] = x < w / 2 ? split_leaf(p, veins[i]) : y < h / 2 ? vine_leaf(p, veins[i]) : -1.0f;
        }
    }
    std::vector<uint8_t> rgba;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t i = static_cast<size_t>(y) * w + x;
            const float cloud = fbm2(vec2(x, y) / 90.0f, 0, 0, 4, 91), v = veins[i];
            vec3 c = x < w / 2 ? vec3(0.035f, 0.115f, 0.030f) : vec3(0.070f, 0.165f, 0.030f);
            c *= 1.0f + 0.7f * cloud;
            c = glm::mix(c, vec3(0.17f, 0.27f, 0.08f), 0.55f * v);
            c = glm::mix(vec3(0.20f, 0.17f, 0.05f), c, ramp(-0.002f, 0.022f, shape[i]));   // dry rim
            // Colour continues outside the leaf: averaged levels must not turn dark at its edge.
            const float alpha = saturate(0.5f + shape[i] * 70.0f);
            rgba.insert(rgba.end(), {byte(to_srgb(c.x)), byte(to_srgb(c.y)), byte(to_srgb(c.z)), byte(alpha)});
        }
    }
    save("leaves_base.png", w, h, rgba);
    const Field height(w, h, [&](float u, float v) {
        const size_t i = static_cast<size_t>(static_cast<int>(v * h)) * w + static_cast<int>(u * w);
        return -2.2f * veins[i] + 1.5f * noise2(vec2(u * 40.0f, v * 40.0f), 0, 0, 92);
    });
    save_normal("leaves_normal.jpg", height, 4.0f);
}

// Charcoal, and the same field once more as light: cracks glow, ash does not.
void embers()
{
    constexpr int n = 512;
    const auto lump = [](float u, float v, float& edge) {
        const vec2 p = vec2(u, v) * 9.0f, base = glm::floor(p);
        float first = 1e9f, second = 1e9f, tone = 0;
        for (int j = -1; j <= 1; ++j) {
            for (int i = -1; i <= 1; ++i) {
                const vec2 c = base + vec2(i, j);
                Rng dice(static_cast<uint64_t>((static_cast<int>(c.x) + 9) % 9) * 131 + static_cast<uint64_t>((static_cast<int>(c.y) + 9) % 9) + 7);
                const float ox = dice.unit(), oy = dice.unit(), t = dice.unit();
                const float d = glm::length(p - c - vec2(ox, oy));
                if (d < first) second = first, first = d, tone = t;
                else second = std::min(second, d);
            }
        }
        edge = second - first;
        return tone;
    };
    save_color("embers_base.jpg", n, n, [&](int x, int y) {
        float edge;
        const float tone = lump(static_cast<float>(x) / n, static_cast<float>(y) / n, edge);
        const float ash = ramp(0.0f, 0.5f, fbm2(vec2(x, y) * (14.0f / n), 14, 14, 4, 93) + 0.3f * tone - 0.05f);
        return glm::mix(vec3(0.025f, 0.022f, 0.021f), vec3(0.30f, 0.28f, 0.26f), ash * ramp(0.05f, 0.2f, edge));
    });
    save_color("embers_light.jpg", n, n, [&](int x, int y) {
        float edge;
        const float tone = lump(static_cast<float>(x) / n, static_cast<float>(y) / n, edge);
        const float draught = 0.55f + 0.9f * fbm2(vec2(x, y) * (3.0f / n), 3, 3, 3, 94);
        const float heat = saturate((1 - ramp(0.0f, 0.30f, edge)) * 0.9f + 0.38f * ramp(0.45f, 1.0f, tone)) * saturate(draught);
        return vec3(heat, std::pow(heat, 1.5f) * 0.34f, heat * heat * 0.05f);   // hotter is yellower
    });
}

void paper()   // the shade of a lantern, once around and from top to bottom
{
    constexpr int w = 512, h = 256;
    save_color("paper_light.jpg", w, h, [](int x, int y) {
        const float u = static_cast<float>(x) / w, v = static_cast<float>(y) / h;
        const float fibres = 0.90f + 0.16f * fbm2(vec2(u * 24.0f, v * 40.0f), 24, 0, 4, 95);
        const float rib = std::abs(std::fmod(v * 8.0f, 1.0f) - 0.5f) * 2;
        const float middle = 0.45f + 0.55f * std::exp(-std::pow((v - 0.55f) * 2.7f, 2.0f));
        const float k = fibres * middle * (1 - 0.40f * ramp(0.90f, 0.98f, rib));
        return vec3(k, k * (0.68f + 0.12f * middle), k * (0.38f + 0.16f * middle));
    });
}

}   // namespace

bool write_showcase_textures(const fs::path& sources, const fs::path& out)
{
    paint_into(out);
    limewash();
    glaze();
    weave();
    tied_cloth();
    hammered_copper();
    water();
    leaves();
    embers();
    paper();
    struct Source {
        const char *from, *to;
        std::function<vec3(vec3)> color;
    };
    for (const Source& s : {Source{"rock_01", "stone", levels(0.13f, 0.38f, 0.85f, {1.05f, 1.0f, 0.92f}, 1.0f)},
                            Source{"red_plaster_weathered", "clay", levels(0.14f, 0.38f, 1.1f, {1.08f, 0.98f, 0.88f}, 1.0f)},
                            Source{"rough_wood", "beam", levels(0.10f, 0.12f, 0.9f, {1.22f, 0.98f, 0.76f}, 1.0f)},
                            Source{"oak_wood_planks", "oak", levels(0.19f, 0.20f, 1.25f, {1.08f, 0.98f, 0.88f}, 1.1f)}}) {
        const std::string from = s.from, to = s.to;
        grade(sources / (from + "_diff_1k.jpg"), (to + "_base.jpg").c_str(), s.color);
        grade(sources / (from + "_nor_gl_1k.jpg"), (to + "_normal.jpg").c_str(), {});
        grade(sources / (from + "_arm_1k.jpg"), (to + "_orm.jpg").c_str(), {});
    }
    return paint_ok();
}
