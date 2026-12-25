// Unit test for wind over land (base/sway.h): the shaders, translated to C++, against the same in C++ and against what must be true of
// anything that stands in the wind: feet stay, nothing tears, gusts travel, and where a thing was is where it was drawn.
//   test_sway <folder for temporary files>
#include "base/accel_plan.h"
#include "base/model.h"
#include "base/sway.h"
#include "base/tests/cpu_shader.h"
#include "base/tests/gltf_file.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

extern "C" void cs_lean(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_bend(CpuGroups* groups, void* entry_parameters, void* globals);

static int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

using glm::vec2, glm::vec3;

template <typename T>
static VkDeviceAddress address(const std::vector<T>& items) { return reinterpret_cast<VkDeviceAddress>(items.data()); }

// A strip of squares of grass along the wind, half a metre apart, leaning as the shader makes them.
struct Meadow {
    Wind wind = {.strength = 1};
    std::vector<SwayPlace> places;
    std::vector<GpuInstance> instances;
    std::vector<GpuMovement> movement;
    std::vector<VkAccelerationStructureInstanceKHR> list;
    static constexpr uint32_t kStill = 3;

    explicit Meadow(float ripples = 1, float sways = 1)
    {
        for (uint32_t i = 0; i < 400; ++i) {
            const vec2 at = 0.5f * static_cast<float>(i) * wind.way;
            places.push_back({.place = at, .sways = sways, .ripples = ripples, .up = {0.1f, 0.9f, 0}, .parts = 1, .instance = kStill + i, .listed = kStill + i});
        }
        instances.assign(kStill + places.size() + 2, {});
        movement.assign(places.size() + 2, {});
        list.assign(kStill + places.size() + 2, {});
        for (const SwayPlace& p : places) {
            GpuInstance& g = instances[p.instance];
            for (int row = 0; row < 3; ++row) g.world[row] = {row == 0, p.up[row], row == 2, row == 0 ? p.place.x : row == 2 ? p.place.y : 0};
            std::memcpy(&list[p.instance].transform, g.world, 48);
        }
    }
    void step(float clock, float before, uint32_t mistake = 0)
    {
        const LeanPush push = {.places = address(places), .instances = address(instances), .movement = address(movement), .list = address(list), .wind = wind, .clock = clock,
                               .clock_before = before, .count = static_cast<uint32_t>(places.size()), .first_moving = kStill, .mistake = mistake};
        const LeanPush* globals = &push;
        CpuGroups groups = {{0, 0, 0}, {(push.count + kSwayGroup - 1) / kSwayGroup, 1, 1}};
        cs_lean(&groups, nullptr, &globals);
    }
    vec3 up(size_t i) const { return {instances[kStill + i].world[0].y, instances[kStill + i].world[1].y, instances[kStill + i].world[2].y}; }
    vec3 foot(size_t i) const { return {instances[kStill + i].world[0].w, instances[kStill + i].world[1].w, instances[kStill + i].world[2].w}; }
    vec3 came(size_t i) const { return {movement[i].rows[0].y, movement[i].rows[1].y, movement[i].rows[2].y}; }
};

// What must be true of a meadow; the mistakes each break one of these.
static bool feet_stay(uint32_t mistake)
{
    Meadow m;
    m.step(12, 12 - 1 / 60.0f, mistake);
    bool ok = true;
    for (size_t i = 0; i < m.places.size(); ++i) ok = ok && glm::distance(m.foot(i), vec3(m.places[i].place.x, 0, m.places[i].place.y)) < 1e-6f;
    return ok;
}
static bool ways_are_true(uint32_t mistake)
{
    Meadow m;
    m.step(12, 12, mistake);
    std::vector<vec3> before;
    for (size_t i = 0; i < m.places.size(); ++i) before.push_back(m.up(i));
    m.step(12 + 1 / 60.0f, 12, mistake);
    float worst = 0, moved = 0;
    for (size_t i = 0; i < m.places.size(); ++i) worst = std::max(worst, glm::distance(m.up(i) - m.came(i), before[i])), moved = std::max(moved, glm::length(m.up(i) - before[i]));
    return moved > 1e-3f && worst < 1e-5f;
}
static bool neighbours_agree(uint32_t mistake)
{
    Meadow m;
    float worst = 0;
    for (float clock : {3.0f, 30.0f, 77.0f}) {
        m.step(clock, clock, mistake);
        for (size_t i = 1; i < m.places.size(); ++i) worst = std::max(worst, glm::distance(m.up(i), m.up(i - 1)));
    }
    return worst < 0.35f;
}
static bool structures_agree(uint32_t mistake)
{
    Meadow m;
    m.step(12, 11.8f, mistake);
    bool ok = true;
    for (const SwayPlace& p : m.places) ok = ok && std::memcmp(&m.list[p.listed].transform, m.instances[p.instance].world, 48) == 0;
    return ok;
}

static void test_lean()
{
    CHECK(feet_stay(0) && !feet_stay(kBreakFeetSlide));
    CHECK(ways_are_true(0) && !ways_are_true(kBreakNothingLeant));
    CHECK(neighbours_agree(0) && !neighbours_agree(kBreakOwnClocks));
    CHECK(structures_agree(0) && !structures_agree(kBreakOldLean));

    // The shader and C++ mean the same wind.
    for (const float ripples : {1.0f, 0.0f}) {
        Meadow m(ripples, 0.6f);
        m.step(41.3f, 41.3f);
        float worst = 0;
        for (size_t i = 0; i < m.places.size(); ++i) {
            const vec2 lean = 0.6f * lean_at(m.wind, m.places[i].place, 41.3f, ripples);
            vec3 to = m.places[i].up + vec3(lean.x, 0, lean.y) * m.places[i].up.y;
            to *= glm::length(m.places[i].up) / glm::length(to);
            worst = std::max(worst, glm::distance(to, m.up(i)));
        }
        CHECK(worst < 2e-4f);
    }
    // What stands still, and what lies behind them in the tables, is left alone; stalks keep their length; nobody lies down.
    Meadow m;
    m.step(5, 5);
    CHECK(m.instances[0].world[1] == glm::vec4(0) && m.instances.back().world[1] == glm::vec4(0) && m.movement.back().rows[0] == glm::vec4(0));
    for (size_t i = 0; i < m.places.size(); ++i) CHECK(std::abs(glm::length(m.up(i)) - glm::length(m.places[i].up)) < 1e-5f && m.up(i).y > 0.45f);
    // Without wind all of it stands as in the file, and nothing has come from anywhere.
    m.wind.strength = 0;
    m.step(9, 8);
    for (size_t i = 0; i < m.places.size(); ++i) CHECK(glm::distance(m.up(i), m.places[i].up) < 1e-6f && glm::length(m.came(i)) < 1e-6f);
}

// The pattern of a gust is carried along: what is here now was GUST_SPEED metres upwind a second ago.
static void test_gust()
{
    const Wind wind = {.strength = 1};
    float worst = 0, least = 1, most = 0, mean = 0;
    constexpr int kTimes = 4000;
    for (int i = 0; i < kTimes; ++i) {
        const vec2 at(static_cast<float>(i % 61) * 7 - 200, static_cast<float>(i % 53) * 9 - 200);
        const float clock = 0.37f * static_cast<float>(i), here = gust_at(wind, at, clock);
        worst = std::max(worst, std::abs(here - gust_at(wind, at - 6.5f * wind.way, clock - 1)));
        least = std::min(least, here), most = std::max(most, here), mean += here / kTimes;
    }
    CHECK(worst < 0.02f && least == 0 && most > 0.9f);
    std::printf("gusts: mean %.2f\n", mean);
    CHECK(mean > 0.2f && mean < 0.5f);                   // mostly calm, now and then hard
    CHECK(wind_clock(4096.0 * 3 + 7) == 7 && wind_clock(-3) == 0);
}

// ---- Bending -----------------------------------------------------------------------

struct Bent {
    std::vector<uint32_t> rest, vertices;
    std::vector<vec3> ways;
    BendPush push;

    // A sheet of triangles in the x-y plane at depth z, `wide` metres and `high` metres large, in cells of `cell`.
    Bent(float wide, float high, float cell, float reach, float z = 0.2f)
    {
        std::vector<ModelVertex> sheet;
        const int nx = static_cast<int>(wide / cell), ny = static_cast<int>(high / cell);
        for (int y = 0; y <= ny; ++y) for (int x = 0; x <= nx; ++x) sheet.push_back({.position = {(static_cast<float>(x) - static_cast<float>(nx) / 2) * cell, static_cast<float>(y) * cell, z}, .u = 0, .normal = {0, 0, 1}, .v = 0, .tangent = {1, 0, 0, 1}});
        across = static_cast<uint32_t>(nx) + 1;
        for (const ModelVertex& v : sheet) {
            uint32_t words[kBendRestWords];
            std::memcpy(words, &v.position, 12);
            pack_directions(v, words + 3);
            rest.insert(rest.end(), words, words + kBendRestWords);
        }
        const auto count = static_cast<uint32_t>(sheet.size());
        for (const ModelVertex& v : sheet) for (int k = 0; k < 3; ++k) { uint32_t bits; std::memcpy(&bits, &v.position[k], 4); vertices.push_back(bits); }
        vertices.resize(vertices.size() + size_t{count} * 3);
        for (uint32_t i = 0; i < count; ++i) std::copy_n(&rest[i * kBendRestWords + 3], 2, &vertices[count * 3 + i * 3]);
        ways.resize(count);
        push = {.rest = address(rest), .vertices = address(vertices), .ways = address(ways), .count = count, .first_attribute = count * 3, .attribute_words = 3,
                .gust = 0.5f, .strength = 1, .height = high, .reach = reach, .leaves = reach > 0};
    }
    void step(float clock, bool fresh, uint32_t mistake = 0)
    {
        push.clock = clock, push.fresh = fresh, push.mistake = mistake;
        const BendPush* globals = &push;
        CpuGroups groups = {{0, 0, 0}, {(push.count + kSwayGroup - 1) / kSwayGroup, 1, 1}};
        cs_bend(&groups, nullptr, &globals);
    }
    vec3 at(uint32_t i) const { vec3 p; std::memcpy(&p, &vertices[i * 3], 12); return p; }
    vec3 rested(uint32_t i) const { vec3 p; std::memcpy(&p, &rest[i * kBendRestWords], 12); return p; }
    vec3 normal(uint32_t i) const
    {
        const uint32_t word = vertices[push.count * 3 + i * 3];
        vec2 e(static_cast<float>(static_cast<int16_t>(word & 0xffff)) / 32767, static_cast<float>(static_cast<int16_t>(word >> 16)) / 32767);
        vec3 n(e.x, e.y, 1 - std::abs(e.x) - std::abs(e.y));
        if (n.z < 0) n = {(1 - std::abs(e.y)) * (e.x >= 0 ? 1.0f : -1.0f), (1 - std::abs(e.x)) * (e.y >= 0 ? 1.0f : -1.0f), n.z};
        return glm::normalize(n);
    }
    uint32_t across = 0;
};

// The mean angle between the normals of the shader and those of the triangles as they are now, in degrees.
static float normals_off(uint32_t mistake)
{
    Bent b(0.6f, 0.9f, 0.01f, 0);
    b.step(3, true, mistake);
    float sum = 0, turned = 0;
    int count = 0;
    for (uint32_t i = b.across * 40; i + b.across + 1 < b.push.count; ++i) {
        if (i % b.across + 1 >= b.across) continue;
        const vec3 n = glm::normalize(glm::cross(b.at(i + 1) - b.at(i), b.at(i + b.across) - b.at(i)));
        sum += glm::degrees(std::acos(std::clamp(glm::dot(n, b.normal(i)), -1.0f, 1.0f)));
        turned += glm::degrees(std::acos(std::clamp(n.z, -1.0f, 1.0f)));
        ++count;
    }
    std::printf("normals: %.2f degrees off, the surface has turned by %.2f\n", sum / static_cast<float>(count), turned / static_cast<float>(count));
    return sum / static_cast<float>(count);
}

static void test_bend()
{
    for (const float reach : {0.0f, 6.0f}) {
        Bent b(reach > 0 ? 8.0f : 1.0f, reach > 0 ? 12.0f : 0.9f, reach > 0 ? 0.05f : 0.01f, reach);
        b.step(7, true);
        float most = 0, foot = 0, tears = 0;
        for (uint32_t i = 0; i < b.push.count; ++i) {
            const float gone = glm::distance(b.at(i), b.rested(i));
            most = std::max(most, gone);
            if (b.rested(i).y <= 0) foot = std::max(foot, gone);
            if (i % b.across > 0) tears = std::max(tears, std::abs(glm::distance(b.at(i), b.at(i - 1)) / glm::distance(b.rested(i), b.rested(i - 1)) - 1));
        }
        std::printf("bent like %s: up to %.3f m, feet %.4f m, stretched by %.2f at most\n", reach > 0 ? "a tree" : "grass", most, foot, tears);
        CHECK(foot < (reach > 0 ? 0.03f : 1e-6f) && most > 0.02f && most < sway_reach(0, b.push.height) && tears < 0.7f);
        // How far each vertex has come is the difference of two frames, and nothing in the first one.
        for (const vec3& way : b.ways) CHECK(way == vec3(0));
        std::vector<vec3> before;
        for (uint32_t i = 0; i < b.push.count; ++i) before.push_back(b.at(i));
        const auto wrong = [&](uint32_t mistake) {
            b.step(7, false);
            b.step(7.1f, false, mistake);
            float worst = 0;
            for (uint32_t i = 0; i < b.push.count; ++i) worst = std::max(worst, glm::distance(b.at(i) - b.ways[i], before[i]));
            return worst;
        };
        CHECK(wrong(0) < 1e-5f && wrong(kBreakNoWaysBent) > 1e-3f);
        b.push.strength = 0;
        b.step(9, false);
        for (uint32_t i = 0; i < b.push.count; i += 17) CHECK(glm::distance(b.at(i), b.rested(i)) < 1e-6f);
    }
    CHECK(normals_off(0) < 2.0f && normals_off(kBreakNormalsStiff) > 4.0f);
}

// Pieces of a plant are only put onto each other: a grain on its thread, a leaf on its twig. What touches at rest has to touch in a gust as well. So of thousands of pairs,
// a millimetre apart, none may part. The leaves of a tree flutter and its wood does not; there a leaf may move as far as its stalk is long.
static void test_touching()
{
    for (const float reach : {0.0f, 7.0f}) {
        const float high = reach > 0 ? 19.0f : 1.0f, wide = reach > 0 ? 7.0f : 0.5f;
        Bent one(1, 1, 0.05f, reach), other(1, 1, 0.05f, reach);
        uint32_t seed = 7;
        const auto random = [&seed] { return static_cast<float>((seed = seed * 1664525u + 1013904223u) >> 8) / 16777216.0f; };
        float apart = 0, leaf_from_twig = 0;
        for (int round = 0; round < 60; ++round) {
            for (uint32_t i = 0; i < one.push.count; ++i) {
                const vec3 at((2 * random() - 1) * wide, random() * high, (2 * random() - 1) * wide), beside = at + 0.001f * glm::normalize(vec3(random(), random(), random()) - 0.5f);
                std::memcpy(&one.rest[i * kBendRestWords], &at, 12);
                std::memcpy(&other.rest[i * kBendRestWords], &beside, 12);
            }
            for (Bent* b : {&one, &other}) b->push.height = high, b->push.gust = 1, b->push.strength = 1, b->push.wind = {0.7f, 0.7f};
            for (const uint32_t leaves : {0u, 1u}) {
                if (leaves && reach <= 0) continue;
                one.push.leaves = 0, other.push.leaves = leaves;            // wood, and beside it wood or a leaf
                one.step(3.7f * static_cast<float>(round), true), other.step(3.7f * static_cast<float>(round), true);
                for (uint32_t i = 0; i < one.push.count; ++i) {
                    float& most = leaves ? leaf_from_twig : apart;
                    most = std::max(most, glm::distance(one.at(i), other.at(i)));
                }
            }
        }
        std::printf("%s in the strongest gust: 1 mm at rest is %.2f mm at most; a leaf comes %.1f mm from its place at the twig\n", reach > 0 ? "a tree" : "grass", 1000 * apart, 1000 * leaf_from_twig);
        CHECK(apart < 0.002f && leaf_from_twig < 0.025f);
    }
}

// ---- From the file to the tables -----------------------------------------------------

static File field()
{
    File f = square("{\"doubleSided\":true}");
    const int places = f.floats({0, 0, 0, 3, 0, 0, 6, 0, 0}, 3);
    f.nodes = "{\"mesh\":0,\"extensions\":{\"EXT_mesh_gpu_instancing\":{\"attributes\":{\"TRANSLATION\":" + std::to_string(places) + "}}},\"extras\":{\"sways\":0.5}},{\"mesh\":0,\"extras\":{\"sways\":1}}";
    f.scene = "0,1";
    return f;
}

static void test_tables()
{
    // Of four objects three sway, and one that stands still comes before them.
    ModelData m;
    File f = field();
    f.nodes = "{\"mesh\":0,\"extras\":{\"sways\":0.5}},{\"mesh\":0}";
    CHECK(f.load(m) && m.swaying_instances == 1 && m.nodes.size() == 2 && m.nodes[0].sways == 0 && m.nodes[1].sways == 0.5f && m.instances.size() == 2);

    CHECK(field().load(m) && m.swaying_instances == 4 && m.meshes[0].windy == Windy::No);
    PackedVertices packed;
    CHECK(vertices_pack(m, packed));
    SwayTables t = sway_tables(m, packed);
    CHECK(t.places.size() == 4 && t.jobs.empty() && t.first_way == std::vector<uint32_t>(4, kNoWay) && sway_problem(m, packed, t).empty());

    // The same, bent as well: all four share one mesh, one job and one set of ways. The file has to say so, and says it at the mesh.
    f = field();
    f.of_mesh = "\"extras\":{\"windy\":2},";
    CHECK(f.load(m) && m.meshes[0].windy == Windy::Tree);
    f.of_mesh = "\"extras\":{\"windy\":1},";
    CHECK(f.load(m) && m.meshes[0].windy == Windy::Grass && vertices_pack(m, packed));
    AccelPlan plan;
    CHECK(accel_plan(m, plan) && plan.bending == 1 && plan.meshes.size() == 1 && plan.meshes[0].bends && plan.swaying == 4 && plan.moving == 0);
    t = sway_tables(m, packed);
    CHECK(t.jobs.size() == 1 && t.jobs[0].count == 4 && !t.jobs[0].alone && t.first_way == std::vector<uint32_t>(4, 1u << kTurnShift) && sway_problem(m, packed, t).empty());
    // Half of the triangles in one frame, half in the next, and structures know it as well as vertices.
    {
        ModelData many;
        for (const uint32_t triangles : {900u, 100u, 400u, 300u, 250u, 7u}) {
            many.meshes.push_back({static_cast<uint32_t>(many.primitives.size()), 1, triangles == 7 ? Windy::No : Windy::Tree});
            many.primitives.push_back({.index_count = 3 * triangles});
        }
        CHECK((wind_turns(many) == std::vector<uint8_t>{1, 1, 2, 2, 2, 0}));
        CHECK(plan.meshes[0].turn == t.jobs[0].turn && t.jobs[0].turn == 1);
    }
    const auto refused = [&](const auto& harm, const char* why) {
        SwayTables lies = t;
        harm(lies);
        const std::string problem = sway_problem(m, packed, lies);
        if (problem.find(why) == std::string::npos) std::printf("  '%s' instead of '%s'\n", problem.c_str(), why);
        return problem.find(why) != std::string::npos;
    };
    CHECK(refused([](SwayTables& l) { std::swap(l.places[0], l.places[1]); }, "out of order"));
    CHECK(refused([](SwayTables& l) { l.places.pop_back(); }, "missing"));
    CHECK(refused([](SwayTables& l) { l.places[2].instance = 9; }, "is not one that sways"));
    CHECK(refused([](SwayTables& l) { l.places[1].up.y = std::nanf(""); }, "impossible numbers"));
    CHECK(refused([](SwayTables& l) { l.jobs[0].count = 5; }, "the ways of another mesh"));
    CHECK(refused([](SwayTables& l) { l.jobs[0].turn = 3, l.first_way.assign(4, 3u << kTurnShift); }, "never its turn"));
    CHECK(refused([](SwayTables& l) { l.jobs[0].first_attribute += 1; }, "into other vertices"));
    CHECK(refused([](SwayTables& l) { l.first_way[3] = 7; }, "ways of another mesh"));
    CHECK(refused([](SwayTables& l) { l.rest.pop_back(); }, "resting vertices are missing"));
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::printf("usage: test_sway <folder for temporary files>\n");
        return 2;
    }
    g_out = argv[1];
    fs::create_directories(g_out);
    fs::copy_file(fs::path(VKPLAY_SOURCE_ASSETS) / "textures" / "uv_grid.png", g_out / "ldr_grid.png", fs::copy_options::overwrite_existing);
    test_gust();
    test_lean();
    test_bend();
    test_touching();
    test_tables();
    if (g_failures == 0) std::printf("all tests of the wind passed\n");
    return g_failures == 0 ? 0 : 1;
}
