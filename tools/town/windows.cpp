// Windows and balconies. Each stands in a hole of a wall: its origin is the middle of the hole's lower edge, in the plane of
// the wall's front.
//
// What is behind the glass decides how a street looks at night. Most windows are dark, and of the lit ones most show a
// curtain or paper. In a few there is a room, a box a metre and a half deep with a lamp in it. From the
// street one sees its ceiling, and that moves against the frame as one walks by. That is all it takes.
#include "town.h"

#include <cmath>
#include <format>

namespace town {

vec2 opening_size(Opening kind)
{
    static constexpr vec2 sizes[] = {{1.70f, 1.15f}, {0.90f, 1.30f}, {1.70f, 2.02f}, {1.30f, 1.00f}, {3.20f, 1.25f}, {1.80f, 1.30f}};
    return sizes[static_cast<size_t>(kind)];
}

namespace {

constexpr float kGlass = -0.1385f;

// What one sees through the window of a lit room, `w` x `h` large: a box behind the wall, open towards the street.
void little_room(Parts& parts, float w, float h, int kind)
{
    constexpr float depth = 1.5f, front = -0.29f, over = 0.28f;
    static constexpr const char* walls[] = {"warm wall", "tiles cream", "warm wall", "render cream"};
    const float x = w / 2 + 0.06f, low = -0.35f, high = h + over, back = front - depth;
    const auto side = [&](vec3 corner, vec3 across, vec3 up, const char* material, float uv) {
        put(parts, material, sheet(1, 1, [=](float u, float v) { return corner + across * u + up * v; }, [=](float u, float v) { return vec2(u * glm::length(across), -v * glm::length(up)) / uv; }));
    };
    const char* paint = walls[kind];
    side({-x, low, back}, {2 * x, 0, 0}, {0, high - low, 0}, paint, 2.6f);
    side({-x, low, front}, {0, 0, -depth}, {0, high - low, 0}, paint, 2.6f);
    side({x, low, back}, {0, 0, depth}, {0, high - low, 0}, paint, 2.6f);
    side({-x, high, back}, {2 * x, 0, 0}, {0, 0, depth}, "ceiling", 2.0f);
    side({-x, low, front}, {2 * x, 0, 0}, {0, 0, -depth}, "wood light", 1.1f);
    const float middle = back + depth * 0.52f;
    if (kind == 0) {        // a round lamp close to the ceiling, a cupboard, a picture
        put(parts, "room warm", turned({{0, -0.030f}, {0.15f, -0.022f, true}, {0.15f, 0.0f, true}, {0, 0}}, 12, 1, 1, 1), at(0, high - 0.05f, middle));
        put(parts, "wood dark", cuboid({0.62f, h * 0.95f, 0.36f}, 1.1f), at(-x + 0.34f, low + h * 0.475f + 0.1f, back + 0.19f));
        put(parts, "posters", picture(0.34f, 0.46f, {0.252f, 0.002f}, {0.498f, 0.998f}), at(w * 0.18f, h * 0.62f, back + 0.012f));
        put(parts, "cloth teal", cuboid({0.5f, 0.10f, 0.02f}), at(w * 0.18f, h * 0.22f, back + 0.024f));
    } else if (kind == 1) { // a kitchen: a tube, a hood, pans on a rail
        put(parts, "room cold", cuboid({0.62f, 0.03f, 0.07f}), at(0.05f, high - 0.06f, middle));
        put(parts, "steel", cuboid({0.55f, 0.20f, 0.36f}), at(w * 0.16f, h * 0.88f, back + 0.19f));
        put(parts, "steel", rod({-x + 0.1f, h * 0.70f, back + 0.06f}, {x - 0.1f, h * 0.70f, back + 0.06f}, 0.008f, 5));
        for (int i = 0; i < 4; ++i) {
            const float at_x = -x + 0.22f + 0.23f * static_cast<float>(i), r = 0.065f + 0.018f * static_cast<float>(i % 3);
            put(parts, i % 2 ? "steel dark" : "steel", turned({{0, 0, true}, {r, 0.004f, true}, {r, 0.03f, true}, {0, 0.012f}}, 12, 1, 1, 1), at(at_x, h * 0.70f - 0.12f - r, back + 0.045f) * turn(90, {1, 0, 0}));
            put(parts, "steel dark", rod({at_x, h * 0.70f, back + 0.06f}, {at_x, h * 0.70f - 0.13f, back + 0.06f}, 0.006f, 4));
        }
        put(parts, "plastic pale", cuboid({0.34f, h * 0.8f, 0.34f}), at(-x + 0.2f, h * 0.4f + low, back + 0.18f));
    } else if (kind == 2) { // a paper globe, and washing on a line
        put(parts, "globe warm", ball(0.17f, 10, 6), at(-w * 0.10f, high - 0.36f, middle - 0.1f));
        put(parts, "cable", rod({-w * 0.10f, high, middle - 0.1f}, {-w * 0.10f, high - 0.2f, middle - 0.1f}, 0.004f, 4));
        put(parts, "cable", rod({-x, h * 0.93f, front - 0.42f}, {x, h * 0.93f, front - 0.42f}, 0.004f, 4));
        static constexpr const char* cloths[] = {"cloth white", "cloth blue", "awning cream", "washing red"};
        for (int i = 0; i < 4; ++i) {
            const float wide = 0.24f + 0.05f * static_cast<float>(i % 2);
            put(parts, cloths[i], curtain(wide, 0.36f + 0.09f * static_cast<float>((i * 3) % 4), 2, 0.012f, 850 + static_cast<uint32_t>(i)), at(-x + 0.10f + (2 * x - 0.35f) * static_cast<float>(i) / 4, h * 0.93f, front - 0.42f));
        }
    } else {                // somebody's workroom: two tubes, shelves with boxes
        for (float s : {-1.0f, 1.0f}) put(parts, "room cold", cuboid({0.06f, 0.03f, 0.9f}), at(s * w * 0.26f, high - 0.05f, middle));
        for (int row = 0; row < 3; ++row) {
            const float y = h * (0.18f + 0.30f * static_cast<float>(row));
            put(parts, "wood dark", cuboid({2 * x - 0.06f, 0.03f, 0.30f}, 1.1f), at(0, y, back + 0.16f));
            for (float at_x = -x + 0.12f; at_x < x - 0.25f;) {
                const float wide = alley::rng.in(0.10f, 0.26f), tall = alley::rng.in(0.10f, 0.26f);
                static constexpr const char* kinds[] = {"cardboard", "plastic pale", "plastic blue", "cloth red", "paint green", "cardboard"};
                put(parts, kinds[alley::rng.next() % 6], cuboid({wide, tall, 0.22f}), at(at_x + wide / 2, y + 0.016f + tall / 2, back + 0.16f));
                at_x += wide + alley::rng.in(0.01f, 0.12f);
            }
        }
    }
}

void sashes(Parts& parts, const char* frame, float w, float h, int count)      // that slide past each other
{
    const float each = w / static_cast<float>(count) + 0.03f;
    for (int i = 0; i < count; ++i) {
        const float x = w * ((static_cast<float>(i) + 0.5f) / static_cast<float>(count) - 0.5f), z = -0.100f + (i % 2 ? 0.028f : 0.0f);
        for (float s : {-1.0f, 1.0f}) {
            put(parts, frame, cuboid({0.045f, h - 0.05f, 0.026f}), at(x + s * (each / 2 - 0.022f), h / 2, z));
            put(parts, frame, cuboid({each - 0.09f, s < 0 ? 0.070f : 0.045f, 0.024f}), at(x, h / 2 + s * (h / 2 - 0.055f), z));
        }
    }
}
void surround(Parts& parts, const char* frame, float w, float h, float thick = 0.05f)
{
    for (float s : {-1.0f, 1.0f}) {
        put(parts, frame, cuboid({thick, h, 0.10f}), at(s * (w / 2 - thick / 2 + 0.008f), h / 2, -0.085f));
        put(parts, frame, cuboid({w - 0.01f, thick, 0.102f}), at(0, h / 2 + s * (h / 2 - thick / 2 + 0.008f), -0.0855f));
    }
}

}   // namespace

int window(Opening kind, int fill, int frame)
{
    static constexpr const char* names[] = {"sliding", "narrow", "tall", "caged", "strip", "lattice"};
    static constexpr const char* frames[] = {"steel", "steel dark", "wood dark", "enamel white"};
    const auto k = static_cast<size_t>(kind);
    const vec2 size = opening_size(kind);
    const float w = size.x, h = size.y;
    // The frame is stored once for each kind, and so is what is behind the glass. A window is a list of the two.
    const int bare = once(std::format("{} frame", names[k]), [&](Parts& parts) {
        const char* metal = frames[0];
        surround(parts, metal, w, h);
        if (kind == Opening::Sliding || kind == Opening::Tall) sashes(parts, metal, w - 0.08f, h - 0.06f, 2);
        if (kind == Opening::Strip) sashes(parts, metal, w - 0.08f, h - 0.06f, 4);
        if (kind == Opening::Narrow) put(parts, metal, cuboid({w - 0.08f, 0.04f, 0.05f}), at(0, h * 0.62f, -0.10f));
        if (kind == Opening::Caged) {   // bars that stand out from the wall, with a shelf for pots
            sashes(parts, metal, w - 0.08f, h - 0.06f, 2);
            const float out = 0.26f, top = h + 0.06f;
            for (int i = 0; i <= 10; ++i) put(parts, "steel dark", cuboid({0.012f, h + 0.16f, 0.012f}), at((w + 0.10f) * (static_cast<float>(i) / 10 - 0.5f), h / 2, out));
            for (float y : {-0.03f, h * 0.5f, top}) {
                put(parts, "steel dark", cuboid({w + 0.13f, 0.022f, 0.022f}), at(0, y, out));
                for (float s : {-1.0f, 1.0f}) put(parts, "steel dark", cuboid({0.018f, 0.018f, out}), at(s * (w + 0.10f) / 2, y, out / 2));
            }
            put(parts, "steel dark", cuboid({w + 0.094f, 0.015f, out - 0.01f}), at(0, -0.0455f, out / 2));
            for (int i = 0; i < 3; ++i) put(parts, "clay", turned({{0, 0, true}, {0.055f, 0, true}, {0.075f, 0.12f, true}, {0, 0.11f}}, 10, 1, 1, 0.3f), at(-w * 0.32f + 0.30f * static_cast<float>(i), -0.036f, out * 0.52f));
            for (int i = 0; i < 24; ++i) {
                const float a = static_cast<float>(i) * 2.4f;
                put(parts, "leaf", blade(0.026f, 0.17f), at(-w * 0.32f + 0.30f * static_cast<float>(i % 3), 0.08f, out * 0.52f) * turn_y(glm::degrees(a)) * turn(16 + 9 * static_cast<float>(i % 4), {1, 0, 0}));
            }
        }
        if (kind == Opening::Lattice) { // upright laths before the glass
            for (int i = 1; i < 22; ++i) put(parts, "wood dark", cuboid({0.026f, h - 0.02f, 0.030f}, 1.1f), at(w * (static_cast<float>(i) / 22 - 0.5f), h / 2, -0.028f));
            for (float y : {0.33f, 0.66f}) put(parts, "wood dark", cuboid({w, 0.030f, 0.022f}, 1.1f), at(0, h * y, -0.0545f));
        }
        if (kind != Opening::Tall) put(parts, "kerb", cuboid({w + 0.14f, 0.05f, 0.17f}, 2.0f), at(0, -0.030f, 0.015f));       // a sill
    });
    const int behind = once(std::format("{} pane {}", names[k], fill), [&](Parts& parts) {
        const mat4 glass = at(0, h / 2, kGlass);
        if (fill == 0) put(parts, "glass dark", picture(w - 0.02f, h - 0.02f), glass);
        else if (fill < kFirstRoom) put(parts, fill < kFirstLit ? "window unlit" : "window lit", window_picture(fill - 1, w - 0.02f, h - 0.02f), glass);
        else little_room(parts, w, h, fill - kFirstRoom);
    });
    const int painted = frame % 4 ? repainted(std::format("{} frame {}", names[k], frame % 4), bare, frames[0], frames[frame % 4]) : bare;
    const int whole = combined(std::format("{} window {} {}", names[k], fill, frame % 4), {painted, behind});
    return kind == Opening::Tall ? whole : streaked(whole, {{{0, -0.055f, 0}, w / 2 + 0.07f, 1.7f}});     // the dust of the glass runs off the sill
}

int balcony(int variant)   // 2.3 m wide, 0.95 m deep, its floor at y = 0
{
    return streaked(once(std::format("balcony {}", variant), [&](Parts& parts) {
        constexpr float w = 2.3f, d = 0.95f, high = 1.08f;
        put(parts, "concrete light", rounded_box({w, 0.13f, d}, 0.01f, {2.4f, Grain::None, anywhere()}), at(0, -0.065f, d / 2));
        const int kind = variant % 3;
        if (kind == 0) {            // a wall of ribbed sheet
            put(parts, "concrete light", cuboid({w, high - 0.10f, 0.09f}, 2.4f), at(0, (high - 0.10f) / 2, d - 0.05f));
            for (float s : {-1.0f, 1.0f}) put(parts, "concrete light", cuboid({0.09f, high - 0.10f, d - 0.10f}, 2.4f), at(s * (w / 2 - 0.045f), (high - 0.10f) / 2, (d - 0.10f) / 2));
            put(parts, "steel", cuboid({w + 0.02f, 0.035f, 0.05f}), at(0, high - 0.03f, d - 0.05f));
            for (float x : {-0.9f, 0.0f, 0.9f}) put(parts, "steel", cuboid({0.03f, 0.08f, 0.03f}), at(x, high - 0.08f, d - 0.05f));
        } else {                    // bars, or milky panels between posts
            const char* paint = kind == 1 ? "steel dark" : "enamel white";
            for (float y : {0.09f, high}) {
                put(parts, paint, cuboid({w, 0.04f, 0.045f}), at(0, y, d - 0.03f));
                for (float s : {-1.0f, 1.0f}) put(parts, paint, cuboid({0.045f, 0.04f, d - 0.05f}), at(s * (w / 2 - 0.022f), y, (d - 0.05f) / 2));
            }
            if (kind == 1) {
                for (int i = 0; i <= 20; ++i) put(parts, paint, cuboid({0.014f, high - 0.10f, 0.014f}), at((w - 0.04f) * (static_cast<float>(i) / 20 - 0.5f), high / 2 + 0.04f, d - 0.03f));
                for (float s : {-1.0f, 1.0f}) for (int i = 1; i < 8; ++i) put(parts, paint, cuboid({0.014f, high - 0.10f, 0.014f}), at(s * (w / 2 - 0.022f), high / 2 + 0.04f, d * static_cast<float>(i) / 8 - 0.03f));
            } else {
                for (int i = 0; i < 4; ++i) put(parts, i == 2 ? "plastic teal" : "plastic pale", cuboid({w / 4 - 0.04f, high - 0.16f, 0.012f}), at(w * ((static_cast<float>(i) + 0.5f) / 4 - 0.5f), high / 2 + 0.04f, d - 0.03f));
            }
        }
        // What people keep there.
        put(parts, "steel", rod({-w / 2 + 0.05f, 2.05f, d - 0.25f}, {w / 2 - 0.05f, 2.05f, d - 0.25f}, 0.013f, 6));
        for (float s : {-1.0f, 1.0f}) put(parts, "steel", rod({s * (w / 2 - 0.10f), 2.05f, d - 0.25f}, {s * (w / 2 - 0.10f), 2.22f, 0.0f}, 0.010f, 5));
        if (variant % 2 == 0) {
            static constexpr const char* cloths[] = {"cloth white", "cloth blue", "washing red", "awning cream", "washing teal"};
            float x = -w / 2 + 0.16f;
            for (int i = 0; i < 5; ++i) {
                const float wide = 0.26f + 0.07f * static_cast<float>((i * 2 + variant) % 3);
                put(parts, cloths[(i + variant) % 5], curtain(wide, 0.55f + 0.11f * static_cast<float>((i * 3 + variant) % 4), 2, 0.014f, 870 + static_cast<uint32_t>(i + 7 * variant)), at(x, 2.045f, d - 0.25f));
                x += wide + 0.09f;
            }
        } else {
            for (int i = 0; i < 3; ++i) {
                const float x = -0.72f + 0.36f * static_cast<float>(i);
                put(parts, i == 1 ? "plastic green" : "clay", turned({{0, 0, true}, {0.09f, 0, true}, {0.125f, 0.22f, true}, {0, 0.20f}}, 12, 1, 1, 0.3f), at(x, 0.0f, d - 0.22f));
                for (int k = 0; k < 14; ++k) put(parts, "leaf", blade(0.045f, 0.50f - 0.02f * static_cast<float>(k)), at(x, 0.20f, d - 0.22f) * turn_y(137.5f * static_cast<float>(k)) * turn(10 + 3.5f * static_cast<float>(k), {1, 0, 0}));
            }
            put(parts, "plastic blue", cuboid({0.42f, 0.30f, 0.32f}), at(0.78f, 0.15f, 0.24f));
        }
    }), {{{0, -0.13f, 0}, 1.15f, 1.5f}});
}

}   // namespace town
