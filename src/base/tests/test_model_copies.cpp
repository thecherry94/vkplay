// A model many times beside each other (base/model_copies.h), without a GPU: the
// order that everything else relies on, what copies share, and that nothing is
// counted beyond what its number can hold.
#include "base/accel_plan.h"
#include "base/compact_triangles.h"
#include "base/light_list.h"
#include "base/model.h"
#include "base/model_copies.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <cstring>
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

bool same_instances(const ModelData& a, size_t first_a, const ModelData& b, size_t first_b, size_t count)
{
    return first_a + count <= a.instances.size() && first_b + count <= b.instances.size() &&
           std::memcmp(a.instances.data() + first_a, b.instances.data() + first_b, count * sizeof(Instance)) == 0;
}

// Everything that whoever comes next takes for granted.
void check_copies(const char* name, const ModelData& one, uint32_t copies)
{
    ModelData many = one;
    CHECK(model_copies(many, copies));
    const size_t still = one.instances.size() - one.moving_instances, still_now = many.instances.size() - many.moving_instances;
    CHECK(many.moving_instances == one.moving_instances && many.travelling_instances == one.travelling_instances);
    CHECK(many.vertices.size() == one.vertices.size() && many.indices.size() == one.indices.size() && many.meshes.size() == one.meshes.size());
    // The model itself has not moved by a bit, and what moves is still last.
    CHECK(same_instances(one, 0, many, 0, still));
    CHECK(same_instances(one, still, many, still_now, one.moving_instances));

    size_t next = 0, resting = 0;
    bool moving = false;
    for (const NodeData& node : many.nodes) {
        CHECK(node.first_instance == next);
        moving = moving || node.moving != kNoNode;
        CHECK(moving == (node.moving != kNoNode));      // none that stands still comes after one that moves
        for (uint32_t i = 0; i < many.meshes[node.mesh].primitive_count; ++i, ++next) {
            CHECK(next < many.instances.size() && many.instances[next].primitive == many.meshes[node.mesh].first_primitive + i);
            CHECK(many.instances[next].world == node.world);
        }
        resting += node.moving == kNoNode;
    }
    CHECK(next == many.instances.size());

    // One structure per mesh, however often it is placed; the list of lamps and its regions hold.
    AccelPlan plan_one, plan_many;
    CHECK(accel_plan(one, plan_one) && accel_plan(many, plan_many));
    CHECK(plan_many.meshes.size() == plan_one.meshes.size() && plan_many.bending == plan_one.bending && plan_many.moving == plan_one.moving);
    const auto start = std::chrono::steady_clock::now();
    const LightListData list = light_list_build(many);
    const LightRegionsData regions = light_regions_build(list, many);
    // How far apart the lamps of one group lie, a mean by their power: that is how finely a region can choose.
    double spread = 0, power = 0;
    for (const LightGroup& group : regions.groups) {
        glm::vec3 lo(1e30f), hi(-1e30f);
        double of_group = 0;
        for (uint32_t i = group.first; i < group.first + group.count; ++i) {
            const LightTriangle& l = list.lights[i];
            if (!(l.density > 0)) continue;
            lo = glm::min(lo, l.corner);
            hi = glm::max(hi, l.corner);
            of_group += l.density * glm::length(glm::cross(l.edge1, l.edge2));
        }
        if (of_group > 0) spread += of_group * glm::length(hi - lo), power += of_group;
    }
    spread /= std::max(power, 1e-30);
    CHECK(spread < 12);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    CHECK(light_list_problem(many, list).empty());
    // What a lamp shines is worked out once for all copies. Each has to have what is its own.
    const LightListData alone = light_list_build(one);
    std::map<std::pair<uint32_t, uint32_t>, glm::vec3> shines;
    for (const LightTriangle& l : alone.lights) shines[{one.instances[l.instance].primitive, l.triangle}] = l.light;
    for (const LightTriangle& l : list.lights) CHECK((l.light == shines[{many.instances[l.instance].primitive, l.triangle}]));
    CHECK(light_regions_problem(list, regions).empty());
    std::printf("%s, %u copies: %zu objects, %zu of them resting nodes, %zu glowing triangles in %zu groups, of %.1f m, regions of %.2f m, %.0f ms\n", name, copies,
                many.instances.size(), resting, list.lights.size(), regions.groups.size(), spread, regions.per_metre > 0 ? 1 / regions.per_metre : 0.0f, ms);
}

// No two copies have a place in common.
void check_places(const ModelData& one, uint32_t copies)
{
    ModelData many = one;
    CHECK(model_copies(many, copies));
    const glm::vec2 step = model_copies_step(one);
    std::vector<glm::vec2> places;
    size_t of_first = 0;
    for (const NodeData& node : many.nodes) {
        if (node.mesh != one.nodes[0].mesh || node.moving != kNoNode) continue;
        ++of_first;
        places.push_back({node.world[3].x - one.nodes[0].world[3].x, node.world[3].z - one.nodes[0].world[3].z});
    }
    CHECK(of_first == copies);
    for (size_t i = 0; i < places.size(); ++i) {
        CHECK(places[i].x == std::round(places[i].x) && std::fmod(places[i].x, step.x) == 0 && std::fmod(places[i].y, step.y) == 0);
        for (size_t k = 0; k < i; ++k) CHECK(places[i] != places[k]);
    }
}

// Four squares: one that stands, one that sways, one that walks away, one that glows.
ModelData small_world()
{
    ModelData data;
    for (const glm::vec2 at : {glm::vec2(0, 0), glm::vec2(1, 0), glm::vec2(1, 1), glm::vec2(0, 1)}) {
        data.vertices.push_back({{at.x, at.y, 0}, at.x, {0, 0, 1}, at.y, {1, 0, 0, 1}});
    }
    data.indices = {0, 1, 2, 0, 2, 3};
    data.materials.resize(2);
    data.materials[1].emissive = glm::vec3(1);
    for (uint32_t i = 0; i < 4; ++i) {
        data.primitives.push_back({0, 6, 0, 4, i == 0 || i == 1 ? 1u : 0u, {0, 0, 0}, {1, 1, 0}});
        data.meshes.push_back({i, 1});
        glm::mat4 world(1.0f);
        world[3] = glm::vec4(2.0f * static_cast<float>(i), 0, static_cast<float>(i), 1);
        data.nodes.push_back({.mesh = i, .first_instance = i, .world = world});
        data.instances.push_back({i, world});
    }
    data.nodes[2].moving = 0;
    data.nodes[3].moving = 1;
    data.nodes[3].travels = true;
    data.moving_instances = 2;
    data.travelling_instances = 1;
    return data;
}

void check_refusals(const ModelData& lane)
{
    const auto refused = [](const char* what, const ModelData& data, uint32_t copies, const char* why) {
        ModelData many = data;
        const std::string problem = model_copies_problem(data, copies);
        const bool kept = !model_copies(many, copies) && many.instances.size() == data.instances.size() && many.nodes.size() == data.nodes.size();
        if (kept && problem.find(why) != std::string::npos) return;
        std::printf("FAIL %s: '%s' should say '%s'\n", what, problem.c_str(), why);
        ++g_failures;
    };
    refused("lamps", lane, 200, "glowing triangles");
    ModelData dark = lane;
    for (MaterialData& m : dark.materials) m.emissive = glm::vec3(0);
    refused("objects", dark, 2000, "can be numbered");
    refused("a number that overflows", dark, UINT32_MAX, "can be numbered");
    ModelData wide = small_world();
    wide.nodes[1].world[3].x = 3000;
    refused("too far", wide, 64, "too coarse");
    ModelData walker = small_world();
    walker.nodes.erase(walker.nodes.begin(), walker.nodes.begin() + 3);
    refused("nobody to repeat", walker, 2, "nothing");
    // The last one that fits, and the first that does not.
    uint32_t most = 1;
    while (model_copies_problem(lane, most + 1).empty()) ++most;
    std::printf("the lane fits %u times; then: %s\n", most, model_copies_problem(lane, most + 1).c_str());
    CHECK(most >= 64);
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    const ModelData small = small_world();
    for (const uint32_t copies : {1u, 2u, 3u, 4u, 5u, 7u, 64u}) {
        check_copies("four squares", small, copies);
        check_places(small, copies);
    }
    ModelData two = small;
    CHECK(model_copies(two, 2) && two.instances.size() == 4 + 3);       // the one that walks away is only there once
    ModelData beside = small;
    CHECK(model_copies(beside, 4, kBreakCopyBeside));
    CHECK(beside.instances[2].world != beside.nodes[2].world);          // the deliberate mistake is one

    for (const char* file : {"/night_alley/night_alley.gltf", "/night_alley/night_alley_walker.gltf"}) {
        ModelData lane;
        CHECK(model_load(std::string(argv[1]) + file, lane));
        for (const uint32_t copies : {1u, 4u, 64u}) check_copies(file, lane, copies);
        check_places(lane, 16);
        if (lane.moving_instances == 0) check_refusals(lane);
    }
    if (g_failures == 0) std::printf("all tests of copies passed\n");
    return g_failures == 0 ? 0 : 1;
}
