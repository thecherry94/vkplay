// Where rain falls (base/rain_map.h), without a GPU: a yard with a roof and
// a slope whose heights are known, a street with a house that rain must stay
// out of, damaged models, and our own scenes.
#include "base/rain_map.h"

#include <chrono>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>

namespace {

int g_failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                               \
        }                                                               \
    } while (0)

// A rectangle given by a corner and two sides.
void add(ModelData& data, glm::vec3 corner, glm::vec3 a, glm::vec3 b, bool holes = false)
{
    const uint32_t first = static_cast<uint32_t>(data.vertices.size()), index = static_cast<uint32_t>(data.indices.size());
    for (const glm::vec3 p : {corner, corner + a, corner + a + b, corner + b}) data.vertices.push_back({.position = p});
    data.indices.insert(data.indices.end(), {0, 1, 2, 0, 2, 3});
    data.materials.push_back({});
    data.materials.back().alpha_mask = holes;
    data.primitives.push_back({index, 6, first, 4, static_cast<uint32_t>(data.materials.size() - 1)});
    data.instances.push_back({static_cast<uint32_t>(data.primitives.size() - 1)});
}

void check_yard()
{
    ModelData data;
    add(data, {-5, 0, -5}, {10, 0, 0}, {0, 0, 10});            // the ground
    add(data, {1, 2.5f, 1}, {3, 0, 0}, {0, 1.5f, 3});          // a roof that climbs from 2.5 to 4 m
    add(data, {-4, 3, -4}, {2, 0, 0}, {0, 0, 2}, true);        // leaves: rain falls through
    add(data, {-3, 0, 3}, {2, 0, 0}, {0, 3, 0});               // a wall seen from above is a line
    const RainMap map = rain_map_build(data);
    CHECK(map.size == glm::uvec2(200, 200) && map.per_metre == 20.0f);
    for (const glm::vec3 at : {glm::vec3(0, 0, 0), glm::vec3(0, 5, 0), glm::vec3(-3, 1, -3), glm::vec3(2, 3.05f, 2), glm::vec3(2, 3.9f, 3.7f), glm::vec3(-4.99f, 0.1f, 4.99f)}) CHECK(open_to_sky(map, at));
    for (const glm::vec3 at : {glm::vec3(2, 0, 2), glm::vec3(2, 2.9f, 2), glm::vec3(3.9f, 3.0f, 3.5f), glm::vec3(0, -0.5f, 0), glm::vec3(7, 1, 0), glm::vec3(0, 1, -5.1f)}) CHECK(!open_to_sky(map, at));
    // The roof's edge to within a square.
    CHECK(open_to_sky(map, {0.93f, 1, 2}) && !open_to_sky(map, {1.07f, 1, 2}));
}

// How far it is to the next square that is lower, or a step higher, by asking all of them.
void check_neighbours()
{
    ModelData data;
    add(data, {0, 0, 0}, {4, 0, 0}, {0, 0, 4});
    uint32_t seed = 9;
    const auto any = [&](float most) { return static_cast<float>((seed = seed * 1664525u + 1013904223u) >> 16) / 65536.0f * most; };
    for (int i = 0; i < 25; ++i) add(data, {any(3.5f), any(4) < 1 ? any(0.4f) : any(3), any(3.5f)}, {0.05f + any(0.8f), 0, 0}, {0, 0, 0.05f + any(0.8f)});
    const RainMap map = rain_map_build(data, kBreakNoWalls);   // the pieces hang so low that they are walls, too
    const int wide = static_cast<int>(map.size.x), high = static_cast<int>(map.size.y);
    CHECK(wide == 80 && high == 80);
    double worst = 0, sum = 0;
    int sheltered = 0;
    for (int i = 0; i < wide * high; ++i) {
        float lower = kFarthest, step = kStepEnds;
        for (int j = 0; j < wide * high; ++j) {
            const float away = (glm::length(glm::vec2(i % wide - j % wide, i / wide - j / wide)) - 0.5f) / map.per_metre;
            const float rise = map.squares[j].height - map.squares[i].height;
            if (rise < -0.3f) lower = std::min(lower, away);
            if (rise > 0.05f && rise < 0.4f && away < 0.4f) step = std::min(step, away);
        }
        const double off = std::max(std::abs(map.squares[i].shelter * kFarthest / 65535.0f - lower), std::abs(map.squares[i].foot * kStepEnds / 255.0f - step));
        worst = std::max(worst, off);
        sum += off / (wide * high);
        sheltered += lower < kFarthest;
    }
    std::printf("shelter and foot: %.4f m off on average, %.3f m at most; %d of %d squares lie higher than one close by\n", sum, worst, sheltered, wide * high);
    CHECK(worst < 1e-3 && sheltered > 500);        // half a step of 8 bits is 0.8 mm
}

void add_box(ModelData& data, glm::vec3 lo, glm::vec3 hi)
{
    const glm::vec3 x(hi.x - lo.x, 0, 0), y(0, hi.y - lo.y, 0), z(0, 0, hi.z - lo.z);
    for (const glm::vec3 up : {glm::vec3(0), y}) add(data, lo + up, x, z);
    for (const glm::vec3 to : {glm::vec3(0), z}) add(data, lo + to, x, y);
    for (const glm::vec3 to : {glm::vec3(0), x}) add(data, lo + to, y, z);
}

// A street along z, at x < 0, and a house as in our scenes: the front wall 30 cm
// thick with a shop window, one with a pane and a doorway, a room 2.6 m high, and above it a hollow
// up to the roof at 7 m. Beside it a shed whose wall ends below its roof, a bridge, an awning.
ModelData street()
{
    ModelData data;
    add(data, {-4, 0, -6}, {10, 0, 0}, {0, 0, 16});
    add_box(data, {0, 0, 0}, {0.3f, 0.9f, 3});                  // the front: below the windows,
    add_box(data, {0, 2.2f, 0}, {0.3f, 7, 6});                  // above them and the door,
    for (const float z : {0.0f, 3.0f, 4.6f, 5.6f}) add_box(data, {0, 0, z}, {0.3f, 7, z + 0.4f});       // and between
    add_box(data, {0, 0, 3.4f}, {0.3f, 0.9f, 4.6f});
    add(data, {0.15f, 0.9f, 3.4f}, {0, 1.3f, 0}, {0, 0, 1.2f});
    data.materials.back().pane = 1.5f;                          // light gets through it, rain does not
    for (const float z : {0.0f, 5.8f}) add_box(data, {0, 0, z}, {4, 7, z + 0.2f});
    add_box(data, {3.8f, 0, 0}, {4, 7, 6});
    add(data, {0, 2.6f, 0}, {4, 0, 0}, {0, 0, 6});              // the ceiling
    add(data, {0, 7, 0}, {4, 0, 0}, {0, 0, 6});                 // the roof
    add_box(data, {0.35f, 0.7f, 0.5f}, {0.8f, 0.8f, 2.9f});     // a bench behind the first window
    add_box(data, {0, 0, 7}, {0.1f, 1.5f, 9});                  // the shed: 1.5 m of wall below a roof at 3 m
    add(data, {0, 3, 7}, {3, 0, 0}, {0, 0, 2});
    add(data, {-3, 2.5f, -4}, {2, 0, 0}, {0, 0, 2});            // the bridge
    add(data, {-1, 2.5f, 1}, {1, 0, 0}, {0, 0.3f, 0});          // the awning's front hangs down a little,
    add(data, {-1, 2.7f, 1}, {1, 0.3f, 0}, {0, 0, 1.5f});       // it climbs to the wall
    return data;
}
float blown_in(const RainMap& map, glm::vec3 at, float shift = 0)
{
    const glm::uvec2 square((glm::vec2(at.x, at.z) - map.corner) * map.per_metre);
    return open_to_sky(map, at) ? 1 : rain_blown_in(map.squares[size_t{square.y} * map.size.x + square.x], at.y, shift);
}

void check_rooms()
{
    const ModelData data = street();
    const RainMap map = rain_map_build(data), roofs = rain_map_build(data, kBreakNoWalls);
    struct Place {
        const char* what;
        glm::vec3 at;           // the middle of a square
        bool dry;
    };
    for (const Place& p : {
             Place{"the sill, outside", {0.025f, 0.9f, 0.725f}, false},
             Place{"the sill below the awning", {0.025f, 0.9f, 1.725f}, true},
             Place{"the bench at the window", {0.475f, 0.8f, 0.725f}, true},
             Place{"the floor behind the wall", {0.375f, 0, 3.225f}, true},
             Place{"the floor under the window", {0.375f, 0, 0.475f}, true},
             Place{"the sill before a pane", {0.025f, 0.9f, 4.025f}, false},
             Place{"the sill behind it", {0.225f, 0.9f, 4.025f}, true},
             Place{"the doorway, outside", {0.025f, 0, 5.325f}, false},
             Place{"two steps into the room", {0.775f, 0, 5.325f}, true},
             Place{"the attic", {0.375f, 3, 3.025f}, true},
             Place{"low in the shed", {0.175f, 0.5f, 8.025f}, true},
             Place{"in the shed, above the wall", {0.175f, 1.7f, 8.025f}, false},
         }) {
        // Dry even where the strongest gust gets to.
        const float shift = p.dry ? -0.5f : 0, now = blown_in(map, p.at, shift), before = blown_in(roofs, p.at, shift);
        std::printf("%-28s %.2f, with roofs only %.2f\n", p.what, now, before);
        CHECK(p.dry ? now == 0 && before > 0.2f : now > 0.2f && std::abs(now - before) < 0.3f);
    }
    // In the open, under the bridge and under the awning nothing has changed.
    double off = 0;
    int wet = 0;
    for (float z = -5.975f; z < 6; z += 0.05f) {
        for (float x = -3.975f; x < -0.1f; x += 0.05f) {
            for (const float y : {0.0f, 1.0f}) {
                off = std::max(off, std::abs(double{blown_in(map, {x, y, z})} - blown_in(roofs, {x, y, z})));
                wet += y == 0 && blown_in(map, {x, y, z}) > 0.1f && !open_to_sky(map, {x, y, z});
            }
        }
    }
    std::printf("under bridge and awning: at most %.3f off, %d squares get wet\n", off, wet);
    CHECK(off < 0.01 && wet > 300);
}

// A yard, and far away houses that say of themselves that no rain gets to them: they must not make the squares coarser.
void check_far_things()
{
    ModelData data;
    add(data, {-20, 0, -20}, {40, 0, 0}, {0, 0, 40});
    add(data, {-300, 0, -300}, {600, 0, 0}, {0, 0, 600});
    data.materials[1].sheltered = true;
    const RainMap map = rain_map_build(data), coarse = rain_map_build(data, kBreakFarCounts);
    std::printf("squares of %.3f m, with the far houses %.3f m\n", 1 / map.per_metre, 1 / coarse.per_metre);
    CHECK(map.per_metre == 20.0f && map.size == glm::uvec2(800, 800) && open_to_sky(map, {0, 1, 0}));
    CHECK(coarse.per_metre < 2.0f);
}

void check_odd_models()
{
    CHECK(rain_map_build({}).squares.empty() && !open_to_sky({}, {0, 0, 0}));
    ModelData leaves;
    add(leaves, {0, 0, 0}, {1, 0, 0}, {0, 0, 1}, true);
    CHECK(rain_map_build(leaves).squares.empty());
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    for (const float bad : {inf, nan, 1e30f}) {
        ModelData data;
        add(data, {0, 0, 0}, {1, 0, 0}, {0, 0, 1});
        add(data, {0, 1, 0}, {bad, 0, 0}, {0, 0, 1});
        const RainMap map = rain_map_build(data);
        CHECK(map.squares.size() == size_t{map.size.x} * map.size.y);
        CHECK(map.squares.empty() || open_to_sky(map, {0.7f, 0.5f, 0.6f}));
    }
    ModelData huge;                                            // as coarse as it must be
    add(huge, {-1e4f, 0, -10}, {2e4f, 0, 0}, {0, 0, 20});
    const RainMap map = rain_map_build(huge);
    CHECK(map.size.x == kMaxRainSquares && map.size.y >= 1 && open_to_sky(map, {5000, 1, 0}));
    // A small file can ask for a lot of work: one large floor, placed again and again.
    ModelData pile;
    add(pile, {-50, 0, -50}, {100, 0, 0}, {0, 0, 100});
    pile.instances.resize(300, pile.instances[0]);
    CHECK(rain_map_build(pile).squares.empty());
    pile.instances.resize(20);
    CHECK(open_to_sky(rain_map_build(pile), {1, 1, 1}));
}

}   // namespace

int main(int argc, char** argv)
{
    check_yard();
    check_neighbours();
    check_rooms();
    check_far_things();
    check_odd_models();
    if (argc == 2) {
        ModelData data;
        CHECK(model_load(std::string(argv[1]) + "/night_alley/night_alley.gltf", data));
        const auto start = std::chrono::steady_clock::now();
        const RainMap map = rain_map_build(data);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        std::printf("the lane: %u x %u squares of %.3f m, %.0f ms, %.2f MiB\n", map.size.x, map.size.y, 1 / map.per_metre, ms, map.squares.size() * sizeof(RainSquare) / 1048576.0);
        CHECK(open_to_sky(map, {0, 0.1f, 2}));                 // the middle of the lane
        CHECK(!open_to_sky(map, {-3.74f, 1.3f, -3.25f}));      // the bar's stove, below its ceiling
        CHECK(!open_to_sky(map, {-0.94f, 1.3f, -18.63f}));     // below the food cart's canopy
        size_t open = 0, ground = 0;
        for (const RainSquare& square : map.squares) {
            ground += square.height > kNoGround;
            open += square.height > kNoGround && square.height < 0.3f;
        }
        std::printf("the sky is open over %.0f %% of the ground\n", 100.0 * open / ground);
        // The mender's workshop is dry, and before the bar the ground under the canopy's edge is as wet as before.
        const RainMap roofs = rain_map_build(data, kBreakNoWalls);
        const std::pair<const char*, glm::vec3> in_the_workshop[] = {{"the sewing machine", {3.1f, 1.0f, -6.32f}}, {"the lamp's shade", {3.05f, 1.7f, -6.35f}}, {"the bench", {2.75f, 0.89f, -6.3f}}};
        for (const auto& [what, at] : in_the_workshop) {
            std::printf("%-20s %.2f, with roofs only %.2f\n", what, blown_in(map, at, -0.5f), blown_in(roofs, at, -0.5f));
            CHECK(blown_in(map, at, -0.5f) == 0 && blown_in(roofs, at, -0.5f) > 0.2f);
        }
        for (const float x : {-1.25f, -1.3f, -1.4f, -1.5f}) {
            const glm::vec3 at(x, 0.02f, -2.5f);               // where no lantern hangs, below which it would be drier
            std::printf("under the canopy at %.2f %.2f, with roofs only %.2f\n", x, blown_in(map, at), blown_in(roofs, at));
            CHECK(std::abs(blown_in(map, at) - blown_in(roofs, at)) < 0.1f && !open_to_sky(map, at));
        }
    }
    std::printf("%s\n", g_failures == 0 ? "rain map ok" : "rain map WRONG");
    return g_failures == 0 ? 0 : 1;
}
