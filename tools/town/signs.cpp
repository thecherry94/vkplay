// What hangs on the walls: signs, awnings, lamps, pipes. Origin: where it touches the wall; z points out of it.
//
// The eye remembers a sign, not a wall. Two houses with the same windows pass as two houses, two with the same sign
// as a mistake. So there are 16 lit pictures in two colours of light, eight boards, twelve signs of neon, and houses.cpp
// sees to it that none is close to its twin.
#include "town.h"

#include <cmath>
#include <format>

namespace town {

int lane_mesh(const std::string& name, size_t which)
{
    const auto it = file().earlier_meshes.find(name);
    if (it == file().earlier_meshes.end() || it->second.empty()) {
        std::printf("the lane has no '%s'\n", name.c_str());
        std::exit(1);
    }
    return it->second[which % it->second.size()];
}

int awning(int variant, float width)   // its upper edge at y = 0; it reaches 1.15 m out and 0.55 m down
{
    return once(std::format("awning {} {:.1f}", variant, width), [&](Parts& parts) {
        const int kind = variant % 7;
        if (kind < 5) {     // cloth in stripes over a frame; it sags a little between the arms, and its edge is cut in arcs
            static constexpr const char* colors[][2] = {{"awning red", "awning cream"}, {"awning green", "awning cream"}, {"awning blue", "awning blue"}, {"awning orange", "awning cream"}, {"awning red", "awning red"}};
            const int stripes = std::max(static_cast<int>(width / 0.30f) | 1, 3);
            const float each = width / static_cast<float>(stripes);
            constexpr float out = 1.12f, down = 0.52f;
            const auto sag = [=](float x) { return 0.030f * (0.5f - 0.5f * std::cos((x / width + 0.5f) * 2 * kPi * std::round(width / 1.4f))); };
            for (int i = 0; i < stripes; ++i) {
                const float x0 = -width / 2 + each * static_cast<float>(i);
                put(parts, colors[kind][i % 2], sheet(2, 6, [=](float u, float v) {
                    const float t = 1 - v, x = x0 + each * u;
                    return vec3(x, -down * t - sag(x) * std::sin(t * kPi), 0.02f + out * t);
                }, [=](float u, float v) { return vec2(x0 + each * u, v * 1.2f) * 2.0f; }), mat4(1), 50);
                put(parts, colors[kind][i % 2], sheet(6, 1, [=](float u, float v) { return vec3(x0 + each * u, -down - (1 - v) * (0.15f + 0.05f * std::sin(u * kPi)), 0.02f + out + 0.012f * (1 - v)); },
                                                       [=](float u, float v) { return vec2(x0 + each * u, v * 0.2f) * 2.0f; }), mat4(1), 50);
            }
            put(parts, "steel", rod({-width / 2, -down - 0.012f, out}, {width / 2, -down - 0.012f, out}, 0.013f, 6));
            for (float s : {-1.0f, 1.0f}) {
                put(parts, "steel", rod({s * (width / 2 - 0.03f), -down - 0.012f, out}, {s * (width / 2 - 0.03f), -down - 0.10f, 0.0f}, 0.010f, 5));
                put(parts, colors[kind][0], sheet(1, 1, [=](float u, float v) { return glm::mix(vec3(s * width / 2, 0, 0.02f), vec3(s * width / 2, -down, 0.02f + out * u), 1 - v); }, [](float u, float v) { return vec2(u, v); }));
            }
        } else if (kind == 5) {   // corrugated iron on brackets
            const mat4 roof = turn(15, {1, 0, 0});
            put(parts, "iron sheet", rounded_box({width, 0.018f, 1.05f}, 0.003f, {1.8f, Grain::None, anywhere()}), roof * at(0, -0.02f, 0.53f));
            for (int i = 0; i <= 5; ++i) put(parts, "wood dark", cuboid({0.045f, 0.07f, 1.02f}, 1.1f), roof * at((width - 0.1f) * (static_cast<float>(i) / 5 - 0.5f), -0.066f, 0.52f));
            for (float s : {-1.0f, 1.0f}) put(parts, "wood dark", rod({s * (width / 2 - 0.3f), -0.62f, 0.01f}, {s * (width / 2 - 0.3f), -0.27f, 0.75f}, 0.022f, 6));
        } else {                  // a slab of concrete, a strip of light under its edge
            put(parts, "concrete light", rounded_box({width, 0.14f, 0.90f}, 0.012f, {2.4f, Grain::None, anywhere()}), at(0, -0.07f, 0.44f));
            put(parts, "steel dark", cuboid({width + 0.02f, 0.03f, 0.92f}), at(0, 0.012f, 0.45f));
            put(parts, "shop white", cuboid({width * 0.7f, 0.025f, 0.07f}), at(0, -0.155f, 0.60f));
        }
    });
}

namespace {

struct SignShape {
    float width, height;
};
// The lit boxes: tall and narrow ones, shorter ones, and small plates.
constexpr SignShape kHung[] = {{0.70f, 2.80f}, {0.55f, 2.20f}, {0.85f, 3.40f}};

void holders(Parts& parts, float reach, float low, float high)
{
    for (float y : {low, high}) {
        put(parts, "steel dark", cuboid({0.045f, 0.045f, reach + 0.04f}), at(0, y, reach / 2));
        put(parts, "steel dark", cuboid({0.12f, 0.18f, 0.02f}), at(0, y, 0.011f));
    }
}

}   // namespace

float sign_height(int variant) { return kHung[variant % 3].height; }

int hung_sign(int number, int variant)
{
    return once(std::format("hung sign {} {}", number, variant), [&](Parts& parts) {
        const SignShape s = kHung[variant % 3];
        constexpr float reach = 0.22f;
        const mat4 middle = at(0, s.height / 2, reach + s.width / 2);
        static constexpr const char* rims[] = {"steel dark", "enamel white", "enamel red", "steel"};
        put(parts, rims[number % 4], rounded_box({0.17f, s.height, s.width}, 0.012f, {1.0f}), middle);
        for (float side : {-90.0f, 90.0f}) put(parts, variant >= 3 ? "sign lit cold" : "sign lit", sign_picture(number % kUprights, s.width - 0.06f, s.height - 0.06f), middle * turn_y(side) * at(0, 0, 0.0865f));
        holders(parts, reach, s.height * 0.18f, s.height * 0.82f);
    });
}

int neon_sign(int number)
{
    return once(std::format("neon sign {}", number), [&](Parts& parts) {
        static constexpr const char* glows[] = {"glow coral", "glow ice", "glow pink", "glow amber", "glow green", "glow violet", "glow gold", "glow teal", "glow white"};
        const char *first = glows[number % 9], *second = glows[(number * 4 + 2) % 9];
        const int kind = number % 4;
        if (kind == 0) {            // three letters, one below the other, in a frame
            constexpr float w = 0.72f, h = 2.05f, reach = 0.25f;
            const mat4 middle = at(0, h / 2, reach + w / 2);
            put(parts, "steel dark", rounded_box({0.12f, h, w}, 0.012f, {1.0f}), middle);
            for (float side : {-90.0f, 90.0f}) {
                const mat4 face = middle * turn_y(side) * at(0, 0, 0.09f);
                for (int i = 0; i < 3; ++i) put(parts, first, alley::neon(alley::glyph(number * 3 + i * 4), 0.48f, 0.014f), face * at(0, 0.64f - 0.64f * static_cast<float>(i), 0));
                put(parts, second, alley::neon({{{-0.31f, -0.97f}, {-0.31f, 0.97f}, {0.31f, 0.97f}, {0.31f, -0.97f}, {-0.31f, -0.97f}}}, 1, 0.009f), face * at(0, 0, -0.012f));
            }
            holders(parts, reach, 0.3f, h - 0.3f);
        } else if (kind == 1) {     // a disc with a picture
            constexpr float r = 0.55f, reach = 0.30f;
            const mat4 middle = at(0, r, reach + r);
            put(parts, "steel dark", turned({{0, -0.05f, true}, {r, -0.05f, true}, {r + 0.015f, 0}, {r, 0.05f, true}, {0, 0.05f}}, 32, 1, 1, 1), middle * turn(90, {0, 0, 1}));
            for (float side : {-90.0f, 90.0f}) {
                const mat4 face = middle * turn_y(side) * at(0, 0, 0.085f);
                std::vector<vec2> circle;
                for (int i = 0; i <= 24; ++i) circle.push_back((r - 0.06f) * vec2(std::cos(static_cast<float>(i) * kPi / 12), std::sin(static_cast<float>(i) * kPi / 12)));
                put(parts, second, alley::neon({circle}, 1, 0.010f), face);
                put(parts, first, alley::neon(number % 8 == 1 ? alley::bowl_picture() : number % 8 == 5 ? alley::fish_picture() : alley::glyph(number), 0.62f, 0.013f), face);
            }
            holders(parts, reach, r - 0.25f, r + 0.25f);
        } else if (kind == 2) {     // an arrow of tubes that points down to a door
            constexpr float reach = 0.25f;
            const mat4 middle = at(0, 0.75f, reach + 0.35f);
            put(parts, "sign back dark", rounded_box({0.10f, 1.4f, 0.70f}, 0.012f, {1.0f}), middle);
            for (float side : {-90.0f, 90.0f}) {
                const mat4 face = middle * turn_y(side) * at(0, 0, 0.08f);
                for (int i = 0; i < 3; ++i) {
                    const float y = -0.52f + 0.20f * static_cast<float>(i);
                    put(parts, i % 2 ? second : first, alley::neon({{{-0.24f, y + 0.20f}, {0, y}, {0.24f, y + 0.20f}}}, 1, 0.014f), face);
                }
                put(parts, first, alley::neon(alley::glyph(number + 3), 0.50f, 0.014f), face * at(0, 0.38f, 0));
            }
            holders(parts, reach, 0.3f, 1.2f);
        } else {                    // two letters without a box, on a grille
            constexpr float reach = 0.18f;
            const mat4 middle = at(0, 0.62f, reach + 0.32f);
            for (int i = 0; i < 7; ++i) put(parts, "steel dark", cuboid({0.012f, 1.24f, 0.012f}), middle * at(0, 0, -0.30f + 0.10f * static_cast<float>(i)));
            for (float y : {-0.6f, -0.2f, 0.2f, 0.6f}) put(parts, "steel dark", cuboid({0.014f, 0.014f, 0.64f}), middle * at(0, y, 0));
            for (float side : {-90.0f, 90.0f}) for (int i = 0; i < 2; ++i) put(parts, i ? second : first, alley::neon(alley::glyph(number * 5 + i), 0.52f, 0.015f), middle * turn_y(side) * at(0, 0.30f - 0.60f * static_cast<float>(i), 0.05f));
            holders(parts, reach, 0.2f, 1.04f);
        }
    });
}

int fascia(int number, bool lit, float width)
{
    return once(std::format("fascia {} {} {:.1f}", number, lit ? "lit" : "painted", width), [&](Parts& parts) {
        constexpr float high = 0.62f;
        const float shown = std::min(width - 0.10f, 4 * (high - 0.06f));
        if (lit) {
            put(parts, "steel dark", rounded_box({width, high, 0.16f}, 0.012f, {1.0f}), at(0, 0, 0.08f));
            put(parts, "sign lit", sign_picture(kUprights + number % kLongSigns, shown, high - 0.06f), at(0, 0, 0.1615f));
            if (width - shown > 0.5f) for (float s : {-1.0f, 1.0f}) put(parts, "enamel white", cuboid({(width - shown) / 2 - 0.10f, high - 0.08f, 0.01f}), at(s * (width / 2 - (width - shown) / 4 - 0.01f), 0, 0.162f));
        } else {
            put(parts, "wood dark", plank({width, high, 0.06f}, 0.010f), at(0, 0, 0.03f));
            put(parts, "boards", board_picture(number, shown, high - 0.06f), at(0, 0, 0.0615f));
            // Lamps on thin arms that light it from above.
            const int count = std::max(static_cast<int>(width / 1.5f), 1);
            for (int i = 0; i < count; ++i) {
                const float x = width * ((static_cast<float>(i) + 0.5f) / static_cast<float>(count) - 0.5f);
                put(parts, "steel dark", pipe({{x, high / 2 + 0.02f, 0.03f}, {x, high / 2 + 0.20f, 0.16f}, {x, high / 2 + 0.20f, 0.32f}, {x, high / 2 + 0.12f, 0.40f}}, 0.009f, 5, 3));
                const mat4 head = at(x, high / 2 + 0.06f, 0.42f) * turn(28, {1, 0, 0});
                put(parts, "enamel green", turned({{0.095f, 0, true}, {0.085f, 0.03f}, {0.035f, 0.075f}, {0.018f, 0.10f, true}, {0, 0.10f}}, 12, 1, 1, 1), head, 40);
                put(parts, "bulb", turned({{0, 0.004f, true}, {0.080f, 0.010f, true}, {0, 0.02f}}, 9, 1, 1, 1), head);
            }
        }
    });
}

int cooler() { return lane_mesh("air conditioner"); }

int meters(int variant)   // 0.9 m wide
{
    return once(std::format("meters {}", variant), [&](Parts& parts) {
        const int count = 2 + variant % 2;
        for (int i = 0; i < count; ++i) {
            const float x = -0.30f + 0.31f * static_cast<float>(i);
            put(parts, "enamel grey", rounded_box({0.25f, 0.36f, 0.13f}, 0.016f, {0.8f}), at(x, 1.65f, 0.085f));
            put(parts, "porcelain", turned({{0, 0, true}, {0.08f, 0, true}, {0.075f, 0.015f, true}, {0, 0.016f}}, 16, 1, 1, 1), at(x, 1.70f, 0.148f) * turn(90, {1, 0, 0}));
            put(parts, "steel", pipe({{x, 1.83f, 0.085f}, {x, 2.75f, 0.05f}, {x + 0.03f, 3.05f, 0.04f}}, 0.013f, 6), mat4(1));
            put(parts, "steel", rod({x, 1.48f, 0.06f}, {x, 0.12f, 0.06f}, 0.013f, 6));
        }
        put(parts, "enamel red", pipe({{0.42f, 0.12f, 0.06f}, {0.42f, 0.85f, 0.06f}, {0.42f, 0.95f, 0.10f}, {0.42f, 0.96f, 0.20f}}, 0.028f, 8, 3));
        put(parts, "enamel red", alley::ring(0.06f, 0.010f, 14, 5), at(0.42f, 0.72f, 0.125f) * turn(90, {1, 0, 0}));
    });
}

int bracket_lamp(int variant) { return variant % 3 == 2 ? lane_mesh("tube lamp", static_cast<size_t>(variant)) : lane_mesh("wall lamp", static_cast<size_t>(variant % 3 ? 8 : 0)); }

int downpipe(float height)
{
    return once(std::format("downpipe {:.1f}", height), [&](Parts& parts) {
        const char* paint = static_cast<int>(height * 10) % 3 ? "enamel grey" : "rust";
        put(parts, paint, pipe({{0, height, 0.09f}, {0, 0.42f, 0.09f}, {0, 0.30f, 0.11f}, {0, 0.20f, 0.22f}}, 0.045f, 9, 3));
        put(parts, paint, turned({{0.05f, 0, true}, {0.10f, 0.14f, true}, {0.085f, 0.14f, true}, {0, 0.06f}}, 10, 1, 1, 1), at(0, height - 0.05f, 0.09f));
        for (float y = 1.1f; y < height; y += 2.1f) {
            put(parts, "steel dark", turned({{0.040f, 0, true}, {0.053f, 0.003f}, {0.053f, 0.035f}, {0.040f, 0.038f, true}}, 10, 1, 1, 0.5f), at(0, y, 0.09f));
            put(parts, "steel dark", cuboid({0.03f, 0.03f, 0.09f}), at(0, y + 0.02f, 0.03f));
        }
    });
}

}   // namespace town
