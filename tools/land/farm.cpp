// Farms: what lies around a house and a barn. A yard of gravel where wheels and boots go, a garden behind a fence, short grass where somebody mows, a meadow with apple trees behind it.
#include "home.h"
#include "plants.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>

namespace land {

namespace {

struct Box { vec2 low, high; };
float inside(const Box& b, vec2 p)          // metres to its edge, outside of it below 0
{
    const vec2 d = glm::max(b.low - p, p - b.high);
    return d.x > 0 && d.y > 0 ? -glm::length(d) : -std::max(d.x, d.y);
}

// All in metres from a place on the edge of the track: X away from it, Z back to where one comes from.
struct Farm {
    Spot spot;
    vec2 right, back;                       // its axes on the ground, to be asked quickly
    vec2 inside(vec2 at) const { const vec2 off = at - vec2(spot.at.x, spot.at.z); return {glm::dot(off, right), glm::dot(off, back)}; }
    Box plot, house, barn, shed, garden;
    std::vector<Box> yard;
    HouseKind house_kind;
    BarnKind barn_kind;
};

const std::vector<Farm>& all_farms()
{
    static const std::vector<Farm> all = [] {
        std::vector<Farm> list;
        vec2 way;
        const vec2 edge = on_track(1060, way);
        Farm f;
        f.spot = {{edge.x, mesh_height(edge), edge.y}, glm::degrees(std::atan2(-way.x, -way.y))};
        f.right = f.spot.ground({1, 0}) - edge, f.back = f.spot.ground({0, 1}) - edge;
        f.plot = {{1.3f, -27}, {41, 33}};
        f.house = {{6.3f, -19.6f}, {18.7f, -11.0f}};
        f.barn = {{24.5f, -13.0f}, {33.5f, 2.0f}};
        f.shed = {{25.0f, 2.0f}, {33.0f, 7.4f}};
        f.garden = {{3.0f, 4.6f}, {13.0f, 14.8f}};
        f.yard = {{{0.0f, -10.4f}, {25.5f, 2.6f}}, {{19.4f, -11.5f}, {33.0f, 7.0f}}, {{18.0f, -19.0f}, {25.5f, -8.0f}}};
        f.house_kind = {12.4f, 8.6f, 5.55f, 1.06f, "wall white", "roof red", true, -0.15f, 8901};
        f.barn_kind = {15.0f, 9.0f, 4.5f, 1.0f, "roof brown", 8902};
        list.push_back(f);
        return list;
    }();
    return all;
}

// Where wheels and boots go: to the barn, to the shed, to the door. Metres to the nearest of these ways.
float off_the_ways(const Farm& f, vec2 p)
{
    const float door = f.house.low.x + f.house_kind.wide / 2 + f.house_kind.door, gate = (f.barn.low.y + f.barn.high.y) / 2;
    const vec2 ways[][2] = {{{0, -3.4f}, {13, -3.4f}}, {{13, -3.4f}, {f.barn.low.x, gate}}, {{13, -3.4f}, {21, 1.5f}}, {{21, 1.5f}, {f.shed.high.x, 5.0f}}, {{door, f.house.high.y}, {door, -4}}, {{door + 1, f.house.high.y + 1.3f}, {20.5f, -10}}, {{20.5f, -10}, {23, -8}}};
    float best = 1e9f;
    for (const auto& w : ways) { const vec2 way = w[1] - w[0], off = p - w[0]; best = std::min(best, glm::length(off - way * std::clamp(glm::dot(off, way) / glm::dot(way, way), 0.0f, 1.0f))); }
    return best;
}
// Where nobody goes grass has come back: 0 to 1.
float overgrown(const Farm& f, vec2 p) { return ramp(1.2f, 2.6f, off_the_ways(f, p) + 0.9f * noise2(p / 1.7f, 0, 0, 853)) * ramp(-0.35f, 0.15f, noise2(p / 4.3f, 0, 0, 854) + 0.4f * noise2(p / 1.3f, 0, 0, 855)); }

// How far inside the yard; its edge is worn, not drawn.
float in_yard(const Farm& f, vec2 p)
{
    float best = -1e9f;
    for (const Box& b : f.yard) best = std::max(best, inside(b, p));
    best += 0.38f * noise2(p / 1.9f, 0, 0, 840) + 0.16f * noise2(p / 0.55f, 0, 0, 841);
    best = std::min(best, -0.45f - inside(f.garden, p));
    // Two footpaths, from the track into the garden and from there to the yard.
    const vec2 middle = (f.garden.low + f.garden.high) * 0.5f;
    const float worn = 0.10f * noise2(p / 0.7f, 0, 0, 856);
    for (const Box& path : {Box{{0.8f, middle.y - 0.42f}, {f.garden.low.x + 0.3f, middle.y + 0.42f}}, {{middle.x - 0.42f, 2.0f}, {middle.x + 0.42f, f.garden.low.y + 0.3f}}}) best = std::max(best, inside(path, p) + worn);
    return best;
}

Ground ground_of(const Farm& f, vec2 p)
{
    if (inside(f.house, p) > -0.05f || inside(f.barn, p) > -0.05f) return Ground::Built;
    if (inside(f.garden, p) > 0) return Ground::Bed;
    if (in_yard(f, p) > 0.12f || inside(f.shed, p) > 0) return Ground::Yard;
    return p.y < 17 && p.x < 23.5f ? Ground::Lawn : Ground::Orchard;
}

float yard_height(const Farm& f, vec2 p)     // in the world
{
    const vec2 at = f.spot.ground(p);
    const float in = in_yard(f, p), wheels = ramp(0.55f, 0.15f, std::abs(std::abs(p.y + 3.4f + 0.5f * noise2({p.x / 7, 1.5f}, 0, 0, 842)) - 0.78f)) * ramp(24, 20, p.x);
    return mesh_height(at) + 0.055f - 0.13f * ramp(0.25f, -0.55f, in) + 0.022f * noise2(p / 2.3f, 0, 0, 843) + 0.009f * noise2(p / 0.6f, 0, 0, 844) - 0.022f * wheels;
}

Spot spot_on(const Farm& f, vec2 p, float turns = 0) { const vec2 at = f.spot.ground(p); return {{at.x, mesh_height(at), at.y}, f.spot.turn + turns}; }

// A piece of ground of `apart` metres' squares, where `there(p)` says so.
MeshData floor_mesh(const Farm& f, const Box& b, float apart, float picture, const std::function<bool(vec2)>& there, const std::function<float(vec2)>& height)
{
    const auto nx = static_cast<int>(std::ceil((b.high.x - b.low.x) / apart)), nz = static_cast<int>(std::ceil((b.high.y - b.low.y) / apart));
    const vec2 step = (b.high - b.low) / vec2(nx, nz);
    const uint32_t row = static_cast<uint32_t>(nx) + 1;
    MeshData m;
    for (int j = 0; j <= nz; ++j) {
        for (int i = 0; i <= nx; ++i) {
            const vec2 p = b.low + step * vec2(i, j), w = f.spot.ground(p);
            m.vertices.push_back({{w.x, height(p), w.y}, {}, w / picture});
        }
    }
    for (int j = 0; j < nz; ++j) {
        for (int i = 0; i < nx; ++i) {
            if (!there(b.low + step * (vec2(i, j) + 0.5f))) continue;
            const uint32_t a = static_cast<uint32_t>(j) * row + static_cast<uint32_t>(i), c = a + row;
            m.indices.insert(m.indices.end(), {a, c, c + 1, a, c + 1, a + 1});
        }
    }
    return finish(m, 80);
}

// ---- The garden ---------------------------------------------------------------------------------------------------

// Two paths that cross, and in each quarter three beds, a boot's width from each other; along two fences there are flowers.
constexpr float kPathX = 0.55f, kBetween = 0.32f, kFlowersWide = 0.85f;

void garden(const Farm& f)
{
    const Box& g = f.garden;
    const vec2 middle = (g.low + g.high) * 0.5f;
    file().object("garden", {{"yard", floor_mesh(f, g, 0.45f, 3.2f, [](vec2) { return true; }, [&](vec2 p) { return mesh_height(f.spot.ground(p)) + 0.036f; })}});
    static constexpr Bed kinds[4][3] = {{Bed::Lettuce, Bed::Onions, Bed::Carrots}, {Bed::Cabbage, Bed::Lettuce, Bed::Cabbage}, {Bed::Beans, Bed::Beans, Bed::Marigolds}, {Bed::Potatoes, Bed::Potatoes, Bed::Onions}};
    for (int quarter = 0; quarter < 4; ++quarter) {
        const bool right = quarter % 2, front = quarter >= 2;
        const float x0 = right ? middle.x + kPathX : g.low.x + kFlowersWide + 0.25f, x1 = right ? g.high.x - kFlowersWide - 0.1f : middle.x - kPathX, z0 = front ? middle.y + kPathX : g.low.y + 0.42f;
        for (int b = 0; b < 3; ++b) {
            const float z = z0 + (static_cast<float>(b) + 0.5f) * kBedWide + static_cast<float>(b) * kBetween;
            if (z + kBedWide / 2 < (front ? g.high.y : middle.y - 0.3f)) bed(spot_on(f, {(x0 + x1) / 2, z}), x1 - x0, kinds[quarter][b]);
        }
    }
    const float half = (g.high.y - g.low.y) / 2 - kPathX;
    for (const float side : {-1.0f, 1.0f}) {
        flower_bed(spot_on(f, {g.low.x + kFlowersWide / 2 + 0.05f, middle.y + side * (kPathX + half / 2)}, 90), half - 0.1f, true);
        flower_bed(spot_on(f, {g.high.x - kFlowersWide / 2 - 0.05f, middle.y + side * (kPathX + half / 2)}, 90), half - 0.1f, false);
    }
    // Weeds that the hoe has missed.
    Rng rng(8950);
    for (int i = 0; i < 35; ++i) {
        const vec2 at = f.spot.ground({rng.in(g.low.x + 0.1f, g.high.x - 0.1f), rng.in(g.low.y + 0.1f, g.high.y - 0.1f)});
        const float u = rng.unit();
        stand("clump", clump_mesh(u < 0.4f ? Clump::Turf : u < 0.7f ? Clump::Plantain : Clump::Clover, rng.next()), {.at = {at.x, mesh_height(at) + 0.03f, at.y}, .turn = turned(rng.in(0, 360)), .scale = vec3(rng.in(0.4f, 0.8f))}, 0.55f);
    }
}

// ---- All of it ------------------------------------------------------------------------------------------------------

void grass_along(const Farm& f, vec2 a, vec2 b, Rng& rng, float nettles)       // at the foot of a wall, in front of it to the left of the way from a to b
{
    const float length = glm::distance(a, b);
    const vec2 out = vec2((b - a).y, -(b - a).x) / length;
    const int n = std::max(static_cast<int>(std::lround(length / 1.5f)), 1);
    for (int i = 0; i < n; ++i) {
        const auto place = [&](float t) { return glm::mix(a, b, t / static_cast<float>(n)) + 0.09f * out; };
        const auto high = [&](vec2 p) { return std::max(mesh_height(f.spot.ground(p)), in_yard(f, p) > 0 ? yard_height(f, p) : -1e9f); };
        const vec2 p = place(static_cast<float>(i) + 0.5f), from = f.spot.ground(place(static_cast<float>(i))), to = f.spot.ground(place(static_cast<float>(i) + 1)), way = to - from, at = f.spot.ground(p);
        const bool nettle = noise2(at / 1.7f, 0, 0, 849) + 0.5f < nettles;
        stand("grass row", grass_row(static_cast<int>(rng.next() % 4), nettle), {.at = {at.x, high(p) - 0.005f, at.y}, .turn = turned(glm::degrees(std::atan2(-way.y, way.x)) + 180), .scale = {length / static_cast<float>(n) / 1.5f, rng.in(0.8f, 1.15f), 1},
                                                                                                 .slope = way * (high(place(static_cast<float>(i) + 1)) - high(place(static_cast<float>(i)))) / glm::dot(way, way)}, nettle ? 0.3f : 0.5f);
    }
}

// A vine that has been led along the wall of the house: over the lower windows, and up between them.
void vine(const Farm& f)
{
    Rng rng(8960);
    Kit kit;
    MeshData leaves;
    const float wall = f.house.low.x - 0.03f, middle = (f.house.low.y + f.house.high.y) / 2, floor = mesh_height(f.spot.ground({f.house.low.x, middle})) - f.spot.at.y;
    const auto at = [&](float along, float up, float out) { return vec3(wall - out, floor + up, middle + along); };
    std::vector<std::vector<vec3>> shoots;
    shoots.push_back(curve({at(0.10f, -0.1f, 0.10f), at(0.04f, 0.6f, 0.08f), at(0.12f, 1.4f, 0.07f), at(0.02f, 2.2f, 0.06f), at(0.06f, 2.95f, 0.06f)}, 4));
    kit.add("bark", finish(tube(shoots[0], [](float t) { return glm::mix(0.042f, 0.022f, t); }, 8, false)));
    for (const float s : {-1.0f, 1.0f}) for (const float y : {3.02f, 3.30f}) shoots.push_back(curve({at(0.06f, y - 0.12f, 0.06f), at(s * 0.7f, y, 0.06f), at(s * 1.9f, y + 0.05f, 0.05f), at(s * 3.0f, y - 0.03f, 0.05f), at(s * 3.8f, y + 0.06f, 0.05f)}, 4));
    for (const float x : {-0.08f, 0.15f, -3.2f, 3.35f}) shoots.push_back(curve({at(x, 3.1f, 0.06f), at(x + 0.1f, 3.9f, 0.06f), at(x - 0.05f, 4.8f, 0.05f), at(x + 0.06f, 5.5f, 0.05f)}, 4));
    for (size_t i = 1; i < shoots.size(); ++i) kit.add("bark", finish(tube(shoots[i], [](float t) { return glm::mix(0.017f, 0.006f, t); }, 5, false)));
    for (size_t i = 1; i < shoots.size(); ++i) {
        for (size_t k = 0; k + 1 < shoots[i].size(); ++k) {
            const float length = glm::distance(shoots[i][k], shoots[i][k + 1]);
            for (int n = static_cast<int>(length * 70); n-- > 0;) {
                vec3 p = glm::mix(shoots[i][k], shoots[i][k + 1], rng.unit());
                const float spread = i < 5 ? 0.26f : 0.18f, hang = rng.in(0, 1);
                p += vec3(-rng.in(0.02f, 0.17f), rng.in(-1.1f, 0.6f) * spread, rng.in(-1, 1) * spread);
                MeshData leaf;
                const float size = rng.in(0.07f, 0.125f);
                broad_leaf(leaf, rng, {}, rng.in(0, 2 * kPi), size, 0.95f * size, 0.1f, 0.35f, 0.38f, 2);
                const float light = saturate(0.35f + 2.6f * (wall - p.x) + rng.in(-0.1f, 0.15f));
                for (Vertex& v : leaf.vertices) v.uv = swatch(kLeafGreen, light);
                append(leaves, moved(leaf, glm::translate(mat4(1), p) * glm::rotate(mat4(1), 0.75f + 0.6f * hang, vec3(0, 0, 1))));
            }
        }
    }
    kit.add("crops", leaves);
    stand("vine", file().mesh("vine", kit.parts), {.at = f.spot.at, .turn = turned(f.spot.turn)});
}

void build(const Farm& f)
{
    Rng rng(8970);
    const Spot& s = f.spot;
    const auto high = [&](vec2 p) { return mesh_height(s.ground(p)) - s.at.y; };
    // The house stands so that three steps lead to its door.
    const vec2 door(f.house.low.x + f.house_kind.wide / 2 + f.house_kind.door, f.house.high.y + 1.9f);
    const vec3 house_at((f.house.low.x + f.house.high.x) / 2, high(door) + 0.05f + 3 * kStep, (f.house.low.y + f.house.high.y) / 2);
    const Spot house = {s.world(house_at), s.turn};
    build_house(house, f.house_kind);
    const vec2 gate(f.barn.low.x - 0.3f, (f.barn.low.y + f.barn.high.y) / 2);
    const Spot barn = {s.world({(f.barn.low.x + f.barn.high.x) / 2, high(gate) + 0.10f, gate.y}), s.turn - 90};
    build_barn(barn, f.barn_kind);
    shed(spot_on(f, {(f.shed.low.x + f.shed.high.x) / 2, f.shed.low.y}), f.shed.high.x - f.shed.low.x, f.shed.high.y - f.shed.low.y);

    Box around = {vec2(1e9f), vec2(-1e9f)};
    for (const Box& b : f.yard) around = {glm::min(around.low, b.low - 1.2f), glm::max(around.high, b.high + 1.2f)};
    around.high.y = std::max(around.high.y, (f.garden.low.y + f.garden.high.y) / 2 + 1.0f);          // the path to the gate
    file().object("yard", {{"yard", floor_mesh(f, around, 0.30f, 3.2f, [&](vec2 p) { return in_yard(f, p) > -0.75f && inside(f.house, p) < 0.4f && inside(f.barn, p) < 0.4f && inside(f.garden, p) < 0.5f; }, [&](vec2 p) { return yard_height(f, p); })}});
    garden(f);

    const Box& g = f.garden;
    const float middle = (g.low.y + g.high.y) / 2;
    const auto along = [&](vec2 a, vec2 b, bool last = true) { fence(s.ground(a), s.ground(b), last); };
    const float across = (g.low.x + g.high.x) / 2;
    along({g.low.x, g.low.y}, {g.low.x, middle - kGate / 2}), along({g.low.x, middle + kGate / 2}, {g.low.x, g.high.y}, false);
    along({g.low.x, g.high.y}, {g.high.x, g.high.y}, false);
    along({g.high.x, g.high.y}, {g.high.x, g.low.y}, false);
    along({g.high.x, g.low.y}, {across + kGate / 2, g.low.y}), along({across - kGate / 2, g.low.y}, {g.low.x, g.low.y}, false);
    garden_gate(s.ground({g.low.x, middle}), s.turn - 90, 62);                // both of them stand open
    garden_gate(s.ground({across, g.low.y}), s.turn + 180, -95);

    // Beside the door.
    const auto before_house = [&](float x, float out, float lift = 0) { const vec2 p(house_at.x + x, f.house.high.y + out); return vec3(p.x, yard_height(f, p) - s.at.y + lift, p.y); };
    const float at_door = f.house_kind.door;
    stand("bench", bench(), s.place(before_house(at_door - 2.45f, 0.06f)));
    stand("barrel", barrel(), s.place(before_house(f.house_kind.wide / 2 - 0.85f, 0.42f, -0.01f), 40));
    stand("cans", cans(), s.place(before_house(f.house_kind.wide / 2 - 1.75f, 0.48f, 0.005f), -25));
    for (const vec3 p : {vec3(at_door + 0.68f, -0.02f, 0.30f), vec3(at_door + 0.70f, -0.02f, 0.62f)}) stand("flower pot", flower_pot(p.z > 0.5f ? 1 : 0), house.place(p + vec3(0, 0, f.house_kind.deep / 2), 50 * p.z));
    stand("flower pot", flower_pot(3), house.place({at_door + 0.66f, -kStep - 0.02f, f.house_kind.deep / 2 + 1.33f}));
    stand("flower pot", flower_pot(2), s.place(before_house(at_door - 3.6f, 0.30f)));
    vine(f);
    // Along the barn.
    const auto before_barn = [&](float x, float out) { const vec3 w = barn.world({x, 0, f.barn_kind.deep / 2 + out}); const vec2 p = f.inside({w.x, w.z}); return vec3(p.x, yard_height(f, p) - s.at.y, p.y); };
    for (int i = 0; i < 2; ++i) stand("firewood", firewood(i), s.place(before_barn(3.6f + 2.45f * static_cast<float>(i), 0.06f), -90, {1, i ? 0.86f : 1.0f, 1}));
    stand("trailer", trailer(), s.place({28.6f, high({28.6f, 4.9f}) + 0.03f, 4.9f}, 176));
    stand("compost", compost(), s.place({14.6f, high({14.6f, 13.6f}), 13.6f}, 6));
    // Current comes from the road on poles, and from the last one to the gable.
    const vec2 poles[] = {{2.7f, -23.0f}, {5.5f, -57.0f}};
    Kit wires;
    vec3 before[4] = {s.world(vec3(f.house.low.x - 0.05f, house_at.y + f.house_kind.eaves + 1.6f, house_at.z + 0.5f))};
    for (int k = 1; k < 4; ++k) before[k] = before[0] - vec3(0, 0.2f * static_cast<float>(k), 0);
    for (int i = 0; i < 2; ++i) {
        const Spot pole = {s.world({poles[i].x, high(poles[i]), poles[i].y}), s.turn + (i ? 80.0f : 88.0f)};
        stand("wire pole", wire_pole(i == 1), {.at = pole.at, .turn = turned(pole.turn)});
        for (int k = 0; k < 4; ++k) { const vec3 end = pole.world(kWires[k]); wires.add("rubber", wire(before[k], end, i ? 0.55f : 0.10f)); before[k] = end; }
    }
    file().object("wires", wires.parts);
    washing_line(spot_on(f, {16.8f, 9.4f}, -90));

    grass_along(f, {f.house.low.x, f.house.low.y}, {f.house.low.x, f.house.high.y}, rng, 0.0f);
    grass_along(f, {f.house.low.x, f.house.high.y}, {house_at.x + at_door - 1.0f, f.house.high.y}, rng, 0);
    grass_along(f, {house_at.x + at_door + 1.0f, f.house.high.y}, {f.house.high.x, f.house.high.y}, rng, 0);
    grass_along(f, {f.house.high.x, f.house.high.y}, {f.house.high.x, f.house.low.y}, rng, 0.2f);
    grass_along(f, {f.barn.low.x, f.barn.low.y}, {f.barn.low.x, gate.y - 2.1f}, rng, 0.45f);
    grass_along(f, {f.barn.low.x, gate.y + 2.1f}, {f.barn.low.x, f.barn.high.y}, rng, 0.3f);
    grass_along(f, {f.barn.high.x, f.barn.high.y}, {f.barn.high.x, f.barn.low.y}, rng, 0.9f);
    grass_along(f, {f.barn.high.x, f.barn.low.y}, {f.barn.low.x, f.barn.low.y}, rng, 0.9f);

    // Where nobody drives, grass comes up between the stones.
    for (int i = 0; i < 1500; ++i) {
        const vec2 p(rng.in(around.low.x, around.high.x), rng.in(around.low.y, around.high.y));
        const float in = in_yard(f, p), chance = std::max(ramp(0.9f, -0.1f, in), 0.8f * overgrown(f, p)) * ramp(0.7f, 1.3f, off_the_ways(f, p)) + 0.02f;
        if (in < -0.25f || rng.unit() > chance || inside(f.house, p) > -0.3f || inside(f.barn, p) > -0.3f || (p.x < 1.8f && p.x > -2)) continue;
        const float u = rng.unit();
        stand("clump", clump_mesh(u < 0.60f ? Clump::Turf : u < 0.78f ? Clump::Plantain : u < 0.92f ? Clump::Clover : Clump::Dandelion, rng.next()),
              {.at = {s.ground(p).x, yard_height(f, p) - 0.008f, s.ground(p).y}, .turn = turned(rng.in(0, 360)), .scale = vec3(rng.in(0.45f, 0.95f))}, 0.55f);
    }
    for (float z = around.low.y; z < around.high.y; z += 0.88f) {
        for (float x = around.low.x; x < around.high.x; x += 0.88f) {
            const vec2 p = vec2(x, z) + vec2(rng.in(-0.2f, 0.2f), rng.in(-0.2f, 0.2f));
            if (in_yard(f, p) < 0.3f || overgrown(f, p) < 0.62f || inside(f.house, p) > -0.7f || inside(f.barn, p) > -0.9f) continue;
            Place low = on_slope(s.ground(p), 1, s.turn + 90.0f * static_cast<float>(rng.next() % 4), 0.55f + 0.5f * overgrown(f, p), {});
            low.at.y = yard_height(f, p) - 0.012f;
            stand("short grass", short_grass(rng.next()), low, 0.4f);
        }
    }
    // The lawn: mown when there is time.
    for (float z = f.plot.low.y; z < f.plot.high.y; z += 0.90f) {
        for (float x = f.plot.low.x; x < f.plot.high.x; x += 0.90f) {
            const vec2 p = vec2(x, z) + vec2(rng.in(-0.06f, 0.06f), rng.in(-0.06f, 0.06f)), at = s.ground(p);
            const bool lawn = ground_of(f, p) == Ground::Lawn || (ground_of(f, p) == Ground::Orchard && (ground_of(f, p - vec2(0.5f, 0)) == Ground::Lawn || ground_of(f, p - vec2(0, 0.5f)) == Ground::Lawn));     // over its edge, so that no gap is left
            if (!lawn || in_yard(f, p) > 0.02f || inside(f.house, p) > -0.45f || beside_track(at).across < 2.3f) continue;
            const float mown = 0.68f + 0.22f * noise2(p / 3.1f, 0, 0, 852) + 0.5f * ramp(-1.6f, -0.4f, inside(f.house, p)) + 0.5f * ramp(-1.2f, -0.2f, inside(f.garden, p));
            stand("short grass", short_grass(rng.next()), on_slope(at, 1, s.turn + 90.0f * static_cast<float>(rng.next() % 4), mown, {}), 0.4f);
            if (rng.unit() < 0.12f) {
                const vec2 beside = at + vec2(rng.in(-0.5f, 0.5f), rng.in(-0.5f, 0.5f));
                stand("clump", clump_mesh(rng.unit() < 0.5f ? Clump::Clover : Clump::Dandelion, rng.next()), {.at = {beside.x, mesh_height(beside), beside.y}, .turn = turned(rng.in(0, 360)), .scale = vec3(rng.in(0.7f, 1.1f))}, 0.55f);
            }
        }
    }
    // Apple trees, a rod apart, and one that is missing.
    for (int j = 0; j < 3; ++j) {
        for (int i = 0; i < 4; ++i) {
            const vec2 p(17.0f + 7.0f * static_cast<float>(i) + rng.in(-0.6f, 0.6f), 18.8f + 6.2f * static_cast<float>(j) + rng.in(-0.6f, 0.6f)), at = s.ground(p);
            if ((i == 2 && j == 1) || p.x > f.plot.high.x - 2) continue;
            stand("apple", tree_for(kApple, 25, rng), {.at = {at.x, mesh_height(at) - 0.04f, at.y}, .turn = turned(rng.in(0, 360)), .scale = vec3(rng.in(0.82f, 1.10f))}, tree_sways(kApple, 25));
        }
    }
    const vec2 lime = s.ground({21.5f, -23.0f});
    stand("lime", tree_for(kLime, 40, rng), {.at = {lime.x, mesh_height(lime) - 0.05f, lime.y}, .turn = turned(70), .scale = vec3(0.72f)}, tree_sways(kLime, 40));
}

}   // namespace

namespace {

struct Tended { Spot spot; vec2 right, back; Box box; Ground what; };
std::vector<Tended>& all_tended()
{
    static std::vector<Tended> all;
    return all;
}

}   // namespace

void tend(const Spot& s, vec2 low, vec2 high, Ground what)
{
    const vec2 middle(s.at.x, s.at.z);
    all_tended().push_back({s, s.ground({1, 0}) - middle, s.ground({0, 1}) - middle, {low, high}, what});
}

Ground ground_at(vec2 at)
{
    for (const Tended& t : all_tended()) {
        const vec2 off = at - vec2(t.spot.at.x, t.spot.at.z);
        if (inside(t.box, {glm::dot(off, t.right), glm::dot(off, t.back)}) > 0) return t.what;
    }
    if (glm::distance(at, kHamlet) > 260) return Ground::Wild;
    for (const Farm& f : all_farms()) {
        const vec2 p = f.inside(at);
        if (inside(f.plot, p) > 0) return ground_of(f, p);
        if (inside(f.yard[0], p) > 0) return Ground::Yard;
    }
    return Ground::Wild;
}

void farms() { for (const Farm& f : all_farms()) build(f); }

}   // namespace land
