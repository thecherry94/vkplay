// Parts for the outskirts of a town: huts, garages, fences of whatever was at hand, and what gathers behind houses. Each is stored once and placed often (parts.cpp).
#include "outskirts.h"
#include "plants.h"

#include "../paint.h"
#include "base/share_work.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <vector>

namespace land {

namespace {

mat4 at(float x, float y, float z) { return glm::translate(mat4(1), {x, y, z}); }
mat4 around_y(float degrees) { return glm::rotate(mat4(1), glm::radians(degrees), vec3(0, 1, 0)); }

// Corrugated iron, `wide` along X and `high` along Y in the plane z = 0, seen from both sides. waves: 13 to a metre as it is sold; fewer and deeper ones for a container.
void iron_sheet(Kit& kit, const char* material, float wide, float high, float wave, float deep, const mat4& by, uint32_t dents = 0)
{
    const int waves = std::max(static_cast<int>(std::lround(wide / wave)), 1);
    for (const float side : {1.0f, -1.0f}) {
        kit.add(material, finish(sheet(waves * 4, dents ? 3 : 1, [&](float u, float v) {
            const float t = side > 0 ? u : 1 - u, bent = dents ? 0.020f * noise2({3.1f * t, 2.3f * v}, 0, 0, dents) : 0.0f;
            return vec3((t - 0.5f) * wide, v * high, deep * std::sin(2 * kPi * t * static_cast<float>(waves)) + bent + 0.001f * side);
        }, [&](float u, float v) { return vec2(u * wide, -v * high); }), 80), by);
    }
}

void box(Kit& kit, const char* material, vec3 low, vec3 high, const mat4& by = mat4(1), bool wood = false) { kit.add(material, bar(low, high, 0, wood), by); }

}   // namespace

void yard_materials()
{
    ModelFile& f = file();
    // Not sheltered: these stand in the rain. What stands in the hamlet is, because nobody has looked at it one by one (pictures.cpp); so are all others that are used here.
    for (Material m : {Material{.name = "plastic white", .color = vec3(0.62f, 0.63f, 0.60f), .roughness = 0.42f}, {.name = "container red", .color = vec3(0.210f, 0.050f, 0.034f), .roughness = 0.55f},
                       {.name = "container blue", .color = vec3(0.040f, 0.100f, 0.170f), .roughness = 0.55f}, {.name = "felt", .color = vec3(0.060f, 0.058f, 0.055f), .roughness = 0.95f},
                       {.name = "door grey", .color = vec3(0.30f, 0.30f, 0.29f), .roughness = 0.50f}, {.name = "door cream", .color = vec3(0.52f, 0.47f, 0.35f), .roughness = 0.50f},
                       {.name = "cover blue", .color = vec3(0.050f, 0.110f, 0.200f), .roughness = 0.55f, .both_sides = true},
                       thin({.name = "foil", .color = vec3(0.60f, 0.62f, 0.60f), .roughness = 0.45f, .both_sides = true}, 0.35f)}) {
        m.sheltered = true;
        f.material(m);
    }
    f.material({.name = "old sign", .roughness = 0.92f, .base = "land_sign.png", .holes = true, .sheltered = true});
    f.material({.name = "wall unweathered", .color = vec3(0.50f, 0.49f, 0.46f), .roughness = 0.95f, .base = "land_render.jpg", .normal = "land_render_n.jpg", .sheltered = true});
    f.years["old sign"] = {0.70f, 0.35f}, f.years["wall unweathered"] = {0.25f, 0.05f};
    for (const char* name : {"container red", "container blue"}) f.years[name] = {0.60f, 0.25f, 0.55f};
    for (const char* name : {"door grey", "door cream", "plastic white"}) f.years[name] = {0.45f, 0.20f, 0.10f};
    f.years["concrete"] = {0.65f, 0.10f};
}

// ---- Huts and garages -----------------------------------------------------------------------------------------------

int hut(int which)
{
    which %= 4;
    return once(std::format("hut {}", which), [&](Kit& kit) {
        static constexpr const char* boards[] = {"wood green", "wood brown", "wood grey", "paint blue"};
        const char *wood = boards[which], *trim = which == 2 ? "wood dark" : "paint white";
        Rng rng(9200 + static_cast<uint64_t>(which));
        constexpr float kX = 1.3f, kDeep = 2.1f, kEaves = 1.98f;
        const bool gable = which % 2 == 0;
        const float rise = gable ? 0.62f : 0.42f;
        const auto top = [&](float x, float z) { return gable ? kEaves + rise * (1 - std::abs(x) / kX) : kEaves + rise * (1 + z / kDeep) ; };       // z from 0 in front to -kDeep: the roof falls to the back
        const float door = which == 1 ? -0.55f : 0.45f, light = which == 1 ? 0.60f : -0.62f;
        // Boards upright all round, with the door and a window in front.
        const auto wall_of = [&](float wide, const mat4& by, const auto& high, bool front) {
            for (float x = -wide / 2; x < wide / 2 - 0.02f;) {
                const float w = std::min(rng.in(0.13f, 0.19f), wide / 2 - x), mid = x + w / 2, up = high(mid), out = rng.in(-0.002f, 0.003f);
                std::vector<vec2> spans = {{0.06f + rng.in(-0.015f, 0.015f), up}};
                if (front && std::abs(mid - door) < 0.40f) spans = {{1.92f, up}};
                if (front && std::abs(mid - light) < 0.30f) spans = {{0.06f, 1.02f}, {1.58f, up}};
                for (const vec2 s : spans) if (s.y > s.x) box(kit, wood, {x, s.x, -0.022f + out}, {x + w - 0.004f, s.y, out}, by, true);
                x += w;
            }
        };
        wall_of(2 * kX, mat4(1), [&](float x) { return top(x, 0) - 0.02f; }, true);
        wall_of(2 * kX, at(0, 0, -kDeep) * around_y(180), [&](float x) { return top(x, -kDeep) - 0.02f; }, false);
        for (const float s : {-1.0f, 1.0f}) wall_of(kDeep, at(s * kX, 0, -kDeep / 2) * around_y(s * 90), [&](float x) { return top(s * kX, -kDeep / 2 - s * x) - 0.02f; }, false);
        // The door: boards on two ledges, and a brace.
        for (int i = 0; i < 5; ++i) box(kit, which == 3 ? "wood grey" : wood, {door - 0.38f + 0.152f * static_cast<float>(i), 0.05f, -0.030f}, {door - 0.231f + 0.152f * static_cast<float>(i), 1.90f, -0.006f}, mat4(1), true);
        for (const float y : {0.32f, 1.55f}) box(kit, "iron", {door - 0.38f, y, -0.005f}, {door + 0.20f, y + 0.035f, 0.002f});
        box(kit, "iron", {door + 0.29f, 0.95f, -0.005f}, {door + 0.35f, 1.05f, 0.022f});
        box(kit, "window", {light - 0.29f, 1.03f, -0.026f}, {light + 0.29f, 1.57f, -0.016f});
        for (const float s : {-1.0f, 0.0f, 1.0f}) box(kit, trim, {light + s * 0.28f - 0.024f, 1.00f, -0.014f}, {light + s * 0.28f + 0.024f, 1.60f, 0.014f}, mat4(1), true);
        for (const float y : {1.00f, 1.555f}) box(kit, trim, {light - 0.33f, y, -0.013f}, {light + 0.33f, y + 0.045f, 0.018f}, mat4(1), true);
        for (const float x : {-kX, kX}) for (const float z : {0.0f, -kDeep}) box(kit, trim, {x - 0.035f, 0.02f, z - 0.035f}, {x + 0.035f, top(x, z) - 0.01f, z + 0.035f}, mat4(1), true);
        // A roof of boards below felt, or of iron.
        if (gable) {
            for (const float s : {-1.0f, 1.0f}) {
                const vec3 high(0, kEaves + rise, 0), low(s * (kX + 0.16f), kEaves - rise * 0.16f / kX, 0);
                const float length = glm::distance(high, low);
                const mat4 lies = at(0, 0, -kDeep / 2) * glm::translate(mat4(1), (high + low) * 0.5f) * glm::rotate(mat4(1), std::atan2(low.y - high.y, low.x - high.x), vec3(0, 0, 1));
                box(kit, "wood dark", {-length / 2, 0.0f, -kDeep / 2 - 0.18f}, {length / 2, 0.022f, kDeep / 2 + 0.18f}, lies, true);
                box(kit, "felt", {-length / 2 - 0.01f, 0.022f, -kDeep / 2 - 0.19f}, {length / 2 + 0.01f, 0.029f, kDeep / 2 + 0.19f}, lies);
            }
        } else {
            const vec3 high(0, kEaves + rise * 1.10f, 0.22f), low(0, kEaves - 0.05f, -kDeep - 0.18f);
            const mat4 lies = glm::translate(mat4(1), low) * glm::rotate(mat4(1), std::atan2(high.z - low.z, high.y - low.y), vec3(1, 0, 0));
            iron_sheet(kit, "sheet iron", 2 * kX + 0.34f, glm::distance(high, low), 0.0762f, 0.009f, lies);
            for (const float s : {-1.0f, 1.0f}) kit.add(trim, beam(low + vec3(s * (kX + 0.10f), -0.05f, 0), high + vec3(s * (kX + 0.10f), -0.05f, 0), 0.03f, 0.09f));
        }
        box(kit, "concrete", {-kX - 0.05f, -0.25f, -kDeep - 0.05f}, {kX + 0.05f, 0.055f, 0.05f});
        box(kit, "concrete", {door - 0.42f, -0.2f, 0.05f}, {door + 0.42f, 0.03f, 0.55f});
    });
}

int garage(int which)
{
    which %= 4;
    return once(std::format("garage {}", which), [&](Kit& kit) {
        static constexpr const char* doors[] = {"door cream", "paint green", "door grey", "container red"};
        constexpr float kX = kGarageWide / 2, kDeep = 5.6f, kHigh = 2.42f, kDoorX = 1.22f, kDoorHigh = 2.06f;
        const char* wall = which % 2 ? "wall grey" : "wall white";
        box(kit, wall, {-kX, -0.3f, -kDeep}, {-kDoorX, kHigh, 0}), box(kit, wall, {kDoorX, -0.3f, -kDeep}, {kX, kHigh, 0});
        box(kit, wall, {-kDoorX, kDoorHigh, -0.16f}, {kDoorX, kHigh, 0}), box(kit, wall, {-kDoorX, -0.3f, -kDeep}, {kDoorX, kHigh, -kDeep + 0.16f});
        box(kit, "felt", {-kX, kHigh, -kDeep - 0.05f}, {kX, kHigh + 0.05f, 0.05f});
        box(kit, "zinc", {-kX, kHigh - 0.03f, 0.05f}, {kX, kHigh + 0.07f, 0.062f});
        // A door that tips up: ribs in a frame.
        for (int i = 0; i < 16; ++i) {
            const float x = -kDoorX + 0.05f + 0.146f * static_cast<float>(i);
            box(kit, doors[which], {x, 0.05f, -0.105f}, {x + 0.112f, kDoorHigh - 0.05f, -0.078f});
        }
        box(kit, doors[which], {-kDoorX, 0.02f, -0.13f}, {kDoorX, kDoorHigh, -0.098f});
        for (const float s : {-1.0f, 1.0f}) box(kit, "zinc", {s * kDoorX - 0.03f, 0, -0.12f}, {s * kDoorX + 0.03f, kDoorHigh, -0.06f});
        box(kit, "iron", {-0.07f, 0.92f, -0.08f}, {0.07f, 0.97f, -0.045f});
        box(kit, "concrete", {-kDoorX, -0.2f, -0.12f}, {kDoorX, 0.02f, 0.25f});
    });
}

int container(int which)
{
    return once(std::format("container {}", which % 2), [&](Kit& kit) {
        const char* paint = which % 2 ? "container blue" : "container red";
        constexpr float kX = 3.03f, kZ = 1.22f, kHigh = 2.59f;
        for (const float s : {1.0f, -1.0f}) iron_sheet(kit, paint, 2 * kX - 0.3f, kHigh - 0.34f, 0.278f, 0.018f, at(0, 0.18f, s * (kZ - 0.03f)) * around_y(s > 0 ? 0.0f : 180.0f), 9210 + static_cast<uint32_t>(which % 2));
        iron_sheet(kit, paint, 2 * kZ - 0.3f, kHigh - 0.34f, 0.278f, 0.018f, at(-kX + 0.03f, 0.18f, 0) * around_y(-90));
        box(kit, paint, {-kX, kHigh - 0.02f, -kZ}, {kX, kHigh, kZ});
        for (const float x : {-kX, kX}) for (const float z : {-kZ, kZ}) box(kit, paint, {std::min(x, x - std::copysign(0.17f, x)), 0, std::min(z, z - std::copysign(0.17f, z))}, {std::max(x, x - std::copysign(0.17f, x)), kHigh + 0.01f, std::max(z, z - std::copysign(0.17f, z))});
        for (const float y : {0.02f, kHigh - 0.16f}) {
            for (const float z : {-kZ, kZ}) box(kit, paint, {-kX, y, std::min(z, z - std::copysign(0.10f, z))}, {kX, y + 0.16f, std::max(z, z - std::copysign(0.10f, z))});
            for (const float x : {-kX, kX}) box(kit, paint, {std::min(x, x - std::copysign(0.10f, x)), y, -kZ}, {std::max(x, x - std::copysign(0.10f, x)), y + 0.16f, kZ});
        }
        // Two doors with four rods.
        for (const float s : {-1.0f, 1.0f}) {
            box(kit, paint, {kX - 0.10f, 0.19f, std::min(0.01f * s, s * 1.04f)}, {kX - 0.05f, kHigh - 0.17f, std::max(0.01f * s, s * 1.04f)});
            for (const float z : {0.24f, 0.76f}) kit.add("zinc", pipe({{kX - 0.02f, 0.12f, s * z}, {kX - 0.02f, kHigh - 0.10f, s * z}}, 0.017f, 6));
        }
    });
}

// ---- What gathers behind houses ------------------------------------------------------------------------------------------

namespace {

void one_pallet(Kit& kit, Rng& rng, const mat4& by)
{
    const char* wood = rng.unit() < 0.7f ? "wood grey" : "wood new";
    for (const float z : {-0.35f, 0.0f, 0.35f}) {
        box(kit, wood, {-0.60f, 0, z - 0.05f}, {0.60f, 0.022f, z + 0.05f}, by, true);
        for (const float x : {-0.53f, 0.0f, 0.53f}) box(kit, wood, {x - 0.07f, 0.022f, z - 0.05f}, {x + 0.07f, 0.100f, z + 0.05f}, by, true);
    }
    for (int i = 0; i < 6; ++i) {
        const float x = -0.60f + 0.211f * static_cast<float>(i);
        box(kit, wood, {x, 0.100f, -0.40f}, {x + 0.145f, 0.144f, 0.40f}, by, true);
    }
}

}   // namespace

int pallets(int which)
{
    return once(std::format("pallets {}", which % 3), [&](Kit& kit) {
        Rng rng(9220 + static_cast<uint64_t>(which % 3));
        for (int i = 0; i < std::array{2, 5, 9}[static_cast<size_t>(which % 3)]; ++i) one_pallet(kit, rng, at(rng.in(-0.03f, 0.03f), 0.146f * static_cast<float>(i), rng.in(-0.03f, 0.03f)) * around_y(rng.in(-3, 3)));
    });
}

int water_tank()
{
    return once("water tank", [](Kit& kit) {
        Rng rng(9230);
        one_pallet(kit, rng, glm::scale(mat4(1), vec3(1, 1, 1.25f)));
        kit.add("plastic white", bar({-0.56f, 0.15f, -0.46f}, {0.56f, 1.13f, 0.46f}, 0.05f, false));
        kit.add("plastic blue", finish(::turned({{0.11f, 0, true}, {0.11f, 0.05f, true}, {0, 0.05f, true}}, 14, 1, 1, 1)), at(0, 1.13f, 0));
        for (int i = 0; i < 5; ++i) {
            const float y = 0.20f + 0.225f * static_cast<float>(i);
            for (const float z : {-0.48f, 0.48f}) box(kit, "zinc", {-0.59f, y, z - 0.009f}, {0.59f, y + 0.018f, z + 0.009f});
            for (const float x : {-0.58f, 0.58f}) box(kit, "zinc", {x - 0.009f, y, -0.48f}, {x + 0.009f, y + 0.018f, 0.48f});
        }
        for (int i = 0; i < 6; ++i) for (const float z : {-0.485f, 0.485f}) { const float x = -0.58f + 0.232f * static_cast<float>(i); box(kit, "zinc", {x - 0.009f, 0.15f, z - 0.008f}, {x + 0.009f, 1.12f, z + 0.008f}); }
        for (int i = 0; i < 5; ++i) for (const float x : {-0.585f, 0.585f}) { const float z = -0.48f + 0.24f * static_cast<float>(i); box(kit, "zinc", {x - 0.008f, 0.15f, z - 0.009f}, {x + 0.008f, 1.12f, z + 0.009f}); }
        box(kit, "plastic blue", {-0.06f, 0.17f, 0.46f}, {0.06f, 0.27f, 0.58f});
    });
}

int crates(int which)
{
    return once(std::format("crates {}", which % 2), [&](Kit& kit) {
        Rng rng(9240 + static_cast<uint64_t>(which % 2));
        const auto crate = [&](const mat4& by) {
            for (int i = 0; i < 3; ++i) {
                const float y = 0.02f + 0.098f * static_cast<float>(i);
                for (const float z : {-0.19f, 0.19f}) box(kit, "wood new", {-0.29f, y, z - 0.006f}, {0.29f, y + 0.075f, z + 0.006f}, by, true);
                for (const float x : {-0.28f, 0.28f}) box(kit, "wood new", {x - 0.006f, y, -0.19f}, {x + 0.006f, y + 0.075f, 0.19f}, by, true);
            }
            box(kit, "wood new", {-0.28f, 0.0f, -0.18f}, {0.28f, 0.012f, 0.18f}, by, true);
        };
        for (int i = 0; i < 4; ++i) crate(at(rng.in(-0.02f, 0.02f), 0.30f * static_cast<float>(i), 0.24f + rng.in(-0.02f, 0.02f)) * around_y(rng.in(-6, 6)));
        for (int i = 0; i < 1 + 2 * (which % 2); ++i) crate(at(0.68f, 0.30f * static_cast<float>(i), 0.26f) * around_y(rng.in(-14, 14)));
    });
}

int tyres(int which)
{
    return once(std::format("tyres {}", which % 2), [&](Kit& kit) {
        Rng rng(9250 + static_cast<uint64_t>(which % 2));
        const MeshData one = finish(::turned({{0.19f, 0.04f}, {0.23f, 0.0f}, {0.29f, 0.005f}, {0.315f, 0.05f}, {0.315f, 0.14f}, {0.29f, 0.185f}, {0.23f, 0.19f}, {0.19f, 0.15f}}, 20, 1, 1, 1), 50);
        for (int i = 0; i < 3 + 2 * (which % 2); ++i) kit.add("rubber", one, at(rng.in(-0.03f, 0.03f), 0.19f * static_cast<float>(i), rng.in(-0.03f, 0.03f)));
        if (which % 2) kit.add("rubber", one, at(0.52f, 0.30f, 0.05f) * glm::rotate(mat4(1), 1.32f, vec3(0, 0, 1)) * at(0, -0.09f, 0));
    });
}

int planks(int which)
{
    return once(std::format("planks {}", which % 2), [&](Kit& kit) {
        Rng rng(9260 + static_cast<uint64_t>(which % 2));
        const char* wood = which % 2 ? "wood grey" : "wood new";
        for (const float x : {-1.3f, 0.0f, 1.3f}) box(kit, "wood dark", {x - 0.05f, 0, 0.02f}, {x + 0.05f, 0.10f, 0.95f}, mat4(1), true);
        for (int layer = 0; layer < 7 - 2 * (which % 2); ++layer) {
            for (int i = 0; i < 5; ++i) {
                if (layer > 4 && rng.unit() < 0.35f) continue;
                const float z = 0.04f + 0.182f * static_cast<float>(i) + rng.in(-0.012f, 0.012f), y = 0.10f + 0.034f * static_cast<float>(layer), off = rng.in(-0.10f, 0.10f);
                box(kit, wood, {-1.8f + off, y, z}, {1.8f + off, y + 0.028f, z + 0.168f}, mat4(1), true);
            }
        }
    });
}

int heap(int which)
{
    return once(std::format("heap {}", which % 2), [&](Kit& kit) {
        const auto seed = static_cast<uint32_t>(9270 + which % 2);
        const float high = which % 2 ? 0.95f : 1.25f;
        MeshData m = sheet(28, 9, [&](float u, float v) {
            const float a = -2 * kPi * u, r = v * (1.55f + 0.35f * noise2({4 * u, 1.5f}, 4, 0, seed)), rise = high * std::max(1 - 0.93f * v - 0.10f * v * v, -0.06f);
            return vec3(r * std::cos(a), std::min(rise, 0.88f * high) + 0.05f * noise2(vec2(r * std::cos(a), r * std::sin(a)) / 0.35f, 0, 0, seed + 1) * (1 - v) - 0.03f * v, r * std::sin(a));
        }, [](float u, float v) { return vec2(5 * u, 1.6f * v); });
        for (Vertex& v : m.vertices) v.uv = vec2(v.position.x, v.position.z) / 3.2f;
        kit.add("yard", finish(m, 80));
    });
}

int foil_tunnel()
{
    return once("foil tunnel", [](Kit& kit) {
        constexpr float kX = 1.2f, kHigh = 1.95f, kLong = 5;
        const auto round = [&](float t, float z, float in) {                  // t: 0 to 1 over the top
            const float a = kPi * t, x = -std::cos(a), y = std::pow(std::max(std::sin(a), 0.0f), 0.75f);
            return vec3((kX - in) * x, (kHigh - in) * y, z);
        };
        // Foil sinks a little between two hoops.
        kit.add("foil", finish(sheet(18, 20, [&](float u, float v) { return round(u, -kLong * v, 0.030f * std::abs(std::sin(kPi * 4 * v)) + 0.008f * noise2({7 * u, 9 * v}, 0, 0, 9280)); }, [](float u, float v) { return vec2(u, v); }), 80));
        for (const float z : {0.0f, -kLong}) {
            for (const float s : {-1.0f, 1.0f}) {              // both ends; in front there is a way in
                if (z == 0 && s > 0) continue;
                kit.add("foil", finish(sheet(10, 1, [&](float u, float v) { const vec3 p = round(s < 0 ? 0.40f * u : 1 - 0.40f * u, z, 0.01f); return vec3(p.x, glm::mix(0.0f, p.y, v), p.z); }, [](float u, float v) { return vec2(u, v); }), 80));
            }
            if (z < 0) kit.add("foil", finish(sheet(6, 1, [&](float u, float v) { const vec3 p = round(0.40f + 0.20f * u, z, 0.01f); return vec3(p.x, glm::mix(0.0f, p.y, v), p.z); }, [](float u, float v) { return vec2(u, v); }), 80));
        }
        for (int i = 0; i <= 4; ++i) {
            std::vector<vec3> hoop;
            for (int k = 0; k <= 14; ++k) hoop.push_back(round(static_cast<float>(k) / 14, -kLong * static_cast<float>(i) / 4, -0.006f));
            kit.add("zinc", pipe(hoop, 0.013f, 5));
        }
        for (const float s : {-1.0f, 1.0f}) box(kit, "wood grey", {s * kX - 0.03f, -0.05f, -kLong}, {s * kX + 0.03f, 0.10f, 0}, mat4(1), true);
        for (const float x : {-0.36f, 0.36f}) box(kit, "wood grey", {x - 0.025f, 0, -0.03f}, {x + 0.025f, 1.80f, 0.03f}, mat4(1), true);
    });
}

int dustbin(int which)
{
    return once(std::format("dustbin {}", which % 2), [&](Kit& kit) {
        const char* body = which % 2 ? "door grey" : "enamel green";
        MeshData m = rounded_box({0.55f, 0.90f, 0.60f}, 0.03f, {1});
        for (Vertex& v : m.vertices) { const float t = v.position.y / 0.90f + 0.5f; v.position.x *= 0.80f + 0.20f * t, v.position.z = (v.position.z - 0.30f) * (0.78f + 0.22f * t) + 0.36f; }
        kit.add(body, finish(m), at(0, 0.52f, 0));
        kit.add(body, bar({-0.30f, 0.965f, 0.03f}, {0.30f, 1.03f, 0.70f}, 0.022f, false));
        kit.add("rubber", pipe({{-0.27f, 1.0f, 0.02f}, {0.27f, 1.0f, 0.02f}}, 0.016f, 6));
        const MeshData wheel = finish(::turned({{0, 0, true}, {0.10f, 0, true}, {0.10f, 0.05f, true}, {0, 0.05f, true}}, 14, 1, 1, 1), 40);
        for (const float s : {-1.0f, 1.0f}) kit.add("rubber", wheel, at(s * 0.25f - 0.025f, 0.10f, 0.12f) * glm::rotate(mat4(1), -kPi / 2, vec3(0, 0, 1)));
    });
}

// ---- Fences ------------------------------------------------------------------------------------------------------------

int panel(Barrier kind, int which)
{
    which %= 3;
    switch (kind) {
        case Barrier::Laths: return picket_panel(which);
        case Barrier::Iron: return once(std::format("iron panel {}", which), [&](Kit& kit) {
            // Sheets that have been something else before: no two reach equally high.
            Rng rng(9300 + static_cast<uint64_t>(which));
            for (int i = 0; i < 3; ++i) iron_sheet(kit, i == 1 && which == 1 ? "enamel green" : "sheet iron", 0.80f, 1.78f + rng.in(-0.14f, 0.10f), 0.0762f, 0.009f, at(0.37f + 0.73f * static_cast<float>(i), 0.02f + rng.in(-0.03f, 0.03f), 0.012f * static_cast<float>(i % 2)) * glm::rotate(mat4(1), rng.in(-0.012f, 0.012f), vec3(0, 0, 1)), 9310 + static_cast<uint32_t>(3 * which + i));
            for (const float y : {0.45f, 1.45f}) kit.add("wood grey", beam({0, y, -0.045f}, {kPanel, y + rng.in(-0.02f, 0.02f), -0.045f}, 0.045f, 0.07f));
            box(kit, "wood grey", {-0.045f, -0.4f, -0.12f}, {0.045f, 1.72f, -0.03f}, mat4(1), true);
        });
        case Barrier::Boards: return once(std::format("board panel {}", which), [&](Kit& kit) {
            Rng rng(9320 + static_cast<uint64_t>(which));
            const char* wood = which == 1 ? "wood brown" : which == 2 ? "wood dark" : "wood grey";
            for (float x = 0; x < kPanel - 0.02f;) {
                const float w = std::min(rng.in(0.12f, 0.17f), kPanel - x);
                if (rng.unit() > 0.03f) box(kit, wood, {x + 0.002f, 0.05f + rng.in(-0.02f, 0.02f), -0.011f}, {x + w - rng.in(0.004f, 0.012f), 1.62f + rng.in(-0.025f, 0.025f), 0.011f + rng.in(-0.002f, 0.003f)}, mat4(1), true);
                x += w;
            }
            for (const float y : {0.40f, 1.32f}) kit.add(wood, beam({0, y, -0.035f}, {kPanel, y, -0.035f}, 0.045f, 0.08f));
            box(kit, wood, {-0.05f, -0.4f, -0.12f}, {0.05f, 1.60f, -0.02f}, mat4(1), true);
        });
        default: return once(std::format("slab panel {}", which), [&](Kit& kit) {      // slabs of concrete between posts
            Rng rng(9340 + static_cast<uint64_t>(which));
            for (int i = 0; i < 4; ++i) kit.add("concrete", bar({0.06f, 0.44f * static_cast<float>(i) - 0.10f, -0.03f}, {kPanel - 0.06f, 0.44f * static_cast<float>(i) + 0.334f, 0.03f + rng.in(-0.004f, 0.004f)}, 0.008f, false));
            kit.add("concrete", bar({-0.075f, -0.5f, -0.075f}, {0.075f, 1.74f, 0.075f}, 0.012f, false));
        });
    }
}

int thicket(int which)
{
    which %= 3;
    return once(std::format("thicket {}", which), [&](Kit& kit) {
        const auto seed = static_cast<uint32_t>(9380 + which);
        Rng rng(seed);
        MeshData leaves;
        // Heaps that run into each other. Leaves lie on their outside, a hand long: from sixty metres that is a pixel or two.
        const auto high_at = [&](float x) { return 2.35f + 0.75f * noise2({x / 2.3f, 1.5f}, 0, 0, seed) + 0.35f * noise2({x / 0.8f, 4.5f}, 0, 0, seed); };
        const auto deep_at = [&](float x) { return 1.05f + 0.35f * noise2({x / 1.9f, 7.5f}, 0, 0, seed); };
        for (int i = 0; i < 3400; ++i) {
            const float x = rng.in(-kThicket / 2 - 0.3f, kThicket / 2 + 0.3f), a = kPi * rng.unit(), high = high_at(x), deep = deep_at(x), in = 1 - 0.22f * rng.unit() * rng.unit();
            const vec3 at_leaf(x, high * std::pow(std::max(std::sin(a), 0.0f), 0.55f) * in * (rng.unit() < 0.35f ? rng.unit() : 1.0f), deep * std::cos(a) * in), out = glm::normalize(vec3(0, 0.35f + std::sin(a), 1.4f * std::cos(a)));
            MeshData leaf;
            const float size = rng.in(0.20f, 0.31f);
            broad_leaf(leaf, rng, {}, rng.in(0, 2 * kPi), size, 0.75f * size, 0.1f, 0.3f, 0.45f, 1);
            const float light = saturate(0.26f + 0.24f * at_leaf.y + rng.in(-0.15f, 0.18f));
            for (Vertex& v : leaf.vertices) v.uv = swatch(light > 0.6f ? kLeafGreen : kDarkLeaf, light);
            append(leaves, moved(leaf, frame(at_leaf, glm::normalize(glm::cross(out, vec3(0.2f, 0.3f, 1))), out + 0.6f * anywhere_on_ball(rng))));
        }
        MeshData dark = finish(sheet(22, 8, [&](float u, float v) { const float x = (u - 0.5f) * kThicket, a = kPi * v; return vec3(x, 0.66f * high_at(x) * std::pow(std::max(std::sin(a), 0.0f), 0.55f), -0.62f * deep_at(x) * std::cos(a)); }, [](float u, float v) { return vec2(u, v); }));
        for (Vertex& v : dark.vertices) v.uv = swatch(kDarkLeaf, 0.02f);
        append(leaves, dark);
        kit.add("crops", leaves);
    });
}

// ---- On walls ------------------------------------------------------------------------------------------------------------

int back_door(int which)
{
    which %= 4;
    return once(std::format("back door {}", which), [&](Kit& kit) {
        static constexpr const char* paint[] = {"door grey", "paint green", "paint brown", "paint blue"};
        constexpr float kX = 0.47f, kUp = 0.17f, kHigh = 2.03f;
        for (const float s : {-1.0f, 1.0f}) box(kit, "concrete", {s * (kX + 0.05f) - 0.05f, 0, -0.02f}, {s * (kX + 0.05f) + 0.05f, kUp + kHigh + 0.09f, 0.055f});
        box(kit, "concrete", {-kX, kUp + kHigh, -0.02f}, {kX, kUp + kHigh + 0.09f, 0.055f});
        box(kit, paint[which], {-kX, kUp, -0.02f}, {kX, kUp + kHigh, 0.018f});
        for (const vec2 y : which % 2 ? std::array{vec2(0.14f, 0.95f), vec2(1.10f, 1.90f)} : std::array{vec2(0.14f, 0.62f), vec2(0.76f, 1.90f)}) {
            const bool light = which % 2 && y.x > 1;
            box(kit, light ? "window" : paint[which], {-kX + 0.12f, kUp + y.x, 0.012f}, {kX - 0.12f, kUp + y.y, light ? 0.022f : 0.030f});
        }
        box(kit, "iron", {kX - 0.09f, kUp + 0.98f, 0.018f}, {kX - 0.05f, kUp + 1.10f, 0.030f}), kit.add("iron", pipe({{kX - 0.07f, kUp + 1.05f, 0.02f}, {kX - 0.07f, kUp + 1.05f, 0.075f}, {kX - 0.18f, kUp + 1.05f, 0.075f}}, 0.009f, 6));
        kit.add("concrete", bar({-0.62f, -0.2f, 0}, {0.62f, kUp, 0.75f}, 0.012f, false));
        // A sheet of iron that keeps the rain off whoever looks for the key.
        const mat4 lies = at(0, kUp + kHigh + 0.24f, 0.62f) * glm::rotate(mat4(1), -1.34f, vec3(1, 0, 0));
        iron_sheet(kit, "sheet iron", 1.30f, 0.66f, 0.0762f, 0.009f, lies);
        for (const float s : {-1.0f, 1.0f}) kit.add("iron", pipe({{s * 0.55f, kUp + kHigh + 0.05f, 0.0f}, {s * 0.55f, kUp + kHigh + 0.23f, 0.52f}}, 0.012f, 5));
    });
}

int back_window(int which)
{
    which %= 8;
    return once(std::format("back window {}", which), [&](Kit& kit) {
        constexpr float kX = 0.50f, kHigh = 0.95f;
        const char* frame = which % 3 == 1 ? "paint brown" : "paint white";
        const vec2 cell(static_cast<float>(which % 4), static_cast<float>(which / 4));
        const vec3 p[4] = {{-kX, 0, 0.012f}, {kX, 0, 0.012f}, {kX, kHigh, 0.012f}, {-kX, kHigh, 0.012f}};
        const auto uv = [&](float x, float y) { return (cell + 0.015f + 0.97f * vec2(x, 1 - y)) / vec2(4, 2); };
        const vec2 t[4] = {uv(0, 0), uv(1, 0), uv(1, 1), uv(0, 1)};
        MeshData pane;
        face(pane, p, t);
        kit.add("panes", pane);
        for (const float s : {-1.0f, 1.0f}) box(kit, frame, {s * kX - 0.045f, -0.04f, -0.01f}, {s * kX + 0.045f, kHigh + 0.04f, 0.045f}, mat4(1), true);
        for (const float y : {0.0f, kHigh}) box(kit, frame, {-kX, y - 0.045f, -0.01f}, {kX, y + 0.045f, 0.044f}, mat4(1), true);
        box(kit, frame, {-0.032f, 0, 0}, {0.032f, kHigh, 0.040f}, mat4(1), true);
        kit.add("zinc", bar({-kX - 0.09f, -0.075f, -0.01f}, {kX + 0.09f, -0.050f, 0.11f}, 0.004f, false));
        if (which % 2) {                                     // bars before it, since anybody can get here
            for (int i = 0; i < 7; ++i) { const float x = -kX + 0.02f + 0.16f * static_cast<float>(i); kit.add("iron", pipe({{x, -0.04f, 0.10f}, {x, kHigh + 0.04f, 0.10f}}, 0.008f, 5)); }
            for (const float y : {0.10f, kHigh - 0.10f}) box(kit, "iron", {-kX - 0.06f, y - 0.012f, 0.0f}, {-kX - 0.03f, y + 0.012f, 0.10f}), box(kit, "iron", {-kX - 0.06f, y - 0.012f, 0.090f}, {kX + 0.06f, y + 0.012f, 0.098f}), box(kit, "iron", {kX + 0.03f, y - 0.012f, 0.0f}, {kX + 0.06f, y + 0.012f, 0.10f});
        }
    });
}

int climber(int which)
{
    return once(std::format("climber {}", which % 2), [&](Kit& kit) {
        const auto seed = static_cast<uint32_t>(9360 + which % 2);
        Rng rng(seed);
        MeshData wood, leaves;
        // It spreads from its foot like a hand; leaves lie on each other like tiles, thinner at its border.
        for (int i = 0; i < 9; ++i) {
            const float to = -1.15f + 0.29f * static_cast<float>(i) + rng.in(-0.1f, 0.1f), high = 3.5f - 0.9f * std::abs(to) + rng.in(-0.3f, 0.2f);
            append(wood, finish(tube(curve({{0.05f * to, -0.1f, 0.03f}, {0.35f * to, 0.35f * high, 0.03f}, {0.85f * to + rng.in(-0.1f, 0.1f), 0.7f * high, 0.025f}, {to, high, 0.02f}}, 3), [](float t) { return glm::mix(0.018f, 0.004f, t); }, 4, false)));
        }
        for (int i = 0; i < 1500; ++i) {
            const float y = 3.55f * std::sqrt(rng.unit()), reach = 0.28f + 1.05f * ramp(0, 1.9f, y), x = rng.in(-1.25f, 1.25f), edge = std::abs(x) / (reach * (1 + 0.25f * noise2({y * 1.3f, x > 0 ? 1.5f : 6.5f}, 0, 0, seed)));
            const float roof = 3.6f - 0.75f * std::abs(x) + 0.35f * noise2({x * 1.7f, 3.5f}, 0, 0, seed + 2);
            if (edge > 1 || y > roof || rng.unit() > ramp(1.02f, 0.72f, edge) * ramp(roof, roof - 0.5f, y) + 0.15f) continue;
            MeshData leaf;
            const float size = rng.in(0.07f, 0.12f), out = rng.in(0.035f, 0.13f);
            broad_leaf(leaf, rng, {}, rng.in(0, 2 * kPi), size, 0.95f * size, 0.1f, 0.35f, 0.38f, 2);
            const float light = saturate(0.20f + 3.4f * out + rng.in(-0.12f, 0.15f));
            for (Vertex& v : leaf.vertices) v.uv = swatch(which % 2 ? kDarkLeaf : kLeafGreen, light);
            append(leaves, moved(leaf, at(x, y, out) * glm::rotate(mat4(1), 0.8f + 0.55f * rng.unit(), vec3(1, 0, 0))));
        }
        kit.add("bark", wood), kit.add("crops", leaves);
    });
}

int tall_climber()
{
    return once("tall climber", [](Kit& kit) {
        constexpr uint32_t kSeed = 9390;
        Rng rng(kSeed);
        MeshData wood, leaves;
        for (int i = 0; i < 11; ++i) {
            const float to = -1.35f + 0.27f * static_cast<float>(i) + rng.in(-0.1f, 0.1f), high = 6.1f - 0.7f * std::abs(to) + rng.in(-0.5f, 0.2f);
            append(wood, finish(tube(curve({{0.06f * to, -0.1f, 0.05f}, {0.22f * to + rng.in(-0.06f, 0.06f), 0.28f * high, 0.045f}, {0.7f * to + rng.in(-0.15f, 0.15f), 0.65f * high, 0.03f}, {to, high, 0.02f}}, 4), [](float t) { return glm::mix(0.036f, 0.005f, std::sqrt(t)); }, 5, false)));
        }
        for (int i = 0; i < 4200; ++i) {
            const float y = 6.4f * std::sqrt(rng.unit()), x = rng.in(-1.9f, 1.9f);
            const float reach = (y < 4 ? 0.55f + 0.95f * ramp(0, 2.2f, y) : 1.45f) * (1 + 0.28f * noise2({y / 1.1f, x > 0 ? 1.5f : 6.5f}, 0, 0, kSeed)), roof = 6.35f - 0.55f * std::abs(x) + 0.5f * noise2({x * 1.5f, 3.5f}, 0, 0, kSeed + 2);
            const float edge = std::abs(x) / reach, thin = 0.5f + 1.2f * noise2(vec2(x, y) / 0.9f, 0, 0, kSeed + 3);
            if (edge > 1 || y > roof || rng.unit() > ramp(1.02f, 0.75f, edge) * ramp(roof, roof - 0.6f, y) * std::clamp(thin + 0.55f, 0.35f, 1.0f)) continue;
            MeshData leaf;
            const float size = rng.in(0.08f, 0.14f), out = rng.in(0.04f, 0.17f);
            broad_leaf(leaf, rng, {}, rng.in(0, 2 * kPi), size, 0.95f * size, 0.1f, 0.35f, 0.38f, 2);
            const float light = saturate(0.18f + 3.0f * out + rng.in(-0.12f, 0.15f));
            for (Vertex& v : leaf.vertices) v.uv = swatch(light > 0.55f ? kLeafGreen : kDarkLeaf, light);
            append(leaves, moved(leaf, at(x, y, out) * glm::rotate(mat4(1), 0.8f + 0.55f * rng.unit(), vec3(1, 0, 0))));
        }
        kit.add("bark", wood), kit.add("crops", leaves);
    });
}

int old_sign()
{
    return once("old sign", [](Kit& kit) {
        const vec3 p[4] = {{-2.5f, 0, 0.004f}, {2.5f, 0, 0.004f}, {2.5f, 3.4f, 0.004f}, {-2.5f, 3.4f, 0.004f}};
        const vec2 t[4] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
        MeshData sign;
        face(sign, p, t);
        kit.add("old sign", sign);
    });
}

int trace_of_a_shed()
{
    return once("trace of a shed", [](Kit& kit) {
        // The outline of what has been there: a wall, and a roof that fell to one side. Its border has kept a little of the mortar.
        const vec3 p[4] = {{-1.7f, 0.02f, 0.003f}, {1.7f, 0.02f, 0.003f}, {1.7f, 2.05f, 0.003f}, {-1.7f, 2.85f, 0.003f}};
        const vec2 t[4] = {{0, 0}, {1.9f, 0}, {1.9f, -1.1f}, {0, -1.6f}};
        MeshData m;
        face(m, p, t);
        kit.add("wall unweathered", m);
        kit.add("mortar", beam({-1.74f, 2.90f, 0.004f}, {1.74f, 2.08f, 0.004f}, 0.018f, 0.055f));
        Rng rng(9395);
        for (float x = -1.5f; x < 1.6f; x += 0.75f) box(kit, "wood dark", {x - 0.05f, 2.66f - 0.236f * (x + 1.7f), -0.01f}, {x + 0.05f, 2.76f - 0.236f * (x + 1.7f), 0.006f + rng.in(0, 0.03f)});       // ends of rafters that somebody has sawn off
    });
}

int pipe_bracket()
{
    static int made = -1;
    if (made >= 0) return made;
    made = once("pipe bracket", [](Kit& kit) { box(kit, "iron", {-0.075f, -0.018f, -0.09f}, {0.075f, 0.018f, 0.062f}); });
    file().leaves_streaks(made, {{{0, -0.02f, -0.09f}, 0.10f, 3.2f, 0.55f}});
    return made;
}

int boat()
{
    return once("boat", [](Kit& kit) {
        // Its hull, from the stern at u = 0 to the bow.
        const auto wide = [](float u) { return 0.86f * std::pow(std::max(1 - std::pow(u, 3.2f), 0.0f), 0.6f) + 0.02f; };
        const auto keel = [](float u) { return 0.52f + 0.42f * std::pow(u, 3.5f); };
        const auto rail = [](float u) { return 1.18f + 0.22f * u * u; };
        kit.add("enamel", finish(sheet(16, 12, [&](float u, float v) {
            const float a = 2 * v - 1, side = std::copysign(std::pow(std::abs(a), 0.62f), a), up = std::pow(std::abs(a), 2.4f);
            return vec3(-2.2f + 4.4f * u, glm::mix(keel(u), rail(u), up), wide(u) * side);
        }, [](float u, float v) { return vec2(u, v); }), 70));
        MeshData stern;
        for (int i = 0; i < 12; ++i) {
            const auto on = [&](float v) { const float a = 2 * v - 1; return vec3(-2.2f, glm::mix(keel(0), rail(0), std::pow(std::abs(a), 2.4f)), wide(0) * std::copysign(std::pow(std::abs(a), 0.62f), a)); };
            triangle(stern, {-2.2f, 1.16f, 0}, on(static_cast<float>(i) / 12), on(static_cast<float>(i + 1) / 12), {0, 0}, {1, 0}, {0, 1});
        }
        flat_normals(stern);
        kit.add("enamel", stern);
        // The cover hangs over the rail and lies on a pole along the middle, with folds between its ropes.
        for (const float side : {1.0f, -1.0f}) {
            kit.add("cover blue", finish(sheet(40, 10, [&](float u, float v) {
                const float w = side > 0 ? v : 1 - v, x = -2.32f + 4.72f * u, along = std::clamp((x + 2.2f) / 4.4f, 0.0f, 1.0f), over = std::abs(2 * w - 1), sign = w < 0.5f ? -1.0f : 1.0f;
                const float out = (wide(along) + 0.05f) * std::min(over / 0.72f, 1.0f), drop = std::max(over - 0.72f, 0.0f) / 0.28f;
                const float top = glm::mix(rail(along) + 0.36f * ramp(-0.02f, 0.16f, along) * std::pow(std::max(1 - along * along * along, 0.0f), 0.5f) + 0.03f, rail(along) + 0.025f, std::pow(std::min(over / 0.72f, 1.0f), 1.3f));
                const float fold = 0.022f * std::sin(26 * x + 3 * sign) * std::min(over / 0.72f, 1.0f) * (0.4f + drop);
                return vec3(x, top - 0.26f * drop + 0.012f * noise2({5 * x, 9 * w}, 0, 0, 9397), sign * (out + 0.02f * drop + fold) + 0.001f * side);
            }, [](float u, float v) { return vec2(4 * u, 2 * v); }), 70));
        }
        // What it stands on.
        for (const float z : {-0.42f, 0.42f}) kit.add("zinc", beam({-2.0f, 0.44f, z}, {1.6f, 0.44f, z}, 0.06f, 0.08f));
        kit.add("zinc", beam({1.5f, 0.44f, 0}, {3.1f, 0.42f, 0}, 0.07f, 0.08f)), kit.add("zinc", beam({1.55f, 0.44f, -0.45f}, {1.55f, 0.44f, 0.45f}, 0.06f, 0.07f)), kit.add("zinc", beam({-0.7f, 0.36f, -0.95f}, {-0.7f, 0.36f, 0.95f}, 0.06f, 0.06f));
        for (const float x : {-1.4f, 0.9f}) box(kit, "wood dark", {x - 0.06f, 0.48f, -0.5f}, {x + 0.06f, keel((x + 2.2f) / 4.4f) + 0.05f, 0.5f}, mat4(1), true);
        const MeshData wheel = finish(::turned({{0, 0.03f, true}, {0.15f, 0.03f, true}, {0.17f, 0.0f}, {0.27f, 0.01f}, {0.285f, 0.05f}, {0.285f, 0.11f}, {0.27f, 0.15f}, {0.17f, 0.16f}, {0.15f, 0.13f, true}, {0, 0.13f, true}}, 20, 1, 1, 1), 40);
        for (const float s : {-1.0f, 1.0f}) kit.add("rubber", wheel, at(-0.7f, 0.285f, s * 1.0f) * glm::rotate(mat4(1), kPi / 2, vec3(1, 0, 0)) * at(0, -0.08f, 0));
        box(kit, "wood grey", {2.85f, 0, -0.10f}, {3.05f, 0.38f, 0.10f}, mat4(1), true);
    });
}

// Letters that nobody can read: lines from corner to corner in a box of one by one, from its upper left.
void paint_old_sign()
{
    constexpr int kWide = 1024, kHigh = 696;
    using Line = std::vector<vec2>;
    static const std::vector<Line> letters[] = {{{{0.1f, 1}, {0.1f, 0.4f}, {0.5f, 0}, {0.9f, 0.4f}, {0.9f, 1}}, {{0.5f, 0.5f}, {0.5f, 0.78f}}}, {{{0.05f, 0}, {0.95f, 0}}, {{0.5f, 0}, {0.5f, 0.55f}, {0.1f, 1}}, {{0.5f, 0.55f}, {0.9f, 1}}},
                                                {{{0.15f, 0}, {0.15f, 1}, {0.85f, 1}}, {{0.15f, 0.5f}, {0.65f, 0.5f}, {0.85f, 0.1f}}}, {{{0.9f, 0}, {0.1f, 0.28f}, {0.9f, 0.62f}, {0.1f, 1}}, {{0.75f, 1}, {0.9f, 1}}}};
    const auto to_line = [](vec2 p, const Line& line) {
        float best = 1e9f;
        for (size_t i = 0; i + 1 < line.size(); ++i) { const vec2 way = line[i + 1] - line[i], off = p - line[i]; best = std::min(best, glm::length(off - way * std::clamp(glm::dot(off, way) / glm::dot(way, way), 0.0f, 1.0f))); }
        return best;
    };
    std::vector<uint8_t> rgba(static_cast<size_t>(kWide) * kHigh * 4);
    share_work(kHigh, work_threads(), [&](uint32_t row) {
        for (int column = 0; column < kWide; ++column) {
            const vec2 p = vec2(static_cast<float>(column) + 0.5f, static_cast<float>(row) + 0.5f) * (5.0f / kWide);        // metres
            const vec3 cream(0.52f, 0.45f, 0.31f), red(0.38f, 0.055f, 0.035f), blue(0.035f, 0.075f, 0.165f);
            vec3 color = cream;
            float thick = 0.10f;                                    // two layers last longer than one
            // An umbrella, for the lane behind these houses.
            const vec2 u = p - vec2(1.32f, 1.62f);
            const float r = glm::length(u * vec2(1, 1.12f)), a = std::atan2(-u.y, u.x), lobes = 0.11f * std::abs(std::sin(4 * a));
            if (u.y < 0 && r < 1.0f && u.y < -0.02f - lobes * r) color = std::fmod(a * 4 / kPi, 2.0f) < 1 ? red : cream, thick = 0.2f;
            if (u.y < 0 && std::abs(r - 1.0f) < 0.028f) color = blue, thick = 0.2f;
            if (to_line(p, {{1.32f, 1.55f}, {1.32f, 2.72f}, {1.24f, 2.86f}, {1.10f, 2.86f}, {1.03f, 2.74f}}) < 0.038f) color = blue, thick = 0.2f;
            for (int i = 0; i < 4; ++i) {
                const vec2 in = (p - vec2(2.62f + 0.56f * static_cast<float>(i), 0.72f)) / vec2(0.44f, 1.0f);
                if (in.x > -0.3f && in.x < 1.3f && in.y > -0.2f && in.y < 1.2f) for (const Line& line : letters[i]) if (to_line(in * vec2(0.44f, 1), [&] { Line l = line; for (vec2& q : l) q.x *= 0.44f; return l; }()) < 0.052f) color = blue, thick = 0.22f;
            }
            if (p.x > 2.55f && p.x < 4.75f && p.y > 2.08f && p.y < 2.62f) {
                color = red, thick = 0.2f;
                for (int i = 0; i < 7; ++i) {
                    const vec2 in = (p - vec2(2.72f + 0.28f * static_cast<float>(i), 2.20f)) / 0.27f;
                    if (in.x > 0 && in.x < 0.85f) for (const Line& line : letters[(i * 3 + 1) % 4]) if (to_line(in, [&] { Line l = line; for (vec2& q : l) q.x *= 0.7f; return l; }()) < 0.085f) color = cream;
                }
            }
            const float border = std::min({p.x, 5.0f - p.x, p.y, 3.4f - p.y});
            if (border > 0.10f && border < 0.16f) color = blue, thick = 0.2f;
            // Sun has bleached it, rain has washed it off from below, and it falls off in flakes.
            const vec2 uv = p / 5.0f;
            const float broad = fbm2(uv * 5.0f, 5, 5, 4, 9396), fine = fbm2(uv * 44.0f, 44, 44, 4, 9397), run = noise2({p.x / 0.16f, p.y / 2.6f}, 0, 0, 9398);
            const float left = 0.36f + thick + 0.55f * broad + 0.34f * fine + 0.16f * run - 0.16f * p.y / 3.4f + 0.10f * std::min(border / 0.3f, 1.0f);
            color = glm::mix(color, vec3(0.34f, 0.32f, 0.29f), std::clamp(0.34f + 0.4f * broad, 0.15f, 0.65f)) * (0.92f + 0.2f * fine);
            const size_t i = 4 * (static_cast<size_t>(row) * kWide + static_cast<size_t>(column));
            for (size_t k = 0; k < 3; ++k) rgba[i + k] = byte(to_srgb(color[static_cast<int>(k)]));
            rgba[i + 3] = byte(std::clamp((left - 0.40f) * 9 + 0.5f, 0.0f, 1.0f));
        }
    });
    save("land_sign.png", kWide, kHigh, rgba);
}

}   // namespace land
