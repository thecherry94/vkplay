// What houses are made of, and the gravel of a yard. All of them are clean here: what the years add comes from the renderer (base/ages.h), since dirt gathers at the foot of a
// wall and below a sill, wherever those may be, and a picture that repeats knows nothing of that.
#include "canvas.h"
#include "home.h"

#include "../paint.h"
#include "base/share_work.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace land {

namespace {

// Render that was thrown on and rubbed with a board: waves as wide as an arm, grains of sand, a few cracks as fine as a hair. 1.8 metres.
void render_wall()
{
    const Strewn grains(430, 430, 301), pieces(3, 3, 302);
    Canvas c(1024, 1024, 1.8f, [&](vec2 p) -> std::pair<float, vec3> {
        const vec2 uv = p / 1.8f;
        const float waves = fbm2(uv * 5.0f, 5, 5, 4, 303), rubbed = noise2(uv * vec2(38, 26), 38, 26, 304), grain = grains.grains(uv);
        const Strewn::Nearest piece = pieces.nearest(uv + 0.05f * vec2(noise2(uv * 9.0f, 9, 9, 305), noise2(uv * 9.0f, 9, 9, 306)) / 3.0f + 0.006f * vec2(noise2(uv * 60.0f, 60, 60, 305), noise2(uv * 60.0f, 60, 60, 306)));
        const float number = piece.number + piece.other, crack = std::abs(number - 1) < 0.18f ? ramp(0.0011f, 0.0003f, pieces.to_border(piece)) * ramp(-0.2f, 0.3f, noise2(uv * 7.0f, 7, 7, 307)) : 0.0f;
        return {0.0030f * waves + 0.0006f * rubbed + 0.0013f * grain - 0.0025f * crack, vec3(0.785f, 0.770f, 0.735f) * (1 + 0.07f * waves + 0.03f * rubbed + 0.10f * (grain - 0.5f)) * (1 - 0.45f * crack)};
    });
    c.write("land_render", 0.25f);
}

// Sandstone, cut by hand: layers in which it was laid down, iron in some of them, and the marks of the chisel. 1.5 metres.
void sandstone()
{
    const Strewn grains(480, 480, 311);
    Canvas c(1024, 1024, 1.5f, [&](vec2 p) -> std::pair<float, vec3> {
        const vec2 uv = p / 1.5f;
        const float bent = uv.y + 0.012f * noise2(uv * 4.0f, 4, 4, 312), layers = noise2({uv.x * 2, bent * 23}, 2, 23, 313) + 0.5f * noise2({uv.x * 5, bent * 71}, 5, 71, 314), broad = fbm2(uv * 4.0f, 4, 4, 5, 315), grain = grains.grains(uv);
        const float strokes = noise2({(uv.x + uv.y) * 64 + 0.6f * noise2(uv * 21.0f, 21, 21, 316), (uv.x - uv.y) * 9}, 64, 9, 317), pits = ramp(0.45f, 0.65f, fbm2(uv * 31.0f, 31, 31, 3, 318));
        vec3 color = glm::mix(vec3(0.300f, 0.225f, 0.150f), vec3(0.440f, 0.345f, 0.235f), saturate(0.5f + 0.9f * broad + 0.25f * layers));
        color = glm::mix(color, vec3(0.330f, 0.170f, 0.085f), 0.55f * ramp(0.25f, 0.75f, layers + 0.5f * broad));
        color *= (1 + 0.22f * (grain - 0.5f)) * (1 + 0.05f * strokes) * (1 - 0.22f * pits);
        return {0.0014f * strokes + 0.0024f * broad + 0.0009f * grain - 0.0020f * pits, color};
    });
    c.write("land_stone", 0.35f);
}

// Wood of a spruce, sawn, its fibres upright: years side by side, knots around which they part, and cracks that the sun has opened. The softer parts of each year have weathered away. 1.2 metres; pale, for a
// colour of its own.
void sawn_wood()
{
    struct Knot { vec2 at; float size; };
    std::vector<Knot> knots;
    Rng rng(320);
    for (int i = 0; i < 15; ++i) knots.push_back({{rng.unit(), rng.unit()}, rng.in(0.005f, 0.013f)});
    Canvas c(1024, 1024, 1.2f, [&](vec2 p) -> std::pair<float, vec3> {
        const vec2 uv = p / 1.2f;
        float aside = 0, knot = 0, ring = 0;
        for (const Knot& k : knots) {
            vec2 d = uv - k.at;
            d -= glm::round(d);                                 // over the edge it goes on at the other side
            const float r = glm::length(d * vec2(1, 0.62f)) / k.size;
            if (r > 9) continue;
            aside += (d.x > 0 ? 1.0f : -1.0f) * k.size * 0.95f * std::exp(-0.5f * std::pow(d.y / (3.2f * k.size), 2.0f)) * std::exp(-0.35f * std::abs(d.x) / k.size);
            if (const float in = ramp(1.12f, 0.92f, r); in > knot) knot = in, ring = std::sin(r * 17);
        }
        const float x = uv.x - aside + 0.010f * noise2({uv.x * 4, uv.y * 2}, 4, 2, 321), years = noise2({x * 74, uv.y * 2.0f}, 74, 2, 322) + 0.45f * noise2({x * 151, uv.y * 3.0f}, 151, 3, 323), fibre = noise2({x * 420, uv.y * 14}, 420, 14, 324);
        const float crack = ramp(0.055f, 0.012f, std::abs(noise2({x * 41, uv.y * 3}, 41, 3, 325))) * ramp(0.10f, 0.40f, noise2({x * 26, uv.y * 5}, 26, 5, 326)), broad = fbm2(uv * vec2(9, 3), 9, 3, 4, 327);
        vec3 color = vec3(0.56f, 0.53f, 0.50f) * (1 + 0.26f * years + 0.13f * fibre + 0.24f * broad);
        color = glm::mix(color, vec3(0.36f, 0.315f, 0.27f) * (1 + 0.20f * ring), 0.75f * knot);
        color *= 1 - 0.72f * crack * (1 - knot);
        return {0.0009f * years + 0.0003f * fibre - 0.0030f * crack * (1 - knot) + 0.0010f * knot, color};
    });
    c.write("land_wood", 0.30f);
}

// Plain tiles with round lower edges, each row half a tile aside of the one below, which it covers for the most part. Sixteen by sixteen of them, 16 cm apart. Each has come out of the kiln with a colour of its own,
// some have been replaced, and lichens have settled on the old ones.
void roof_tiles()
{
    constexpr int kTiles = 16;
    const Strewn spots(26, 26, 331), small(70, 70, 332);
    const auto number = [](int row, int column, uint64_t purpose) { return Rng(static_cast<uint64_t>(((row % kTiles) + kTiles) % kTiles * kTiles + ((column % kTiles) + kTiles) % kTiles) + 700 * purpose + 5).unit(); };
    Canvas c(1024, 1024, 2.56f, [&](vec2 p) -> std::pair<float, vec3> {
        const vec2 uv = p / 2.56f;
        int row = static_cast<int>(std::floor(uv.y * kTiles));
        float up = 1 - (uv.y * kTiles - static_cast<float>(row));               // 0 at the lower edge of its row
        const auto across = [&](int r, int& column) { const float x = uv.x * kTiles + (((r % 2) + 2) % 2 ? 0.5f : 0.0f) + 0.05f * (number(r, 3, 1) - 0.5f); column = static_cast<int>(std::floor(x)); return x - std::floor(x) - 0.5f; };
        int column = 0;
        float x = across(row, column);
        const float hangs = 0.05f * (number(row, column, 2) - 0.5f), edge = 0.03f + hangs + 0.24f * (1 - std::sqrt(std::max(1 - 3.6f * x * x, 0.0f)));
        const bool below = up < edge;
        if (below) ++row, ++up, x = across(row, column);
        const float joint = ramp(0.476f, 0.492f, std::abs(x)), own = number(row, column, 3), kind = number(row, column, 4), rough = fbm2(uv * 40.0f, 40, 40, 4, 333), broad = fbm2(uv * 5.0f, 5, 5, 4, 334);
        vec3 color = glm::mix(vec3(0.300f, 0.105f, 0.062f), vec3(0.430f, 0.170f, 0.095f), own);
        if (kind > 0.93f) color = vec3(0.560f, 0.215f, 0.110f);                 // a new one
        else if (kind < 0.12f) color = vec3(0.190f, 0.090f, 0.064f);
        color *= 1 + 0.28f * rough + 0.30f * broad;
        const float old = kind > 0.93f ? 0.1f : 1.0f, damp = ramp(-0.25f, 0.45f, broad + 0.4f * rough);
        color = glm::mix(color, vec3(0.105f, 0.088f, 0.070f), old * (0.42f * damp + 0.30f * ramp(0.55f, 0.95f, up)));      // soot and algae, most just below the next row
        const vec2 ragged = uv + 0.004f * vec2(noise2(uv * 150.0f, 150, 150, 335), noise2(uv * 150.0f, 150, 150, 336));
        for (const Strewn* from : {&spots, &small}) {
            const Strewn::Nearest one = from->nearest(ragged);
            const float size = 0.16f + 0.9f * one.number, crust = one.number < 0.34f ? ramp(size, 0.7f * size, one.first) * old * ramp(-0.3f, 0.2f, broad + rough) : 0.0f;
            color = glm::mix(color, (one.other < 0.18f ? vec3(0.42f, 0.27f, 0.06f) : vec3(0.330f, 0.330f, 0.270f)) * (1 + 0.5f * rough), 0.72f * crust);
        }
        const float moss = old * ramp(0.30f, 0.75f, joint + 0.7f * broad + 0.35f * rough);
        color = glm::mix(color, vec3(0.070f, 0.080f, 0.030f), 0.6f * moss);
        return {0.015f * (1 - 0.55f * up) - (below ? 0.004f : 0.0f) - 0.006f * joint * (1 - moss) + 0.0012f * rough + 0.002f * moss + 0.003f * (own - 0.5f) * x, color * (1 - 0.45f * joint * (1 - moss)) * (below ? 0.72f : 1.0f)};
    });
    c.write("land_tiles", 0.45f);
}

// Slates of the church.
void slates()
{
    Canvas c(1024, 1024, 2.56f, [&](vec2 p) -> std::pair<float, vec3> {
        const vec2 uv = p / 2.56f;
        const float row = uv.y * 16, down = row - std::floor(row), x = uv.x * 14 + (static_cast<int>(row) % 2 ? 0.5f : 0.0f), across = std::abs(x - std::floor(x) - 0.5f) * 2;
        const float own = Rng(static_cast<uint64_t>(static_cast<int>(row) * 14 + static_cast<int>(x) % 14 + 3)).in(0.72f, 1.22f);
        return {0.012f * down - 0.006f * ramp(0.94f, 0.99f, across), vec3(0.66f) * own * (1 + 0.4f * fbm2(uv * 4.0f, 4, 4, 5, 121)) * (1 - 0.4f * ramp(0.94f, 0.99f, across))};
    });
    c.write("land_slates", 0.45f);
}

void old_boards()
{
    constexpr int kSize = 1024;
    save_color("land_boards.jpg", kSize, kSize, [&](int x, int y) {
        const float u = static_cast<float>(x) / kSize, v = static_cast<float>(y) / kSize, gap = std::abs(u * 7 - std::round(u * 7));
        Rng rng(static_cast<uint64_t>(u * 7) + 9);
        return glm::mix(vec3(0.115f, 0.082f, 0.055f), vec3(0.20f, 0.17f, 0.14f), rng.unit()) * (1 + 0.5f * fbm2({u * 70, v * 3}, 70, 3, 4, 122)) * ramp(0.0f, 0.05f, gap);
    });
}

// What one sees through eight windows by day: rooms are dark, since a window lets in a hundredth of what is outside, and what hangs close behind the glass is bright. Light goes through two panes, in and out
// again, so of white cloth half is left.
vec3 behind_glass(int which, vec2 p)        // p: 0 to 1, from the upper left corner
{
    const float x = p.x, y = p.y;
    const auto folds = [&](float across, float seed) { return 0.72f + 0.28f * std::sin(across * 58 + 3.0f * noise2({across * 7, y * 1.3f + seed}, 0, 0, 341)) * (0.6f + 0.4f * noise2({across * 16, seed}, 0, 0, 342)); };
    // The room: its floor gets some light, the ceiling hardly any; furniture against the far wall.
    vec3 room = vec3(0.020f, 0.018f, 0.015f) * (0.45f + 1.3f * y * y) * (1 + 0.4f * noise2(p * 3.0f, 0, 0, 343 + static_cast<uint32_t>(which)));
    if (y > 0.42f && std::abs(x - 0.30f - 0.07f * static_cast<float>(which % 4)) < 0.17f) room *= 0.55f;
    if (y > 0.70f) room += vec3(0.010f, 0.007f, 0.004f) * (y - 0.70f) / 0.3f;
    const vec3 white(0.400f, 0.390f, 0.360f), lace(0.330f, 0.325f, 0.300f);
    const auto net = [&](vec3 behind, float much) {             // threads and holes, with a pattern in them
        const float pattern = 0.5f + 0.5f * std::sin(x * 88) * std::sin(y * 117), flower = ramp(0.25f, 0.45f, noise2(p * vec2(13, 17), 0, 0, 344));
        return glm::mix(behind, lace * folds(x, 1), much * (0.55f + 0.18f * pattern + 0.25f * flower));
    };
    const auto drape = [&](vec3 behind, vec3 of, float open_at) {       // to both sides, held by a band
        const float side = std::min(x, 1 - x), edge = open_at * (0.55f + 0.75f * std::pow(std::abs(y - 0.62f) / 0.62f, 1.6f));
        return side < edge ? of * folds(side * 1.6f, 3 + (x > 0.5f ? 5.0f : 0.0f)) * (1 - 0.35f * ramp(edge - 0.03f, edge, side)) : behind;
    };
    const auto pots = [&](vec3 behind) {
        vec3 c = behind;
        for (int i = 0; i < 3; ++i) {
            const float at = 0.20f + 0.29f * static_cast<float>(i) + 0.03f * static_cast<float>((i * 7 + which) % 3), dx = x - at;
            if (y > 0.86f && std::abs(dx) < 0.075f - 0.12f * (y - 0.86f)) c = vec3(0.17f, 0.075f, 0.042f) * (0.8f + 3 * dx);
            const float leaf = noise2(p * vec2(31, 36), 0, 0, 345 + static_cast<uint32_t>(i)), r = glm::length(vec2(dx, (y - 0.79f) * 0.95f)) / 0.115f;
            if (r + 0.7f * leaf < 0.85f && y < 0.875f) c = glm::mix(vec3(0.020f, 0.042f, 0.012f), vec3(0.075f, 0.135f, 0.035f), saturate(0.5f + 1.4f * leaf));
            if (i != 1 && r < 0.9f && y < 0.80f && noise2(p * vec2(44, 50), 0, 0, 349) > 0.42f) c = vec3(0.30f, 0.035f, 0.055f);
        }
        return c;
    };
    switch (which) {
        case 0: return y > 0.52f + 0.006f * std::sin(x * 88) ? net(room, 1) : y < 0.13f + 0.012f * std::sin(x * 40) ? white * folds(x, 2) : room;
        case 1: return drape(pots(room), {0.300f, 0.245f, 0.170f}, 0.30f);
        case 2: return net(room, 0.95f);
        case 3: return y < 0.20f + 0.015f * std::sin(x * 31) ? net(room, 1.2f) : pots(room);
        case 4: return y < 0.46f ? vec3(0.335f, 0.300f, 0.225f) * (0.90f + 0.10f * std::sin(y * 170)) * (y > 0.445f ? 0.6f : 1.0f) : drape(room, white, 0.10f);
        case 5: {
            const bool u = std::fmod(x * 15, 1.0f) < 0.5f, v = std::fmod(y * 20, 1.0f) < 0.5f;
            const vec3 check = u && v ? vec3(0.250f, 0.020f, 0.022f) : u || v ? vec3(0.320f, 0.150f, 0.145f) : white;
            return y > 0.55f ? check * folds(x, 4) : drape(room, white, 0.17f);
        }
        case 6: {                           // a window on the other side of the room
            const bool there = std::abs(x - 0.64f) < 0.09f && std::abs(y - 0.47f) < 0.085f && std::abs(x - 0.64f) > 0.007f;
            return drape(there ? vec3(0.150f, 0.175f, 0.160f) : room, {0.115f, 0.145f, 0.175f}, 0.22f);
        }
        default: {                          // nobody has cleaned this one for years
            const float rim = ramp(0.16f, 0.0f, std::min({x, 1 - x, y, 1 - y})), dust = saturate(0.22f + 0.5f * rim + 0.5f * fbm2(p * 5.0f, 0, 0, 4, 346) + 0.25f * ramp(0.6f, 1.0f, y));
            const float a = std::atan2(y, x), r = glm::length(p), web = r < 0.42f ? std::max(ramp(0.05f, 0.01f, std::abs(std::sin(a * 11))) * 0.6f, ramp(0.12f, 0.03f, std::abs(std::sin(r * 70 + 0.5f * std::cos(a * 22))))) : 0.0f;
            return glm::mix(room * 0.7f, vec3(0.120f, 0.112f, 0.096f), std::min(0.65f * dust + 0.35f * web, 0.9f));
        }
    }
}
void windows()
{
    constexpr int kWide = 2048, kHigh = 1024;
    std::vector<vec3> colors(static_cast<size_t>(kWide) * kHigh);
    share_work(kHigh, work_threads(), [&](uint32_t row) {
        for (int px = 0; px < kWide; ++px) {
            const int column = px / 512, line = static_cast<int>(row) / 512;
            colors[size_t{row} * kWide + static_cast<size_t>(px)] = behind_glass(line * 4 + column, (vec2(px % 512, static_cast<int>(row) % 512) + 0.5f) / 512.0f);
        }
    });
    save_color("land_windows.jpg", kWide, kHigh, [&](int x, int y) { return colors[static_cast<size_t>(y) * kWide + static_cast<size_t>(x)]; }, 92);
}

// Nine ends of split logs: a sector of the trunk each, its middle in a corner. Grey where they have lain for a year, yellow where the saw has just been.
void log_ends()
{
    constexpr int kSize = 1024;
    save_color("land_logs.jpg", kSize, kSize, [](int px, int py) {
        const int which = py * 3 / kSize * 3 + px * 3 / kSize;
        Rng rng(static_cast<uint64_t>(which) + 350);
        const vec2 p = glm::fract((vec2(px, py) + 0.5f) * 3.0f / static_cast<float>(kSize)), middle(rng.in(-0.25f, 0.45f), rng.in(-0.25f, 0.35f)), d = p - middle;
        const float fresh = rng.unit(), bent = glm::length(d) * (1 + 0.05f * noise2(p * 4.0f, 0, 0, 351)), a = std::atan2(d.y, d.x), years = 0.5f + 0.5f * std::sin(bent * 95 + 2 * noise2({bent * 9, static_cast<float>(which)}, 0, 0, 352));
        vec3 c = glm::mix(vec3(0.225f, 0.180f, 0.130f), vec3(0.430f, 0.310f, 0.170f), fresh * fresh) * (0.80f + 0.25f * years) * (1 + 0.18f * noise2(p * 60.0f, 0, 0, 353) + 0.25f * noise2(p * 3.0f, 0, 0, 354 + static_cast<uint32_t>(which)));
        const float split = ramp(0.030f, 0.006f, std::abs(std::sin(a * 5 + 1.7f * static_cast<float>(which) + 0.25f * noise2({bent * 14, a}, 0, 0, 355)))) * ramp(0.05f, 0.35f, bent) * ramp(1.1f, 0.6f, bent);
        c *= 1 - 0.75f * split;
        return c * (1 + 0.05f * std::sin(p.x * 210 + p.y * 60));             // the teeth of the saw
    }, 90);
}

// Gravel that has been driven into loam for a hundred years. 3.2 metres.
void yard_floor()
{
    constexpr float kWide = 3.2f;
    constexpr int kSize = 2048;
    const Strewn crumbs(620, 620, 361), grit(300, 300, 362);
    Canvas c(kSize, kSize, kWide, [&](vec2 p) -> std::pair<float, vec3> {
        const vec2 uv = p / kWide;
        const float broad = fbm2(uv * 4.0f, 4, 4, 5, 363), patchy = fbm2(uv * 28.0f, 28, 28, 4, 364), small = crumbs.grains(uv), large = grit.grains(uv);
        const vec3 loam = glm::mix(vec3(0.165f, 0.128f, 0.090f), vec3(0.255f, 0.215f, 0.165f), saturate(0.5f + 1.2f * broad + 0.9f * patchy));
        return {0.005f * broad + 0.004f * patchy + 0.0016f * small + 0.0036f * large, loam * (0.60f + 0.35f * small + 0.45f * large)};
    });
    Rng rng(365);
    const auto chance = [&] { return rng.unit() + rng.unit() + rng.unit() + rng.unit() - 2.0f; };
    static constexpr vec3 kinds[] = {{0.345f, 0.320f, 0.270f}, {0.290f, 0.270f, 0.230f}, {0.245f, 0.235f, 0.215f}, {0.200f, 0.195f, 0.185f}, {0.300f, 0.240f, 0.170f}, {0.410f, 0.390f, 0.345f}};
    for (int i = 0; i < 62000; ++i) {
        const vec2 at = kWide * vec2(rng.unit(), rng.unit());
        const float lies = 0.62f + 0.9f * fbm2(at / kWide * 6.0f, 6, 6, 3, 366);
        const float u = rng.unit();
        if (rng.unit() > lies) continue;
        c.stone(at, std::clamp(0.0088f * std::exp(0.55f * chance()), 0.0035f, 0.024f), rng.in(0.16f, 0.42f), rng.in(0.05f, 0.35f), u < 0.25f, kinds[rng.next() % 6] * rng.in(0.80f, 1.12f), rng);
    }
    for (int i = 0; i < 900; ++i) c.straw(kWide * vec2(rng.unit(), rng.unit()), rng.in(0, 2 * kPi), rng.in(0.01f, 0.07f), rng.in(0.0016f, 0.0032f), vec3(0.24f, 0.19f, 0.115f) * rng.in(0.7f, 1.2f), vec3(0.30f, 0.245f, 0.15f), rng);
    c.write("land_yard", 0.5f);
}

}   // namespace

void house_pictures()
{
    for (const auto paint : {render_wall, sandstone, sawn_wood, roof_tiles, slates, old_boards, windows, log_ends, yard_floor}) paint();
}

}   // namespace land
