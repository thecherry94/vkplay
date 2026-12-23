// Where rain falls (base/rain_map.h), without a GPU: a yard with a roof and
// a slope whose heights are known, damaged models, and our own scenes.
#include "base/rain_map.h"

#include <chrono>
#include <cstdio>
#include <limits>
#include <string>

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
        for (const auto [h, shelter, foot] : map.squares) {
            ground += h > kNoGround;
            open += h > kNoGround && h < 0.3f;
        }
        std::printf("the sky is open over %.0f %% of the ground\n", 100.0 * open / ground);
    }
    std::printf("%s\n", g_failures == 0 ? "rain map ok" : "rain map WRONG");
    return g_failures == 0 ? 0 : 1;
}
