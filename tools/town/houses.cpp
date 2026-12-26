// The houses: walls made to measure, with holes where the parts go.
//
// What a house is made of is decided by its style, and a style only knows what belongs together: an old wooden house has two
// floors, laths before its windows and a roof of tiles, flats have balconies one above the other and tanks on a flat roof. Which
// of the possible walls, shops and signs it gets is chance, but chance that remembers: nothing that stands within a few houses
// is taken again.
#include "town.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <format>

namespace town {

using glm::vec4;

int house_count = 0;
std::vector<ShopPlaced> shops_placed;

namespace {

struct Wall {
    const char* front;
    float uv;                                           // metres that its texture covers
    const char* foot;                                   // the same, splashed by the street, up to 0.8 m
    const char* side;                                   // the cheaper wall that only neighbours and birds see
    float side_uv;
};
constexpr Wall kWalls[] = {
    {"plaster", 2.6f, "plaster foot", "stucco grey", 2.8f},  {"brick red", 1.25f, "brick red foot", "render dark", 3.0f}, {"tiles", 1.27f, nullptr, "concrete", 2.4f},          {"cedar dark", 1.13f, nullptr, "cedar grey", 1.13f},
    {"concrete", 2.4f, nullptr, "concrete", 2.4f},           {"stucco ochre", 2.8f, nullptr, "stucco grey", 2.8f}, {"tiles brown", 1.27f, nullptr, "render dark", 3.0f}, {"brick dark", 1.9f, "brick dark foot", "concrete dark", 2.4f},
    {"stucco green", 2.8f, nullptr, "render", 3.0f},         {"tiles cream", 1.27f, nullptr, "stucco white", 2.8f},       {"cedar", 1.13f, nullptr, "cedar grey", 1.13f},           {"stucco white", 2.8f, nullptr, "stucco grey", 2.8f},
    {"concrete light", 2.4f, nullptr, "concrete", 2.4f},     {"tiles blue", 1.27f, nullptr, "concrete dark", 2.4f},       {"stucco blue", 2.8f, nullptr, "render", 3.0f},          {"brick brown", 1.9f, "brick dark foot", "render", 3.0f},
    {"iron blue", 1.8f, nullptr, "stucco grey", 2.8f},        {"stucco rose", 2.8f, nullptr, "stucco grey", 2.8f}};

struct Style {
    std::vector<int> walls;
    std::vector<Opening> openings;                      // the usual one first
    int least, most;                                    // floors
    bool tiles;                                         // a gable of tiles, otherwise a flat roof
    std::vector<OnRoof> things;
};
const Style& style(int number)
{
    static const std::vector<Style> all = {
        {{3, 10, 0, 5, 11, 17}, {Opening::Lattice, Opening::Narrow, Opening::Sliding}, 2, 2, true, {OnRoof::Antenna}},
        {{2, 4, 9, 13, 8, 12, 6}, {Opening::Tall, Opening::Sliding, Opening::Narrow}, 3, 6, false, {OnRoof::Stairhouse, OnRoof::Cisterns, OnRoof::Coolers, OnRoof::Laundry, OnRoof::Antenna, OnRoof::Dish, OnRoof::Garden, OnRoof::Terrace, OnRoof::Pipes}},
        {{0, 1, 5, 7, 8, 11, 15, 17, 14, 16}, {Opening::Sliding, Opening::Caged, Opening::Narrow}, 2, 4, false, {OnRoof::Shed, OnRoof::Tank, OnRoof::Garden, OnRoof::Laundry, OnRoof::Vents, OnRoof::Antenna, OnRoof::Dish, OnRoof::Skylight, OnRoof::Skylight, OnRoof::Terrace, OnRoof::Terrace, OnRoof::Stairhouse, OnRoof::Pipes}},
        {{4, 6, 9, 12, 13, 2}, {Opening::Strip, Opening::Narrow, Opening::Sliding}, 4, 6, false, {OnRoof::Billboard, OnRoof::Stairhouse, OnRoof::Coolers, OnRoof::Coolers, OnRoof::Vents, OnRoof::Tank, OnRoof::Pipes}}};
    return all[static_cast<size_t>(number) % all.size()];
}

constexpr float kGround = 3.72f, kFloorHigh = 2.85f, kThick = 0.30f, kParapet = 0.85f;
constexpr float kLap = 0.08f;                           // so far do the walls behind reach into the front's: who looks along a wall must find no slit

// ---- Chance that remembers ---------------------------------------------------------------

// book-begin: fresh
struct Taken {
    vec2 at;
    int what;
};
std::vector<Taken> taken_signs, taken_shops, taken_fronts, taken_walls;
// One of `count`, not taken within so many metres; if all are, the one that is farthest away.
int fresh(std::vector<Taken>& all, vec2 at, int count, float within, const std::function<int(int)>& name = [](int i) { return i; })
{
    const int first = static_cast<int>(dice.next() % static_cast<uint32_t>(count));
    int best = name(first);
    float farthest = -1;
    for (int k = 0; k < count; ++k) {
        const int what = name((first + k) % count);
        float closest = 1e9f;
        for (const Taken& t : all) if (t.what == what) closest = std::min(closest, glm::distance(t.at, at));
        if (closest > farthest) farthest = closest, best = what;
        if (closest > within) break;
    }
    all.push_back({at, best});
    return best;
}
// book-end: fresh

vec2 on_plan(const mat4& place) { return {place[3].x, place[3].z}; }
bool roll(float chance) { return dice.unit() < chance; }

// ---- A wall with holes ---------------------------------------------------------------------

// Its front in as few rectangles as the holes allow, the insides of the holes, and its two ends. The back is left out, but
// for what stands above `roof`, where somebody on the flat roof behind it can see it.
// book-begin: wall
void wall_with_holes(Parts& parts, const Wall& wall, float width, float height, float roof, const std::vector<Hole>& holes, const mat4& where)
{
    std::vector<float> xs = {-width / 2, width / 2}, ys = {-0.15f, height};
    if (wall.foot) ys.push_back(0.8f);
    for (const Hole& h : holes) xs.insert(xs.end(), {h.x0, h.x1}), ys.insert(ys.end(), {h.y0, h.y1});
    for (std::vector<float>* v : {&xs, &ys}) {
        std::sort(v->begin(), v->end());
        v->erase(std::unique(v->begin(), v->end(), [](float a, float b) { return b - a < 0.004f; }), v->end());
    }
    const auto solid = [&](size_t i, size_t j) {
        const float x = (xs[i] + xs[i + 1]) / 2, y = (ys[j] + ys[j + 1]) / 2;
        return std::ranges::none_of(holes, [&](const Hole& h) { return x > h.x0 && x < h.x1 && y > h.y0 && y < h.y1; });
    };
    const vec2 shift = anywhere();
    const auto rectangle = [&](MeshData& to, vec3 corner, vec3 across, vec3 up) {
        append(to, sheet(1, 1, [=](float u, float v) { return corner + across * u + up * v; }, [&](float u, float v) {
            const vec3 p = corner + across * u + up * v;
            return shift + vec2(p.x - p.z, -p.y) / wall.uv;
        }));
    };
    MeshData high, low;
    for (size_t j = 0; j + 1 < ys.size(); ++j) {
        MeshData& to = wall.foot && ys[j + 1] < 0.81f ? low : high;
        for (size_t i = 0; i + 1 < xs.size();) {
            size_t end = i;
            while (end + 1 < xs.size() && solid(end, j)) ++end;
            if (end > i) rectangle(to, {xs[i], ys[j], 0}, {xs[end] - xs[i], 0, 0}, {0, ys[j + 1] - ys[j], 0});
            i = std::max(end, i + 1);
        }
    }
    for (const Hole& h : holes) {
        const float w = h.x1 - h.x0, up = h.y1 - h.y0;
        rectangle(high, {h.x0, h.y0, 0}, {0, 0, -kThick}, {0, up, 0}), rectangle(high, {h.x1, h.y0, -kThick}, {0, 0, kThick}, {0, up, 0});
        rectangle(high, {h.x0, h.y0, 0}, {w, 0, 0}, {0, 0, -kThick}), rectangle(high, {h.x0, h.y1, -kThick}, {w, 0, 0}, {0, 0, kThick});
    }
    const float all = height + 0.15f;
    rectangle(high, {width / 2, -0.15f, 0}, {0, 0, -kThick}, {0, all, 0}), rectangle(high, {-width / 2, -0.15f, -kThick}, {0, 0, kThick}, {0, all, 0});
    rectangle(high, {-width / 2, height, 0}, {width, 0, 0}, {0, 0, -kThick});
    if (roof < height) rectangle(high, {width / 2, roof - 0.03f, -kThick}, {-width, 0, 0}, {0, height - roof + 0.03f, 0});
    put(parts, wall.front, std::move(high), where);
    if (!low.indices.empty()) put(parts, wall.foot, std::move(low), where);
}
// book-end: wall

// Only the vertices that are used: splitting a mesh leaves the others behind.
MeshData packed(const MeshData& m)
{
    MeshData out;
    std::vector<uint32_t> number(m.vertices.size(), ~0u);
    for (const uint32_t i : m.indices) {
        if (number[i] == ~0u) number[i] = static_cast<uint32_t>(out.vertices.size()), out.vertices.push_back(m.vertices[i]);
        out.indices.push_back(number[i]);
    }
    return out;
}

// A window for walls that nobody comes near: on the wall, not in it.
int flat_window(int fill, int kind)
{
    return streaked(once(std::format("flat window {} {}", fill, kind), [&](Parts& parts) {
        const vec2 size = kind ? vec2(0.9f, 1.2f) : vec2(1.5f, 1.05f);
        put(parts, fill < kFirstLit ? (fill == 0 ? "glass dark" : "window unlit") : "window lit", window_picture(std::max(fill - 1, 0), size.x, size.y), at(0, 0, 0.012f));
        for (float s : {-1.0f, 1.0f}) {
            put(parts, "steel dark", cuboid({0.05f, size.y + 0.044f, 0.05f}), at(s * size.x / 2, 0, 0.02f));
            put(parts, "steel dark", cuboid({size.x, 0.05f, 0.048f}), at(0, s * size.y / 2, 0.0195f));
        }
        if (!kind) put(parts, "steel dark", cuboid({0.04f, size.y, 0.03f}), at(0, 0, 0.018f));
        put(parts, "kerb", cuboid({size.x + 0.16f, 0.05f, 0.14f}, 2.0f), at(0, -size.y / 2 - 0.04f, 0.05f));
    }), {{{0, kind ? -0.665f : -0.590f, 0}, kind ? 0.53f : 0.83f, 1.6f}});
}
int any_fill(bool rooms = true)
{
    static std::deque<int> last;
    int fill = 0;
    if (roll(0.36f)) {
        do fill = kFirstLit + static_cast<int>(dice.next() % static_cast<uint32_t>((rooms ? kFills : kFirstRoom) - kFirstLit)); while (std::ranges::find(last, fill) != last.end());
        last.push_back(fill);
        if (last.size() > 7) last.pop_front();
    } else fill = roll(0.45f) ? 0 : 1 + static_cast<int>(dice.next() % 4);
    return fill;
}

int once_board(int number)      // 6 m x 1.5 m
{
    return once(std::format("painted wall {}", number), [&](Parts& parts) {
        put(parts, "wood dark", cuboid({6.1f, 1.6f, 0.06f}, 1.1f), at(0, 0, 0.032f));
        put(parts, "boards", board_picture(number, 6.0f, 1.5f), at(0, 0, 0.064f));
        for (float x : {-2.2f, 0.0f, 2.2f}) {
            put(parts, "steel dark", pipe({{x, 0.82f, 0.04f}, {x, 1.10f, 0.35f}, {x, 1.10f, 0.75f}, {x, 0.98f, 0.92f}}, 0.018f, 6, 3));
            const mat4 head = at(x, 0.88f, 0.96f) * turn(35, {1, 0, 0});
            put(parts, "enamel green", turned({{0.17f, 0, true}, {0.15f, 0.05f}, {0.06f, 0.13f}, {0.03f, 0.18f, true}, {0, 0.18f}}, 14, 1, 1, 1), head, 40);
            put(parts, "enamel white", turned({{0, 0.17f}, {0.055f, 0.12f}, {0.145f, 0.048f}, {0.17f, 0}}, 14, 1, 1, 1), head, 40);
            put(parts, "bulb", turned({{0, 0.006f, true}, {0.164f, 0.016f, true}, {0, 0.03f}}, 9, 1, 1, 1), head);
        }
    });
}

void bare_side(const mat4& place, float width, float height, float from)      // windows, coolers and a pipe on a cheap wall
{
    const int columns = std::max(static_cast<int>(width / 3.2f), 1);
    // High up, where neighbours leave it free: a name in letters of a metre and a half, with lamps above it.
    if (width > 6.4f && height > 12.0f && roll(0.45f)) {
        const float y = height - 2.4f;
        file().node("painted wall", once_board(fresh(taken_signs, on_plan(place), kBoards, 80, [](int i) { return 300 + i; }) - 300), place * at(0, y, 0));
        height = y - 1.0f;
    }
    for (float y = from; y + 1.0f < height; y += kFloorHigh) {
        for (int i = 0; i < columns; ++i) {
            if (roll(0.42f)) continue;
            const float x = width * ((static_cast<float>(i) + 0.5f) / static_cast<float>(columns) - 0.5f) + dice.in(-0.2f, 0.2f);
            if (roll(0.10f)) file().node("lamp", bracket_lamp(static_cast<int>(dice.next() % 2)), place * at(std::clamp(x - 1.3f, -width / 2 + 0.3f, width / 2 - 0.3f), y + 0.75f, 0));      // over a back door or a landing
            file().node("window", flat_window(roll(0.55f) ? static_cast<int>(dice.next() % 5) : kFirstLit + static_cast<int>(dice.next() % static_cast<uint32_t>(kFirstRoom - kFirstLit)), static_cast<int>(dice.next() % 2)), place * at(x, y, 0));
            if (roll(0.25f)) file().node("cooler", cooler(), place * at(std::clamp(x + 1.25f, -width / 2 + 0.5f, width / 2 - 0.6f), y - 0.1f, 0));
        }
    }
}

// ---- What stands before a house --------------------------------------------------------------

// x: along the wall; it needs `room` metres there.
void clutter(const mat4& place, float x, float room, bool bright)
{
    static std::deque<int> last;
    int what;
    do what = static_cast<int>(dice.next() % 14); while (std::ranges::find(last, what) != last.end());
    last.push_back(what);
    if (last.size() > 6) last.pop_front();
    const mat4 here = place * at(x, kPave, 0);
    const vec4 middle = here * vec4(0, 0, 0.4f, 1);
    standing.push_back({middle.x, middle.z, std::clamp(room / 2, 0.45f, 0.85f)});
    const auto thing = [&](const char* name, size_t which, float dx, float y, float z, float angle, float size = 1) { file().node(name, lane_mesh(name, which), here * at(dx, y, z) * turn_y(angle) * glm::scale(mat4(1), vec3(size))); };
    switch (what) {
    case 0: case 1:
        if (room > 1.15f) file().node("vending machine", vending(static_cast<int>(dice.next() % 4)), here * at(0, 0, 0.04f) * turn_y(dice.in(-1, 1)));
        break;
    case 2: thing("tall plant", 0, 0, 0, 0.30f, dice.in(0, 360), dice.in(0.85f, 1.2f)), thing("small plant", 0, 0.42f, 0, 0.28f, dice.in(0, 360), dice.in(0.9f, 1.3f)); break;
    case 3:
        // A stack is of one colour, some of it older; a stray one stands beside it.
        for (int i = 0, red = static_cast<int>(std::abs(place[3].z)) % 2; i < 3; ++i) {
            static constexpr const char* kStacks[2][3] = {{"crate, plastic blue, full", "crate, plastic blue, old, full", "crate, plastic blue, old"}, {"crate, plastic red", "crate, plastic red, old", "crate, plastic red"}};
            thing(kStacks[red][i], 0, 0, 0.272f * static_cast<float>(i), 0.25f, dice.in(-5, 5));
        }
        if (room > 1.0f) thing(static_cast<int>(std::abs(place[3].z) / 3) % 2 ? "crate, plastic green, full" : "crate, plastic yellow, old, full", 0, 0.50f, 0, 0.26f, dice.in(-9, 9));
        break;
    case 4: case 5:
        if (room > 1.7f) file().node("bicycle", lane_mesh("bicycle"), here * at(-0.5f, 0, 0.36f) * turn_y(dice.in(-3, 3)) * turn(-9, {1, 0, 0}));
        break;
    case 6: thing("bin", 0, 0, 0, 0.42f, dice.in(-4, 4)); if (room > 1.3f) thing("bin", 1, 0.66f, 0, 0.42f, dice.in(-4, 4)); break;
    case 7: thing("cardboard box", 1, 0, 0, 0.28f, dice.in(-8, 8)), thing("cardboard box", 3, 0.03f, 0.362f, 0.28f, dice.in(-14, 14)); break;
    case 8: thing("small plant", 0, -0.2f, 0, 0.24f, dice.in(0, 360), 1.2f), thing("small plant", 0, 0.12f, 0, 0.30f, dice.in(0, 360), 0.9f), thing("small plant", 0, 0.45f, 0, 0.22f, dice.in(0, 360), 1.05f); break;
    case 9: file().node("signboard", signboard(static_cast<int>(dice.next() % 6), bright), here * at(0, 0, 0.62f) * turn_y(dice.in(-20, 20))); break;
    case 13: if (room > 1.3f) file().node("tarpaulin", tarpaulin(static_cast<int>(dice.next() % 6)), here * at(0, 0, 0.62f) * turn_y(dice.in(-8, 8) + (roll(0.5f) ? 0.0f : 180.0f))); break;
    case 10: thing("stool", 0, 0, 0, 0.35f, 0), thing("stool", 0, 0.45f, 0, 0.38f, 30); break;
    case 11: file().node("sacks", sacks(static_cast<int>(dice.next() % 3)), here * at(0, 0, 0.42f) * turn_y(dice.in(-20, 20))); break;
    default: file().node("scooter", scooter(static_cast<int>(dice.next() % 3)), here * at(0, 0, 0.52f) * turn_y(dice.in(-12, 12) + (roll(0.5f) ? 0.0f : 180.0f))); break;
    }
}

}   // namespace

// ---- A house -----------------------------------------------------------------------------------

namespace {

struct Spot {                                           // a shop in its hole
    Front front;
    Shop shop;
    float x;
    int variant;
};

// One face of a house: shops below, windows above, and what hangs there. `low`: nothing above the ground floor.
void face(Parts& parts, const House& h, const mat4& place, const mat4& in_house, float width, float height, const std::vector<int>& shops, bool main)
{
    const Style& s = style(h.style);
    const Wall& wall = kWalls[h.wall];
    std::vector<Hole> holes;
    // The ground floor: shops side by side, the gaps between them equal.
    std::vector<Spot> spots;
    float all = 0;
    for (const int shop : shops) {
        const auto numbered = [&](int variant) { return 100 * shop + variant; };        // the like of it as far away as can be
        const int variant = fresh(taken_fronts, on_plan(place), front_variants(static_cast<Shop>(shop)), 1000, numbered) - 100 * shop;
        const Front f = front(static_cast<Shop>(shop), variant);
        if (all + f.width + 0.42f * static_cast<float>(spots.size() + 2) > width) continue;
        spots.push_back({f, static_cast<Shop>(shop), 0, variant});
        all += f.width;
    }
    const float gap = (width - all) / static_cast<float>(spots.size() + 1);
    float x = -width / 2;
    for (Spot& spot : spots) {
        x += gap;
        spot.x = x + spot.front.width / 2;
        holes.push_back({x + 0.005f, x + spot.front.width - 0.005f, 0.05f, spot.front.height});
        file().node("front", spot.front.mesh, place * at(spot.x, 0, 0));
        dress_front(place * at(spot.x, 0, 0), spot.shop, spot.variant, spot.front.width);
        x += spot.front.width;
    }
    const vec2 here = on_plan(place);
    for (const Spot& spot : spots) {
        const vec4 stand = place * vec4(spot.x + 0.8f, 0, 4.2f, 1);         // where one sees it well
        shops_placed.push_back({static_cast<int>(spot.shop), {stand.x, stand.z}, glm::degrees(std::atan2(place[2].x, place[2].z)) + 9});
        const Front& f = spot.front;
        const bool closed = spot.shop == Shop::Shutter || spot.shop == Shop::ShutterPair;
        const mat4 above = place * at(spot.x, 0, 0);
        if (f.width > 2.5f) {
            const float covers = std::min(f.width + 0.3f, width - 0.1f);
            // Closed shops and old houses have a painted board, the others that or a sign lit from behind.
            const bool old = h.style == 0, may_glow = !closed && !old;
            const int sign = fresh(taken_signs, on_plan(above), may_glow ? kBoards + kLongSigns : kBoards, 60, [](int i) { return i < kBoards ? 300 + i : 100 + i - kBoards; });
            const bool lit = sign < 300;
            if (!closed || !roll(0.5f)) file().node("fascia", fascia(sign % 100, lit, std::min(f.width, 4.2f)), above * at(0, 3.36f, 0));
            if (!closed && spot.shop != Shop::Arcade && (spot.shop == Shop::Grocer || spot.shop == Shop::Books || roll(0.55f))) {
                const int kind = old ? 5 : static_cast<int>(dice.next() % 7);
                file().node("awning", awning(kind, std::round(covers * 2) / 2), above * at(0, 3.02f, 0));
            }
            if ((spot.shop == Shop::Noodles || spot.shop == Shop::Tea) && roll(0.8f)) {
                const int count = spot.shop == Shop::Noodles ? 3 : 2;
                for (int i = 0; i < count; ++i) {
                    const mat4 hook = above * at(-f.width / 2 + 0.25f + (f.width - 0.5f) * static_cast<float>(i) / static_cast<float>(count - 1), 2.52f, 0.62f);
                    file().node("lantern", lane_mesh("lantern"), hook);
                    file().node("lantern's arm", once("lantern's arm", [](Parts& p) { put(p, "steel dark", cuboid({0.02f, 0.02f, 0.66f}), at(0, 0.03f, -0.31f)); }), hook);
                }
            }
        }
    }
    // Bare pieces of wall between them.
    x = -width / 2;
    for (size_t i = 0; i <= spots.size(); ++i) {
        const float to = i < spots.size() ? spots[i].x - spots[i].front.width / 2 : width / 2, middle = (x + to) / 2;
        const bool boxes = to - x > 0.95f && roll(0.3f);
        if (!boxes && !spots.empty()) dress_wall(place, x, to);
        if (boxes) file().node("meters", meters(static_cast<int>(dice.next() % 2)), place * at(middle, 0, 0));
        else if (to - x > 0.45f && spots.empty()) file().node("lamp", bracket_lamp(static_cast<int>(dice.next() % 3)), place * at(middle, 3.0f, 0));
        if (to - x > 0.62f && (to - x > 1.2f || roll(0.6f))) clutter(place, middle, to - x + 0.2f, main);
        if (to - x > 2.8f) clutter(place, middle + 1.4f, 1.2f, main), clutter(place, middle - 1.4f, 1.2f, main);
        if (to - x > 1.6f) file().node("lamp", bracket_lamp(static_cast<int>(dice.next() % 3)), place * at(middle, 3.1f, 0));
        x = i < spots.size() ? to + spots[i].front.width : to;
    }
    for (const Spot& spot : spots) {
        if ((spot.shop == Shop::Shutter || spot.shop == Shop::ShutterPair) && roll(0.6f)) clutter(place, spot.x + dice.in(-0.6f, 0.6f), 1.8f, main);
        else if (spot.front.lights && spot.front.width > 2.5f && spot.shop != Shop::Grocer && spot.shop != Shop::Books && spot.shop != Shop::Garage && roll(0.45f)) clutter(place, spot.x + (roll(0.5f) ? 1.0f : -1.0f) * (spot.front.width / 2 - 0.2f), 0.9f, main);
    }

    // Upper floors: columns of windows. A column keeps its kind from floor to floor, as stairs and kitchens do.
    const float body = height - (s.tiles ? 0.0f : kParapet);
    struct Column {
        float x;
        Opening kind;
    };
    std::vector<Column> columns;
    const float usable = width - 0.5f;
    for (float left = usable; left > 0.95f;) {
        Opening kind = s.openings[h.windows % 3 == 2 && columns.size() == 1 ? 2 : 0];
        if (kind == Opening::Tall && columns.size() % 2 == 1) kind = Opening::Sliding;
        if (opening_size(kind).x + 0.35f > left) kind = s.openings[1];
        if (opening_size(kind).x + 0.35f > left) kind = Opening::Narrow;
        if (opening_size(kind).x + 0.30f > left) break;
        columns.push_back({0, kind});
        left -= opening_size(kind).x + 0.62f;
    }
    if (h.seed % 2) std::ranges::reverse(columns);
    float wide = 0;
    for (const Column& c : columns) wide += opening_size(c.kind).x;
    const float space = (width - wide) / static_cast<float>(columns.size() + 1);
    x = -width / 2;
    for (Column& c : columns) x += space, c.x = x + opening_size(c.kind).x / 2, x += opening_size(c.kind).x;
    const int frame = static_cast<int>(h.seed / 2 % 4);
    const int rail = static_cast<int>(h.seed / 8 % 6);
    int number = 0;
    for (float y = kGround; y + kFloorHigh <= body + 0.05f; y += kFloorHigh, ++number) {
        for (const Column& c : columns) {
            const vec2 size = opening_size(c.kind);
            const float sill = y + (c.kind == Opening::Tall ? 0.12f : 2.35f - size.y);
            holes.push_back({c.x - size.x / 2, c.x + size.x / 2, sill, sill + size.y});
            const int fill = any_fill();
            file().node("window", window(c.kind, fill, h.style == 0 ? 2 : frame), place * at(c.x, sill, 0));
            if (c.kind == Opening::Tall && size.x + 0.6f < width) file().node("balcony", balcony((rail + number * (rail % 2) + static_cast<int>(c.x > 0)) % 6), place * at(std::clamp(c.x, -width / 2 + 1.2f, width / 2 - 1.2f), sill + 0.01f, 0));
            else if (h.style != 0 && c.kind != Opening::Tall && c.kind != Opening::Caged && roll(0.30f)) {
                const float beside = c.x + size.x / 2 + space / 2;
                if (space > 1.05f) file().node("cooler", cooler(), place * at(beside, sill + 0.35f, 0));
                else if (sill - y > 1.15f && size.x > 1.2f) file().node("cooler", cooler(), place * at(c.x, sill - 0.42f, 0));
            }
        }
    }
    wall_with_holes(parts, wall, width, height, s.tiles ? height + 1 : body, holes, in_house);
    // A ledge at each floor, or only above the shops.
    if (h.style != 0) {
        for (float y = kGround + 0.36f; y < body; y += h.style == 3 ? kFloorHigh : 100.0f) put(parts, "kerb", cuboid({width - 0.012f, 0.07f, 0.10f}, 2.0f), in_house * at(0, y, 0.045f));
        put(parts, "kerb", cuboid({width + 0.02f, 0.09f, kThick + 0.10f}, 2.0f), in_house * at(0, height + (std::abs(in_house[0].x) > 0.5f ? 0.040f : 0.042f), -kThick / 2));       // two that meet at a corner do not lie in one plane
    } else {
        put(parts, "wood dark", cuboid({width - 0.03f, 0.20f, 0.06f}, 1.1f), in_house * at(0, kGround + 0.42f, 0.028f));
        for (float px : {-width / 2 + 0.07f, width / 2 - 0.07f}) put(parts, "wood dark", cuboid({0.13f, height, 0.05f}, 1.1f), in_house * at(px, height / 2, 0.024f));
    }
    // Signs that stand out: near an edge, above the shops, one over the other.
    if (h.signs && !spots.empty()) {
        const float edge = (h.seed % 3 == 0 ? -1.0f : 1.0f) * (width / 2 - 0.22f);
        float y = 3.95f;
        const int count = h.style == 0 ? static_cast<int>(roll(0.5f)) : 1 + static_cast<int>(roll(0.6f)) + static_cast<int>(roll(0.35f));
        for (int i = 0; i < count; ++i) {
            const bool neon = roll(0.36f);
            if (neon) {
                const int n = fresh(taken_signs, here, 24, 70, [](int k) { return 200 + k; }) - 200;
                if (y + 2.3f > body) break;
                file().node("neon", neon_sign(n), place * at(edge, y, 0));
                y += n % 4 == 0 ? 2.3f : 1.55f;
            } else {
                const int n = fresh(taken_signs, here, kUprights, 90), shape = static_cast<int>(dice.next() % 6);
                if (y + sign_height(shape) > body + 0.3f) break;
                file().node("sign", hung_sign(n, shape), place * at(edge, y, 0));
                y += sign_height(shape) + 0.18f;
            }
        }
    }
    if (!h.plain && width > 3) file().node("wires", front_wires(static_cast<int>(h.seed % 3)), place * at(0, h.style == 0 ? 3.86f : 3.98f, 0) * glm::scale(mat4(1), vec3(width / 6, 1, 1)));
    file().node("downpipe", downpipe(std::floor(body * 2) / 2), place * at((h.seed % 3 == 0 ? 1.0f : -1.0f) * (width / 2 - 0.09f), 0, h.style == 0 ? 0.05f : 0.0f));
}

void roof_things(const House& h, float height)
{
    // Laid out from large to small, each where nothing stands yet.
    struct Rect {
        vec2 middle, half;
    };
    std::vector<Rect> there;
    const Style& s = style(h.style);
    std::vector<OnRoof> wanted = s.things;
    for (size_t i = wanted.size(); i > 1; --i) std::swap(wanted[i - 1], wanted[dice.next() % i]);
    const int most = h.plain ? 4 : 4 + static_cast<int>(h.width * h.depth / 26);
    int count = 0;
    for (const OnRoof what : wanted) {
        if (count >= most) break;
        if (what == OnRoof::Billboard && (h.plain || h.width < 5.2f)) continue;
        const vec2 size = on_roof_size(what);
        for (int tries = 0; tries < 24; ++tries) {
            const bool turned_by = what != OnRoof::Billboard && roll(0.5f);
            const vec2 half = (turned_by ? vec2(size.y, size.x) : size) / 2.0f + 0.12f, room = vec2(h.width / 2 - 0.25f, h.depth / 2 - 0.35f) - half;
            if (room.x < 0 || room.y < 0) continue;
            vec2 middle(dice.in(-room.x, room.x), dice.in(-room.y, room.y));
            if (what == OnRoof::Billboard) middle.y = room.y;           // at the front, where the street sees it
            if (std::ranges::any_of(there, [&](const Rect& r) { return std::abs(r.middle.x - middle.x) < r.half.x + half.x && std::abs(r.middle.y - middle.y) < r.half.y + half.y; })) continue;
            there.push_back({middle, half});
            const float angle = turned_by ? (roll(0.5f) ? 90.0f : -90.0f) : what == OnRoof::Billboard ? 0.0f : roll(0.5f) ? 0.0f : 180.0f;
            file().node("on the roof", on_roof(what, static_cast<int>(dice.next() % 6)), h.place * at(middle.x, height, -h.depth / 2 + middle.y) * turn_y(angle));
            ++count;
            break;
        }
    }
}

}   // namespace

// book-begin: house
void house(const House& h)
{
    const Style& s = style(h.style);
    const Wall& wall = kWalls[h.wall];
    const float body = kGround + kFloorHigh * static_cast<float>(h.floors - 1) + 0.12f, height = s.tiles ? body : body + kParapet;
    Parts parts;
    if (h.plain) {
        put(parts, wall.side, moved(shell({h.width, height, h.depth}, wall.side_uv, true, false), at(0, 0, -h.depth / 2)));
        bare_side(h.place, h.width, body, kGround + 1.0f);
    } else {
        face(parts, h, h.place, mat4(1), h.width, height, h.shops, true);
        // Behind the front: three walls. At a corner one of them is a front, too.
        for (float side : {-1.0f, 1.0f}) {
            const bool open = side < 0 ? h.open_left : h.open_right;
            const mat4 where = at(side * (h.width / 2 + 0.002f), 0, (kLap - kThick - h.depth) / 2) * turn_y(90 * side);       // 2 mm outside: not in one plane with the end of the front
            const mat4 lower = at(0, -0.003f, 0);       // nor do their upper ends lie in one
            if (open) {
                House other = h;
                other.seed = h.seed * 7 + 5, other.signs = h.signs && roll(0.5f);
                static constexpr Shop kinds[] = {Shop::Bar, Shop::Shutter, Shop::Noodles, Shop::Stairs, Shop::Garage, Shop::Door};
                face(parts, other, h.place * where * lower, where * lower, h.depth - kThick + kLap, height, {static_cast<int>(kinds[dice.next() % 6]), static_cast<int>(kinds[dice.next() % 6])}, true);
            } else {
                put(parts, wall.side, sheet(1, 1, [&](float u, float v) { return vec3((u - 0.5f) * (h.depth - kThick + kLap), v * height - 0.1f * (1 - v), 0); }, [&](float u, float v) { return vec2(u * h.depth, -v * height) / wall.side_uv; }), where);
                bare_side(h.place * where, h.depth - kThick, body, kGround + 1.0f);
            }
        }
        put(parts, wall.side, sheet(1, 1, [&](float u, float v) { return vec3((u - 0.5f) * h.width, v * height - 0.1f * (1 - v), 0); }, [&](float u, float v) { return vec2(u * h.width, -v * height) / wall.side_uv; }), at(0, 0, 0.004f - h.depth) * turn_y(180));       // nor this one with the end of a side
    }
    bare_side(h.place * at(0, 0, -h.depth) * turn_y(180), h.width, body, kGround + 1.0f);
    if (s.tiles) {
        // There are roofs for three widths; in between they are stretched a little.
        const float width = std::clamp(std::round(h.width / 1.8f), 3.0f, 5.0f) * 1.8f, depth = 9;
const mat4 roof = h.place * at(0, height + 0.02f, -h.depth / 2) * glm::scale(mat4(1), vec3(h.width / width, 1, h.depth / depth));
        for (float side : {0.0f, 180.0f}) file().node("roof", tile_slope(width, depth, h.roof), roof * turn_y(side));
        file().node("ridge", tile_ridge(width, depth, h.roof), roof);
        for (float z : {-0.05f, 0.05f - h.depth}) put(parts, "wood dark", cuboid({h.width - 0.03f, 0.27f, 0.06f}, 1.1f), at(0, height + 0.12f, z));     // between wall and eaves, or one sees into the attic
        put(parts, "wood dark", moved(sheet(1, 1, [&](float u, float v) { return vec3((u - 0.5f) * (h.width - 0.02f), 0, (0.5f - v) * (h.depth - 0.02f)); }, [&](float u, float v) { return vec2(u, v) * 6.0f; }), at(0, height + 0.006f, -h.depth / 2)));
        file().node("on the roof", on_roof(OnRoof::Antenna, static_cast<int>(dice.next() % 6)), h.place * at(dice.in(-0.3f, 0.3f) * h.width, height + tile_roof_height(h.depth) - 0.1f, -h.depth / 2));
    } else {
        static constexpr const char* skins[] = {"roof green", "roof grey", "concrete dark", "roof grey"};
        put(parts, skins[h.roof % 4], moved(sheet(1, 1, [&](float u, float v) { return vec3((u - 0.5f) * h.width, 0, (0.5f - v) * (h.depth - 0.02f)); }, [&](float u, float v) { return vec2(u * h.width, v * h.depth) / 2.4f; }), at(0, body, -h.depth / 2)));
        // The parapet: the walls go on above the roof, here are their insides and tops.
        const float in = 0.16f, z0 = h.plain ? 0.0f : -kThick;
        for (float side : {-1.0f, 1.0f}) put(parts, wall.side, cuboid({in, kParapet, h.depth + z0 - 0.02f}, wall.side_uv), at(side * (h.width / 2 - in / 2 - 0.004f), body + kParapet / 2 + 0.008f, (z0 - h.depth) / 2));
        put(parts, wall.side, cuboid({h.width - 2 * in - 0.02f, kParapet, in}, wall.side_uv), at(0, body + kParapet / 2 + 0.008f, -h.depth + in / 2 + 0.010f));
        if (h.plain) put(parts, wall.side, cuboid({h.width - 2 * in - 0.02f, kParapet, in}, wall.side_uv), at(0, body + kParapet / 2 + 0.008f, -in / 2 - 0.004f));
        roof_things(h, body);
    }
    for (Part& p : parts) p.mesh = packed(p.mesh);
    file().object("house", parts, h.place);
    ++house_count;
}
// book-end: house

void under_the_railway(const House& h)
{
    Parts parts;
    const float high = kTrainHigh - 1.05f;
    const auto bricks = [&](float width, const mat4& where) {
        put(parts, "brick dark", sheet(1, 1, [=](float u, float v) { return vec3((u - 0.5f) * width, v * high - 0.1f * (1 - v), 0); }, [=](float u, float v) { return vec2(u * width, -v * high) / 1.9f; }), where);
    };
    face(parts, h, h.place, mat4(1), h.width, high, h.shops, true);
    for (float side : {-1.0f, 1.0f}) bricks(h.depth - kThick, at(side * h.width / 2, 0, -kThick - (h.depth - kThick) / 2) * turn_y(90 * side));
    bricks(h.width, at(0, 0, -h.depth) * turn_y(180));
    put(parts, "roof grey", moved(sheet(1, 1, [&](float u, float v) { return vec3((u - 0.5f) * h.width, 0, (0.5f - v) * h.depth); }, [](float u, float v) { return vec2(u, v) * 3.0f; }), at(0, high + 0.006f, -h.depth / 2)));
    for (Part& p : parts) p.mesh = packed(p.mesh);
    file().object("house", parts, h.place);
    ++house_count;
}

// ---- All of them ---------------------------------------------------------------------------------

namespace {

struct Row {
    std::vector<int> styles;                            // of style(); one of them by chance
    std::vector<Shop> shops;
    int most_floors = 6;
    bool open_left = false, open_right = false;         // the first and the last stand at corners
    float passages = 0.12f, depth = 9;
};
const std::vector<Shop> kBusy = {Shop::Noodles, Shop::Grocer, Shop::Laundry, Shop::Lamps, Shop::Books, Shop::Arcade, Shop::Chemist, Shop::Tea, Shop::Shutter, Shop::Bar, Shop::Garage, Shop::ShutterPair},
                        kQuiet = {Shop::Shutter, Shop::ShutterPair, Shop::Garage, Shop::Bar, Shop::Tea, Shop::Bar, Shop::Laundry, Shop::Shutter, Shop::Noodles, Shop::Books};

// Houses side by side from one place to another. Whoever goes that way has the street on the right.
void row(vec2 from, vec2 to, const Row& r)
{
    const float length = glm::distance(from, to);
    const vec2 along = (to - from) / length;
    const mat4 frame(vec4(along.x, 0, along.y, 0), vec4(0, 1, 0, 0), vec4(-along.y, 0, along.x, 0), vec4(from.x, 0, from.y, 1));
    int last_style = -1, last_floors = 0;
    for (float x = 0; x < length - 2;) {
        const bool first = x == 0;
        float left = length - x, width = dice.in(4.9f, 8.6f);
        if (left - width < 4.6f) width = left < 9.6f ? left : left / 2;
        const bool last = left - width < 2;
        House h;
        h.width = width, h.depth = r.depth + dice.in(-0.8f, 0.8f);
        do h.style = r.styles[dice.next() % r.styles.size()]; while (r.styles.size() > 2 && h.style == last_style && roll(0.7f));
        const Style& s = style(h.style);
        do h.floors = s.least + static_cast<int>(dice.next() % static_cast<uint32_t>(s.most - s.least + 1)); while (h.floors > r.most_floors || (h.floors == last_floors && s.most > s.least && roll(0.6f)));
        const float back = dice.in(0.0f, 0.22f);       // no two fronts in one plane
        h.place = frame * at(x + width / 2, 0, -back);
        const vec2 here = on_plan(h.place);
        h.wall = fresh(taken_walls, here, static_cast<int>(s.walls.size()), 21, [&](int i) { return s.walls[static_cast<size_t>(i)]; });
        h.roof = static_cast<int>(dice.next() % 12), h.windows = static_cast<int>(dice.next() % 6), h.seed = dice.next() % 4096;
        h.open_left = first && r.open_left, h.open_right = last && r.open_right;
        // One shop, and beside it what still fits: a bar, the stairs to the flats, a door.
        const int shop = fresh(taken_shops, here, static_cast<int>(r.shops.size()), 32, [&](int i) { return static_cast<int>(r.shops[static_cast<size_t>(i)]); });
        h.shops = {shop};
        const float beside = width - front(static_cast<Shop>(shop), 0).width;
        if (beside > 3.0f) h.shops.push_back(static_cast<int>(roll(0.6f) ? Shop::Stairs : Shop::Bar));
        else if (beside > 1.9f && roll(0.55f)) h.shops.push_back(static_cast<int>(Shop::Door));
        if (h.shops.size() == 2 && beside > 5.2f) h.shops.push_back(static_cast<int>(roll(0.5f) ? Shop::Bar : Shop::Shutter));
        if (roll(0.5f)) std::ranges::reverse(h.shops);
        house(h);
        last_style = h.style, last_floors = h.floors;
        x += width;
        if (!last && length - x > 7 && roll(r.passages)) {
            passage(frame * at(x + 0.6f, 0, -0.3f), 1.2f, r.depth);
            x += 1.2f;
        } else x += dice.in(0.0f, 0.05f);
    }
}

// Houses that only birds see, close together between the streets.
void behind(vec2 low, vec2 high, int most_floors)
{
    for (float z = low.y; z < high.y - 4;) {
        const float deep = std::min(dice.in(6.5f, 9.5f), high.y - z);
        for (float x = low.x; x < high.x - 4;) {
            const float wide = high.x - x < 11 ? high.x - x : dice.in(5.5f, 9);
            House h;
            h.width = std::min(wide, 10.0f) - 0.4f, h.depth = deep - 0.5f, h.plain = true, h.signs = false;
            h.style = static_cast<int>(dice.next() % 4);
            const Style& s = style(h.style);
            h.floors = std::min(s.least + static_cast<int>(dice.next() % 2), most_floors);
            h.wall = s.walls[dice.next() % s.walls.size()], h.roof = static_cast<int>(dice.next() % 12);
            h.place = at(x + wide / 2, 0, z + deep - 0.25f);
            house(h);
            x += wide;
        }
        z += deep;
    }
}

}   // namespace

void quarter()
{
    const std::vector<int> mixed = {0, 1, 2, 2, 3, 0}, old = {0, 0, 2, 1}, tall = {1, 2, 3, 0, 2};
    const float x0 = kWestX1, sx0 = kSquareX0, sx1 = kSquareX1, lx0 = kLongX0, lx1 = kLongX1;
    // B, the cross street, on both sides of the lane's own houses.
    row({x0, -21.5f}, {-11.3f, -21.5f}, {mixed, kBusy, 5, true, false});
    row({11.3f, -21.5f}, {sx0, -21.5f}, {{1, 2}, kBusy, 4, false, true, 0});
    row({sx0, -16}, {11.3f, -16}, {{2, 3}, kBusy, 4, true, false, 0});
    row({-11.3f, -16}, {x0, -16}, {mixed, kQuiet, 4, false, true});
    // The square.
    row({sx0, -31.6f}, {sx0, kSquareZ0}, {{0}, {Shop::Bar}, 2, false, true, 0});
    row({sx0, kSquareZ0}, {lx0, kSquareZ0}, {{1, 3}, {Shop::Chemist, Shop::Arcade}, 5, false, true, 0});
    row({lx1, kSquareZ0}, {sx1, kSquareZ0}, {{3, 2}, {Shop::Arcade, Shop::Lamps}, 6, true, false, 0});
    row({sx1, kSquareZ0}, {sx1, -24}, {{0, 2}, kBusy, 3, false, true, 0});
    row({sx1, -18}, {sx1, kSquareZ1}, {{0, 1}, kBusy, 4, true, false, 0});
    row({sx1, kSquareZ1}, {41, kSquareZ1}, {{2, 0}, kBusy, 4, false, true, 0});
    row({36, kSquareZ1}, {sx0, kSquareZ1}, {{0, 1}, kBusy, 4, true, false, 0});
    // D, the long street.
    row({lx0, -46.4f}, {lx0, kBackZ1}, {tall, kBusy, 6, false, true});
    row({lx0, -108.5f}, {lx0, kTrainZ1}, {tall, kBusy, 6});
    row({lx0, kTrainZ0}, {lx0, kLongEnd}, {tall, kBusy, 6});
    row({lx1, kLongEnd}, {lx1, kTrainZ0}, {tall, kBusy, 6});
    row({lx1, kTrainZ1}, {lx1, -46.4f}, {tall, kBusy, 6});
    // F, the back street, and G in the west.
    row({23.0f, kBackZ1}, {x0, kBackZ1}, {old, kQuiet, 4, false, true});
    row({kWestX0, kBackZ0}, {lx0, kBackZ0}, {old, kQuiet, 4, false, true});
    row({x0, -82.4f}, {x0, -31.4f}, {old, kQuiet, 4});
    row({kWestX0, 20}, {kWestX0, kBackZ0}, {mixed, kQuiet, 4});
    row({x0, -5.4f}, {x0, 20}, {old, kQuiet, 3});
    // The ways out: E and S.
    row({62, -24}, {95, -24}, {mixed, kQuiet, 4});
    row({95, -18}, {62, -18}, {mixed, kQuiet, 4});
    row({95, -27}, {95, -15}, {{1}, kQuiet, 5, false, false, 0});
    row({36, 30}, {36, 4}, {old, kQuiet, 3});
    row({41, 4}, {41, 30}, {old, kQuiet, 4});
    if (!in_a_world) {              // there it leads out
        row({43, 30}, {33.5f, 30}, {{1, 3}, kQuiet, 5, false, false, 0});
    }
    // Between the streets.
    behind({-34, -82}, {23, -46.5f}, 4);
    behind({-34, -46.5f}, {14, -31.5f}, 4);
    behind({-34, -5.4f}, {-12, 20}, 3);
    behind({14, -5.0f}, {23.6f, 24}, 3);
    behind({-10.8f, 9.6f}, {13.5f, 26}, 3);
    // Behind the lane's own houses, which are 3 m deep, and what stands on these.
    behind({-11.1f, -12.4f}, {-5.6f, 9.4f}, 3);
    behind({5.6f, -12.4f}, {11.1f, 9.4f}, 3);
    behind({-11.2f, -31.3f}, {11.2f, -24.9f}, 3);
    struct Top {
        OnRoof what;
        float x, height, z, angle;
    };
    for (const Top& t : {Top{OnRoof::Tank, 4.4f, 8.75f, 2.0f, 0}, {OnRoof::Laundry, 4.0f, 8.75f, -1.8f, 90}, {OnRoof::Shed, 4.2f, 7.55f, -6.0f, -90}, {OnRoof::Antenna, 4.6f, 7.55f, -8.8f, 0}, {OnRoof::Coolers, 4.3f, 11.15f, -12.2f, -90}, {OnRoof::Tank, -4.3f, 9.35f, 3.6f, 0},
                         {OnRoof::Garden, -4.0f, 9.35f, 1.4f, 90}, {OnRoof::Vents, -4.2f, 7.65f, -3.0f, 90}, {OnRoof::Antenna, -4.8f, 7.65f, -5.4f, 40}, {OnRoof::Cisterns, -4.3f, 10.35f, -8.6f, 90}, {OnRoof::Dish, -4.1f, 8.55f, -13.0f, 60}, {OnRoof::Pipes, 0.0f, 7.35f, -23.2f, 0},
                         {OnRoof::Laundry, -7.0f, 9.75f, -23.2f, 0}, {OnRoof::Vents, 7.0f, 8.45f, -23.2f, 0}}) {
        file().node("on the roof", on_roof(t.what, 1), at(t.x, t.height, t.z) * turn_y(t.angle));
    }
}

}   // namespace town
