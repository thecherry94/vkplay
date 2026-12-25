// Roofs, and what has gathered on them. Origin: on the roof, y = 0; what stands there keeps within on_roof_size().
//
// From the street one sees none of this but tanks and antennas against the sky. From above it is all there is.
#include "town.h"

#include <cmath>
#include <format>
#include <utility>

namespace town {

// Nobody comes close to what lies on a roof: there round things keep the sides they are given.
struct AsAsked {
    float before = std::exchange(g_round_within, 0.0f);
    ~AsAsked() { g_round_within = before; }
};

float tile_roof_height(float depth) { return (depth / 2 + 0.55f) * 0.46f; }

// book-begin: roof-tiles
// One slope of pan tiles: a wave across, a step down at the end of each row. The next row lies on the one below it.
static MeshData slope(float width, float length)
{
    constexpr float wide = 0.27f, row = 0.28f, thick = 0.030f;
    const int waves = static_cast<int>(std::round(width / wide)), rows = static_cast<int>(std::ceil(length / row));
    constexpr int pieces = 4;
    const auto profile = [](float t) { return t < 0.4f ? 0.045f * std::sin(t / 0.4f * kPi) : -0.012f * std::sin((t - 0.4f) / 0.6f * kPi); };     // a roll, and a trough beside it
    MeshData all;
    const float each = width / static_cast<float>(waves), high = length / static_cast<float>(rows);
    for (int r = 0; r < rows; ++r) {
        // Three lines of points: the upper end, the lower end, and the edge below it. y is up, z down the slope.
        append(all, sheet(waves * pieces, 2, [=](float u, float v) {
            const float x = u * width, wave = profile(glm::fract(u * static_cast<float>(waves) + 1e-4f));
            const float z = high * static_cast<float>(r);
            if (v > 0.9f) return vec3(x - width / 2, wave, z);
            return vec3(x - width / 2, wave + (v > 0.1f ? thick : 0.0f), z + high + (v > 0.1f ? 0.012f : 0.010f));
        }, [=](float u, float v) { return vec2(u * width / each / 16, (static_cast<float>(r) + (v > 0.9f ? 0.0f : v > 0.1f ? 0.97f : 0.999f)) / 16); }));
    }
    return all;
}
// book-end: roof-tiles

namespace {

constexpr const char* kTiles[] = {"roof tiles", "roof tiles blue", "roof tiles brown"};
struct Gable {
    float half, high, length, angle, wide;              // from the ridge to the eaves: across, up, along the slope; degrees; the roof is wider than the house
    Gable(float width, float depth) : half(depth / 2 + 0.55f), high(tile_roof_height(depth)), length(std::hypot(half, high)), angle(glm::degrees(std::atan2(high, half))), wide(width + 0.36f) {}
};
int in_tint(const std::string& name, int plain, int tint) { return tint % 3 ? repainted(std::format("{} {}", name, tint % 3), plain, kTiles[0], kTiles[tint % 3]) : plain; }

}   // namespace

int tile_slope(float width, float depth, int tint)
{
    const std::string name = std::format("tile slope {:.1f} x {:.1f}", width, depth);
    return in_tint(name, once(name, [&](Parts& parts) {
        const Gable g(width, depth);
        const mat4 side = at(0, g.high, 0) * turn(g.angle, {1, 0, 0});
        put(parts, kTiles[0], slope(g.wide, g.length), side, 50);
        put(parts, "wood dark", cuboid({g.wide - 0.02f, 0.05f, g.length - 0.02f}, 1.1f), side * at(0, -0.055f, g.length / 2));        // boards under them
        const int waves = static_cast<int>(std::round(g.wide / 0.27f));                                                                // round ends along the eaves
        for (int i = 0; i < waves; ++i) put(parts, kTiles[0], turned({{0, 0.012f}, {0.052f, 0.008f, true}, {0.052f, -0.03f, true}}, 8, 1, 0.1f, 1), side * at(g.wide * (static_cast<float>(i) + 0.2f) / static_cast<float>(waves) - g.wide / 2, 0.012f, g.length + 0.014f) * turn(90, {1, 0, 0}));
        put(parts, "steel dark", turned({{0, 0, true}, {0.055f, 0, true}, {0.055f, g.wide, true}, {0, g.wide}}, 8, 1, 1, 1), at(-g.wide / 2, -0.07f, g.half + 0.05f) * turn(-90, {0, 0, 1}));      // the gutter
    }), tint);
}

int tile_ridge(float width, float depth, int tint)      // round tiles on flat ones, an end piece like a wave, the gables below
{
    const AsAsked as_asked;
    const std::string name = std::format("tile ridge {:.1f} x {:.1f}", width, depth);
    return in_tint(name, once(name, [&](Parts& parts) {
        const Gable g(width, depth);
        put(parts, kTiles[0], cuboid({g.wide + 0.04f, 0.12f, 0.22f}, 4.3f), at(0, g.high + 0.05f, 0));
        for (float x = -g.wide / 2; x < g.wide / 2 - 0.1f; x += 0.30f) put(parts, kTiles[0], turned({{0.095f, 0, true}, {0.105f, 0.02f}, {0.100f, 0.29f, true}}, 9, 1, 0.1f, 4.3f), at(x, g.high + 0.12f, 0) * turn(-90, {0, 0, 1}));
        for (float s : {-1.0f, 1.0f}) {
            put(parts, kTiles[0], rounded_box({0.09f, 0.42f, 0.38f}, 0.03f, {4.3f}), at(s * (g.wide / 2 + 0.03f), g.high + 0.16f, 0));
            put(parts, kTiles[0], rounded_box({0.08f, 0.20f, 0.18f}, 0.03f, {4.3f}), at(s * (g.wide / 2 + 0.03f), g.high + 0.42f, 0));
            put(parts, "cedar dark", sheet(1, 1, [=](float u, float v) { return vec3(s * (width / 2 - 0.02f), v * (g.high - 0.10f), s * (0.5f - u) * (depth - 0.1f) * (1 - v)); }, [=](float u, float v) { return vec2((u - 0.5f) * depth * (1 - v), v * g.high) / 1.13f; }));
            for (float t : {0.0f, 180.0f}) put(parts, "wood dark", cuboid({0.05f, 0.20f, g.length}, 1.1f), turn_y(t) * at(0, g.high, 0) * turn(g.angle, {1, 0, 0}) * at(s * (g.wide / 2 - 0.03f), -0.10f, g.length / 2));
        }
    }), tint);
}

vec2 on_roof_size(OnRoof what)
{
    static constexpr vec2 sizes[] = {{1.7f, 1.7f}, {2.4f, 1.3f}, {2.4f, 2.6f}, {0.6f, 0.6f}, {0.9f, 0.9f}, {1.8f, 0.8f}, {2.9f, 0.8f}, {2.8f, 1.2f}, {2.6f, 0.9f}, {2.4f, 1.9f}, {1.9f, 1.4f}, {4.4f, 1.3f}, {2.6f, 1.0f}, {3.2f, 2.5f}};
    return sizes[static_cast<size_t>(what)];
}

int on_roof(OnRoof what, int variant)
{
    const AsAsked as_asked;
    static constexpr const char* names[] = {"tank", "cisterns", "stair house", "antenna", "dish", "vents", "coolers", "washing", "garden", "shed", "skylight", "billboard", "pipes", "terrace"};
    static constexpr int variants[] = {6, 1, 6, 3, 1, 2, 1, 3, 3, 4, 1, 4, 1, 3};      // of each: no more than one can tell apart
    variant %= variants[static_cast<size_t>(what)];
    return once(std::format("roof: {} {}", names[static_cast<size_t>(what)], variant), [&](Parts& parts) {
        Rng& chance = alley::rng;
        switch (what) {
        case OnRoof::Tank: {    // a drum on legs, a ladder
            const float leg = 0.9f + 0.5f * static_cast<float>(variant % 2), r = 0.68f;
            for (float x : {-0.55f, 0.55f}) for (float z : {-0.55f, 0.55f}) put(parts, "rust", cuboid({0.07f, leg, 0.07f}), at(x, leg / 2, z));
            for (float s : {-1.0f, 1.0f}) put(parts, "rust", cuboid({1.25f, 0.064f, 0.064f}), at(0, leg - 0.002f, s * 0.55f)), put(parts, "rust", rod({-0.55f, 0.1f, s * 0.55f}, {0.55f, leg - 0.1f, s * 0.55f}, 0.014f, 5));
            put(parts, "wood dark", cuboid({1.4f, 0.05f, 1.4f}, 1.1f), at(0, leg + 0.06f, 0));
            const char* skin = variant % 3 == 0 ? "enamel cream" : variant % 3 == 1 ? "steel" : "cedar grey";
            put(parts, skin, turned({{0, 0, true}, {r, 0, true}, {r, 0.40f}, {r + 0.015f, 0.42f}, {r, 0.44f}, {r, 0.90f}, {r + 0.015f, 0.92f}, {r, 0.94f}, {r, 1.35f, true}, {0.25f, 1.56f, true}, {0.25f, 1.62f, true}, {0, 1.62f}}, 22, 1, 3, 1.2f), at(0, leg + 0.085f, 0), 40);
            for (float x : {-0.17f, 0.17f}) put(parts, "steel", rod({x, 0, 0.76f}, {x, leg + 1.5f, 0.76f}, 0.012f, 5));
            for (float y = 0.2f; y < leg + 1.45f; y += 0.28f) put(parts, "steel", rod({-0.17f, y, 0.76f}, {0.17f, y, 0.76f}, 0.009f, 4));
            put(parts, "steel", pipe({{0.3f, leg + 0.1f, -0.3f}, {0.3f, 0.25f, -0.3f}, {0.35f, 0.08f, -0.4f}, {0.8f, 0.07f, -0.7f}}, 0.028f, 7, 3));
            break;
        }
        case OnRoof::Cisterns: {    // boxes of pressed panels
            put(parts, "concrete", cuboid({2.2f, 0.22f, 1.2f}, 2.4f), at(0, 0.11f, 0));
            for (int i = 0; i < 3; ++i) for (int row = 0; row < 2; ++row) for (float s : {-1.0f, 1.0f}) put(parts, "enamel cream", rounded_box({0.655f, 0.655f, 0.06f}, 0.03f, {0.9f, Grain::None, anywhere()}), at(-0.66f + 0.66f * static_cast<float>(i), 0.56f + 0.66f * static_cast<float>(row), s * 0.47f));
            put(parts, "enamel cream", cuboid({1.96f, 1.32f, 0.96f}), at(0, 0.89f, 0));
            put(parts, "steel", turned({{0, 0, true}, {0.22f, 0, true}, {0.22f, 0.06f, true}, {0, 0.08f}}, 14, 1, 1, 1), at(0.5f, 1.55f, 0));
            put(parts, "steel", pipe({{-0.98f, 0.5f, 0.2f}, {-1.08f, 0.5f, 0.2f}, {-1.10f, 0.1f, 0.2f}, {-1.10f, 0.06f, 0.63f}}, 0.03f, 7, 3));
            break;
        }
        case OnRoof::Stairhouse: {  // where the stairs come out, a lamp over the door
            put(parts, variant % 2 ? "render" : "concrete light", shell({2.3f, 2.35f, 2.5f}, 2.6f));
            put(parts, "concrete", rounded_box({2.6f, 0.14f, 2.8f}, 0.012f, {2.4f}), at(0, 2.40f, 0));
            put(parts, variant % 3 ? "enamel green" : "enamel blue", cuboid({0.85f, 1.98f, 0.05f}), at(-0.45f, 1.02f, 1.262f));
            put(parts, "steel dark", cuboid({0.97f, 2.06f, 0.03f}), at(-0.45f, 1.05f, 1.254f));
            put(parts, "window lit", window_picture(9, 0.55f, 0.55f), at(0.62f, 1.45f, 1.256f));
            put(parts, "street lamp", turned({{0, -0.06f}, {0.09f, -0.035f}, {0.095f, 0.03f, true}, {0, 0.03f}}, 10, 1, 1, 1), at(-0.45f, 2.18f, 1.36f));
            put(parts, "steel dark", cuboid({0.18f, 0.03f, 0.18f}), at(-0.45f, 2.225f, 1.36f));
            put(parts, "clay", turned({{0, 0, true}, {0.12f, 0, true}, {0.16f, 0.26f, true}, {0, 0.24f}}, 12, 1, 1, 0.3f), at(0.55f, 0, 1.46f));
            break;
        }
        case OnRoof::Antenna: {
            const float high = 2.3f + 0.7f * static_cast<float>(variant % 3);
            put(parts, "steel", rod({0, 0, 0}, {0, high, 0}, 0.018f, 6));
            for (int k = 0; k < 2; ++k) {
                const mat4 boom = at(0, high - 0.15f - 0.65f * static_cast<float>(k), 0) * turn_y(35.0f * static_cast<float>(variant) + 70.0f * static_cast<float>(k));
                put(parts, "steel", rod({-0.55f, 0, 0}, {0.75f, 0, 0}, 0.010f, 5), boom);
                for (int i = 0; i < 8; ++i) put(parts, "steel", rod({-0.5f + 0.16f * static_cast<float>(i), 0.008f, -0.34f + 0.022f * static_cast<float>(i)}, {-0.5f + 0.16f * static_cast<float>(i), 0.008f, 0.34f - 0.022f * static_cast<float>(i)}, 0.005f, 4), boom);
            }
            for (int i = 0; i < 3; ++i) put(parts, "cable", rod({0, high * 0.6f, 0}, vec3(0.29f * std::cos(2.094f * static_cast<float>(i)), 0, 0.29f * std::sin(2.094f * static_cast<float>(i))), 0.004f, 4));
            break;
        }
        case OnRoof::Dish: {
            put(parts, "steel", rod({0, 0, 0}, {0, 0.7f, 0}, 0.024f, 7));
            const mat4 head = at(0, 0.82f, 0.08f) * turn(52, {1, 0, 0});
            put(parts, "enamel white", turned({{0, 0, true}, {0.22f, 0.045f}, {0.38f, 0.15f, true}, {0.385f, 0.142f, true}, {0.22f, 0.030f}, {0, -0.015f}}, 20, 2, 1, 1), head);
            put(parts, "steel", rod({0, 0.02f, 0.36f}, {0, 0.42f, 0.02f}, 0.008f, 5), head);
            put(parts, "plastic pale", cuboid({0.06f, 0.09f, 0.06f}), head * at(0, 0.43f, 0));
            break;
        }
        case OnRoof::Vents: {
            for (int i = 0; i < 3; ++i) {
                const float x = -0.62f + 0.62f * static_cast<float>(i), high = 0.45f + 0.18f * static_cast<float>((i + variant) % 3);
                put(parts, "iron plain", turned({{0.13f, 0, true}, {0.13f, high, true}}, 14, 1, 1, 1), at(x, 0, 0));
                put(parts, "iron plain", turned({{0.13f, 0, true}, {0.22f, 0.02f, true}, {0.22f, 0.10f, true}, {0, 0.24f}}, 14, 1, 1, 1), at(x, high + 0.03f, 0));
                put(parts, "concrete", cuboid({0.42f, 0.10f, 0.42f}, 2.4f), at(x, 0.05f, 0));
            }
            break;
        }
        case OnRoof::Coolers: {     // the machines of the flats below, side by side
            for (int i = 0; i < 3; ++i) {
                const mat4 one = at(-0.96f + 0.96f * static_cast<float>(i), 0.16f + 0.29f, 0.0f);
                put(parts, i == variant % 3 ? "enamel white" : "enamel cream", rounded_box({0.80f, 0.58f, 0.30f}, 0.014f, {1.0f, Grain::None, anywhere()}), one);
                put(parts, "soot", turned({{0.22f, 0, true}, {0, 0}}, 20, 1, 1, 1), one * at(-0.12f, 0, 0.1515f) * turn(90, {1, 0, 0}));
                for (int k = 0; k < 4; ++k) put(parts, "enamel cream", alley::ring(0.23f - 0.055f * static_cast<float>(k), 0.005f, 20, 4), one * at(-0.12f, 0, 0.166f) * turn(90, {1, 0, 0}));
                for (int k = 0; k < 3; ++k) put(parts, "plastic dark", cuboid({0.36f, 0.07f, 0.004f}), one * at(-0.12f, 0, 0.157f + 0.0012f * static_cast<float>(k)) * turn(60.0f * static_cast<float>(k), {0, 0, 1}));
                for (float s : {-1.0f, 1.0f}) put(parts, "concrete", cuboid({0.12f, 0.16f, 0.36f}, 2.4f), one * at(s * 0.28f, -0.37f, 0));
                put(parts, "plastic pale", pipe({{-0.52f + 0.96f * static_cast<float>(i), 0.35f, -0.05f}, {-0.50f + 0.96f * static_cast<float>(i), 0.12f, -0.16f}, {-0.50f + 0.96f * static_cast<float>(i), 0.05f, -0.34f}}, 0.022f, 6, 3));
            }
            break;
        }
        case OnRoof::Laundry: {     // two posts with crossbars, lines, a sheet left out in the rain
            for (float s : {-1.0f, 1.0f}) put(parts, "steel", rod({s * 1.3f, 0.01f, 0}, {s * 1.3f, 1.95f, 0}, 0.022f, 7)), put(parts, "steel", rod({s * 1.3f, 1.92f, -0.5f}, {s * 1.3f, 1.92f, 0.5f}, 0.016f, 6)), put(parts, "concrete", cuboid({0.32f, 0.12f, 0.32f}, 2.4f), at(s * 1.3f, 0.06f, 0));
            for (float z : {-0.45f, 0.0f, 0.45f}) put(parts, "plastic pale", rod({-1.3f, 1.93f, z}, {1.3f, 1.93f, z}, 0.007f, 4));
            static constexpr const char* cloths[] = {"cloth white", "awning cream", "cloth blue", "cloth white", "washing teal", "washing red"};
            for (int i = 0; i < 4; ++i) {
                const float wide = 0.35f + 0.45f * static_cast<float>((i + variant) % 2);
                put(parts, cloths[(i * 2 + variant) % 6], curtain(wide, 0.7f + 0.2f * static_cast<float>(i % 3), 2, 0.03f, 890 + static_cast<uint32_t>(i + 9 * variant)), at(-1.15f + 0.62f * static_cast<float>(i), 1.925f, i % 2 ? -0.45f : 0.45f));
            }
            break;
        }
        case OnRoof::Garden: {      // boxes and pots
            for (int i = 0; i < 5; ++i) {
                const float x = -1.05f + 0.52f * static_cast<float>(i);
                const bool chest = (i + variant) % 3 == 0;
                if (chest) put(parts, "plastic pale", cuboid({0.48f, 0.24f, 0.36f}), at(x, 0.12f, 0));
                else put(parts, i % 2 ? "clay" : "plastic blue", turned({{0, 0, true}, {0.13f, 0, true}, {0.18f, 0.28f, true}, {0, 0.26f}}, 12, 1, 1, 0.3f), at(x, 0, 0));
                const int leaves = 16 + 4 * (i % 3);
                const float tall = 0.35f + 0.22f * static_cast<float>((i * 2 + variant) % 4);
                for (int k = 0; k < leaves; ++k) {
                    const float high = tall * chance.in(0.6f, 1.1f), dx = chance.in(-0.10f, 0.10f), dz = chance.in(-0.08f, 0.08f), lean = chance.in(5, 48);
                    put(parts, k % 7 == 6 ? "leaf yellow" : "leaf", blade(0.055f, high), at(x + dx, 0.24f, dz) * turn_y(137.5f * static_cast<float>(k)) * turn(lean, {1, 0, 0}));
                }
            }
            break;
        }
        case OnRoof::Shed: {        // somebody has built a room up here out of iron sheets
            put(parts, variant % 2 ? "iron blue" : "iron sheet", shell({2.2f, 1.95f, 1.7f}, 1.8f, true, false));
            const mat4 roof = at(0, 2.06f, 0) * turn(8, {1, 0, 0});
            put(parts, variant % 3 ? "iron red" : "iron green", rounded_box({2.45f, 0.03f, 2.0f}, 0.004f, {1.8f, Grain::None, anywhere()}), roof);
            put(parts, "wood dark", cuboid({0.8f, 1.75f, 0.04f}, 1.1f), at(-0.5f, 0.9f, 0.866f));
            put(parts, variant % 2 ? "window lit" : "window unlit", window_picture(variant % 2 ? 13 : 1, 0.62f, 0.5f), at(0.5f, 1.25f, 0.8535f));
            for (float s : {-1.0f, 1.0f}) put(parts, "wood dark", cuboid({0.05f, 0.58f, 0.03f}, 1.1f), at(0.5f + s * 0.33f, 1.25f, 0.86f)), put(parts, "wood dark", cuboid({0.70f, 0.05f, 0.03f}, 1.1f), at(0.5f, 1.25f + s * 0.27f, 0.861f));
            for (int i = 0; i < 3; ++i) put(parts, "kerb", cuboid({0.22f, 0.12f, 0.18f}, 2.0f), at(-0.8f + 0.75f * static_cast<float>(i), 2.14f - 0.03f * static_cast<float>(i % 2), 0.3f - 0.5f * static_cast<float>(i % 2)));     // stones hold it down
            break;
        }
        case OnRoof::Skylight: {    // a room under the roof is lit
            put(parts, "concrete", shell({1.8f, 0.34f, 1.3f}, 2.4f, true, false));
            const mat4 pane = at(0, 0.42f, 0) * turn(-90 + 8, {1, 0, 0});
            put(parts, "window lit", window_picture(15, 1.66f, 1.18f), pane);
            for (int i = 0; i <= 3; ++i) put(parts, "steel dark", cuboid({0.05f, 1.32f, 0.05f}), pane * at(-0.87f + 0.58f * static_cast<float>(i), 0, 0.01f));
            for (float s : {-1.0f, 1.0f}) put(parts, "steel dark", cuboid({1.776f, 0.06f, 0.055f}), pane * at(0, s * 0.62f, 0.008f));
            break;
        }
        case OnRoof::Billboard: {   // letters of neon before a frame; whoever comes from behind sees how it is held
            for (float x : {-1.9f, -0.65f, 0.65f, 1.9f}) {
                put(parts, "rust", cuboid({0.07f, 2.6f, 0.07f}), at(x, 1.3f, 0.25f));
                put(parts, "rust", rod({x, 0.05f, -0.55f}, {x, 2.2f, 0.22f}, 0.026f, 6));
            }
            for (float y : {0.75f, 1.5f, 2.5f}) put(parts, "rust", cuboid({4.1f, 0.06f, 0.06f}), at(0, y, 0.30f));
            static constexpr const char* glows[] = {"glow coral", "glow teal", "glow honey", "glow pink", "glow ice"};
            put(parts, "sign back dark", cuboid({4.2f, 1.7f, 0.05f}), at(0, 1.70f, 0.36f));
            for (int i = 0; i < 4; ++i) put(parts, glows[variant % 5], alley::neon(i == 0 ? (variant % 2 ? alley::bowl_picture() : alley::umbrella_picture()) : alley::glyph(variant * 4 + i * 5), 1.0f, 0.024f), at(-1.52f + 1.02f * static_cast<float>(i), 1.72f, 0.46f));
            put(parts, glows[(variant + 2) % 5], alley::neon({{{-2.0f, -0.76f}, {-2.0f, 0.76f}, {2.0f, 0.76f}, {2.0f, -0.76f}, {-2.0f, -0.76f}}}, 1, 0.014f), at(0, 1.70f, 0.43f));
            break;
        }
        case OnRoof::Terrace: {     // somebody sits up here in summer: a frame with bulbs, a table, a mat of reed
            for (float x : {-1.5f, 1.5f}) for (float z : {-1.1f, 1.1f}) put(parts, "wood dark", cuboid({0.07f, 2.2f, 0.07f}, 1.1f), at(x, 1.1f, z));
            for (float z : {-1.1f, 1.1f}) put(parts, "wood dark", cuboid({3.2f, 0.07f, 0.06f}, 1.1f), at(0, 2.2f, z));
            for (int i = 0; i < 9; ++i) put(parts, "wood dark", cuboid({0.045f, 0.06f, 2.4f}, 1.1f), at(-1.45f + 0.3625f * static_cast<float>(i), 2.26f, 0));
            put(parts, "awning cream", sheet(10, 3, [&](float u, float v) { return vec3((u - 0.5f) * 1.9f - 0.5f, 2.31f + 0.02f * std::sin(u * 30), (0.5f - v) * 2.2f); }, [](float u, float v) { return vec2(u * 6, v * 6); }), mat4(1), 80);
            for (int i = 0; i < 7; ++i) {
                const float x = -1.35f + 0.45f * static_cast<float>(i), z = i % 2 ? 1.08f : -1.08f;
                put(parts, "cable", rod({x, 2.18f, z}, {x, 2.04f, z}, 0.004f, 4));
                put(parts, (i + variant) % 3 == 0 ? "globe amber" : "festoon", turned({{0, -0.10f}, {0.045f, -0.065f}, {0.032f, -0.030f}, {0.012f, 0.0f, true}}, 6, 1, 1, 1), at(x, 2.05f, z));
            }
            put(parts, "wood light", cuboid({1.1f, 0.05f, 0.7f}, 1.1f), at(0.35f, 0.62f, 0));
            for (float x : {-0.12f, 0.82f}) put(parts, "wood dark", cuboid({0.06f, 0.60f, 0.55f}, 1.1f), at(x, 0.30f, 0));
            for (float z : {-0.65f, 0.65f}) put(parts, "wood dark", cuboid({1.1f, 0.40f, 0.28f}, 1.1f), at(0.35f, 0.20f, z));
            put(parts, "clay", turned({{0, 0, true}, {0.14f, 0, true}, {0.20f, 0.32f, true}, {0, 0.30f}}, 12, 1, 1, 0.3f), at(-1.15f, 0, 0.6f));
            for (int k = 0; k < 22; ++k) {
                const float lean = chance.in(5, 50);
                put(parts, "leaf", blade(0.06f, 0.75f), at(-1.15f, 0.28f, 0.6f) * turn_y(137.5f * static_cast<float>(k)) * turn(lean, {1, 0, 0}));
            }
            break;
        }
        default: {                  // pipes from nowhere to nowhere
            for (int i = 0; i < 3; ++i) {
                const float z = -0.28f + 0.24f * static_cast<float>(i);
                put(parts, i == 1 ? "rust" : "enamel grey", pipe({{-1.25f, 0.0f, z}, {-1.22f, 0.16f, z}, {-1.0f, 0.20f, z}, {0.8f, 0.20f, z}, {1.0f, 0.22f, z}, {1.05f, 0.5f + 0.3f * static_cast<float>(i), z}}, 0.035f + 0.012f * static_cast<float>(i % 2), 8, 3));
            }
            for (float x : {-0.7f, 0.4f}) put(parts, "concrete", cuboid({0.12f, 0.15f, 0.75f}, 2.4f), at(x, 0.075f, -0.05f));
        }
        }
    });
}

}   // namespace town
