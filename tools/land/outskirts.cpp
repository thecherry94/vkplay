// What stands between the last houses of the town and the first field (outskirts.h). Allotments and the house beside the road are plans, as the farms of the hamlet are (farm.cpp); here are the yards
// behind the houses, what hangs on their walls, garages, a builder's yard and the trees that hide what is only painted.
//
// Places are counted from the middle of a quarter, x to the east and z to the south; its streets end at z = 36. Where its walls are is a table, since the town is another model: check_world --backs
// prints it, and check_world looks whether everything that hangs on a wall still has one.
#include "outskirts.h"

#include "../paint.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <span>

namespace land {

namespace {

// ---- Backs ----------------------------------------------------------------------------------------------------------

struct Back { float x0, x1, z, high; };     // a wall that looks to the south. Below 4 metres all of them are bare
// book-begin: backs
constexpr Back kBacks1[] = {{-58.8f, -50.0f, 20.00f, 8.8f}, {-43.8f, -34.0f, 20.00f, 10.2f}, {-33.8f, -27.0f, 18.81f, 10.0f}, {-26.5f, -20.5f, 18.81f, 7.0f}, {-20.2f, -12.0f, 18.81f, 10.2f}, {-10.5f, -2.8f, 24.67f, 10.2f}, {-2.5f, 5.8f, 24.67f, 10.2f},
                            {6.2f, 13.5f, 24.67f, 10.2f}, {14.2f, 23.5f, 20.92f, 10.2f}, {26.5f, 36.0f, 30.00f, 8.8f}, {41.2f, 50.5f, 30.00f, 13.0f}, {52.2f, 60.8f, -6.00f, 8.8f}, {62.2f, 68.8f, -8.12f, 13.0f}, {68.8f, 75.8f, -8.67f, 10.2f},
                            {75.8f, 80.8f, -8.37f, 13.0f}, {80.8f, 88.8f, -9.07f, 10.2f}, {88.8f, 95.0f, -8.73f, 7.0f}, {95.2f, 105.0f, -15.00f, 10.2f}};
constexpr Back kBacks2[] = {{-58.8f, -50.0f, 20.00f, 13.0f}, {-43.8f, -35.5f, 20.00f, 7.5f}, {-33.8f, -26.8f, 19.75f, 7.0f}, {-26.5f, -20.5f, 19.75f, 10.2f}, {-20.0f, -12.0f, 19.75f, 10.2f}, {-10.5f, -3.8f, 22.90f, 10.2f}, {-3.2f, 4.2f, 22.90f, 10.0f},
                            {4.8f, 13.5f, 22.90f, 7.5f}, {14.2f, 23.5f, 23.75f, 10.2f}, {27.8f, 36.0f, 30.00f, 8.8f}, {41.2f, 51.0f, 30.00f, 13.0f}, {52.2f, 62.0f, -6.00f, 8.8f}, {62.0f, 70.2f, -8.13f, 13.0f}, {70.2f, 77.2f, -9.19f, 7.0f},
                            {77.2f, 83.5f, -8.83f, 13.0f}, {83.8f, 89.5f, -9.21f, 10.2f}, {89.5f, 95.0f, -8.57f, 13.0f}, {95.2f, 104.8f, -15.00f, 16.0f}};
constexpr Back kBacks3[] = {{-58.8f, -50.0f, 20.00f, 10.2f}, {-43.5f, -35.0f, 20.00f, 7.5f}, {-33.8f, -27.8f, 19.64f, 10.0f}, {-27.5f, -19.8f, 19.64f, 10.2f}, {-19.2f, -12.0f, 19.64f, 10.2f}, {-10.5f, -2.2f, 25.75f, 10.2f}, {-1.8f, 4.8f, 25.75f, 7.5f},
                            {5.0f, 13.5f, 25.75f, 9.8f}, {14.2f, 23.5f, 23.75f, 10.2f}, {27.8f, 36.0f, 30.00f, 10.2f}, {41.2f, 51.0f, 30.00f, 8.8f}, {52.2f, 61.0f, -6.00f, 10.2f}, {62.2f, 67.0f, -8.53f, 13.0f}, {67.0f, 71.8f, -9.39f, 7.0f},
                            {71.8f, 77.5f, -8.34f, 7.5f}, {77.5f, 82.8f, -8.57f, 13.0f}, {82.8f, 90.2f, -9.46f, 7.0f}, {90.2f, 95.2f, -9.54f, 10.2f}, {95.2f, 104.8f, -15.00f, 10.2f}};
// book-end: backs

// ---- Yards ----------------------------------------------------------------------------------------------------------------

struct Edge {                               // one side of one quarter
    vec2 middle;
    float street;
    vec2 land(vec2 q) const { return middle + q; }
    Spot spot(vec2 q, float turn = 0) const { const vec2 at = land(q); return {{at.x, floor_height(at), at.y}, turn}; }
};

void put(const Edge& e, const char* name, int mesh, vec2 q, float turn = 0, vec3 scale = vec3(1)) { stand(name, mesh, e.spot(q, turn).place({}, 0, scale)); }

// Weeds between two stones, more of them where nobody walks.
void weeds(const Edge& e, vec2 low, vec2 high, float per_metre, Rng& rng)
{
    for (int i = static_cast<int>((high.x - low.x) * (high.y - low.y) * per_metre); i-- > 0;) {
        const vec2 q(rng.in(low.x, high.x), rng.in(low.y, high.y));
        if (noise2(q / 2.6f, 0, 0, 9400) < rng.in(-0.25f, 0.35f) || rng.unit() > 0.18f + 0.82f * ramp(38, 12, from_walked_roads(e.land(q)))) continue;
        const float u = rng.unit();
        stand("clump", clump_mesh(u < 0.25f ? Clump::Tall : u < 0.55f ? Clump::Rye : u < 0.75f ? Clump::Turf : u < 0.88f ? Clump::Plantain : Clump::Dandelion, rng.next()), e.spot(q, rng.in(0, 360)).place({0, -0.008f, 0}, 0, vec3(rng.in(0.5f, 1.0f))), 0.4f);
    }
}

// Earth that has been brought here and grass on it. Its border goes down into the concrete, so nobody has drawn it.
void green(const Edge& e, vec2 low, vec2 high, Rng& rng)
{
    const vec2 size = high - low;
    const int nx = std::max(static_cast<int>(size.x / 0.45f), 2), nz = std::max(static_cast<int>(size.y / 0.45f), 2);
    const auto in = [&](vec2 q) { const vec2 d = glm::min(q - low, high - q); const float edge = std::min(d.x, d.y); return edge - 0.1f + 0.45f * ramp(0, 0.7f, edge) * noise2(q / 1.7f, 0, 0, 9401); };
    MeshData m = sheet(nx, nz, [&](float u, float v) {
        const vec2 q = low + size * vec2(u, 1 - v), at = e.land(q);
        return vec3(at.x, floor_height(at) - 0.05f + 0.10f * ramp(-0.1f, 0.9f, in(q)) + 0.015f * noise2(q / 0.8f, 0, 0, 9402), at.y);
    }, [](float, float) { return vec2(0); });
    for (Vertex& v : m.vertices) v.uv = vec2(v.position.x, v.position.z) / 2.4f;
    file().object("yard", {{"soil", finish(m, 80)}});
    const float apart = from_walked_roads(e.land((low + high) * 0.5f)) < 30 ? 0.85f : 2.0f;           // fewer and larger ones where nobody comes close
    for (float z = low.y + 0.4f; z < high.y - 0.3f; z += apart) {
        for (float x = low.x + 0.4f; x < high.x - 0.3f; x += apart) {
            const vec2 q = vec2(x, z) + vec2(rng.in(-0.15f, 0.15f), rng.in(-0.15f, 0.15f));
            const float inside = in(q);
            if (inside < 0.35f || noise2(q / 3.1f, 0, 0, 9403) > 0.42f) continue;
            const float wide = glm::mix(0.7f, 1.1f, ramp(0.35f, 1.2f, inside)) * apart / 0.85f;
            stand("short grass", short_grass(rng.next()), e.spot(q, rng.in(0, 360)).place({0, 0.035f, 0}, 0, {wide, rng.in(0.6f, 1.1f), wide}), 0.4f);
        }
    }
}

void hang(const Edge& e, const char* name, int mesh, float x, float y, const Back& b, vec3 scale = vec3(1)) { const vec2 at = e.land({x, b.z}); stand(name, mesh, {.at = {at.x, e.street - 0.03f + y, at.y}, .scale = scale}); }

// What a wall gets that has only been a wall.
void dress(const Edge& e, const Back& b, Rng& rng, float door, float plant = -1e9f, float spreads = 1.7f)      // plant: where one climbs up it, and how far to each side
{
    for (const float x : {b.x0 + 0.22f, b.x1 - 0.22f}) {
        if (rng.unit() < 0.25f) continue;
        hang(e, "downpipe", downpipe(), x, 0.35f, {b.x0, b.x1, b.z + 0.09f, b.high}, {1, b.high - 0.6f, 1});
        hang(e, "downpipe", downpipe_foot(), x, 0, {b.x0, b.x1, b.z + 0.09f, b.high});
        if (from_walked_roads(e.land({x, b.z})) < 45) for (float y = 2.6f; y < b.high - 1; y += rng.in(2.4f, 3.4f)) hang(e, "pipe bracket", pipe_bracket(), x, y, {b.x0, b.x1, b.z + 0.09f, b.high});
    }
    if (door > b.x0) hang(e, "back door", back_door(static_cast<int>(rng.next() % 4)), door, 0, b);
    // Windows of the ground floor, where a door, a pipe or a plant is not.
    for (float x = b.x0 + 1.3f; x < b.x1 - 1.2f; x += rng.in(1.7f, 3.2f)) {
        if ((door > b.x0 && std::abs(x - door) < 1.35f) || std::abs(x - plant) < spreads) continue;
        hang(e, "back window", back_window(static_cast<int>(rng.next() % 8)), x, rng.unit() < 0.7f ? 1.25f : 1.75f, b);
    }
}

// Behind one house, from its wall to `front`.
// overgrown: a plant climbs up to the eaves, and beside it one sees where a shed has been.
void yard(const Edge& e, const Back& b, float front, int number, bool gate_left, bool overgrown = false)
{
    Rng rng(9410 + static_cast<uint64_t>(number));
    const float wide = b.x1 - b.x0, deep = front - b.z, door = gate_left ? b.x0 + 0.24f * wide : b.x1 - 0.24f * wide;
    const int kind = number % 5;
    // Something along the wall: a roof with wood below it, or a plant.
    const float other = gate_left ? b.x1 - 0.30f * wide : b.x0 + 0.30f * wide;
    dress(e, b, rng, door, kind == 0 || kind == 3 ? -1e9f : other, overgrown ? 3.2f : 1.7f);
    if (kind == 0 || kind == 3) {
        shed(e.spot({other, b.z}), std::min(0.5f * wide, 4.2f), 2.4f);
        put(e, "firewood", firewood(number % 2), {other - 1.1f, b.z + 0.08f});
        put(e, "dustbin", dustbin(1), {other + 0.6f, b.z + 0.2f}, 8);
        if (wide > 8) put(e, "crates", crates(0), {other + 1.4f, b.z + 0.25f}, -10);
    } else if (overgrown) {
        hang(e, "climber", tall_climber(), other + 1.6f, -0.05f, b), hang(e, "trace of a shed", trace_of_a_shed(), other - 1.1f, 0, b);
    } else {
        hang(e, "climber", climber(number), other, -0.05f, b, {std::min(wide / 7, 1.25f), 1, 1});
        put(e, "bench", bench(), {other, b.z + 0.10f});
    }
    put(e, "barrel", barrel(), {gate_left ? b.x1 - 0.55f : b.x0 + 0.55f, b.z + 0.42f}, 30.0f * static_cast<float>(number));
    put(e, "dustbin", dustbin(0), {door + (gate_left ? -1.0f : 1.0f), b.z + 0.10f}, rng.in(-8, 8));
    if (deep < 3) return;
    // Its fences: one side is his, the other his neighbour's.
    static constexpr Barrier kinds[] = {Barrier::Boards, Barrier::Laths, Barrier::Iron, Barrier::Slabs, Barrier::Hedge, Barrier::Boards, Barrier::Laths};
    const Barrier side = kinds[number % 7], before = kinds[(number * 3 + 1) % 7];
    barrier(side, e.land({b.x1 + 0.12f, b.z + 0.15f}), e.land({b.x1 + 0.12f, front}));
    if (kind != 4) {                        // one of five keeps his yard open, for the car
        const float gate = door, half = 0.62f;
        if (gate - half > b.x0 + 0.8f) barrier(before, e.land({b.x0 + 0.12f, front}), e.land({gate - half, front}));
        if (gate + half < b.x1 - 0.8f) barrier(before, e.land({gate + half, front}), e.land({b.x1 + 0.12f, front}));
    } else {
        put(e, "trailer", trailer(), {other, front - 2.2f}, rng.in(80, 100));
        put(e, "tyres", tyres(1), {door + 1.4f, front - 1.0f}, 20);
    }
    // Half of the ground is green, and there is his: a line, a tree, a heap that rots.
    const float middle = (b.x0 + b.x1) / 2;
    const vec2 low(gate_left ? door + 1.1f : b.x0 + 0.4f, b.z + 3.0f), high(gate_left ? b.x1 - 0.2f : door - 1.1f, front - 0.25f);
    if (kind != 4 && high.x - low.x > 2.5f && high.y - low.y > 2) {
        green(e, low, high, rng);
        if (kind == 1 && wide > 8.6f) washing_line(e.spot({middle, front - 3.0f}));
        else if (kind == 2) stand("apple", tree_for(kApple, 40, rng), e.spot((low + high) * 0.5f, rng.in(0, 360)).place({0, -0.04f, 0}, 0, vec3(rng.in(0.6f, 0.8f))), tree_sways(kApple, 40));
        else if (kind == 3) bed(e.spot({(low.x + high.x) / 2, high.y - 1.5f}), high.x - low.x - 0.6f, number % 2 ? Bed::Potatoes : Bed::Cabbage), bed(e.spot({(low.x + high.x) / 2, high.y - 3.0f}), high.x - low.x - 0.6f, Bed::Onions);
        put(e, "compost", compost(), {gate_left ? b.x1 - 0.9f : b.x0 + 1.1f, front - 1.0f}, rng.in(-6, 6));
    }
    if (from_walked_roads(e.land({door, b.z})) < 30) put(e, "flower pot", flower_pot(number), {door + (gate_left ? 0.95f : -0.95f), b.z + 0.35f});
    weeds(e, {b.x0, b.z + 0.2f}, {b.x1, front}, 0.7f, rng);
    // Along the wall.
    if (from_walked_roads(e.land({middle, b.z})) < 30) for (float x = b.x0 + 0.8f; x < b.x1 - 0.6f; x += 1.5f) if (std::abs(x - door) > 1.5f) stand("grass row", grass_row(static_cast<int>(rng.next() % 4), rng.unit() < 0.3f), e.spot({x, b.z + 0.10f}).place({}, 0, {1, rng.in(0.6f, 1.1f), 1}), 0.4f);
}

// ---- Beside the mouth of the street -------------------------------------------------------------------------------------------

// Somebody who builds keeps all that a building needs behind a fence of iron.
void builders_yard(const Edge& e, vec2 low, vec2 high, Rng& rng)
{
    const float gate = low.x + 5;
    barrier(Barrier::Iron, e.land(low), e.land({high.x, low.y})), barrier(Barrier::Iron, e.land({high.x, low.y}), e.land(high));
    barrier(Barrier::Iron, e.land({low.x, high.y}), e.land(low));
    barrier(Barrier::Iron, e.land({gate + 2.4f, high.y}), e.land(high)), barrier(Barrier::Iron, e.land({low.x, high.y}), e.land({gate - 2.4f, high.y}));
    put(e, "container", container(0), {high.x - 4.0f, low.y + 1.9f}, 180), put(e, "container", container(1), {high.x - 4.3f, low.y + 4.7f}, 178);
    for (int i = 0; i < 7; ++i) put(e, "pallets", pallets(static_cast<int>(rng.next() % 3)), {low.x + 1.4f + 1.45f * static_cast<float>(i), low.y + 1.2f + rng.in(-0.1f, 0.1f)}, rng.in(-5, 5));
    for (int i = 0; i < 3; ++i) put(e, "pallets", pallets(2 - i % 2), {high.x - 1.3f + rng.in(-0.1f, 0.1f), high.y - 2.0f - 1.3f * static_cast<float>(i)}, 90 + rng.in(-6, 6));
    put(e, "planks", planks(0), {low.x + 3.2f, low.y + 3.0f}), put(e, "planks", planks(1), {low.x + 7.4f, low.y + 3.1f}, 3);
    put(e, "heap", heap(0), {high.x - 4.2f, high.y - 4.0f}, 40), put(e, "heap", heap(1), {high.x - 7.6f, high.y - 3.4f}, 200);
    put(e, "water tank", water_tank(), {low.x + 1.2f, high.y - 4.0f}, 88), put(e, "water tank", water_tank(), {low.x + 1.15f, high.y - 5.5f}, 92);
    put(e, "tyres", tyres(1), {low.x + 1.2f, high.y - 7.2f}), put(e, "trailer", trailer(), {low.x + 10.5f, high.y - 5.0f}, 150);
    weeds(e, low, high, 0.5f, rng);
}

void garages(const Edge& e, vec2 from, int count, Rng& rng)       // their doors look to the south
{
    const int first = static_cast<int>(rng.next() % 4);
    for (int i = 0; i < count; ++i) put(e, "garage", garage(rng.unit() < 0.35f ? first : static_cast<int>(rng.next() % 4)), from + vec2((static_cast<float>(i) + 0.5f) * kGarageWide, 0));
    const float end = from.x + static_cast<float>(count) * kGarageWide;
    put(e, "tyres", tyres(0), {end + 0.5f, from.y - 1.0f}), put(e, "crates", crates(1), {from.x - 0.9f, from.y - 1.6f}, -90), put(e, "dustbin", dustbin(1), {end + 0.5f, from.y - 2.2f}, 90);
    for (float x = from.x; x < end; x += 1.5f) stand("grass row", grass_row(static_cast<int>(rng.next() % 4), false), e.spot({x + 0.7f, from.y - 5.75f}, 180).place({}), 0.4f);
}

// Trees and bushes in a double row, close enough that what is painted behind them stays a guess.
void screen(const Edge& e, vec2 from, vec2 to, Rng& rng)
{
    const float length = glm::distance(from, to);
    const vec2 way = (to - from) / length, over(-way.y, way.x);
    const auto grow = [&](const char* name, const TreeKind& kind, vec2 q, float size) { stand(name, tree_for(kind, 60, rng), e.spot(q, rng.in(0, 360)).place({0, -0.05f, 0}, 0, vec3(size)), tree_sways(kind, 60)); };
    for (float s = 1; s < length; s += rng.in(4.0f, 6.5f)) {
        const vec2 q = from + way * s + over * rng.in(-1.6f, 1.6f);
        const float u = rng.unit();
        if (u < 0.45f) grow("birch", kBirch, q, rng.in(0.65f, 0.95f));
        else if (u < 0.75f) grow("lime", kLime, q, rng.in(0.45f, 0.62f));
        else grow("oak", kOak, q, rng.in(0.45f, 0.60f));
    }
    for (float s = 0; s < length; s += rng.in(3.2f, 5.0f)) grow("bush", kBush, from + way * s + over * rng.in(1.8f, 3.6f), rng.in(0.6f, 1.05f));
}

// The mouth of the southern street. Each of the three quarters has its own order of the same things.
void mouth(const Edge& e, std::span<const Back> backs, size_t site)
{
    Rng rng(9450 + site);
    int number = static_cast<int>(3 * site);
    for (const Back& b : backs) {
        // Yards to the west end at the lane. To the east the houses stand forty metres further back, and before their yards there is room.
        if (b.x1 - b.x0 > 4.5f) yard(e, b, b.z > 28 ? 34.4f : b.z > 0 ? 33.4f : b.z < -10 ? 0.0f : b.z + 11.5f, number, number % 2 == 0, site == 0 && b.x0 > 25 && b.x1 < 37);
        ++number;
    }
    if (site != 1) {
        garages(e, {55, 19}, 6, rng), builders_yard(e, {76, 11}, {103, 33}, rng);
    } else {
        garages(e, {84, 19}, 6, rng), builders_yard(e, {54, 10}, {80, 32}, rng);
    }
    const float x = site == 1 ? 82.0f : 70.5f;
    put(e, "trailer", trailer(), {x, 25}, 200), put(e, "pallets", pallets(1), {site == 1 ? 82.5f : 54.0f, 21.5f}, 12);
    weeds(e, {52, 6}, {104, 34}, site ? 0.10f : 0.5f, rng), weeds(e, {-60, 33}, {34, 45}, site ? 0.10f : 0.5f, rng);
    // The lane between the yards and the allotments.
    const auto lane = [&](const char* name, int mesh, float west, float south, float turn = 0) { put(e, name, mesh, {west - 9.0f * static_cast<float>(site), south}, turn + 25.0f * static_cast<float>(site)); };
    lane("trailer", trailer(), 17.5f, 38.2f, 84), lane("planks", planks(1), 1.5f, 36.0f), lane("pallets", pallets(1), -6.0f, 36.6f, -4), lane("pallets", pallets(0), -4.4f, 36.9f, 30), lane("tyres", tyres(1), 24.4f, 36.0f, 100);
    lane("water tank", water_tank(), -14.5f, 36.4f, 4), garages(e, {site == 1 ? -52.0f : -34.0f, 40.6f}, 4, rng);
    if (site == 0) {
        // The largest wall of all looks at whoever arrives. Somebody has used that once.
        hang(e, "old sign", old_sign(), 44.35f, 6.25f, {41.2f, 50.5f, 30.0f, 13});
        green(e, {103.6f, 2}, {106.4f, 35}, rng), screen(e, {105, 34}, {105, 3}, rng);          // what is painted begins behind them
        put(e, "boat", boat(), {51.0f, 40.4f}, 14), put(e, "heap", heap(1), {46.9f, 43.6f}, 70), put(e, "planks", planks(1), {55.5f, 37.4f}, 8);
        for (int i = 0; i < 26; ++i) { const float a = rng.in(0, 2 * kPi), r = rng.in(0.8f, 1.9f); stand("clump", clump_mesh(rng.unit() < 0.5f ? Clump::Tall : Clump::Rye, rng.next()), e.spot({46.9f + r * std::cos(a), 43.6f + r * std::sin(a)}, rng.in(0, 360)).place({0, 0.95f * std::max(1 - r / 1.55f, 0.0f) - 0.04f, 0}, 0, vec3(rng.in(0.6f, 1.1f))), 0.4f); }
    }
    screen(e, {106, 41}, {184, 41}, rng), screen(e, {-140, 41}, {site == 1 ? -56.0f : -46.0f, 41}, rng);
}

// On the three sides from which nobody comes: trees and bushes along the gravel, thin enough that here and there one sees a wall, and close enough that nobody sees where the plate ends.
void belt(const Edge& e, size_t site)
{
    Rng rng(9470 + site);
    constexpr vec2 kLow(-143, -295), kHigh(187, 41);
    const vec2 corners[] = {{kHigh.x, kHigh.y}, {kHigh.x, kLow.y}, {kLow.x, kLow.y}, {kLow.x, kHigh.y}};
    for (int side = 0; side < 3; ++side) {
        const vec2 from = corners[side], to = corners[side + 1], way = glm::normalize(to - from), out(-way.y, way.x);
        const float length = glm::distance(from, to);
        const auto winds = [&](float s) { return 2.5f + 6.0f * noise2({s / 41, 0.5f + static_cast<float>(side)}, 0, 0, 9474 + static_cast<uint32_t>(site)); };       // or the hedge would be the straight line that it hides
        for (float s = 0; s < length; s += rng.in(8.5f, 13.5f)) {
            const vec2 q = from + way * s + out * (std::max(winds(s), 0.0f) + rng.in(-1.5f, 2.0f)), at = e.land(q);
            if (beside_roads(at, 8) < 4) continue;
            const float u = rng.unit(), size = rng.in(0.85f, 1.15f);
            const TreeKind& kind = u < 0.35f ? kLime : u < 0.70f ? kOak : kBirch;
            stand(u < 0.35f ? "lime" : u < 0.70f ? "oak" : "birch", tree_for(kind, 200, rng), e.spot(q, rng.in(0, 360)).place({0, -0.05f, 0}, 0, vec3(size * (u < 0.35f ? 0.62f : u < 0.70f ? 0.60f : 0.85f))), tree_sways(kind, 200));
        }
        for (float s = kThicket / 2; s < length; s += kThicket * rng.in(0.92f, 1.0f)) {
            const vec2 q = from + way * s + out * (std::max(winds(s), 0.0f) + rng.in(0.6f, 2.0f));
            if (beside_roads(e.land(q), 12) < 8 || rng.unit() < 0.12f) continue;
            stand("thicket", thicket(static_cast<int>(rng.next() % 3)), e.spot(q, glm::degrees(std::atan2(-way.y, way.x)) + rng.in(-4, 4) + (rng.unit() < 0.5f ? 180.0f : 0.0f)).place({}, 0, {1, rng.in(0.85f, 1.2f), 1}));
        }
        for (float s = 0; s < length; s += rng.in(11.0f, 19.0f)) {
            const vec2 q = from + way * s + out * (std::max(winds(s), 0.0f) + rng.in(1.5f, 4.0f));
            if (beside_roads(e.land(q), 8) < 3 || noise2(vec2(s / 23, static_cast<float>(side) + 0.5f), 0, 0, 9471 + static_cast<uint32_t>(site)) < -0.35f) continue;
            stand("bush", tree_for(kBush, 200, rng), e.spot(q, rng.in(0, 360)).place({0, -0.05f, 0}, 0, vec3(rng.in(0.9f, 1.4f))), tree_sways(kBush, 200));
        }
    }
}

}   // namespace

void outskirts()
{
    for (size_t n = 0; n < sites().size(); ++n) {
        const Edge e = {sites()[n].middle, street_height(n)};
        mouth(e, n == 0 ? std::span<const Back>(kBacks1) : n == 1 ? std::span<const Back>(kBacks2) : std::span<const Back>(kBacks3), n);
        belt(e, n);
    }
}

}   // namespace land
