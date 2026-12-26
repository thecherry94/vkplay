// The ground, the wires over it, and what stands in the streets.
#include "town.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace town {

namespace {

constexpr float kThreshold = 0.008f;        // metres above the road

// ---- Ground ------------------------------------------------------------------------------

// A piece of road, `length` along z, its middle at the origin. The whole picture lies on it, stretched a little: only its ends fit to each other.
int road(bool second, float length)
{
    return once(std::format("road {} {:.2f}", second ? 'b' : 'a', length), [&](Parts& parts) {
        put(parts, second ? "road b" : "road a", sheet(2, 4, [=](float u, float v) { return vec3((u - 0.5f) * kRoadWide, 0, (0.5f - v) * length); }, [=](float u, float v) { return vec2(u, 1 - v); }));
    });
}
// Stones across the mouth of a street, where another ground begins: water does not go on there. A little higher than both, their middle at the origin.
int threshold(float wide)
{
    return once(std::format("threshold {:.1f}", wide), [&](Parts& parts) {
        const int stones = static_cast<int>(std::round(wide / 0.62f));
        const float each = wide / static_cast<float>(stones);
        for (int i = 0; i < stones; ++i) {
            const float k = static_cast<float>(i);
            put(parts, "kerb", rounded_box({each - 0.008f, 0.16f, 0.18f}, 0.012f, {2.0f, Grain::None, glm::fract(vec2(0.37f, 0.71f) * k)}), at(-wide / 2 + each * (k + 0.5f), kThreshold - 0.08f + 0.001f * static_cast<float>(i * 3 % 5 - 2), 0));
        }
    });
}
// Two pictures, each either way round: the same puddle comes again after 45 m. Stones lie at its beginning and its end, if they are asked for.
void roads(vec2 from, vec2 to, bool stones_from, bool stones_to)
{
    const float length = glm::distance(from, to), angle = glm::degrees(std::atan2(from.x - to.x, from.y - to.y));
    const int first = static_cast<int>(dice.next() % 4), count = std::max(static_cast<int>(std::round(length / kRoadLong)), 1);
    for (int i = 0; i < count; ++i) {
        const int number = first + i;
        const vec2 middle = glm::mix(from, to, (static_cast<float>(i) + 0.5f) / static_cast<float>(count));
        file().node("road", road(number % 2, length / static_cast<float>(count)), at(middle.x, 0, middle.y) * turn_y(angle + (number % 4 < 2 ? 0.0f : 180.0f)));
    }
    for (const auto& [wanted, where] : {std::pair{stones_from, from}, {stones_to, to}}) if (wanted) file().node("threshold", threshold(kRoadWide), at(where.x, 0, where.y) * turn_y(angle));
}

// Kerb stones along x and the slabs behind them, towards -z. The kerb's edge is at z = 0.
int pavement(float length, float deep, int variant)
{
    return once(std::format("pavement {:.2f} {:.2f} {}", length, deep, variant), [&](Parts& parts) {
        Rng& chance = alley::rng;
        const int stones = std::max(static_cast<int>(std::round(length / 0.93f)), 1);
        const float each = length / static_cast<float>(stones);
        for (int i = 0; i < stones; ++i) {
            const float high = kPave - 0.004f + chance.in(-0.003f, 0.003f);
            put(parts, "kerb", rounded_box({each - 0.008f, 0.26f, 0.16f}, 0.016f, {2.0f, Grain::None, anywhere()}), at(-length / 2 + each * (static_cast<float>(i) + 0.5f), high - 0.13f, -0.08f + chance.in(-0.003f, 0.003f)));
        }
        const int across = std::max(static_cast<int>(std::round((deep - 0.165f) / 0.42f)), 1), along = static_cast<int>(std::round(length / 0.62f));
        const float w = length / static_cast<float>(along), d = (deep - 0.165f) / static_cast<float>(across);
        const auto slab = [&](float x, float z, float wide) {
            put(parts, "slabs", tile(wide - 0.006f, d - 0.006f, 0.05f, 0.005f, {2.4f, Grain::None, anywhere()}), at(x, kPave + chance.in(-0.0025f, 0.0025f), z) * turn(chance.in(-0.25f, 0.25f), {1, 0, 0}));
        };
        for (int j = 0; j < across; ++j) {
            const float z = -0.165f - d * (static_cast<float>(j) + 0.5f);
            const bool shifted = j % 2 == 0;            // half a slab, so that the joints do not run through
            for (int i = 0; i < along - (shifted ? 1 : 0); ++i) slab(-length / 2 + w * (static_cast<float>(i) + (shifted ? 1.0f : 0.5f)), z, w);
            if (shifted) for (float s : {-1.0f, 1.0f}) slab(s * (length / 2 - w / 4), z, w / 2);
        }
        put(parts, "yard", moved(sheet(1, 1, [=](float u, float v) { return vec3((u - 0.5f) * length, 0, -v * deep); }, [=](float u, float v) { return vec2(u * length, v * deep) / 2.4f; }), at(0, kPave - 0.022f, 0)));     // seen between the slabs
    });
}
// Along a kerb; whoever goes that way has the road on the right, as with row() in houses.cpp.
void pavements(vec2 from, vec2 to, float deep)
{
    const float length = glm::distance(from, to), angle = glm::degrees(std::atan2(-(to.y - from.y), to.x - from.x));
    const int count = std::max(static_cast<int>(std::round(length / 5.6f)), 1);
    const float each = length / static_cast<float>(count), known = std::round(each / 0.4f) * 0.4f;      // few lengths, each stretched a little
    for (int i = 0; i < count; ++i) {
        const vec2 middle = glm::mix(from, to, (static_cast<float>(i) + 0.5f) / static_cast<float>(count));
        file().node("pavement", pavement(known, deep, i % 2), at(middle.x, 0, middle.y) * turn_y(angle) * glm::scale(mat4(1), vec3(each / known, 1, 1)));
    }
}

// Where the southern street leads out into the open, the last stones on both sides of it go down into the ground.
void sunken_kerbs(float from)
{
    constexpr float kLong = 1.2f;
    const mat4 down = at(0, 0, from) * turn(glm::degrees(std::asin((kPave + 0.03f) / kLong)), {1, 0, 0}) * at(0, 0, -from);
    file().node("pavement", pavement(kLong, 0.6f, 0), down * at(36.6f, 0, from + kLong / 2) * turn_y(90));
    file().node("pavement", pavement(kLong, 0.6f, 1), down * at(40.4f, 0, from + kLong / 2) * turn_y(-90));
}

void flat(const char* material, vec2 low, vec2 high, float y, float uv)
{
    const vec2 size = high - low;
    const int nx = std::max(static_cast<int>(size.x / 40), 1), nz = std::max(static_cast<int>(size.y / 40), 1);
    file().object("ground", {{material, finish(sheet(nx, nz, [=](float u, float v) { return vec3(low.x + u * size.x, y, high.y - v * size.y); }, [=](float u, float v) { return vec2(u * size.x, -v * size.y) / uv; }))}});
}

void iron_in_the_ground()
{
    for (const vec2& p : {vec2(38.6f, -52), {37.2f, -74}, {39.3f, -101}, {37.6f, -121}, {38.9f, -147}, {37.0f, -171}, {-20, -18.9f}, {-33, -18.2f}, {17.5f, -19}, {-47.4f, -40}, {-46.5f, -66}, {-46.8f, 3}, {10, -95.4f}, {-22, -94.5f}, {38.2f, 11}, {71, -21.4f}}) {
        file().node("cover", lane_mesh("cover"), at(p.x, 0, p.y) * turn_y(dice.in(0, 180)));
    }
    for (float z = -48; z > -196; z -= 17) for (float x : {35.45f, 40.55f}) file().node("drain", lane_mesh("drain"), at(x, 0, z + (x > 38 ? 7.0f : 0.0f)));
}

// ---- Poles and wires ---------------------------------------------------------------------

int pole(int variant)   // of concrete; its arms along x, its cables run along z, its lamp hangs over +x
{
    return once(std::format("pole {}", variant), [&](Parts& parts) {
        put(parts, "concrete pole", turned({{0.150f, -0.1f, true}, {0.135f, 3.0f}, {0.115f, 6.5f}, {0.095f, 9.6f, true}, {0, 9.6f}}, 16, 3, 1, 2.4f));
        for (float y : {8.2f, 9.0f}) {
            put(parts, "rust", cuboid({1.9f, 0.08f, 0.08f}), at(0.25f, y, 0.12f));
            for (float x : {-0.65f, -0.25f, 0.75f, 1.12f}) put(parts, "porcelain", turned({{0, 0, true}, {0.03f, 0, true}, {0.05f, 0.03f}, {0.03f, 0.05f}, {0.045f, 0.08f}, {0.025f, 0.11f}, {0, 0.12f}}, 9, 1, 1, 0.2f), at(x, y + 0.036f, 0.12f));
        }
        for (int i = 0; variant % 2 == 0 && i < 1 + variant / 2; ++i) {     // a transformer, or two
            const mat4 drum = at(i ? -0.42f : 0.42f, 6.35f, 0);
            put(parts, "enamel grey", turned({{0, 0, true}, {0.24f, 0, true}, {0.25f, 0.02f}, {0.25f, 0.74f}, {0.235f, 0.78f, true}, {0, 0.80f}}, 20, 1, 1, 1.0f), drum);
            for (int k = 0; k < 14; ++k) put(parts, "enamel grey", cuboid({0.012f, 0.56f, 0.07f}), drum * turn_y(360.0f / 14 * static_cast<float>(k)) * at(0, 0.38f, 0.275f));
            put(parts, "rust", cuboid({0.34f, 0.05f, 0.06f}), drum * at(i ? 0.25f : -0.25f, 0.12f, 0));
        }
        put(parts, "enamel grey", cuboid({0.28f, 0.42f, 0.18f}), at(0, 2.3f, 0.20f));
        put(parts, "enamel cream", cuboid({0.22f, 0.30f, 0.15f}), at(0.02f, 5.35f, 0.18f));
        for (int i = 0; i < 8; ++i) {
            const float s = i % 2 ? 1.0f : -1.0f, y = 3.2f + 0.40f * static_cast<float>(i);
            put(parts, "steel", rod({s * 0.08f, y, 0}, {s * 0.27f, y, 0}, 0.010f, 5));
        }
        put(parts, "plastic yellow", turned({{0.150f, 0, true}, {0.152f, 0.002f}, {0.148f, 1.3f}, {0.144f, 1.302f, true}}, 16, 1, 1, 0.5f), at(0, 0.25f, 0));
        for (int i = 0; i < 4; ++i) put(parts, "cable", alley::ring(0.17f + 0.02f * static_cast<float>(i), 0.007f, 16, 4), at(0.05f, 5.75f + 0.06f * static_cast<float>(i), 0.14f) * turn(78 + 5 * static_cast<float>(i), {1, 0, 0}));
        put(parts, "enamel grey", pipe({{0, 5.0f, 0}, {0.35f, 5.35f, 0}, {1.0f, 5.45f, 0}, {1.35f, 5.42f, 0}}, 0.024f, 6, 3));
        put(parts, "enamel grey", rounded_box({0.62f, 0.09f, 0.24f}, 0.03f, {1.0f}), at(1.45f, 5.42f, 0));
        put(parts, "street lamp cold", cuboid({0.46f, 0.02f, 0.17f}), at(1.47f, 5.367f, 0));
    });
}
int span(float length, int variant)     // the cables from one pole to the next, along -z
{
    return once(std::format("span {:.1f} {}", length, variant), [&](Parts& parts) {
        int i = 0;
        for (float y : {8.32f, 9.12f}) for (float x : {-0.65f, -0.25f, 0.75f, 1.12f}) wire(parts, {x, y, 0.12f}, {x, y, 0.12f - length}, 0.35f + 0.09f * static_cast<float>((i++ * 5 + variant) % 4), 0.009f);
        for (int k = 0; k < 4; ++k) wire(parts, {0.13f, 5.8f + 0.13f * static_cast<float>(k), 0}, {0.13f, 5.8f + 0.13f * static_cast<float>(k), -length}, 0.45f + 0.10f * static_cast<float>((k * 3 + variant) % 4), 0.013f);
    });
}
int drop(int variant)                   // from a pole across the street to a house
{
    return once(std::format("drop {}", variant), [&](Parts& parts) {
        const float v = static_cast<float>(variant);
        for (int k = 0; k < 2 + variant % 2; ++k) wire(parts, {0, 6.2f + 0.2f * static_cast<float>(k), 0}, {7.3f + 0.3f * v, 5.4f + 0.4f * static_cast<float>((k + variant) % 3), 1.1f * static_cast<float>(k) - 1.2f + 0.7f * v}, 0.25f + 0.1f * static_cast<float>(k), 0.008f);
    });
}
// Along one side of a street; `lamps`: how far the poles are turned, so that their lamps hang over it.
void poles(vec2 from, vec2 to, float step, float lamps)
{
    const float length = glm::distance(from, to);
    const vec2 along = (to - from) / length;
    const float angle = glm::degrees(std::atan2(-along.x, -along.y));                   // the cables run along -z of the pole
    const bool turned_round = std::abs(std::remainder(lamps - angle, 360.0f)) > 90;     // or, for the lamp's sake, along +z
    int number = static_cast<int>(dice.next() % 3);
    for (float way = 0; way <= length + 0.01f; way += step, ++number) {
        const vec2 p = from + along * way;
        const mat4 place = at(p.x, 0, p.y) * turn_y(angle + (turned_round ? 180.0f : 0.0f));
        file().node("pole", pole(number % 3), place);
        posts.push_back({p, angle}), standing.push_back({p, 0.3f});
        if (way + step <= length + 0.01f) file().node("wires", span(step, number % 2), turned_round ? place * at(0, 0, step) : place);
        for (int k = 0; k < 2; ++k) file().node("wires", drop((number + k * 2) % 4), place * turn_y(k ? 24.0f : -20.0f));
    }
}

// A street lamp of this town: whoever mends umbrellas has made its hood.
int street_lamp()
{
    return once("street lamp", [](Parts& parts) {
        put(parts, "stair paint", turned({{0.13f, 0, true}, {0.13f, 0.10f, true}, {0.075f, 0.16f}, {0.060f, 0.55f}, {0.072f, 0.60f}, {0.045f, 0.66f, true}, {0.038f, 3.2f, true}, {0, 3.2f}}, 14, 2, 1, 1.0f));
        put(parts, "stair paint", pipe({{0, 3.15f, 0}, {0, 3.62f, 0}, {0.12f, 3.95f, 0}, {0.42f, 4.08f, 0}, {0.68f, 3.95f, 0}, {0.72f, 3.78f, 0}}, 0.026f, 8, 4));
        put(parts, "stair paint", pipe({{0, 3.30f, 0}, {0.22f, 3.40f, 0}, {0.34f, 3.62f, 0}, {0.30f, 3.85f, 0}}, 0.012f, 6, 3));
        // Eight ribs, cloth between them, the bulb below.
        const MeshData hood = sheet(32, 6, [](float u, float v) {
            const float a = u * 2 * kPi, t = 1 - v, r = 0.44f * std::sin(t * 1.05f) / std::sin(1.05f) * (1 - 0.11f * t * t * std::abs(std::sin(a * 4)));
            return vec3(r * std::sin(a), -0.21f * (1 - std::cos(t * 1.05f)) / (1 - std::cos(1.05f)), r * std::cos(a));
        }, [](float u, float v) { return vec2(u * 8, v); });
        put(parts, "canopy red", hood, at(0.72f, 3.76f, 0), 20);
        for (int i = 0; i < 8; ++i) {
            const float a = static_cast<float>(i) * kPi / 4;
            put(parts, "steel dark", rod({0.72f, 3.755f, 0}, {0.72f + 0.43f * std::sin(a), 3.545f, 0.43f * std::cos(a)}, 0.006f, 4));
        }
        put(parts, "street lamp", turned({{0, 3.52f}, {0.075f, 3.545f}, {0.10f, 3.60f}, {0.075f, 3.66f, true}, {0, 3.66f}}, 8, 1, 1, 1), at(0.72f, 0, 0));
        put(parts, "brass", turned({{0.05f, 3.655f, true}, {0.04f, 3.76f, true}, {0, 3.76f}}, 9, 1, 1, 1), at(0.72f, 0, 0));
    });
}

}   // namespace

void wire(Parts& parts, vec3 a, vec3 b, float sag, float radius, int pieces)
{
    std::vector<vec3> path;
    for (int i = 0; i <= pieces; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(pieces);
        path.push_back(glm::mix(a, b, t) - vec3(0, sag * 4 * t * (1 - t), 0));
    }
    put(parts, "cable", tube(path, [=](float) { return radius; }, 4, false));
}

void grounds()
{
    // No two pieces lie on each other: a road ends where the one it meets begins.
    const float w0 = kSquareX0, w1 = kSquareX1, n = kSquareZ0, s = kSquareZ1;
    roads({38, n}, {38, kLongEnd}, true, false);                                                                // D
    pavements({35.2f, n}, {35.2f, kBackZ1}, 1.8f), pavements({35.2f, kBackZ0}, {35.2f, kLongEnd}, 1.8f), pavements({40.8f, kLongEnd}, {40.8f, n}, 1.8f);
    roads({-47, 20}, {-47, kBackZ0}, false, false);                                                             // G
    pavements({-49.15f, 20}, {-49.15f, -97.15f}, 0.85f), pavements({-44.85f, kBackZ1}, {-44.85f, -21.5f}, 0.85f), pavements({-44.85f, -16}, {-44.85f, 20}, 0.85f);
    roads({-11, -18.75f}, {-44.2f, -18.75f}, true, true), roads({11, -18.75f}, {w0, -18.75f}, true, true);      // B, on both sides of the lane's own piece
    pavements({-44.85f, -20.65f}, {-11, -20.65f}, 0.85f), pavements({11, -20.65f}, {w0, -20.65f}, 0.85f);
    pavements({w0, -16.85f}, {11, -16.85f}, 0.85f), pavements({-11, -16.85f}, {-44.85f, -16.85f}, 0.85f);
    roads({35.2f, -95}, {-44.2f, -95}, true, true);                                                             // F
    pavements({35.2f, -92.85f}, {-44.85f, -92.85f}, 0.85f), pavements({-50, -97.15f}, {35.2f, -97.15f}, 0.85f);
    roads({w1, -21}, {95, -21}, true, false);                                                                   // E
    pavements({w1, -23.15f}, {95, -23.15f}, 0.85f), pavements({95, -18.85f}, {w1, -18.85f}, 0.85f);
    const float out = in_a_world ? 36.0f : 30.0f, kerbs_end = in_a_world ? 34.4f : 30.0f;
    roads({38.5f, s}, {38.5f, out}, true, false);                                                               // S
    pavements({36.6f, kerbs_end}, {36.6f, s}, 0.6f), pavements({40.4f, s}, {40.4f, kerbs_end}, 0.6f);
    if (in_a_world) sunken_kerbs(kerbs_end);
    // The square, with a pavement along its houses.
    flat("setts", {w0, n}, {w1, s}, 0.0f, kSettsWide);
    constexpr float d = 1.3f;
    pavements({w0, n + d}, {35.2f, n + d}, d), pavements({40.8f, n + d}, {w1, n + d}, d), pavements({w1, s - d}, {41, s - d}, d), pavements({36, s - d}, {w0, s - d}, d);
    pavements({w1 - d, n + d}, {w1 - d, -24}, d), pavements({w1 - d, -18}, {w1 - d, s - d}, d), pavements({w0 + d, -21.5f}, {w0 + d, n + d}, d), pavements({w0 + d, s - d}, {w0 + d, -16}, d);
    // Yards and passages, and the land outside.
    flat("yard", {-64, -214}, {108, 36}, -0.03f, 2.4f);
    if (in_a_world) flat("far ground", {-138, -290}, {182, 36}, -0.12f, 10);
    else flat("far ground", {-330, -480}, {370, 300}, -0.12f, 10);
    iron_in_the_ground();
}

int garland(float length, int variant)      // its ends at y = 0
{
    return once(std::format("garland {:.1f} {}", length, variant), [&](Parts& parts) {
        const float sag = length * 0.055f;
        const auto hang = [=](float t) { return vec3((t - 0.5f) * length, -sag * 4 * t * (1 - t), 0); };
        std::vector<vec3> path;
        for (int i = 0; i <= 16; ++i) path.push_back(hang(static_cast<float>(i) / 16));
        put(parts, "cable", tube(path, [](float) { return 0.005f; }, 4, false));
        const int count = static_cast<int>(length / 0.85f);
        for (int i = 0; i < count; ++i) {
            const vec3 p = hang((static_cast<float>(i) + 0.5f) / static_cast<float>(count));
            put(parts, "lacquer", rod(p, p + vec3(0, -0.045f, 0), 0.013f, 5));
            put(parts, i % 2 && variant ? (variant == 1 ? "globe rose" : "globe teal") : "festoon", turned({{0, -0.13f}, {0.034f, -0.112f}, {0.044f, -0.085f}, {0.032f, -0.058f}, {0.013f, -0.044f, true}}, 7, 1, 1, 0.2f), at(p.x, p.y, p.z));
        }
    });
}

void passage(const mat4& place, float width, float depth)
{
    // A lamp far in, coolers on the walls, bins: enough to look into and go on.
    file().node("lamp", bracket_lamp(1), place * at(-width / 2, 2.9f, -depth * 0.62f) * turn_y(90));
    file().node("cooler", cooler(), place * at(width / 2 + 0.02f, 2.7f, -2.0f) * turn_y(-90));
    file().node("cooler", cooler(), place * at(-width / 2 - 0.02f, 3.6f, -4.2f) * turn_y(90));
    file().node("bin", lane_mesh("bin", dice.next() % 3), place * at(-0.1f, 0, -1.3f) * turn_y(dice.in(-12, 12)));
    file().node("cardboard box", lane_mesh("cardboard box", 1), place * at(0.1f, 0, -2.6f) * turn_y(dice.in(-30, 30)));
    file().node("sacks", sacks(static_cast<int>(dice.next() % 3)), place * at(0, 0, -4.4f));
}

void furniture()
{
    // D: the town's own lamps on both sides, poles between them on the west.
    const auto free = [](float z) { return !(z < kBackZ1 + 1 && z > kBackZ0 - 1) && !(z < kTrainZ1 + 1 && z > kTrainZ0 - 1); };
    for (int i = 0; i < 10; ++i) {
        const float z = -42 - 16.4f * static_cast<float>(i);
        for (const vec2& p : {vec2(35.0f, z), vec2(41.0f, z - 8.2f)}) standing.push_back({p, 0.3f});
        if (free(z)) file().node("street lamp", street_lamp(), at(35.0f, kPave, z));
        if (free(z - 8.2f) || z - 8.2f > kBackZ0 - 1) file().node("street lamp", street_lamp(), at(41.0f, kPave, z - 8.2f) * turn_y(180));
    }
    poles({34.95f, -49.5f}, {34.95f, -89.5f}, 20, 0), poles({34.95f, -103}, {34.95f, -126}, 23, 0), poles({34.95f, -147.5f}, {34.95f, -195.5f}, 24, 0);
    poles({-44.6f, -26}, {-44.6f, -89}, 21, 180), poles({-49.4f, 14}, {-49.4f, -8}, 22, 0);
    poles({-13.5f, -16.6f}, {-41.5f, -16.6f}, 14, 90);
    poles({26, -92.6f}, {-40, -92.6f}, 22, 90);
    poles({56, -18.6f}, {92, -18.6f}, 18, 90), poles({36.4f, 24}, {36.4f, 0}, 24, 0);
    for (float z = -46; z > -88; z -= 8.4f) file().node("string of bulbs", garland(9.0f, static_cast<int>(-z) % 3), at(38, 5.3f + dice.in(-0.15f, 0.25f), z) * turn_y(dice.in(-9, 9)));
    for (int i = 0; i < 6; ++i) file().node("bicycle", lane_mesh("bicycle"), at(43.6f + 0.62f * static_cast<float>(i), 0, -33.1f) * turn_y(84 + dice.in(-5, 5)) * turn(-6, {1, 0, 0}));
}

// ---- What stands before the houses ---------------------------------------------------------------

int vending(int variant)
{
    return once(std::format("vending machine {}", variant), [&](Parts& parts) {
        static constexpr const char* cases[] = {"enamel white", "enamel blue", "enamel red", "enamel green"};
        const char* paint = cases[variant % 4];
        constexpr float w = 1.02f, h = 1.83f, d = 0.70f;
        put(parts, paint, rounded_box({w, h, d - 0.16f}, 0.015f, {1.2f, Grain::None, anywhere()}), at(0, h / 2, (d - 0.16f) / 2));
        for (float s : {-1.0f, 1.0f}) put(parts, paint, cuboid({0.07f, h - 0.006f, 0.18f}, 1.2f), at(s * (w / 2 - 0.036f), h / 2, d - 0.09f));
        put(parts, paint, cuboid({w - 0.13f, 0.86f, 0.17f}, 1.2f), at(0, 0.43f, d - 0.09f));
        put(parts, paint, cuboid({w - 0.13f, 0.12f, 0.17f}, 1.2f), at(0, h - 0.06f, d - 0.09f));
        put(parts, "vending panel", picture(w - 0.14f, 0.86f), at(0, 1.285f, d - 0.150f));
        for (int row = 0; row < 3; ++row) {
            const float y = 0.875f + 0.28f * static_cast<float>(row);
            put(parts, "plastic pale", cuboid({w - 0.146f, 0.016f, 0.10f}), at(0, y, d - 0.095f));
            for (int i = 0; i < 9; ++i) {
                const bool slim = (i + row + variant) % 3 == 0;
                const float r = slim ? 0.024f : 0.031f, high = slim ? 0.17f : 0.13f, x = -0.38f + 0.095f * static_cast<float>(i);
                alley::rng.next();
                put(parts, "cans", alley::can((i / 2 + row * 3 + variant * 5) % 8, r, high, 10), at(x, y + 0.008f, d - 0.112f) * turn_y(static_cast<float>((i * 7 + row * 5 + variant) % 9 - 4) * 3));      // two of a kind beside each other
                put(parts, i % 4 == 1 ? "button red" : "button green", picture(0.045f, 0.012f), at(x, y - 0.001f, d - 0.0435f));
            }
        }
        // Lamps behind the edge of each shelf, which shine back and down onto the cans; from the street one does not see them.
        for (float y : {1.698f, 1.416f, 1.136f}) put(parts, "vending tube", picture(w - 0.20f, 0.026f), at(0, y, d - 0.032f) * turn_y(180) * turn(40, {1, 0, 0}));
        put(parts, "pane", picture(w - 0.14f, 0.86f), at(0, 1.285f, d - 0.022f));
        put(parts, "sign lit", sign_picture(kUprights + (variant * 3 + 1) % 8, 0.60f, 0.15f), at(-0.13f, 0.70f, d + 0.001f));
        put(parts, "steel", cuboid({0.15f, 0.28f, 0.016f}), at(0.32f, 0.62f, d));
        put(parts, "soot", cuboid({0.05f, 0.008f, 0.006f}), at(0.32f, 0.70f, d + 0.009f));
        put(parts, "steel dark", cuboid({0.68f, 0.18f, 0.02f}), at(-0.05f, 0.26f, d) * turn(-6, {1, 0, 0}));
        // A dark foot, the gap around the door, hinges, a strip of prices under each row, and what somebody has stuck on it.
        put(parts, "soot", cuboid({w - 0.02f, 0.052f, 0.012f}), at(0, 0.030f, d - 0.001f));
        for (float s : {-1.0f, 1.0f}) put(parts, "soot", cuboid({0.005f, h - 0.13f, 0.004f}), at(s * (w / 2 - 0.018f), h / 2 + 0.03f, d + 0.0005f));
        put(parts, "soot", cuboid({w - 0.036f, 0.005f, 0.004f}), at(0, h - 0.034f, d + 0.0005f));
        for (float y : {0.16f, 0.95f, 1.70f}) put(parts, "steel", cuboid({0.022f, 0.075f, 0.022f}), at(-w / 2 + 0.006f, y, d - 0.008f));
        for (int row = 0; row < 3; ++row) {
            for (int i = 0; i < 9; ++i) {
                const float x = -0.38f + 0.095f * static_cast<float>(i), y = 0.855f + 0.28f * static_cast<float>(row);
                put(parts, "porcelain", picture(0.052f, 0.022f), at(x, y, d - 0.0440f));
                put(parts, (i * 3 + row) % 4 ? "soot" : "plastic red", picture(0.030f, 0.007f), at(x + 0.004f, y + 0.002f, d - 0.0434f));
            }
        }
        put(parts, "posters", picture(0.25f, 0.36f, {0.25f * static_cast<float>(variant % 4) + 0.002f, 0.002f}, {0.25f * static_cast<float>(variant % 4) + 0.248f, 0.998f}), at(w / 2 + 0.001f, 0.98f, 0.26f) * turn_y(90) * turn(1.6f, {0, 0, 1}));
    });
}

int signboard(int variant, bool lit)
{
    return once(std::format("signboard {} {}", variant, lit), [&](Parts& parts) {
        if (lit && variant % 2 == 0) {      // a lit box on a foot
            put(parts, "steel dark", rounded_box({0.46f, 0.04f, 0.34f}, 0.01f, {1.0f}), at(0, 0.02f, 0));
            put(parts, variant % 4 ? "enamel white" : "enamel red", rounded_box({0.40f, 1.16f, 0.20f}, 0.012f, {1.0f}), at(0, 0.64f, 0));
            for (float a : {0.0f, 180.0f}) put(parts, "sign lit", sign_picture((variant * 3 + 2) % kUprights, 0.275f, 1.10f), turn_y(a) * at(0, 0.64f, 0.1015f));
            return;
        }
        for (float s : {-1.0f, 1.0f}) {     // two boards that lean against each other
            const mat4 side = turn_y(s > 0 ? 0.0f : 180.0f) * at(0, 0.47f, 0.13f) * turn(-12, {1, 0, 0});
            put(parts, "wood dark", cuboid({0.50f, 0.92f, 0.02f}, 1.1f), side);
            put(parts, "menu", picture(0.44f, 0.82f), side * at(0, 0.0f, 0.0115f));
            for (float x : {-1.0f, 1.0f}) put(parts, "wood light", cuboid({0.03f, 0.96f, 0.03f}, 1.1f), side * at(x * 0.24f, 0, 0.004f));
        }
    });
}

int sacks(int variant)      // tied up and put out for the night
{
    return once(std::format("sacks {}", variant), [&](Parts& parts) {
        struct Sack {
            float x, y, z, angle, lean;
        };
        static constexpr Sack places[] = {{0, 0, 0, 0, 0}, {0.52f, 0, 0.06f, 130, 4}, {-0.46f, 0, 0.10f, 250, -5}, {0.10f, 0.30f, 0.02f, 40, 26}};
        for (int i = 0; i < 2 + variant; ++i) {
            const Sack& s = places[i];
            put(parts, (i + variant) % 3 == 1 ? "sack pale" : "sack dark", crumpled(std::format("sack {}", (i + variant) % 3)), at(s.x, s.y, s.z) * turn_y(s.angle) * turn(s.lean, {1, 0, 0}), 75);
        }
    });
}

int tarpaulin(int variant)
{
    return once(std::format("tarpaulin {}", variant), [&](Parts& parts) {
        static constexpr const char* cloths[] = {"tarpaulin blue", "tarpaulin green", "tarpaulin grey"};
        put(parts, cloths[variant % 3], crumpled(variant % 2 ? "tarpaulin high" : "tarpaulin low"), mat4(1), 75);
        // What lies below shows at the corners.
        if (variant % 2 == 0) put(parts, "plastic yellow", cuboid({0.60f, 0.32f, 0.42f}), at(-0.25f, 0.165f, -0.05f) * turn_y(6)), put(parts, "cardboard", cuboid({0.53f, 0.32f, 0.40f}, 0.7f), at(0.36f, 0.165f, 0.02f) * turn_y(-9));
        else {
            static constexpr const char* crates[] = {"plastic red", "plastic yellow", "cardboard"};     // the boxes it fell on, a little smaller
            for (int i = 0; i < 3; ++i) put(parts, crates[(i + variant / 2) % 3], cuboid({0.56f, 0.345f, 0.46f}, 0.7f), at(-0.02f + 0.008f * static_cast<float>(i), 0.176f + 0.352f * static_cast<float>(i), 0) * turn_y(4 + 2 * static_cast<float>(i % 2)));
            put(parts, "wood light", cuboid({0.46f, 0.51f, 0.42f}, 1.1f), at(0.52f, 0.258f, -0.06f) * turn_y(-12));
        }
    });
}

int scooter(int variant)
{
    return once(std::format("scooter {}", variant), [&](Parts& parts) {
        static constexpr const char* paints[] = {"plastic teal", "enamel cream", "enamel red"};
        const char* paint = paints[variant % 3];
        const auto body = [&](vec3 size, float round, const mat4& where, const char* what) { put(parts, what, rounded_box(size, round, {1.0f, Grain::None, anywhere()}), where); };
        for (float x : {-0.60f, 0.62f}) {
            const mat4 wheel = at(x, 0.215f, 0) * turn(90, {1, 0, 0});
            put(parts, "rubber", alley::ring(0.165f, 0.050f, 22, 8), wheel);
            put(parts, "steel", turned({{0, -0.03f, true}, {0.12f, -0.03f, true}, {0.12f, 0.03f, true}, {0, 0.03f}}, 16, 1, 1, 1), wheel);
        }
        body({0.62f, 0.09f, 0.30f}, 0.03f, at(0.08f, 0.27f, 0), "plastic dark");                                 // where the feet are
        body({0.72f, 0.36f, 0.32f}, 0.11f, at(-0.52f, 0.52f, 0) * turn(-5, {0, 0, 1}), paint);
        body({0.70f, 0.13f, 0.27f}, 0.055f, at(-0.45f, 0.755f, 0) * turn(3, {0, 0, 1}), "rubber");               // the seat
        body({0.10f, 0.62f, 0.36f}, 0.045f, at(0.42f, 0.60f, 0) * turn(20, {0, 0, 1}), paint);
        body({0.36f, 0.09f, 0.17f}, 0.04f, at(0.63f, 0.455f, 0) * turn(-6, {0, 0, 1}), paint);
        body({0.17f, 0.16f, 0.22f}, 0.06f, at(0.35f, 0.93f, 0), paint);
        put(parts, "porcelain", turned({{0, 0, true}, {0.062f, 0, true}, {0.05f, 0.022f}, {0, 0.03f}}, 14, 1, 1, 1), at(0.435f, 0.935f, 0) * turn(-90, {0, 0, 1}));
        for (float s : {-1.0f, 1.0f}) {
            put(parts, "steel dark", rod({0.62f, 0.22f, s * 0.07f}, {0.40f, 0.86f, s * 0.05f}, 0.022f, 7));
            put(parts, "steel dark", pipe({{0.34f, 0.98f, 0}, {0.31f, 1.00f, s * 0.18f}, {0.25f, 1.00f, s * 0.31f}}, 0.013f, 7, 2));
            put(parts, "rubber", rod({0.265f, 1.00f, s * 0.24f}, {0.225f, 1.00f, s * 0.35f}, 0.020f, 8));
            put(parts, "chrome", pipe({{0.33f, 0.99f, s * 0.13f}, {0.32f, 1.14f, s * 0.20f}, {0.31f, 1.20f, s * 0.24f}}, 0.006f, 5, 2));
            put(parts, "chrome", turned({{0, 0, true}, {0.055f, 0, true}, {0.045f, 0.022f}, {0, 0.03f}}, 12, 1, 1, 1), at(0.31f, 1.225f, s * 0.25f) * turn(-90, {0, 0, 1}));
        }
        body({0.03f, 0.07f, 0.16f}, 0.012f, at(-0.885f, 0.60f, 0), "lens red");
        put(parts, "enamel white", cuboid({0.012f, 0.11f, 0.17f}), at(-0.90f, 0.44f, 0) * turn(12, {0, 0, 1}));
        put(parts, "chrome", pipe({{-0.30f, 0.24f, -0.14f}, {-0.60f, 0.24f, -0.17f}, {-0.86f, 0.30f, -0.17f}}, 0.036f, 8, 2));
        if (variant % 2) body({0.40f, 0.32f, 0.40f}, 0.03f, at(-0.80f, 0.99f, 0), "enamel red");                 // a box for bowls of noodles
        put(parts, "steel dark", rod({-0.15f, 0.25f, 0.05f}, {-0.12f, 0.0f, 0.17f}, 0.012f, 5));
    });
}

}   // namespace town
