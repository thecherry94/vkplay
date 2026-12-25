// The colours of the land, all calculated. What a leaf reflects and lets through comes from measurements (plants.md): mature leaves reflect
// 3, 9 and hardly 1 per cent of red, green and blue as scattered light and let 6, 12 and 0 through. The renderer divides one colour into the two.
#include "land.h"

#include "../paint.h"
#include "base/share_work.h"

#include <cmath>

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

// Upper half: 32 blades from root to tip, side by side. Lower half: 16 colours from dark to light, in the order of Swatch in meadow.cpp.
void meadow_colours(const char* name)
{
    static constexpr vec3 swatches[16] = {
        {0.72f, 0.72f, 0.66f}, {0.78f, 0.56f, 0.015f}, {0.70f, 0.36f, 0.010f}, {0.40f, 0.16f, 0.25f}, {0.38f, 0.10f, 0.36f}, {0.13f, 0.09f, 0.42f},     // petals
        {0.13f, 0.23f, 0.045f}, {0.38f, 0.32f, 0.15f}, {0.42f, 0.31f, 0.24f}, {0.44f, 0.38f, 0.20f}, {0.26f, 0.33f, 0.12f}, {0.12f, 0.19f, 0.05f},    // stalks and heads
        {0.36f, 0.12f, 0.065f}, {0.10f, 0.20f, 0.03f}, {0.10f, 0.20f, 0.03f}, {0.10f, 0.20f, 0.03f}};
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
        const float bend = 0.8f * noise2({u * 7, v * 5}, 7, 5, 71) + 0.45f * noise2({u * 22, v * 16}, 22, 16, 72);
        const float wide = std::abs(noise2({u * 22 + bend, v * 5 + 0.5f * bend}, 22, 5, 73)), narrow = std::abs(noise2({u * 47 + 1.6f * bend, v * 13 + bend}, 47, 13, 78));
        const float ridge = std::min(ramp(0.0f, 0.30f, wide), 0.45f + 0.55f * ramp(0.0f, 0.22f, narrow));
        const float plates = std::abs(noise2({u * 26 + bend, v * 24 + bend}, 26, 24, 74));
        return ridge * (0.80f + 0.20f * ramp(0.0f, 0.10f, plates)) + 0.22f * fbm2({u * 50, v * 34}, 50, 34, 5, 75);
    });
    save_color("land_bark.jpg", kSize, kSize, [&](int x, int y) {
        const float h = height.at(x, y), u = static_cast<float>(x) / kSize, v = static_cast<float>(y) / kSize;
        vec3 c = glm::mix(vec3(0.058f, 0.046f, 0.036f), vec3(0.180f, 0.155f, 0.128f), saturate(1.05f * h));
        c *= 1 + 0.45f * fbm2({u * 9, v * 9}, 9, 9, 6, 76);
        const float moss = ramp(0.12f, 0.42f, fbm2({u * 5, v * 4}, 5, 4, 4, 77)) * ramp(0.25f, 0.7f, h);
        return glm::mix(c, vec3(0.125f, 0.150f, 0.075f), 0.55f * moss);
    });
    save_normal("land_bark_n.png", Field(kSize, kSize, [&](float u, float v) { return 0.016f * height.at(static_cast<int>(u * kSize), static_cast<int>(v * kSize)); }), 1.0f / kSize);
    save_orm("land_bark_orm.jpg", kSize, kSize, [&](int x, int y) { return vec3(1 - 0.7f * hollow(height, x, y, 10, 0.6f), 0.92f - 0.12f * height.at(x, y), 0); });
}

// What lies between the stalks: old grass, moss, soil. 2 metres.
void soil()
{
    constexpr int kSize = 1024;
    const Field straw(kSize, kSize, [](float u, float v) {
        float most = 0;
        for (int layer = 0; layer < 5; ++layer) {           // fibres in five directions, some above the others
            const float a = 0.63f * static_cast<float>(layer);
            const int fx = static_cast<int>(std::lround(40 * std::cos(a))), fy = static_cast<int>(std::lround(40 * std::sin(a)));
            const float along = u * static_cast<float>(fx) + v * static_cast<float>(fy), across = -u * static_cast<float>(fy) + v * static_cast<float>(fx);
            const float line = std::abs(noise2({across * 2, along * 0.25f + 9.0f * static_cast<float>(layer)}, 80, 0, 81 + static_cast<uint32_t>(layer)));
            most = std::max(most, ramp(0.55f, 0.75f, line) * (0.6f + 0.1f * static_cast<float>(layer)));
        }
        return 0.5f * most + 0.35f * fbm2({u * 24, v * 24}, 24, 24, 4, 88);
    });
    save_color("land_soil.jpg", kSize, kSize, [&](int x, int y) {
        const float u = static_cast<float>(x) / kSize, v = static_cast<float>(y) / kSize, h = straw.at(x, y);
        const vec3 earth = glm::mix(vec3(0.040f, 0.033f, 0.020f), vec3(0.040f, 0.066f, 0.017f), ramp(-0.25f, 0.15f, fbm2({u * 7, v * 7}, 7, 7, 4, 89)));
        return glm::mix(earth, vec3(0.125f, 0.110f, 0.050f), ramp(0.20f, 0.55f, h));
    });
}

// The track: trodden earth with small stones, 2.6 metres.
void track_ground()
{
    constexpr int kSize = 1024;
    const auto stones = [](float u, float v, int cells, uint32_t seed, float& tint) {      // height of rounded stones, one in some of the cells
        const float x = u * static_cast<float>(cells), y = v * static_cast<float>(cells);
        float best = 0;
        for (int j = -1; j <= 1; ++j) {
            for (int i = -1; i <= 1; ++i) {
                const int cx = static_cast<int>(std::floor(x)) + i, cy = static_cast<int>(std::floor(y)) + j;
                Rng rng(static_cast<uint64_t>((cy + cells) % cells) * 7919 + static_cast<uint64_t>((cx + cells) % cells) + seed * 104729ull);
                if (rng.unit() > 0.55f) continue;
                const vec2 off = vec2(x, y) - vec2(static_cast<float>(cx) + rng.in(0.2f, 0.8f), static_cast<float>(cy) + rng.in(0.2f, 0.8f));
                const float a = rng.in(0, 3), r = rng.in(0.16f, 0.42f), wide = rng.in(1, 1.7f), light = rng.unit();
                const vec2 turned(off.x * std::cos(a) + off.y * std::sin(a), (off.y * std::cos(a) - off.x * std::sin(a)) * wide);
                const float h = r * std::sqrt(std::max(1 - glm::dot(turned, turned) / (r * r), 0.0f));
                if (h > best) best = h, tint = light;
            }
        }
        return best / static_cast<float>(cells);
    };
    std::vector<float> tints(static_cast<size_t>(kSize) * kSize, -1);
    const Field height(kSize, kSize, [&](float u, float v) {
        float tint = -1, one = 0;
        const float large = 0.7f * stones(u, v, 34, 91, one) * ramp(-0.12f, 0.16f, fbm2({u * 5, v * 5}, 5, 5, 3, 90));
        if (large > 0) tint = one;
        const float small = 0.8f * stones(u, v, 110, 92, one);
        if (small > large) tint = one;
        tints[static_cast<size_t>(v * kSize) * kSize + static_cast<size_t>(u * kSize)] = std::max(large, small) > 0.0010f ? tint : -1;
        return 2.6f * std::max(large, small) + 0.014f * fbm2({u * 12, v * 12}, 12, 12, 5, 93);
    });
    save_color("land_track.jpg", kSize, kSize, [&](int x, int y) {
        const float u = static_cast<float>(x) / kSize, v = static_cast<float>(y) / kSize, t = tints[static_cast<size_t>(y) * kSize + static_cast<size_t>(x)];
        vec3 c = glm::mix(vec3(0.155f, 0.115f, 0.075f), vec3(0.27f, 0.215f, 0.150f), 0.5f + 1.2f * fbm2({u * 9, v * 9}, 9, 9, 5, 94));
        if (t >= 0) c = glm::mix(c, glm::mix(vec3(0.15f, 0.135f, 0.12f), vec3(0.34f, 0.30f, 0.25f), t * t), 0.65f);
        return c * (1 - 0.45f * hollow(height, x, y, 5, 0.008f));
    });
    save_normal("land_track_n.png", height, 2.6f / kSize);
}

void rock_faces()
{
    constexpr int kSize = 1024;
    const Field height(kSize, kSize, [](float u, float v) {
        const float layers = noise2({u * 3 + 0.5f * noise2({u * 4, v * 4}, 4, 4, 95), v * 26 + 2.5f * noise2({u * 3, v * 3}, 3, 3, 96)}, 3, 26, 100);
        return 0.75f * fbm2({u * 7, v * 7}, 7, 7, 8, 97) + 0.10f * layers;
    });
    save_color("land_rock.jpg", kSize, kSize, [&](int x, int y) {
        const float u = static_cast<float>(x) / kSize, v = static_cast<float>(y) / kSize, h = height.at(x, y);
        vec3 c = glm::mix(vec3(0.17f, 0.165f, 0.155f), vec3(0.36f, 0.345f, 0.315f), saturate(0.5f + 1.1f * h));
        const float lichen = fbm2({u * 6, v * 6}, 6, 6, 5, 98), pale = fbm2({u * 11, v * 11}, 11, 11, 4, 99);
        c = glm::mix(c, vec3(0.15f, 0.17f, 0.075f), 0.75f * ramp(0.10f, 0.26f, lichen));
        return glm::mix(c, vec3(0.46f, 0.46f, 0.38f), 0.7f * ramp(0.22f, 0.27f, pale));
    });
    save_normal("land_rock_n.png", Field(kSize, kSize, [&](float u, float v) { return 0.055f * height.at(static_cast<int>(u * kSize), static_cast<int>(v * kSize)); }), 1.6f / kSize);
}

// The land from above. Our meadow has no fields in it, and its patches are those of places.cpp seen from too far away to tell one from the other.
void covers()
{
    const auto color = [](vec2 at) {
        const vec3 meadow = vec3(0.120f, 0.170f, 0.050f) * (1 + 0.30f * fbm2(at / 30.0f, 0, 0, 5, 103) + 0.18f * fbm2(at / 6.0f, 0, 0, 3, 104));
        return glm::mix(glm::mix(meadow, field_color(at), ramp(-1, -4, inside_meadow(at))), vec3(0.032f, 0.052f, 0.014f), wooded(at));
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

// For houses. Tiles in rows that overlap, three metres of them; boards that have turned grey; render that has weathered.
void house_pictures()
{
    constexpr int kSize = 1024;
    const Field tiles(kSize, kSize, [](float u, float v) {
        const float row = v * 12, x = u * 15 + (static_cast<int>(row) % 2 ? 0.5f : 0.0f), across = std::abs(x - std::floor(x) - 0.5f) * 2, down = row - std::floor(row);
        return 0.020f * down + 0.012f * std::sqrt(std::max(1 - across * across, 0.0f));
    });
    save_color("land_tiles.jpg", kSize, kSize, [&](int x, int y) {
        const float u = static_cast<float>(x) / kSize, v = static_cast<float>(y) / kSize;
        const int row = static_cast<int>(v * 12), column = static_cast<int>(u * 15 + (row % 2 ? 0.5f : 0.0f)) % 15;
        Rng rng(static_cast<uint64_t>(row * 15 + column + 3));
        return vec3(0.62f) * rng.in(0.80f, 1.15f) * (1 + 0.55f * fbm2({u * 4, v * 4}, 4, 4, 5, 121)) * (0.55f + 0.45f * ramp(0.0f, 0.02f, tiles.at(x, y)));
    });
    save_normal("land_tiles_n.png", tiles, 3.0f / kSize);
    save_color("land_boards.jpg", kSize, kSize, [&](int x, int y) {
        const float u = static_cast<float>(x) / kSize, v = static_cast<float>(y) / kSize, gap = std::abs(u * 7 - std::round(u * 7));
        Rng rng(static_cast<uint64_t>(u * 7) + 9);
        return glm::mix(vec3(0.115f, 0.082f, 0.055f), vec3(0.20f, 0.17f, 0.14f), rng.unit()) * (1 + 0.5f * fbm2({u * 70, v * 3}, 70, 3, 4, 122)) * ramp(0.0f, 0.05f, gap);
    });
    save_color("land_render.jpg", kSize, kSize, [&](int x, int y) {
        const float u = static_cast<float>(x) / kSize, v = static_cast<float>(y) / kSize;
        return vec3(0.80f) * (1 + 0.16f * fbm2({u * 3, v * 2}, 3, 2, 6, 123));
    });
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

void materials(bool of_a_tree)
{
    constexpr vec3 kThroughLeaves = {1.4f, 1.15f, 0.5f};     // yellower than what they throw back
    ModelFile& f = file();
    f.soft = {"meadow", "leaves", "far leaves", "twigs", "water"};          // somebody on foot goes through them, and wades
    f.porosity["bark"] = f.porosity["twigs"] = 0.8f, f.porosity["soil"] = f.porosity["track"] = 1, f.porosity["rock"] = 0.4f;
    // None of it counts for the map that says where rain falls: looked at one by one, 600 million triangles would take minutes.
    for (Material m : {Material{.name = "bark", .base = "land_bark.jpg", .normal = "land_bark_n.png", .orm = "land_bark_orm.jpg"},
                       {.name = "twigs", .base = "land_bark.jpg", .normal = "land_bark_n.png", .orm = "land_bark_orm.jpg"},
                       {.name = "birch bark", .roughness = 0.8f, .base = "land_birch.jpg"},
                       {.name = "leaves", .roughness = 0.46f, .base = "land_leaves.jpg", .both_sides = true, .leaf = 0.55f, .leaf_tint = kThroughLeaves},
                       {.name = "far leaves", .roughness = 0.85f, .base = "land_leaves.jpg", .both_sides = true, .leaf = 0.55f, .leaf_tint = kThroughLeaves},
                       {.name = "soil", .base = "land_soil.jpg"},
                       {.name = "meadow", .roughness = 0.52f, .base = "land_meadow.png", .both_sides = true, .leaf = 0.55f, .leaf_tint = kThroughLeaves},
                       {.name = "track", .roughness = 0.95f, .base = "land_track.jpg", .normal = "land_track_n.png"},
                       {.name = "rock", .roughness = 0.88f, .base = "land_rock.jpg", .normal = "land_rock_n.png"},
                       {.name = "wall white", .color = vec3(0.98f, 0.95f, 0.88f), .base = "land_render.jpg"},
                       {.name = "wall cream", .color = vec3(0.90f, 0.78f, 0.56f), .base = "land_render.jpg"},
                       {.name = "wall ochre", .color = vec3(0.78f, 0.55f, 0.30f), .base = "land_render.jpg"},
                       {.name = "roof red", .color = vec3(0.52f, 0.17f, 0.095f), .roughness = 0.85f, .base = "land_tiles.jpg", .normal = "land_tiles_n.png"},
                       {.name = "roof brown", .color = vec3(0.32f, 0.17f, 0.115f), .roughness = 0.85f, .base = "land_tiles.jpg", .normal = "land_tiles_n.png"},
                       {.name = "roof slate", .color = vec3(0.12f, 0.13f, 0.145f), .roughness = 0.6f, .base = "land_tiles.jpg", .normal = "land_tiles_n.png"},
                       {.name = "boards", .roughness = 0.9f, .base = "land_boards.jpg"},
                       {.name = "frame", .color = vec3(0.72f), .roughness = 0.6f},
                       {.name = "window", .color = vec3(0.020f, 0.024f, 0.028f), .roughness = 0.12f},
                       {.name = "asphalt", .color = vec3(0.115f, 0.112f, 0.108f), .roughness = 0.92f},
                       {.name = "water", .color = vec3(0.020f, 0.028f, 0.018f), .roughness = 0.08f},
                       {.name = "hay", .color = vec3(0.42f, 0.33f, 0.155f)},
                       {.name = "near cover", .base = "land_near.jpg", .bare = true},
                       {.name = "far cover", .base = "land_far.jpg", .bare = true}}) {
        m.sheltered = true;
        if (of_a_tree && std::string(m.name) == "meadow") break;            // what follows has pictures that a single tree is not given
        f.material(m);
    }
}

// Those that a single tree needs come first; `all`: the others as well.
bool write_pictures(const std::filesystem::path& out, bool all)
{
    paint_into(out);
    leaves("land_leaves.jpg");
    bark();
    birch_bark();
    soil();
    if (!all) return paint_ok();
    meadow_colours("land_meadow.png");
    track_ground();
    rock_faces();
    house_pictures();
    covers();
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
