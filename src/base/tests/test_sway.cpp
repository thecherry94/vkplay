// Unit test for wind over land (base/sway.h): the shaders, translated to C++, against the same in C++ and against what must be true of
// anything that stands in the wind: feet stay, nothing tears, gusts travel, and where a thing was is where it was drawn.
//   test_sway <folder for temporary files>
#include "base/accel_plan.h"
#include "base/model.h"
#include "base/moving.h"
#include "base/skinning.h"
#include "base/sway.h"
#include "base/tests/cpu_shader.h"
#include "base/tests/gltf_file.h"
#include "base/unwatched.h"
#include "base/wind.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

extern "C" void cs_lean(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_bend(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_ways_probe(CpuGroups* groups, void* entry_parameters, void* globals);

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
    bool trembles = false;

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
                               .clock_before = before, .count = static_cast<uint32_t>(places.size()), .first_moving = kStill, .mistake = mistake, .trembles = trembles ? 1u : 0u};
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
static bool ways_are_true(uint32_t mistake, bool trembles = false)
{
    Meadow m;
    m.trembles = trembles;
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

// In a street everything that sways feels the gust that carries its rain and steam (base/wind.h). How far the two are apart at most, also after hours.
static float other_than_steam(uint32_t mistake)
{
    const vec2 strongest(0.35f, -1.75f);
    const Wind wind = wind_of_scene(strongest, false, 1, mistake);
    float worst = 0, most = 0;
    for (int i = 0; i < 4000; ++i) {
        const double clock = i < 2000 ? 0.031 * i : 40000.0 + 0.031 * i;
        const vec2 at(38 + 0.001f * static_cast<float>(i), -40 - 0.07f * static_cast<float>(i % 2000));
        const float steam = glm::length(wind_at(strongest, clock, at.y)) / glm::length(strongest);
        worst = std::max(worst, std::abs(gust_at(wind, at, wind_clock(clock, wind.street > 0)) - steam)), most = std::max(most, steam);
    }
    CHECK(most > 0.95f);
    return worst;
}
static void test_street()
{
    std::printf("a flag and the steam beside it feel gusts that are %.4f apart, %.2f if the flag has that of the land (871)\n", other_than_steam(0), other_than_steam(kBreakOtherGust));
    CHECK(other_than_steam(0) < 0.01f && other_than_steam(kBreakOtherGust) > 0.5f);
    // Where grass or trees bend it is the land's wind, and without a gust in particles.txt as well.
    CHECK(wind_of_scene({0.35f, -1.75f}, true, 0.8f).street == 0 && wind_of_scene({0, 0}, false, 0.8f).street == 0 && wind_of_scene({0, 0}, false, 0.8f).way == Wind().way);
    CHECK(glm::distance(wind_of_scene({0.35f, -1.75f}, false, 0.8f).way, glm::normalize(vec2(0.35f, -1.75f))) < 1e-6f && wind_of_scene({0.35f, -1.75f}, false, 0.8f).strength == 0.8f);
}

// ---- Trembling ----------------------------------------------------------------------

// What trembling adds to the lean of squares that stand two metres apart, over half a minute.
struct Trembling {
    float size = 0;         // metres for each metre of height, on average
    float alike = 0;        // 0: neighbours know nothing of each other, 1: they go together
    float a_second = 0;     // how much of it is another a second later, 1: about all
};
static Trembling trembling(float ripples, uint32_t mistake)
{
    Meadow with(ripples), without(ripples);
    with.trembles = true;
    for (Meadow* m : {&with, &without}) for (SwayPlace& p : m->places) p.up = {0, 1, 0};
    std::vector<std::vector<float>> seen(with.places.size() / 4);
    for (int i = 0; i < 300; ++i) {
        const float clock = 20 + 0.1f * static_cast<float>(i);
        with.step(clock, clock, mistake), without.step(clock, clock);
        for (size_t k = 0; k < seen.size(); ++k) seen[k].push_back(with.up(4 * k).x / with.up(4 * k).y - without.up(4 * k).x / without.up(4 * k).y);
    }
    const auto product = [](const std::vector<float>& a, const std::vector<float>& b, size_t later) {
        float sum = 0;
        for (size_t i = 0; i + later < a.size(); ++i) sum += a[i] * b[i + later];
        return sum / static_cast<float>(a.size() - later);
    };
    float own = 0, beside = 0, later = 0;
    for (size_t k = 0; k + 1 < seen.size(); ++k) own += product(seen[k], seen[k], 0), beside += product(seen[k], seen[k + 1], 0), later += product(seen[k], seen[k], 10);
    return {std::sqrt(own / static_cast<float>(seen.size() - 1)), beside / std::max(own, 1e-20f), 1 - later / std::max(own, 1e-20f)};
}
static void test_trembling()
{
    const Trembling t = trembling(1, 0);
    std::printf("squares of grass tremble by %.3f metres for each of height; those 2 m apart %.2f alike (940: %.2f); after a second %.2f of it is new\n", t.size, t.alike, trembling(1, kBreakAllTremble).alike, t.a_second);
    CHECK(t.size > 0.02f && t.size < 0.08f && std::abs(t.alike) < 0.25f && t.a_second > 0.5f);
    CHECK(trembling(1, kBreakAllTremble).alike > 0.95f);
    CHECK(trembling(0.02f, 0).size < 0.002f);                   // eight metres wide: the mean of all that is in it
    CHECK(ways_are_true(0, true) && !ways_are_true(kBreakTrembleUntold, true));
    // Trees and washing do not, to the last bit; and what trembles keeps its length and its feet. The same in C++.
    for (const auto& [ripples, up] : {std::pair{0.0f, vec3(0, 1, 0)}, {1.0f, vec3(0, -1, 0)}, {1.0f, vec3(0.1f, 0.9f, 0)}}) {
        Meadow with(ripples, 0.85f), without(ripples, 0.85f);
        with.trembles = true;
        for (Meadow* m : {&with, &without}) for (SwayPlace& p : m->places) p.up = up;
        with.step(33.3f, 33.2f), without.step(33.3f, 33.2f);
        const bool grass = ripples > 0 && up.y > 0;
        float worst = 0;
        for (size_t i = 0; i < with.places.size(); ++i) {
            CHECK(grass || (with.up(i) == without.up(i) && with.came(i) == without.came(i)));
            CHECK(std::abs(glm::length(with.up(i)) - glm::length(up)) < 1e-5f && with.foot(i) == without.foot(i));
            const vec2 at = with.places[i].place, lean = 0.85f * (lean_at(with.wind, at, 33.3f, ripples) + tremble_at(with.wind, at, 33.3f, ripples));
            const vec3 to = up + vec3(lean.x, 0, lean.y) * up.y;
            if (grass) worst = std::max(worst, glm::distance(to * (glm::length(up) / glm::length(to)), with.up(i)));
        }
        CHECK(worst < 2e-4f);
    }
}

static float trees_lag(uint32_t mistake, bool cloth = false);     // seconds behind the grass; cloth: washing instead of trees

static void test_lean()
{
    CHECK(feet_stay(0) && !feet_stay(kBreakFeetSlide));
    CHECK(ways_are_true(0) && !ways_are_true(kBreakNothingLeant));
    CHECK(neighbours_agree(0) && !neighbours_agree(kBreakOwnClocks));
    CHECK(structures_agree(0) && !structures_agree(kBreakOldLean));
    std::printf("trees follow a gust after %.1f s\n", trees_lag(0));
    CHECK(trees_lag(0) >= 0.35f && trees_lag(0) <= 2 && trees_lag(kBreakNoDelay) < 0.15f);

    // The shader and C++ mean the same wind.
    for (const auto& [ripples, street] : {std::pair{1.0f, false}, {0.0f, false}, {1.0f, true}, {0.0f, true}}) {
        Meadow m(ripples, 0.6f);
        if (street) m.wind = wind_of_scene({0.35f, -1.75f}, false, 1);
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
    // Washing hangs: its axis points down. Its lower end goes where the wind goes, keeps its distance from the line, and comes later than the grass does, but sooner than a tree.
    const auto taken_along = [](uint32_t mistake) {
        Meadow m(1, 0.5f);
        for (SwayPlace& p : m.places) p.up = {0, -1, 0};
        float along = 0, off = 0;
        for (const float clock : {5.0f, 23.0f, 41.3f, 60.0f}) {
            m.step(clock, clock, mistake);
            for (size_t i = 0; i < m.places.size(); ++i) {
                along += glm::dot(vec2(m.up(i).x, m.up(i).z), m.wind.way) / static_cast<float>(4 * m.places.size()), off = std::max(off, std::abs(glm::length(m.up(i)) - 1));
                CHECK(m.up(i).y < -0.5f);
            }
        }
        CHECK(off < 1e-5f);
        return along;
    };
    std::printf("the lower ends of washing are %.2f m downwind of the line, on average\n", taken_along(0));
    CHECK(taken_along(0) > 0.1f && taken_along(kBreakHangsUpwards) < -0.1f);
    std::printf("and follow the gust after %.1f s\n", trees_lag(0, true));
    CHECK(trees_lag(0, true) >= 0.15f && trees_lag(0, true) < trees_lag(0) && trees_lag(kBreakNoDelay, true) < 0.15f);
    {
        Meadow m(1, 0.6f);
        for (SwayPlace& p : m.places) p.up = {0, -1, 0};
        m.step(41.3f, 41.3f);
        for (size_t i = 0; i < m.places.size(); ++i) {
            const vec2 lean = 0.6f * lean_at(m.wind, m.places[i].place, 41.3f, 1, true);
            CHECK(glm::distance(m.up(i), glm::normalize(vec3(lean.x, -1, lean.y))) < 2e-4f);
        }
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
                .gust = 0.5f, .strength = 1, .height = high, .reach = reach, .swing = 0.5f};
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
        const uint32_t word = vertices[push.first_attribute + i * 3];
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

// Pieces of a plant are only put onto each other: a grain on its thread, a twig on its bough. What touches at rest has to touch in a gust as well. So of thousands of pairs,
// a millimetre apart, none may part. (Leaves: below.)
static void test_touching()
{
    for (const float reach : {0.0f, 7.0f}) {
        const float high = reach > 0 ? 19.0f : 1.0f, wide = reach > 0 ? 7.0f : 0.5f;
        Bent one(1, 1, 0.05f, reach), other(1, 1, 0.05f, reach);
        uint32_t seed = 7;
        const auto random = [&seed] { return static_cast<float>((seed = seed * 1664525u + 1013904223u) >> 8) / 16777216.0f; };
        float apart = 0;
        for (int round = 0; round < 60; ++round) {
            for (uint32_t i = 0; i < one.push.count; ++i) {
                const vec3 at((2 * random() - 1) * wide, random() * high, (2 * random() - 1) * wide), beside = at + 0.001f * glm::normalize(vec3(random(), random(), random()) - 0.5f);
                std::memcpy(&one.rest[i * kBendRestWords], &at, 12);
                std::memcpy(&other.rest[i * kBendRestWords], &beside, 12);
            }
            for (Bent* b : {&one, &other}) b->push.height = high, b->push.gust = b->push.swing = 1, b->push.strength = 1, b->push.wind = {0.7f, 0.7f};
            one.step(3.7f * static_cast<float>(round), true), other.step(3.7f * static_cast<float>(round), true);
            for (uint32_t i = 0; i < one.push.count; ++i) apart = std::max(apart, glm::distance(one.at(i), other.at(i)));
        }
        std::printf("%s in the strongest gust: 1 mm at rest is %.2f mm at most\n", reach > 0 ? "a tree" : "grass", 1000 * apart);
        CHECK(apart < 0.002f);
    }
}

// book-begin: leaves-turn
// Leaves of four corners: the end of the stalk, the tip, and both sides. Beside them, as wood, a twig that ends where the stalk does. What a gust makes of them in two seconds:
struct Turning {
    float torn = 0;         // metres: how far a stalk came away from its twig
    float bent = 0;         // metres: how much a leaf changed its shape
    float turns = 0;        // degrees: how far most leaves turn from one side to the other
    float alike = 0;        // 0 to 1: how much a leaf turns when its neighbour does
    float lit_wrong = 0;    // degrees between the normal that is told and the leaf's own
};
static Turning leaves_in_wind(float gust, uint32_t mistake)
{
    Bent leaves(1, 1, 0.05f, 7), twigs(1, 1, 0.05f, 7);
    const uint32_t count = leaves.push.count / 4;
    leaves.push.count = twigs.push.count = 4 * count;
    leaves.push.leaves = 1;
    uint32_t seed = 11;
    const auto random = [&seed] { return static_cast<float>((seed = seed * 1664525u + 1013904223u) >> 8) / 16777216.0f; };
    for (uint32_t i = 0; i < count; ++i) {
        const vec3 stalk(6 * random() - 3, 4 + 12 * random(), 6 * random() - 3), along = glm::normalize(vec3(random() - 0.5f, -0.4f * random(), random() - 0.5f)), side = glm::normalize(glm::cross(along, vec3(0.1f, 1, 0.2f)));
        const vec3 corners[4] = {stalk, stalk + 0.07f * along, stalk + 0.03f * along + 0.03f * side, stalk + 0.03f * along - 0.03f * side};
        for (uint32_t c = 0; c < 4; ++c) {
            uint32_t* to = &leaves.rest[(4 * i + c) * kBendRestWords];
            uint32_t words[2];
            pack_directions({.position = {}, .u = 0, .normal = glm::cross(side, along), .v = 0, .tangent = {1, 0, 0, 1}}, words);
            std::memcpy(to, &corners[c], 12), to[3] = words[0], to[4] = c;
            std::memcpy(&twigs.rest[(4 * i + c) * kBendRestWords], &stalk, 12);
        }
    }
    for (Bent* b : {&leaves, &twigs}) b->push.height = 19, b->push.gust = b->push.swing = gust;
    Turning result;
    std::vector<std::vector<float>> angles(count);
    std::vector<float> widest;
    for (int frame = 0; frame < 60; ++frame) {
        const float clock = 20 + static_cast<float>(frame) / 30;
        leaves.step(clock, frame == 0, mistake), twigs.step(clock, frame == 0);
        for (uint32_t i = 0; i < count; ++i) {
            const vec3 a = leaves.at(4 * i), b = leaves.at(4 * i + 1), c = leaves.at(4 * i + 2), d = leaves.at(4 * i + 3), normal = glm::normalize(glm::cross(c - d, b - a));
            result.torn = std::max(result.torn, glm::distance(a, twigs.at(4 * i)));
            result.bent = std::max({result.bent, std::abs(glm::distance(a, b) - 0.07f), std::abs(glm::distance(c, d) - 0.06f), std::abs(glm::distance(a, c) - 0.0424264f)});
            result.lit_wrong = std::max(result.lit_wrong, glm::degrees(std::acos(std::clamp(glm::dot(normal, leaves.normal(4 * i)), -1.0f, 1.0f))));
            const vec3 level = glm::normalize(c - d);
            angles[i].push_back(glm::degrees(std::asin(std::clamp(level.y, -1.0f, 1.0f))));
        }
    }
    for (const std::vector<float>& of : angles) widest.push_back(*std::ranges::max_element(of) - *std::ranges::min_element(of));
    std::ranges::nth_element(widest, widest.begin() + count / 2);
    result.turns = widest[count / 2];
    for (uint32_t i = 0; i + 1 < count; ++i) {
        float ab = 0, aa = 0, bb = 0;
        for (size_t f = 1; f < angles[i].size(); ++f) {
            const float a = angles[i][f] - angles[i][f - 1], b = angles[i + 1][f] - angles[i + 1][f - 1];
            ab += a * b, aa += a * a, bb += b * b;
        }
        result.alike += ab / std::sqrt(std::max(aa * bb, 1e-12f)) / static_cast<float>(count - 1);
    }
    return result;
}

static void test_leaves()
{
    const Turning gust = leaves_in_wind(1, 0), calm = leaves_in_wind(0, 0);
    std::printf("leaves: torn off by %.4f mm, out of shape by %.4f mm; most turn by %.0f degrees in a gust and by %.0f in a calm; normals %.2f degrees off; neighbours alike %.2f\n", 1000 * gust.torn, 1000 * gust.bent, gust.turns,
                calm.turns, gust.lit_wrong, gust.alike);
    CHECK(gust.torn == 0 && calm.torn == 0 && gust.bent < 2e-5f);
    CHECK(gust.turns > 30 && gust.turns < 110 && calm.turns > 2 && calm.turns < 15);
    CHECK(gust.lit_wrong < 0.2f && std::abs(gust.alike) < 0.2f);
    CHECK(leaves_in_wind(1, kBreakTurnsAboutTip).torn > 0.01f);
    CHECK(leaves_in_wind(1, kBreakAllAlike).alike > 0.8f);
    CHECK(leaves_in_wind(1, kBreakLeavesUnlit).lit_wrong > 20);
}
// book-end: leaves-turn

// When a gust comes grass goes with it, and a tree some time later. Seconds between the two, over many gusts: how far the one curve has to be moved until both rise together.
static float trees_lag(uint32_t mistake, bool cloth)
{
    Meadow trees(cloth ? 0.02f : 0.0f, 1), grass(0.02f, 1);
    if (cloth) for (SwayPlace& p : trees.places) p.up = {0, -1, 0};
    std::vector<std::pair<float, float>> leans;
    constexpr float kStep = 0.1f;
    for (int i = 0; i < 1200; ++i) {
        const float clock = 50 + kStep * static_cast<float>(i);
        trees.step(clock, clock, mistake), grass.step(clock, clock);
        const auto with_wind = [&](const Meadow& m) { return m.up(7).x * m.wind.way.x + m.up(7).z * m.wind.way.y; };
        leans.push_back({with_wind(grass), with_wind(trees)});
    }
    for (size_t i = 0; i + 1 < leans.size(); ++i) leans[i] = {leans[i + 1].first - leans[i].first, leans[i + 1].second - leans[i].second};
    leans.pop_back();
    float best = -1, lag = 0;
    for (size_t shift = 0; shift < 40; ++shift) {
        float ab = 0, a1 = 0, b1 = 0, aa = 0, bb = 0;
        const size_t n = leans.size() - 40;
        for (size_t i = 0; i < n; ++i) {
            const float a = leans[i].first, b = leans[i + shift].second;
            ab += a * b, a1 += a, b1 += b, aa += a * a, bb += b * b;
        }
        const auto count = static_cast<float>(n);
        const float fits = (ab / count - a1 * b1 / count / count) / std::sqrt((aa / count - a1 * a1 / count / count) * (bb / count - b1 * b1 / count / count));
        if (fits > best) best = fits, lag = kStep * static_cast<float>(shift);
    }
    return lag;
}

// ---- How often ---------------------------------------------------------------------

static void test_pace()
{
    // The closer the more often, and the wind in a crown never comes or goes at once: somebody who runs does not see it.
    uint32_t every = 0;
    float share = 0, step = 0;
    for (float away = 400; away >= 0; away -= 4.2f / 60) {
        const WindPace pace = wind_pace(away, true);
        CHECK((every == 0 || pace.every <= every) && pace.share >= share && kSeldomest % pace.every == 0);
        step = std::max(step, pace.share - share), every = pace.every, share = pace.share;
    }
    CHECK(every == 2 && share == 1 && step < 0.005f && wind_pace(400, true).share == 0 && wind_pace(25, false).every == kSeldomest && wind_pace(25, false).share == 1);

    // How far boughs go in a picture of 1920x1080 until their mesh is bent the next time: the outer half of a crown in a strong gust.
    const auto goes = [](float away, uint32_t frames) {
        Bent b(8, 16, 0.25f, 4);
        b.push.gust = b.push.swing = 1, b.push.strength = 0.8f;
        double sum = 0;
        int count = 0;
        for (int k = 0; k < 40; ++k) {
            const float clock = 3.1f * static_cast<float>(k);
            b.step(clock, true), b.step(clock + static_cast<float>(frames) / 60, false);
            for (uint32_t i = 0; i < b.push.count; ++i) if (b.rested(i).y > 8 && std::abs(b.rested(i).x) > 2) sum += glm::length(b.ways[i]), ++count;
        }
        return static_cast<float>(sum / count) / away * 935;            // pixels for each metre of width one metre away
    };
    std::printf("between two bendings boughs go %.2f pixels at 5 m, %.2f at 30, %.2f at 60, %.2f at 100\n", goes(5, wind_pace(5, true).every), goes(30, wind_pace(30, true).every), goes(60, wind_pace(60, true).every), goes(100, wind_pace(100, true).every));
    CHECK(goes(30, wind_pace(30, true).every) < 0.5f && goes(60, wind_pace(60, true).every) < 0.5f);

    // Nobody waits longer than their pace says, and no frame has much more to do than the others: a hand that is too large for that is alone in its frame.
    uint32_t seed = 5;
    const auto random = [&seed](uint32_t n) { return static_cast<uint32_t>(((seed = seed * 1664525u + 1013904223u) >> 8) % n); };
    double worst = 0;
    for (int round = 0; round < 300; ++round) {
        std::vector<uint32_t> triangles(3 + random(20)), often(triangles.size());
        for (size_t h = 0; h < often.size(); ++h) often[h] = 2u << random(3), triangles[h] = 1000 + random(200'000);
        const std::vector<uint32_t> phases = wind_phases(triangles, often);
        double load[kSeldomest] = {}, all = 0;
        for (size_t h = 0; h < often.size(); ++h) {
            CHECK(phases[h] < often[h]);
            all += static_cast<double>(triangles[h]) / often[h];
            for (uint32_t f = phases[h]; f < kSeldomest; f += often[h]) load[f] += triangles[h];
        }
        worst = std::max(worst, (*std::ranges::max_element(load) - all) / *std::ranges::max_element(triangles));
    }
    std::printf("the fullest frame has at most %.2f of the largest mesh more to do than the mean\n", worst);
    CHECK(worst < 1);

    // Three hands: one tree close by, one 80 metres away, one so far away that it only leans. Then the clock stands, and then the wind dies down.
    SwayTables t;
    t.hand_triangles = {0, 1000, 5000, 3000};
    const float at[] = {10, 80, 300};
    for (uint32_t h = 0; h < 3; ++h) t.bend_places.push_back({{-2, 0, -at[h] - 4}, {2, 9, -at[h]}, h + 1});
    const auto who = [](float x) { return Onlooker{.view = frustum_from(glm::perspective(1.0f, 1.8f, 0.1f, 1000.0f) * glm::translate(glm::mat4(1), {-x, -1.7f, 0})), .place = {x, 1.7f, 0}}; };
    Sway sway;
    const auto choose = [&](const Onlooker& from, float strength, float now, bool still, bool all) { sway_choose(sway, t, &from, strength, now, still, all); };
    choose(who(0), 1, 5, false, true);
    CHECK(sway.turns == 0b1110);                        // at first everything
    int bent[4] = {};
    float clock = 5;
    for (int i = 0; i < 80; ++i) {
        choose(who(0), 1, clock += 1 / 60.0f, false, false);
        for (int h = 0; h < 4; ++h) bent[h] += sway.turns >> h & 1;
    }
    CHECK(bent[0] == 0 && bent[1] == 40 && bent[2] == 10 && bent[3] == 0);
    choose(who(0), 1, clock, true, false);
    for (uint32_t h = 1; h < 3; ++h) CHECK(sway.hands[h].clock == clock);          // whoever was behind has caught up
    choose(who(0), 1, clock, true, false);
    CHECK(sway.turns == 0);
    // Walking about while the clock stands: what feels more or less of the wind is bent anew, nothing else.
    t.bend_places[1] = {{-2, 0, -124}, {2, 9, -120}, 2};
    choose(who(0), 1, clock, true, false);
    CHECK(sway.turns == 0b100 && sway.hands[2].blows > 0.4f && sway.hands[2].blows < 0.6f);
    choose(who(0), 0, clock, false, false);
    choose(who(0), 0, clock += 1, true, false);
    for (uint32_t h = 1; h < 4; ++h) CHECK(sway.hands[h].blows == 0);
    choose(who(0), 0, clock += 1, true, false);
    CHECK(sway.turns == 0);                             // in a calm time does nothing
    // Asked to look at nobody, it bends all of them, and fully.
    int all[4] = {};
    for (int i = 0; i < 80; ++i) {
        sway_choose(sway, t, nullptr, 1, clock += 1 / 60.0f, false, false);
        for (int h = 0; h < 4; ++h) all[h] += sway.turns >> h & 1;
    }
    CHECK(all[1] == 40 && all[2] == 40 && all[3] == 40 && sway.hands[3].blows == 1);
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

// How far the middle of a triangle has come, say those whom motion vectors are for: its mesh was bent by 0.1 m towards z when it was last its turn, and the object leant by nothing.
static float way_told(uint32_t hand, uint32_t turns)
{
    ModelData m;
    PackedVertices packed;
    CHECK(field().load(m) && vertices_pack(m, packed));
    const std::vector<GpuInstance> instances = {gpu_instance(m, packed, m.instances[0], kInstanceBends)};
    const std::vector<GpuMovement> movement(1);
    const std::vector<uint32_t> first = {1 | hand << kHandShift};           // the first way in the buffer belongs to somebody else
    const std::vector<vec3> bent(5, vec3(0, 0, 0.1f));
    float told[3] = {};
    struct {
        VkDeviceAddress vertices, indices, instances, materials;
        WaysRef ways;
        float* told;
    } push = {address(packed.words), address(m.indices), address(instances), 0, {.movement = address(movement), .bent = address(bent), .first_way = address(first), .first_moving = 0, .first_traveller = 0, .turns = turns}, told};
    const void* globals = &push;
    CpuGroups groups = {{0, 0, 0}, {1, 1, 1}};
    cs_ways_probe(&groups, nullptr, &globals);
    CHECK(told[0] == 0 && told[1] == 0);
    // The rasterizer asks the processor for the same.
    Skinning skinning;
    skinning.starts = first, skinning.ways.address = 4096;
    CHECK(skinning_ways(skinning, 0, turns) == (told[2] > 0 ? 4096 + sizeof(vec3) : 0));
    return told[2];
}
static void test_rests_have_not_come()
{
    for (const uint32_t hand : {1u, 7u, kHands - 1}) {
        CHECK(std::abs(way_told(hand, 1u << hand) - 0.1f) < 1e-6f && std::abs(way_told(hand, UINT32_MAX) - 0.1f) < 1e-6f);
        CHECK(way_told(hand, 0) == 0 && way_told(hand, ~(1u << hand)) == 0);         // others were bent, this one was not
    }
    CHECK(std::abs(way_told(0, 0) - 0.1f) < 1e-6f);     // joints bend in every frame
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
    {
        const SwayTables leans = sway_tables(m, packed);            // as a whole; nothing is bent, and the wind is that of the land
        AccelPlan stiff;
        CHECK(leans.jobs.empty() && leans.trembles && leans.land && sway_problem(m, packed, leans).empty() && leans.places.size() == 4);
        CHECK(accel_plan(m, stiff) && stiff.bending == 0 && stiff.meshes.size() == 1);
    }
    m.meshes[0].windy = Windy::Blades;
    CHECK(!sway_tables(m, packed).trembles && sway_tables(m, packed).land);          // each blade for itself
    AccelPlan plan;
    CHECK(accel_plan(m, plan) && plan.bending == 1 && plan.meshes.size() == 1 && plan.meshes[0].bends && plan.swaying == 4 && plan.moving == 0);
    t = sway_tables(m, packed);
    CHECK(t.jobs.size() == 1 && t.jobs[0].count == 4 && !t.jobs[0].alone && t.first_way == std::vector<uint32_t>(4, 1u << kHandShift) && sway_problem(m, packed, t).empty());
    // Of a tree each corner of a leaf knows which one it is: here one leaf of four. A conifer's twigs are no leaves.
    f.of_mesh = "\"extras\":{\"windy\":2},";
    {
        ModelData tree;
        PackedVertices words;
        CHECK(f.load(tree) && vertices_pack(tree, words));
        SwayTables of_tree = sway_tables(tree, words);
        CHECK(of_tree.jobs.size() == 1 && of_tree.jobs[0].leaves == 1 && sway_problem(tree, words, of_tree).empty());
        for (uint32_t v = 0; v < 4 && of_tree.rest.size() == 4 * kBendRestWords; ++v) CHECK(of_tree.rest[v * kBendRestWords + 4] == v);
        of_tree.rest[2 * kBendRestWords + 4] = 3;
        CHECK(sway_problem(tree, words, of_tree).find("begins outside") != std::string::npos);
        of_tree.rest[2 * kBendRestWords + 4] = 2, of_tree.rest[3 * kBendRestWords + 4] = 0;
        CHECK(sway_problem(tree, words, of_tree).find("begins outside") != std::string::npos);
        f.of_mesh = "\"extras\":{\"windy\":3},";
        CHECK(f.load(tree) && tree.meshes[0].windy == Windy::Conifer && vertices_pack(tree, words) && sway_tables(tree, words).jobs[0].leaves == 0 && sway_tables(tree, words).jobs[0].reach > 0);
        // Two leaves, one behind the other.
        ModelData two;
        two.indices = {0, 1, 2, 0, 2, 3, 0, 1, 2, 2, 1, 4};
        const Primitive first = {.first_index = 0, .index_count = 6, .vertex_count = 4};
        CHECK((leaf_corners(two, first) == std::vector<uint32_t>{0, 1, 2, 3}));
        two.indices = {0, 1, 2, 3, 4, 5, 3, 5, 6, 7, 8, 9};
        CHECK((leaf_corners(two, {.first_index = 0, .index_count = 12, .vertex_count = 10}) == std::vector<uint32_t>{0, 1, 2, 0, 1, 2, 3, 0, 1, 2}));
    }
    // Each mesh is in a hand by itself while there are enough of them, and structures know it as well as vertices.
    {
        ModelData many;
        for (const uint32_t triangles : {900u, 100u, 400u, 300u, 250u, 7u}) {
            many.meshes.push_back({static_cast<uint32_t>(many.primitives.size()), 1, triangles == 7 ? Windy::No : Windy::Tree});
            many.primitives.push_back({.index_count = 3 * triangles});
        }
        CHECK((wind_hands(many) == std::vector<uint8_t>{1, 2, 3, 4, 5, 0}));
        many.meshes.assign(100, many.meshes[0]);
        const std::vector<uint8_t> hands = wind_hands(many);
        CHECK(*std::ranges::min_element(hands) == 1 && *std::ranges::max_element(hands) == kHands - 1);
        CHECK(plan.meshes[0].hand == t.jobs[0].hand && t.jobs[0].hand == 1 && t.hand_triangles == std::vector<uint32_t>({0, 2}));
        // Where it stands: at four places, each with room for the wind.
        CHECK(t.bend_places.size() == 4);
        for (const BendPlace& p : t.bend_places) CHECK(p.hand == 1 && p.max.y - p.min.y > 1.5f * sway_reach(0.5f, 0));
        // Places kept for what comes later may be anywhere: whoever looks from far away has to expect it close by.
        ModelData more = m;
        for (int i = 0; i < 2; ++i) more.nodes.push_back({.mesh = 0, .sways = 1, .name = "reserved", .reserved = 1});
        model_moving_last(more);
        Sway sway;
        const Onlooker far_off = {.view = frustum_from(glm::perspective(1.0f, 1.8f, 0.1f, 1000.0f)), .place = {5000, 2, 5000}};
        sway_choose(sway, t, &far_off, 1, 3, false, true);
        CHECK(sway.hands[1].share == 0);
        sway_choose(sway, sway_tables(more, packed), &far_off, 1, 3, false, true);
        CHECK(sway.hands[1].share == 1);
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
    CHECK(refused([](SwayTables& l) { l.jobs[0].hand = 3, l.first_way.assign(4, 3u << kHandShift); }, "never its turn"));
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
    test_street();
    test_lean();
    test_trembling();
    test_bend();
    test_touching();
    test_pace();
    test_leaves();
    test_tables();
    test_rests_have_not_come();
    if (g_failures == 0) std::printf("all tests of the wind passed\n");
    return g_failures == 0 ? 0 : 1;
}
