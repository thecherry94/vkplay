// The houses along the lane: walls with holes, windows, copings, and what
// closes the streets at their ends.
#include "alley.h"

#include <algorithm>
#include <cmath>

namespace alley {

using glm::mat4, glm::vec2, glm::vec3;

void house(const char* name, const House& h)
{
    std::vector<float> also_x, also_y;
    for (const Hole& hole : h.holes) also_x.insert(also_x.end(), {hole.x0, hole.x1}), also_y.insert(also_y.end(), {hole.y0, hole.y1});
    if (h.foot) also_y.push_back(0.8f);
    if (h.paint) also_x.insert(also_x.end(), {h.painted.x0, h.painted.x1}), also_y.insert(also_y.end(), {h.painted.y0, h.painted.y1});
    const auto unique = [](std::vector<float> v) {   // holes that share an edge must not make a cell without width
        std::sort(v.begin(), v.end());
        v.erase(std::unique(v.begin(), v.end(), [](float a, float b) { return b - a < 1e-3f; }), v.end());
        return v;
    };
    const auto xs = steps(h.x0, h.x1, 0.8f, unique(also_x)), ys = steps(rng.in(-0.28f, -0.2f), h.height, 0.8f, unique(also_y));
    MeshData wall = wall_panel(xs, ys, [&](int i, int j) {
        const float x = (xs[i] + xs[i + 1]) / 2, y = (ys[j] + ys[j + 1]) / 2;
        return std::none_of(h.holes.begin(), h.holes.end(), [&](const Hole& o) { return x > o.x0 && x < o.x1 && y > o.y0 && y < o.y1; });
    }, 0.30f, 0.012f, h.uv);
    const uint32_t seed = rng.next();
    displace(wall, [&](vec3 p) { return vec3(0, 0, 0.006f * noise3(vec3(p.x, p.y, 0) * 0.9f, seed)); });
    Parts parts;
    put(parts, h.wall, wall, at(0, 0, -0.15f));
    // Moves a piece of the front into a material of its own; its vertices stay, so no seam shows.
    const auto own_material = [&](const char* material, const Hole& piece) -> MeshData& {
        MeshData rest = parts[0].mesh, moved = rest;
        rest.indices.clear(), moved.indices.clear();
        const MeshData& all = parts[0].mesh;
        for (size_t i = 0; i < all.indices.size(); i += 3) {
            const auto p = [&](size_t k) { return all.vertices[all.indices[i + k]].position; };
            const vec3 m = (p(0) + p(1) + p(2)) / 3.0f;
            std::vector<uint32_t>& to = m.x > piece.x0 && m.x < piece.x1 && m.y > piece.y0 && m.y < piece.y1 && m.z > -0.02f ? moved.indices : rest.indices;
            to.insert(to.end(), {all.indices[i], all.indices[i + 1], all.indices[i + 2]});
        }
        parts[0].mesh = rest;
        parts.push_back({material, moved});
        return parts.back().mesh;
    };
    if (h.foot) own_material(h.foot, {h.x0 - 1, h.x1 + 1, -1.0f, 0.8f});
    if (h.paint) {
        for (Vertex& v : own_material(h.paint, h.painted).vertices) v.uv = {(v.position.x - h.painted.x0) / (h.painted.x1 - h.painted.x0), (h.painted.y1 - v.position.y) / (h.painted.y1 - h.painted.y0)};
    }
    // The coping, and a gutter pipe's worth of shadow below it.
    const float middle = (h.x0 + h.x1) / 2, w = h.x1 - h.x0;
    put(parts, "kerb", box({w - 0.02f - rng.in(0.0f, 0.02f), 0.13f, 0.52f}, 0.012f, 2.0f), at(middle, h.height + 0.03f, -0.13f + rng.in(-0.01f, 0.0f)));
    put(parts, "kerb", box({w - 0.03f, 0.05f, 0.10f}, 0.008f, 2.0f), at(middle, h.height - 0.10f, 0.03f));
    const float low = 3.05f + rng.in(0.0f, 0.06f), high = h.height - 0.05f;
    put(parts, h.wall, box({w - 0.05f - rng.in(0.0f, 0.03f), high - low, 3.0f}, 0.01f, h.uv), at(middle, (low + high) / 2, -1.82f));
    file.object(name, parts, h.place);
}

void window(const mat4& where, const Hole& hole, Pane pane, const char* frame, int columns, int rows, bool sill, bool clear)
{
    const float w = hole.x1 - hole.x0, h = hole.y1 - hole.y0;
    Parts parts;
    for (float y : {-1.0f, 1.0f}) put(parts, frame, box({w + 0.02f, 0.06f, 0.07f}, 0.005f), at(0, y * (h / 2 - 0.022f), -0.115f));
    for (float x : {-1.0f, 1.0f}) put(parts, frame, box({0.06f, h - 0.03f, 0.066f}, 0.005f), at(x * (w / 2 - 0.022f), 0, -0.115f));
    for (int i = 1; i < columns; ++i) put(parts, frame, box({0.034f, h - 0.04f, 0.05f}, 0.004f), at(w * (static_cast<float>(i) / static_cast<float>(columns) - 0.5f), 0, -0.113f));
    for (int i = 1; i < rows; ++i) put(parts, frame, box({w - 0.04f, 0.030f, 0.046f}, 0.004f), at(0, h * (static_cast<float>(i) / static_cast<float>(rows) - 0.5f), -0.112f));
    const float back = clear ? -0.302f : -0.165f;             // the house itself is solid from 0.32 m on
    put(parts, "glass dark", box({w + 0.04f, h + 0.04f, 0.02f}, 0.002f), at(0, 0, back));
    if (clear) {
        put(parts, "pane", picture(w - 0.03f, h - 0.03f), at(0, 0, -0.120f));
        // Between the glass and the light: what people put on their window sills.
        const float sill_at = -h / 2 + 0.012f, z = -0.215f;
        put(parts, "wood dark", box({w - 0.01f, 0.024f, 0.14f}, 0.003f), at(0, -h / 2 + 0.006f, z));
        put(parts, "clay", turned({{0, 0, true}, {0.034f, 0, true}, {0.046f, 0.082f, true}, {0.049f, 0.084f}, {0.049f, 0.098f, true}, {0, 0.094f}}, 16, 1, 1, 0.2f), at(-w * 0.31f, sill_at, z));
        for (int i = 0; i < 9; ++i) {
            const float turn_by = 40.0f * static_cast<float>(i) + 13.0f * static_cast<float>(i % 3), lean = 14.0f + 6.0f * static_cast<float>(i % 4);
            put(parts, "leaf", box({0.020f, 0.15f - 0.008f * static_cast<float>(i % 5), 0.0016f}, 0.0005f), at(-w * 0.31f, sill_at + 0.085f, z) * turn_y(turn_by) * turn(lean, {1, 0, 0}) * at(0, 0.075f, 0));
        }
        put(parts, "porcelain blue", turned({{0, 0, true}, {0.030f, 0, true}, {0.045f, 0.05f}, {0.040f, 0.10f}, {0.017f, 0.15f}, {0.022f, 0.19f, true}, {0, 0.185f}}, 18, 2, 1, 0.2f), at(w * 0.12f, sill_at, z + 0.01f));
        put(parts, "glass green", turned({{0, 0, true}, {0.032f, 0, true}, {0.033f, 0.01f}, {0.033f, 0.14f}, {0.012f, 0.19f}, {0.012f, 0.24f, true}, {0, 0.24f}}, 14, 2, 1, 0.2f), at(w * 0.29f, sill_at, z - 0.01f));
    }
    if (pane != Pane::Dark) {
        const int k = static_cast<int>(pane) - 1;
        const vec2 corner(static_cast<float>(k % 2) * 0.5f, static_cast<float>(k / 2) * 0.5f);
        put(parts, pane == Pane::Blind ? "window cold" : "window warm", picture(w - 0.05f, h - 0.05f, corner + 0.008f, corner + 0.492f), at(0, 0, back + 0.0115f));
    }
    if (sill) put(parts, "kerb", box({w + 0.18f, 0.055f, 0.20f}, 0.008f, 2.0f), at(0, -h / 2 - 0.020f, 0.005f));
    file.object("window", parts, where * at((hole.x0 + hole.x1) / 2, (hole.y0 + hole.y1) / 2, 0));
    if (sill) file.leaves_streaks(file.mesh_count - 1, {{{0, -h / 2 - 0.0475f, 0}, w / 2 + 0.09f, 1.7f}});      // the dust of the glass runs off it
}

namespace {

// Holes given by z, for a wall on either side.
Hole along(int side, float z0, float z1, float y0, float y1) { return side > 0 ? Hole{z0, z1, y0, y1} : Hole{-z1, -z0, y0, y1}; }

struct Opening {
    Hole hole;
    Pane pane;
    int columns = 2, rows = 2;
    bool clear = false;
};
void house_with_windows(const char* name, House h, const std::vector<Opening>& openings, const char* frame)
{
    for (const Opening& o : openings) h.holes.push_back(o.hole);
    house(name, h);
    for (const Opening& o : openings) window(h.place, o.hole, o.pane, frame, o.columns, o.rows, true, o.clear);
}

void bars(const mat4& place, const Hole& h)   // before a window at the height of passers-by
{
    Parts parts;
    const float mid = (h.x0 + h.x1) / 2, w = h.x1 - h.x0;
    const int count = static_cast<int>(w / 0.11f);
    for (int i = 0; i <= count; ++i) put(parts, "stair paint", rod({h.x0 + w * static_cast<float>(i) / static_cast<float>(count), h.y0 - 0.02f, 0.075f}, {h.x0 + w * static_cast<float>(i) / static_cast<float>(count), h.y1 + 0.04f, 0.075f}, 0.008f, 6));
    for (float y : {h.y0 + 0.06f, h.y1 - 0.06f}) {
        put(parts, "stair paint", box({w + 0.08f, 0.030f, 0.010f}, 0.002f), at(mid, y, 0.075f));
        for (float x : {h.x0 - 0.03f, h.x1 + 0.03f}) put(parts, "stair paint", box({0.026f, 0.026f, 0.09f}, 0.003f), at(x, y, 0.036f));
    }
    file.object("window bars", parts, place);
}

void left_side()
{
    bars(on_wall(-1, 0), along(-1, 3.55f, 4.75f, 1.25f, 2.35f));
    house_with_windows("plaster house", {on_wall(-1, 0), -kNearEnd - 0.1f, 0.82f, 9.4f, "plaster", 2.6f, {}, "plaster foot"},
                       {{along(-1, 3.55f, 4.75f, 1.25f, 2.35f), Pane::Curtain, 3, 2, true}, {along(-1, 3.0f, 3.9f, 3.5f, 4.8f), Pane::Dark}, {along(-1, 0.4f, 1.3f, 3.5f, 4.8f), Pane::Lamp}, {along(-1, 0.4f, 1.3f, 6.3f, 7.6f), Pane::Dark}, {along(-1, 3.0f, 3.9f, 6.3f, 7.6f), Pane::Dark}},
                       "wood dark");
    // The bar: its lower holes belong to shops.cpp.
    house_with_windows("bar house", {on_wall(-1, 0, 0, 0.12f), 0.76f, 6.34f, 7.7f, "render", 3.0f, {{1.25f, 4.75f, 1.013f, 2.25f}, {5.02f, 5.90f, 0.06f, 2.25f}}},
                       {{along(-1, -2.75f, -1.35f, 3.75f, 4.95f), Pane::Paper, 4, 3, true}, {along(-1, -5.45f, -4.05f, 3.75f, 4.95f), Pane::Dark, 4, 3}, {along(-1, -3.0f, -1.9f, 5.95f, 6.85f), Pane::Dark}, {along(-1, -5.3f, -4.2f, 5.95f, 6.85f), Pane::Dark}},
                       "wood dark");
    house_with_windows("stair house", {on_wall(-1, 0, 0, 0.02f), 6.26f, 11.34f, 10.4f, "brick red", 1.25f, {{9.30f, 10.20f, 3.20f, 5.25f}}, "brick red foot", kAdvert, "advert"},
                       {{along(-1, -8.3f, -7.3f, 3.9f, 5.3f), Pane::Dark}, {along(-1, -8.3f, -7.3f, 6.7f, 8.1f), Pane::Dark}, {along(-1, -10.6f, -9.6f, 6.7f, 8.1f), Pane::Curtain}}, "steel dark");
    house_with_windows("corner house left", {on_wall(-1, 0, 0, 0.16f), 11.26f, 15.96f, 8.6f, "concrete", 2.4f, {}},
                       {{along(-1, -13.2f, -12.2f, 3.6f, 4.9f), Pane::Dark}, {along(-1, -15.3f, -14.3f, 3.6f, 4.9f), Pane::Blind}, {along(-1, -13.2f, -12.2f, 6.2f, 7.5f), Pane::Dark}, {along(-1, -15.3f, -14.3f, 6.2f, 7.5f), Pane::Dark}}, "steel dark");
}

void right_side()
{
    house_with_windows("brick house", {on_wall(1, 0), -3.96f, kNearEnd + 0.1f, 8.8f, "brick dark", 1.9f, {{1.55f, 4.15f, 0.06f, 2.55f}}, "brick dark foot"},
                       {{along(1, -3.2f, -2.2f, 3.7f, 5.1f), Pane::Dark}, {along(1, -0.6f, 0.4f, 3.7f, 5.1f), Pane::Dark}, {along(1, 2.4f, 3.4f, 3.7f, 5.1f), Pane::Dark}, {along(1, -3.2f, -2.2f, 6.4f, 7.7f), Pane::Dark}, {along(1, -0.6f, 0.4f, 6.4f, 7.7f), Pane::Blind}, {along(1, 2.4f, 3.4f, 6.4f, 7.7f), Pane::Dark}},
                       "steel dark");
    house_with_windows("mender's house", {on_wall(1, 0, 0, 0.10f), -9.64f, -3.86f, 7.6f, "render", 3.0f, {{-7.60f, -5.00f, 0.62f, 2.35f}, {-8.95f, -8.00f, 0.06f, 2.32f}}},
                       {{along(1, -5.9f, -5.0f, 3.9f, 5.2f), Pane::Curtain, 2, 2, true}, {along(1, -8.6f, -7.7f, 3.9f, 5.2f), Pane::Dark}, {along(1, -5.9f, -5.0f, 6.0f, 7.0f), Pane::Dark}, {along(1, -8.6f, -7.7f, 6.0f, 7.0f), Pane::Dark}}, "wood dark");
    house_with_windows("tiled house", {on_wall(1, 0, 0, 0.0f), -15.96f, -9.56f, 11.2f, "tiles", 1.27f, {{-11.60f, -10.60f, 0.06f, 2.30f}, {-15.20f, -12.60f, 0.06f, 2.60f}}},
                       {{along(1, -11.6f, -10.4f, 3.7f, 5.0f), Pane::Blind}, {along(1, -14.6f, -13.4f, 3.7f, 5.0f), Pane::Dark}, {along(1, -11.6f, -10.4f, 6.4f, 7.7f), Pane::Dark}, {along(1, -14.6f, -13.4f, 6.4f, 7.7f), Pane::Dark}, {along(1, -11.6f, -10.4f, 9.0f, 10.2f), Pane::Dark}},
                       "steel dark");
}

void ends()
{
    // Behind the camera: a brick wall, before it a fence of iron sheets with a gate.
    const mat4 near_end = at(0, 0, kNearEnd) * turn_y(180);
    house_with_windows("near end", {near_end, -2.7f, 2.7f, 7.0f, "brick dark", 1.9f, {}}, {{{-0.2f, 1.1f, 3.9f, 5.2f}, Pane::Paper, 3, 2}}, "wood dark");
    Parts parts;
    for (int i = 0; i < 6; ++i) put(parts, "iron sheet", rounded_box({0.90f, 2.6f, 0.03f}, 0.004f, {1.8f, Grain::None, anywhere()}), at(-2.0f + 0.80f * static_cast<float>(i), 1.42f, 0.10f + (i % 2 ? 0.032f : 0.0f)) * turn(rng.in(-0.6f, 0.6f), {0, 0, 1}));
    for (float y : {0.5f, 2.2f}) put(parts, "wood dark", plank({4.36f, 0.10f, 0.05f}), at(0, y, 0.165f));
    file.object("fence", parts, near_end);

    // The far side of the cross street. The shop front in the middle is in signs.cpp.
    const mat4 far_side = at(0, 0, kFarWall);
    house("far house middle", {far_side, -3.3f, 3.3f, 7.4f, "tiles", 1.27f, {{-2.45f, 2.45f, 0.35f, 2.75f}}});
    const auto far_house = [&](const char* name, float x0, float x1, float height, const char* wall, float uv, float back, std::vector<Opening> openings) {
        house_with_windows(name, {far_side * at(0, 0, back), x0, x1, height, wall, uv, {}}, openings, "steel dark");
    };
    far_house("far house left", -kCross - 0.2f, -3.26f, 9.8f, "brick red", 1.25f, -0.09f,
              {{{-5.4f, -4.4f, 3.6f, 5.0f}, Pane::Lamp}, {{-7.6f, -6.6f, 3.6f, 5.0f}, Pane::Dark}, {{-5.4f, -4.4f, 6.4f, 7.8f}, Pane::Dark}, {{-7.6f, -6.6f, 6.4f, 7.8f}, Pane::Curtain}, {{-9.8f, -8.8f, 3.6f, 5.0f}, Pane::Dark}});
    far_house("far house right", 3.26f, kCross + 0.2f, 8.5f, "concrete", 2.4f, -0.06f,
              {{{4.4f, 5.4f, 3.6f, 5.0f}, Pane::Dark}, {{6.6f, 7.6f, 3.6f, 5.0f}, Pane::Paper}, {{4.4f, 5.4f, 6.2f, 7.6f}, Pane::Blind}, {{8.8f, 9.8f, 3.6f, 5.0f}, Pane::Dark}});
    // The near side of the cross street, seen by whoever turns round there.
    const mat4 near_side = at(0, 0, kMouth) * turn_y(180);
    house("cross house left", {near_side, 2.37f, kCross + 0.2f, 8.36f, "concrete", 2.4f, {}});
    house("cross house right", {near_side, -kCross - 0.2f, -2.21f, 10.95f, "tiles", 1.27f, {}});
    // Both ends of the cross street.
    for (int s : {-1, 1}) {
        house("cross street end", {at(static_cast<float>(s) * kCross, 0, (kMouth + kFarWall) / 2) * turn_y(-90.0f * static_cast<float>(s)), -3.1f, 3.1f, 7.9f, "brick dark", 1.9f, {}});
    }
}

}   // namespace

void houses()
{
    left_side();
    right_side();
    ends();
}

}   // namespace alley
