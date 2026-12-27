// The colours of the land, all calculated. What a leaf reflects and lets through comes from measurements (plants.md): mature leaves reflect
// 3, 9 and hardly 1 per cent of red, green and blue as scattered light and let 6, 12 and 0 through. The renderer divides one colour into the two.
#include "canvas.h"
#include "outskirts.h"

#include "../paint.h"
#include "base/share_work.h"

#include <cmath>
#include <functional>
#include <vector>

namespace land {

namespace {

// All leaves in one picture, 8 by 4. First those of a lime from sunny to shady, then an oak's, in the third row a birch's and a bush's; the last row has whole crowns
// seen from afar, two of limes, then oak, birch, bush, spruce, and the twigs of a spruce close by.
constexpr vec3 kGreens[32] = {
    {0.112f, 0.240f, 0.026f}, {0.090f, 0.215f, 0.025f}, {0.078f, 0.200f, 0.024f}, {0.070f, 0.185f, 0.024f}, {0.062f, 0.172f, 0.022f}, {0.056f, 0.155f, 0.022f}, {0.047f, 0.135f, 0.021f}, {0.040f, 0.118f, 0.020f},
    {0.120f, 0.205f, 0.030f}, {0.100f, 0.185f, 0.028f}, {0.085f, 0.170f, 0.027f}, {0.076f, 0.155f, 0.026f}, {0.068f, 0.142f, 0.025f}, {0.060f, 0.130f, 0.024f}, {0.050f, 0.112f, 0.022f}, {0.043f, 0.098f, 0.020f},
    {0.125f, 0.235f, 0.035f}, {0.100f, 0.205f, 0.032f}, {0.082f, 0.180f, 0.030f}, {0.066f, 0.150f, 0.027f}, {0.095f, 0.200f, 0.030f}, {0.076f, 0.170f, 0.027f}, {0.062f, 0.145f, 0.025f}, {0.048f, 0.115f, 0.022f},
    {0.074f, 0.175f, 0.030f}, {0.092f, 0.190f, 0.032f}, {0.078f, 0.145f, 0.030f}, {0.105f, 0.195f, 0.042f}, {0.070f, 0.150f, 0.030f}, {0.036f, 0.078f, 0.028f}, {0.048f, 0.100f, 0.030f}, {0.032f, 0.070f, 0.024f}};

// From the stalk (x = 0) to the tip (1), y from -0.5 to 0.5.
vec3 leaf_color(int picture, float x, float y)
{
    const vec2 at(x * 9 + 31.0f * static_cast<float>(picture), y * 9);
    vec3 c = kGreens[picture] * (1 + 0.22f * noise3(vec3(at * 0.7f, 1)) + 0.10f * noise3(vec3(at * 3.0f, 2)));
    if (picture >= 24) return c;
    // Veins: one along the middle, the others leave it at an angle and bend towards the tip.
    const float side = std::abs(y), along = x - 0.75f * side - 0.35f * side * side, apart = 0.115f;
    const float off = std::abs(along / apart - std::round(along / apart)) * apart, fine = std::abs(noise3(vec3(at * 5.0f, 3)));
    const float vein = std::max(ramp(0.012f, 0.004f, side), 0.75f * ramp(0.007f, 0.002f, off) * ramp(0.5f, 0.3f, side));
    c = glm::mix(c, 1.6f * kGreens[picture] + vec3(0.02f), 0.75f * vein + 0.12f * ramp(0.10f, 0.0f, fine));
    const float spot = noise3(vec3(at * 1.7f, 4 + static_cast<float>(picture)));                  // no leaf stays without a spot
    return glm::mix(c, vec3(0.16f, 0.10f, 0.03f), ramp(0.62f, 0.72f, spot));
}

constexpr vec3 kGreenWood(0.10f, 0.12f, 0.045f);
vec3 leaves_at(vec2 uv)
{
    uv *= vec2(8, 4);
    const int column = std::min(static_cast<int>(uv.x), 7), row = std::min(static_cast<int>(uv.y), 3);
    const float x = (uv.x - static_cast<float>(column) - 0.04f) / 0.92f, y = (uv.y - static_cast<float>(row) - 0.5f) / 0.94f;
    return x < 0.02f && std::abs(y) > 0.40f ? kGreenWood : leaf_color(row * 8 + column, x, y);       // the corners are for stems
}

void leaves(const char* name)
{
    constexpr int kWide = 2048, kHigh = 1024;
    save_color(name, kWide, kHigh, [](int px, int py) { return leaves_at((vec2(px, py) + 0.5f) / vec2(kWide, kHigh)); }, 95);
}

// Upper half: 32 blades from root to tip, side by side, each with a rib along its middle. Lower half: 16 colours from dark to light.
void plants(const char* name, const vec3 (&swatches)[16], const std::function<vec3(int, float)>& blades, float spots, float inside)
{
    constexpr int kWide = 1024, kHigh = 512, kBlade = kWide / 32;
    save_color(name, kWide, kHigh, [&](int px, int py) {
        const float t = static_cast<float>(py) / kHigh * 2;
        // Deep in the shade of all others (deep_shade). The inside of a field of corn is one sheet, made of what lets half of the light through.
        if (py >= kHigh - 6) return (px * 16 / kWide < 4 ? inside : 0.28f) * swatches[px * 16 / kWide];
        if (t >= 1) return swatches[px * 16 / kWide] * (0.62f + 0.42f * (t - 1));
        const float across = std::abs(static_cast<float>(px % kBlade) + 0.5f - kBlade / 2) / 13;           // 0 its middle, 1 its edge
        vec3 c = blades(px / kBlade, t);
        c *= 1 + 0.38f * ramp(0.16f, 0.05f, across) - 0.10f * ramp(0.18f, 0.30f, across) + 0.10f * std::sin(9.5f * kPi * across);
        const float spot = noise2({static_cast<float>(px) / 7.0f, static_cast<float>(py) / 21.0f}, 0, 0, 221);     // something has eaten there, or rust sits on it
        return glm::mix(c, vec3(0.24f, 0.165f, 0.070f), spots * ramp(0.52f, 0.66f, spot));
    }, 97);
}

void meadow_colours(const char* name)
{
    static constexpr vec3 swatches[16] = {      // in the order of Swatch in plants.h
        {0.72f, 0.72f, 0.66f}, {0.78f, 0.56f, 0.015f}, {0.70f, 0.36f, 0.010f}, {0.40f, 0.16f, 0.25f}, {0.38f, 0.10f, 0.36f}, {0.13f, 0.09f, 0.42f},     // petals
        {0.14f, 0.29f, 0.095f}, {0.35f, 0.305f, 0.185f}, {0.34f, 0.275f, 0.245f}, {0.40f, 0.365f, 0.255f}, {0.26f, 0.33f, 0.15f}, {0.13f, 0.25f, 0.095f},    // stalks and heads
        {0.36f, 0.12f, 0.065f}, {0.185f, 0.115f, 0.060f}, {0.250f, 0.205f, 0.130f}, {0.11f, 0.26f, 0.080f}};      // rust; a dead leaf, old straw
    plants(name, swatches, [](int blade, float t) {
        Rng rng(static_cast<uint64_t>(blade) + 5);
        const float warm = rng.in(0, 1), light = rng.in(0.80f, 1.22f), from = rng.in(0.55f, 1.3f);
        vec3 c = light * glm::mix(vec3(0.085f, 0.245f, 0.088f), vec3(0.165f, 0.310f, 0.092f), warm);
        c = glm::mix(vec3(0.17f, 0.19f, 0.075f), c, ramp(0.0f, 0.35f, t));                      // pale where no light gets to it
        c = glm::mix(c, vec3(0.42f, 0.33f, 0.13f), 0.8f * ramp(from, from + 0.25f, t));         // some tips are dry
        if (blade >= 28) c = glm::mix(vec3(0.27f, 0.20f, 0.09f), vec3(0.47f, 0.37f, 0.17f), t) * light;
        return c;
    }, 0.7f, 0.28f);
}

void crop_colours(const char* name)
{
    static constexpr vec3 swatches[16] = {      // in the order of Tint in crops.cpp
        {0.130f, 0.205f, 0.074f}, {0.185f, 0.245f, 0.100f}, {0.29f, 0.28f, 0.12f}, {0.38f, 0.34f, 0.16f}, {0.46f, 0.41f, 0.21f}, {0.115f, 0.185f, 0.055f},    // wheat, barley, awns, maize
        {0.38f, 0.33f, 0.175f}, {0.200f, 0.225f, 0.100f}, {0.260f, 0.220f, 0.135f}, {0.190f, 0.300f, 0.055f}, {0.130f, 0.050f, 0.048f}, {0.130f, 0.215f, 0.120f},            // hay: pale, green, grey; from here on gardens (home.h): lettuce, green and red, cabbage
        {0.078f, 0.165f, 0.032f}, {0.045f, 0.105f, 0.028f}, {0.500f, 0.030f, 0.022f}, {0.560f, 0.150f, 0.260f}};      // leaves, darker ones, pelargoniums, peonies
    plants(name, swatches, [](int blade, float t) {
        Rng rng(static_cast<uint64_t>(blade) + 205);
        const float u = rng.unit(), light = rng.in(0.85f, 1.15f);
        if (blade < 10) return light * glm::mix(glm::mix(vec3(0.078f, 0.160f, 0.062f), vec3(0.108f, 0.188f, 0.064f), u), vec3(0.32f, 0.26f, 0.12f), blade == 9 ? 0.8f : 0.8f * ramp(0.80f, 1.0f, t));     // wheat
        if (blade < 18) return light * glm::mix(vec3(0.150f, 0.180f, 0.060f), vec3(0.34f, 0.28f, 0.125f), saturate(0.2f + 0.6f * u + 0.5f * t));                                                      // barley turns
        if (blade < 24) return light * glm::mix(vec3(0.095f, 0.170f, 0.040f), glm::mix(vec3(0.062f, 0.140f, 0.030f), vec3(0.100f, 0.180f, 0.034f), u), ramp(0.0f, 0.3f, t));                               // maize
        if (blade < 29) return light * glm::mix(glm::mix(vec3(0.38f, 0.33f, 0.175f), vec3(0.180f, 0.220f, 0.072f), (0.35f + 0.5f * u) * ramp(0.1f, 0.8f, t)), vec3(0.30f, 0.22f, 0.11f), 0.8f * ramp(0.90f, 0.97f, t));      // stubs
        return light * glm::mix(vec3(0.17f, 0.24f, 0.090f), vec3(0.105f, 0.255f, 0.080f), ramp(0.0f, 0.4f, t));
    }, 0.5f, 0.52f);
}

// A crust of lichen: it has grown outwards from where it began, one in some of the cells of `from`, and is pale at its rim. Paints over `c`; returns how thick it is there, 0 to 1.
float lichen(vec3& c, vec2 uv, const Strewn& from, float share, float least, float holds, vec3 of, vec3 rim)
{
    const vec2 ragged = uv + 0.010f * vec2(noise2(uv * 40.0f, 40, 40, 88), noise2(uv * 40.0f, 40, 40, 89)) + 0.007f * vec2(noise2(uv * 120.0f, 120, 120, 90), noise2(uv * 120.0f, 120, 120, 91)) + 0.003f * vec2(noise2(uv * 300.0f, 300, 300, 90), noise2(uv * 300.0f, 300, 300, 91));
    const Strewn::Nearest one = from.nearest(ragged);
    if (one.number > share) return 0;
    const float size = least + (0.62f - least) * one.number / share, inside = 1 - one.first / size;
    if (inside <= 0) return 0;
    const float crust = ramp(0.0f, 0.10f, inside) * holds * saturate(0.8f + 0.7f * noise2(uv * 150.0f, 150, 150, 92));
    c = glm::mix(c, glm::mix(rim, of, ramp(0.0f, 0.4f, inside)) * (1 + 0.3f * noise2(uv * 220.0f, 220, 220, 93)), 0.85f * crust);
    return crust;
}

// Bark of a tree a hundred years old, a metre each way: ridges as wide as a finger and as long as an arm that part and meet again at sharp angles, and deep furrows between them. Each ridge is split along its fibres,
// cracked across, and rough down to the smallest scale.
struct Bark { float high, furrow; };        // furrow: 1 in the deepest line between two ridges
Bark bark_at(vec2 uv)
{
    static const Strewn ridges(38, 5, 71);
    const vec2 bent = uv + vec2(0.016f * noise2(uv * vec2(4, 3), 4, 3, 73) + 0.0075f * noise2(uv * vec2(15, 9), 15, 9, 74) + 0.0022f * noise2(uv * vec2(60, 40), 60, 40, 76), 0.05f * noise2(uv * vec2(9, 3), 9, 3, 75));
    const Strewn::Nearest ridge = ridges.nearest(bent);
    const float wide = 0.0055f + 0.0045f * noise2(uv * vec2(11, 5), 11, 5, 77), furrow = 1 - ramp(0.0f, wide, ridges.to_border(ridge));       // metres
    const float splits = ramp(0.16f, 0.02f, std::abs(noise2(bent * vec2(84, 7), 84, 7, 78)));
    // Cracks across a ridge, a few centimetres from one to the next, each ridge at places of its own.
    const float place = uv.y * 21 + 5 * ridge.number + 0.35f * noise2(uv * vec2(50, 9), 50, 9, 79), across = ramp(0.055f, 0.012f, std::abs(place - std::round(place))) * ramp(-0.15f, 0.25f, noise2({std::round(place) * 0.37f + 9 * ridge.number, 31 * ridge.number}, 0, 0, 80));
    const float rough = fbm2(uv * vec2(75, 20), 75, 20, 5, 81), fine = fbm2(uv * vec2(260, 130), 260, 130, 3, 82);
    const float top = 0.78f + 0.14f * (ridge.number - 0.5f) - 0.26f * splits - 0.24f * across + 0.62f * rough + 0.26f * fine;
    return {saturate(top * (1 - 0.88f * furrow) + 0.10f * furrow * (1 + rough)), furrow};
}

void bark()
{
    constexpr int kSize = 2048;
    std::vector<float> high(static_cast<size_t>(kSize) * kSize);
    std::vector<vec3> colors(high.size());
    const auto each = [&](const auto& f) { share_work(kSize, work_threads(), [&](uint32_t y) { for (int x = 0; x < kSize; ++x) f(x, static_cast<int>(y), size_t{y} * kSize + static_cast<size_t>(x)); }); };
    each([&](int x, int y, size_t i) {
        const vec2 uv = (vec2(x, y) + 0.5f) / static_cast<float>(kSize);
        const Bark b = bark_at(uv);
        high[i] = b.high;
        vec3 c = glm::mix(vec3(0.060f, 0.043f, 0.030f), vec3(0.205f, 0.180f, 0.142f), ramp(0.08f, 0.95f, b.high));
        c *= 1 + 0.40f * fbm2(uv * 8.0f, 8, 8, 6, 83) + 0.22f * noise2(uv * vec2(420, 110), 420, 110, 84);
        c = glm::mix(c, vec3(0.030f, 0.021f, 0.016f), 0.75f * ramp(0.72f, 1.0f, b.furrow));
        // Green algae where it stays damp, and small lichens.
        const float algae = ramp(0.0f, 0.45f, fbm2(uv * vec2(4, 3), 4, 3, 5, 85)) * ramp(0.10f, 0.6f, b.high);
        c = glm::mix(c, vec3(0.098f, 0.112f, 0.052f), 0.42f * algae);
        static const Strewn spots(17, 17, 86), small(48, 48, 87);
        const auto grows = [&](const Strewn& from, float share, float least, float covers, vec3 of, vec3 rim) { high[i] += 0.05f * lichen(c, uv, from, share, least, covers * ramp(0.30f, 0.62f, b.high), of, rim); };
        grows(spots, 0.22f, 0.10f, 0.62f, {0.190f, 0.200f, 0.158f}, {0.265f, 0.272f, 0.228f});
        grows(small, 0.20f, 0.08f, 0.70f, {0.225f, 0.232f, 0.195f}, {0.290f, 0.295f, 0.252f});
        grows(small, 0.012f, 0.10f, 0.8f, {0.250f, 0.180f, 0.045f}, {0.300f, 0.230f, 0.070f});
        colors[i] = c;
    });
    const Field height(kSize, kSize, std::vector<float>(high));
    each([&](int x, int y, size_t i) { colors[i] *= 1 - 0.40f * hollow(height, x, y, 8, 0.45f); });
    save_color("land_bark.jpg", kSize, kSize, [&](int x, int y) { return colors[static_cast<size_t>(y) * kSize + static_cast<size_t>(x)]; }, 92);
    for (float& h : high) h *= kBarkDeep;
    save_normal("land_bark_n.jpg", Field(kSize, kSize, std::move(high)), 1.0f / kSize, 93);
}

// Limestone that has lain in the weather: layers, cracks, pits that rain has eaten into it, lichens, and moss where it stays damp. 1.6 metres.
void rock_faces()
{
    constexpr int kSize = 1024;
    static const Strewn blocks(5, 7, 96), pits(60, 60, 97), spots(13, 13, 98), small(40, 40, 99);
    std::vector<float> high(static_cast<size_t>(kSize) * kSize);
    std::vector<vec3> colors(high.size());
    share_work(kSize, work_threads(), [&](uint32_t row) {
        for (int x = 0; x < kSize; ++x) {
            const size_t i = size_t{row} * kSize + static_cast<size_t>(x);
            const vec2 uv = (vec2(x, row) + 0.5f) / static_cast<float>(kSize), bent = uv + 0.035f * vec2(noise2(uv * 6.0f, 6, 6, 95), noise2(uv * 6.0f, 6, 6, 94)) + 0.008f * vec2(noise2(uv * 31.0f, 31, 31, 95), noise2(uv * 31.0f, 31, 31, 94));
            const Strewn::Nearest block = blocks.nearest(bent), pit = pits.nearest(bent);
            const float crack = ramp(0.030f, 0.004f, block.second - block.first) * ramp(0.55f, 0.85f, block.number + 0.3f * noise2(uv * 9.0f, 9, 9, 106)), hole = ramp(0.30f, 0.08f, pit.first) * ramp(0.72f, 0.95f, pit.number);
            const float layers = noise2({bent.x * 3, bent.y * 30}, 3, 30, 100), rough = fbm2(uv * 7.0f, 7, 7, 7, 97), fine = fbm2(uv * 110.0f, 110, 110, 3, 101);
            float h = 0.72f * rough + 0.16f * layers + 0.07f * fine + 0.12f * block.number - 0.30f * crack - 0.10f * hole;
            vec3 c = glm::mix(vec3(0.105f, 0.098f, 0.086f), vec3(0.225f, 0.211f, 0.185f), saturate(0.48f + 0.9f * h + 0.5f * fine));
            c = glm::mix(c, vec3(0.230f, 0.175f, 0.110f), 0.45f * ramp(0.05f, 0.45f, fbm2(uv * 4.0f, 4, 4, 4, 102)));             // iron
            c *= 1 - 0.6f * crack - 0.35f * hole;
            const float moss = ramp(0.12f, 0.30f, fbm2(uv * 6.0f, 6, 6, 5, 105) + 0.25f * crack);
            c = glm::mix(c, vec3(0.082f, 0.096f, 0.036f) * (1 + 0.9f * fine), 0.72f * moss);
            const float crust = lichen(c, uv, spots, 0.30f, 0.16f, 0.8f * (1 - moss), {0.190f, 0.194f, 0.168f}, {0.285f, 0.288f, 0.258f}) + lichen(c, uv, small, 0.13f, 0.10f, 0.7f * (1 - moss), {0.265f, 0.265f, 0.240f}, {0.310f, 0.310f, 0.282f}) +
                                lichen(c, uv, small, 0.022f, 0.10f, 0.9f * (1 - moss), {0.290f, 0.195f, 0.035f}, {0.340f, 0.250f, 0.060f});
            high[i] = 0.050f * (h + 0.05f * moss * (1 + fine)) + 0.0012f * crust, colors[i] = c;
        }
    });
    save_color("land_rock.jpg", kSize, kSize, [&](int x, int y) { return colors[static_cast<size_t>(y) * kSize + static_cast<size_t>(x)]; }, 92);
    save_normal("land_rock_n.jpg", Field(kSize, kSize, std::move(high)), 1.6f / kSize, 93);
}

// The land from above. Our meadow has no fields in it, and its patches are those of places.cpp seen from too far away to tell one from the other.
void covers()
{
    const auto color = [](vec2 at) {
        const vec3 meadow = kMeadowSheet * (1 + 0.30f * fbm2(at / 30.0f, 0, 0, 5, 103) + 0.18f * fbm2(at / 6.0f, 0, 0, 3, 104));
        const vec3 land = glm::mix(glm::mix(meadow, field_color(at), ramp(-1, -4, inside_meadow(at))), vec3(0.032f, 0.052f, 0.014f), wooded(at));
        const float road = beside_roads(at, 5);
        if (under_water(at, 1)) return lake_floor(at, land);
        return road > 4.1f ? land : glm::mix(land, meadow, ramp(3.4f, 2.4f, road + 0.6f * noise2(at / 3.0f, 0, 0, 907)));       // a verge on both sides of a road
    };
    for (const auto& [name, wide, size] : {std::tuple{"land_near.jpg", kNearCover, 4096}, {"land_far.jpg", kFarCover, 2048}}) {
        std::vector<vec3> colors(static_cast<size_t>(size) * size);
        const float texel = wide / static_cast<float>(size), half = wide / 2;
        const int row = size;
        share_work(static_cast<uint32_t>(row), work_threads(), [&](uint32_t y) {
            for (int x = 0; x < row; ++x) colors[size_t{y} * row + x] = color((vec2(x, y) + 0.5f) * texel - half);
        });
        save_color(name, row, row, [&](int x, int y) { return colors[static_cast<size_t>(y) * row + x]; }, 92);
    }
}

// White paper with black marks across it, and black where it has burst; everything runs around the trunk.
void birch_bark()
{
    constexpr int kSize = 1024;
    save_color("land_birch.jpg", kSize, kSize, [](int px, int py) {
        const float u = (static_cast<float>(px) + 0.5f) / kSize, v = (static_cast<float>(py) + 0.5f) / kSize;
        vec3 c = glm::mix(vec3(0.50f, 0.47f, 0.42f), vec3(0.66f, 0.65f, 0.61f), 0.5f + fbm2({u * 5, v * 30}, 5, 30, 4, 111));
        const float marks = noise2({u * 14, v * 90}, 14, 90, 112) + 0.25f * noise2({u * 30, v * 120}, 30, 120, 113);
        c = glm::mix(c, vec3(0.085f, 0.075f, 0.065f), 0.85f * ramp(0.44f, 0.56f, marks));
        const float burst = noise2({u * 3, v * 5}, 3, 5, 114) + 0.5f * noise2({u * 9, v * 11}, 9, 11, 115) + 0.25f * noise2({u * 28, v * 30}, 28, 30, 116);
        return glm::mix(c, vec3(0.040f, 0.034f, 0.030f), ramp(0.40f, 0.50f, burst));
    });
}

}   // namespace

float bark_height(vec2 uv) { return bark_at(uv - glm::floor(uv)).high; }

void materials(bool of_a_tree)
{
    constexpr vec3 kThroughLeaves = {1.4f, 1.15f, 0.5f};     // yellower than what they throw back
    ModelFile& f = file();
    f.soft = {"meadow", "leaves", "far leaves", "twigs", "water", "crops", "pebbles", "clods"};       // somebody on foot goes through them, wades, and does not stumble
    f.porosity["bark"] = f.porosity["twigs"] = 0.8f, f.porosity["soil"] = f.porosity["track"] = 1, f.porosity["rock"] = 0.4f;
    f.soft.insert({"cloth white", "cloth cream", "cloth blue", "cloth red"});
    f.smooth_materials.insert({"panes", "church glass"});
    // What the years do to them (base/ages.h).
    for (const char* name : {"wall white", "wall cream", "wall ochre", "wall green", "wall grey", "wall trim"}) f.years[name] = {0.62f, 0.12f}, f.porosity[name] = 0.8f;
    for (const char* name : {"wood grey", "wood dark", "wood brown", "wood green"}) f.years[name] = {0.45f, 0.20f}, f.porosity[name] = 0.7f;
    for (const char* name : {"paint green", "paint brown", "paint blue", "paint white", "enamel green", "oak"}) f.years[name] = {0.50f, 0.22f}, f.porosity[name] = 0.15f;
    for (const char* name : {"zinc", "sheet iron", "iron", "enamel"}) f.years[name] = {0.60f, 0.15f, std::string(name) == "sheet iron" ? 0.75f : std::string(name) == "iron" ? 0.6f : 0.1f};
    for (const char* name : {"sandstone", "clay", "roof red", "roof brown"}) f.years[name] = {0.45f, 0.12f}, f.porosity[name] = 0.7f;
    // None of it counts for the map that says where rain falls: looked at one by one, 600 million triangles would take minutes.
    for (Material m : {Material{.name = "bark", .roughness = 0.9f, .base = "land_bark.jpg", .normal = "land_bark_n.jpg"},
                       {.name = "twigs", .roughness = 0.8f, .base = "land_bark.jpg"},
                       {.name = "birch bark", .roughness = 0.8f, .base = "land_birch.jpg"},
                       {.name = "leaves", .roughness = 0.46f, .base = "land_leaves.jpg", .both_sides = true, .leaf = 0.55f, .leaf_tint = kThroughLeaves},
                       {.name = "far leaves", .roughness = 0.85f, .base = "land_leaves.jpg", .both_sides = true, .leaf = 0.55f, .leaf_tint = kThroughLeaves},
                       {.name = "soil", .roughness = 0.95f, .base = "land_soil.jpg", .normal = "land_soil_n.jpg", .bare = true},
                       {.name = "meadow", .roughness = 0.52f, .base = "land_meadow.png", .both_sides = true, .leaf = 0.55f, .leaf_tint = {1.28f, 1.15f, 0.62f}},      // straw in it as well, which would glow orange
                       {.name = "crops", .roughness = 0.55f, .base = "land_crops.png", .both_sides = true, .leaf = 0.5f, .leaf_tint = kThroughLeaves},
                       {.name = "track", .roughness = 0.95f, .base = "land_track.jpg", .normal = "land_track_n.jpg"},
                       {.name = "field soil", .roughness = 0.95f, .base = "land_field.jpg", .normal = "land_field_n.jpg", .bare = true},
                       {.name = "cut grass", .roughness = 0.9f, .base = "land_cut.jpg", .normal = "land_cut_n.jpg", .bare = true},
                       {.name = "pebbles", .roughness = 0.82f, .base = "land_pebbles.jpg", .normal = "land_pebbles_n.jpg"},
                       {.name = "clods", .roughness = 0.95f, .base = "land_field.jpg", .normal = "land_field_n.jpg"},
                       {.name = "rock", .roughness = 0.88f, .base = "land_rock.jpg", .normal = "land_rock_n.jpg"},
                       {.name = "wall white", .color = vec3(0.98f, 0.95f, 0.88f), .base = "land_render.jpg", .normal = "land_render_n.jpg"},
                       {.name = "wall cream", .color = vec3(0.90f, 0.78f, 0.56f), .base = "land_render.jpg", .normal = "land_render_n.jpg"},
                       {.name = "wall ochre", .color = vec3(0.78f, 0.55f, 0.30f), .base = "land_render.jpg", .normal = "land_render_n.jpg"},
                       {.name = "wall green", .color = vec3(0.66f, 0.72f, 0.55f), .base = "land_render.jpg", .normal = "land_render_n.jpg"},
                       {.name = "wall grey", .color = vec3(0.72f, 0.72f, 0.69f), .base = "land_render.jpg", .normal = "land_render_n.jpg"},
                       {.name = "wall trim", .color = vec3(0.92f, 0.90f, 0.85f), .base = "land_render.jpg", .normal = "land_render_n.jpg"},
                       {.name = "sandstone", .roughness = 0.92f, .base = "land_stone.jpg", .normal = "land_stone_n.jpg"},
                       {.name = "clay", .color = vec3(0.92f, 0.50f, 0.42f), .roughness = 0.9f, .base = "land_stone.jpg", .normal = "land_stone_n.jpg"},
                       {.name = "mortar", .color = vec3(0.42f, 0.40f, 0.36f), .roughness = 0.95f},
                       {.name = "roof red", .roughness = 0.85f, .base = "land_tiles.jpg", .normal = "land_tiles_n.jpg"},
                       {.name = "roof brown", .color = vec3(0.62f, 0.80f, 0.95f), .roughness = 0.85f, .base = "land_tiles.jpg", .normal = "land_tiles_n.jpg"},
                       {.name = "roof slate", .color = vec3(0.12f, 0.13f, 0.145f), .roughness = 0.92f, .base = "land_slates.jpg", .normal = "land_slates_n.jpg"},
                       {.name = "wood grey", .color = vec3(0.375f, 0.345f, 0.315f), .roughness = 0.88f, .base = "land_wood.jpg", .normal = "land_wood_n.jpg"},
                       {.name = "wood dark", .color = vec3(0.195f, 0.150f, 0.115f), .roughness = 0.86f, .base = "land_wood.jpg", .normal = "land_wood_n.jpg"},
                       {.name = "wood brown", .color = vec3(0.38f, 0.225f, 0.125f), .roughness = 0.75f, .base = "land_wood.jpg", .normal = "land_wood_n.jpg"},
                       {.name = "wood new", .color = vec3(0.74f, 0.60f, 0.42f), .roughness = 0.8f, .base = "land_wood.jpg", .normal = "land_wood_n.jpg"},
                       {.name = "wood green", .color = vec3(0.13f, 0.23f, 0.13f), .roughness = 0.7f, .base = "land_wood.jpg", .normal = "land_wood_n.jpg"},
                       {.name = "oak", .color = vec3(0.33f, 0.185f, 0.090f), .roughness = 0.48f, .base = "land_wood.jpg", .normal = "land_wood_n.jpg", .normal_scale = 0.6f},
                       {.name = "paint green", .color = vec3(0.045f, 0.115f, 0.060f), .roughness = 0.45f, .normal = "land_wood_n.jpg", .normal_scale = 0.45f},
                       {.name = "church glass", .color = vec3(0.030f, 0.038f, 0.042f), .roughness = 0.10f},
                       {.name = "brass", .color = vec3(0.80f, 0.56f, 0.22f), .roughness = 0.38f, .metallic = 1},
                       {.name = "granite", .color = vec3(0.115f, 0.115f, 0.120f), .roughness = 0.30f},
                       {.name = "running water", .color = vec3(0.42f, 0.47f, 0.50f), .roughness = 0.06f},
                       {.name = "concrete", .color = vec3(0.36f, 0.35f, 0.33f), .roughness = 0.92f},
                       {.name = "enamel yellow", .color = vec3(0.72f, 0.52f, 0.045f), .roughness = 0.38f},
                       {.name = "paint brown", .color = vec3(0.150f, 0.075f, 0.040f), .roughness = 0.45f, .normal = "land_wood_n.jpg", .normal_scale = 0.45f},
                       {.name = "paint blue", .color = vec3(0.110f, 0.175f, 0.235f), .roughness = 0.45f, .normal = "land_wood_n.jpg", .normal_scale = 0.45f},
                       {.name = "paint white", .color = vec3(0.74f, 0.735f, 0.70f), .roughness = 0.42f, .normal = "land_wood_n.jpg", .normal_scale = 0.35f},
                       {.name = "zinc", .color = vec3(0.30f, 0.31f, 0.315f), .roughness = 0.52f},
                       {.name = "sheet iron", .color = vec3(0.36f, 0.375f, 0.38f), .roughness = 0.50f},
                       {.name = "iron", .color = vec3(0.035f, 0.036f, 0.038f), .roughness = 0.55f},
                       {.name = "enamel", .color = vec3(0.66f, 0.65f, 0.61f), .roughness = 0.35f},
                       {.name = "enamel green", .color = vec3(0.055f, 0.120f, 0.075f), .roughness = 0.38f},
                       {.name = "plastic blue", .color = vec3(0.030f, 0.105f, 0.290f), .roughness = 0.45f},
                       {.name = "rubber", .color = vec3(0.028f, 0.028f, 0.029f), .roughness = 0.85f},
                       {.name = "pot soil", .color = vec3(0.060f, 0.042f, 0.028f), .roughness = 1},
                       {.name = "mat", .color = vec3(0.130f, 0.092f, 0.055f), .roughness = 1},
                       {.name = "log ends", .roughness = 0.92f, .base = "land_logs.jpg"},
                       {.name = "panes", .roughness = 0.04f, .base = "land_windows.jpg"},
                       {.name = "yard", .roughness = 0.95f, .base = "land_yard.jpg", .normal = "land_yard_n.jpg"},
                       thin({.name = "cloth white", .color = vec3(0.68f, 0.68f, 0.66f), .roughness = 0.9f, .both_sides = true}, 0.30f),
                       thin({.name = "cloth cream", .color = vec3(0.62f, 0.55f, 0.42f), .roughness = 0.9f, .both_sides = true}, 0.30f),
                       thin({.name = "cloth blue", .color = vec3(0.095f, 0.170f, 0.340f), .roughness = 0.9f, .both_sides = true}, 0.28f),
                       thin({.name = "cloth red", .color = vec3(0.42f, 0.060f, 0.055f), .roughness = 0.9f, .both_sides = true}, 0.28f),
                       {.name = "boards", .roughness = 0.9f, .base = "land_boards.jpg"},
                       {.name = "frame", .color = vec3(0.72f), .roughness = 0.6f},
                       {.name = "window", .color = vec3(0.020f, 0.024f, 0.028f), .roughness = 0.12f},
                       {.name = "road", .roughness = 0.90f, .base = "land_road.jpg", .normal = "land_road_n.jpg"},
                       {.name = "road patch", .roughness = 0.86f, .base = "land_road_patch.jpg", .normal = "land_road_patch_n.jpg"},
                       {.name = "bitumen", .color = vec3(0.026f, 0.025f, 0.025f), .roughness = 0.85f},
                       {.name = "crack", .color = vec3(0.022f, 0.020f, 0.018f)},
                       {.name = "water", .color = vec3(0.020f, 0.028f, 0.018f), .roughness = 0.08f},
                       {.name = "hay", .color = vec3(0.42f, 0.33f, 0.155f)},
                       {.name = "corn from afar", .base = "land_crops.png", .both_sides = true, .leaf = 0.5f, .leaf_tint = kThroughLeaves, .bare = true},
                       {.name = "near cover", .base = "land_near.jpg", .bare = true},
                       {.name = "far cover", .base = "land_far.jpg", .bare = true}}) {
        m.sheltered = true;
        if (of_a_tree && std::string(m.name) == "meadow") break;            // what follows has pictures that a single tree is not given
        f.material(m);
    }
}

// all: also those that a single tree does not need. Side by side, the slowest first.
bool write_pictures(const std::filesystem::path& out, bool all, bool gravel)
{
    paint_into(out);
    std::vector<std::function<void()>> pictures = {soil_floor, [] { leaves("land_leaves.jpg"); }, bark, birch_bark};
    if (all) pictures.insert(pictures.begin(), {covers, road_floor, track_floor, field_floor, cut_floor, pebble_faces, rock_faces, house_pictures, [] { meadow_colours("land_meadow.png"); }, [] { crop_colours("land_crops.png"); }});
    if (gravel) pictures.push_back(gravel_floor), pictures.push_back(paint_old_sign);
    share_work(static_cast<uint32_t>(pictures.size()), work_threads(), [&](uint32_t i) { pictures[i](); });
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
                const vec3 color = leaves_at(mix([](const Vertex& v) { return v.uv; }));
                for (int k = 0; k < 3; ++k) rgba[4 * pixel + static_cast<size_t>(k)] = byte(to_srgb(color[k]));
                rgba[4 * pixel + 3] = 255;
            }
        }
    }
    save("land_shoot.png", kSize, kSize, rgba);
    return paint_ok();
}

bool write_map(const std::filesystem::path& dir)
{
    paint_into(dir);
    constexpr int kSize = 1200;
    save_color("map.png", kSize, kSize, [](int px, int py) {
        const vec2 at = (vec2(px, py) - vec2(kSize / 2, kSize * 3 / 4)) * 5.0f;       // our meadow is at 600, 900
        const float h = ground_height(at), dx = ground_height(at + vec2(12, 0)) - h, dz = ground_height(at + vec2(0, 12)) - h;
        const float light = saturate(glm::dot(glm::normalize(vec3(-dx, 12, -dz)), glm::normalize(vec3(-0.6f, 0.6f, -0.5f))));
        vec3 c = light * glm::mix(vec3(0.35f, 0.45f, 0.20f), vec3(0.05f, 0.16f, 0.05f), wooded(at));
        if (gathered_water(at + kPlace) > 1.2e6f) c = vec3(0.05f, 0.15f, 0.5f);
        if (std::abs(std::fmod(at.x + 10000, 500.0f)) < 5 || std::abs(std::fmod(at.y + 10000, 500.0f)) < 5) c *= 1.4f;
        if (std::abs(std::fmod(h + 1000, 20.0f)) < 0.8f) c *= 0.6f;        // lines of 20 m
        if (glm::length(at) < 20) c = vec3(1, 0, 0);
        return c;
    });
    return paint_ok();
}

}   // namespace land
