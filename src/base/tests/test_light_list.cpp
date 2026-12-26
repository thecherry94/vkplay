// The list of everything that glows (base/light_list.h), without a GPU. A GPU
// follows its numbers blindly, and a chance that is not what it claims to be
// makes a wrong picture that looks right.
#include "base/light_list.h"
#include "base/moving.h"

#include <glm/gtc/packing.hpp>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <random>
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

double area(const LightTriangle& l) { return 0.5 * glm::length(glm::cross(glm::dvec3(l.edge1), glm::dvec3(l.edge2))); }
double chance(const LightTriangle& l) { return l.density * area(l); }

// A square of 1 m, two triangles, with this material.
void add_square(ModelData& data, const MaterialData& material, const glm::mat4& world)
{
    if (data.vertices.empty()) {
        for (const glm::vec2 at : {glm::vec2(0, 0), glm::vec2(1, 0), glm::vec2(1, 1), glm::vec2(0, 1)}) {
            data.vertices.push_back({{at.x, at.y, 0}, at.x, {0, 0, 1}, at.y, {1, 0, 0, 1}});
        }
        data.indices = {0, 1, 2, 0, 2, 3};
    }
    data.primitives.push_back({0, 6, 0, 4, static_cast<uint32_t>(data.materials.size()), {0, 0, 0}, {1, 1, 0}});
    data.materials.push_back(material);
    data.instances.push_back({static_cast<uint32_t>(data.primitives.size() - 1), world});
}

glm::mat4 scaled(float x, float y, float z)
{
    glm::mat4 m(1.0f);
    m[0][0] = x;
    m[1][1] = y;
    m[2][2] = z;
    return m;
}

LightListData checked(const char* name, const ModelData& data)
{
    LightListData list = light_list_build(data);
    const std::string problem = light_list_problem(data, list);
    if (!problem.empty()) {
        std::printf("FAIL %s: %s\n", name, problem.c_str());
        ++g_failures;
    }
    return list;
}

MaterialData glowing(glm::vec3 light)
{
    MaterialData m;
    m.emissive = light;
    return m;
}

void check_sizes()
{
    ModelData data;
    add_square(data, glowing(glm::vec3(1)), glm::mat4(1.0f));
    add_square(data, MaterialData{}, glm::mat4(1.0f));                  // does not glow
    add_square(data, glowing(glm::vec3(1)), scaled(2, 3, 5));           // six times as large
    add_square(data, glowing(glm::vec3(1)), scaled(-2, 1, 1));          // mirrored
    MaterialData both = glowing(glm::vec3(4));
    both.double_sided = true;
    add_square(data, both, glm::mat4(1.0f));                            // four times as bright
    const LightListData list = checked("sizes", data);
    CHECK(list.lights.size() == 8);
    CHECK(list.first == (std::vector<uint32_t>{0, kNoLight, 2, 4, 6}));
    if (list.lights.size() != 8) return;
    const double all = 1 + 6 + 2 + 4;
    const double want[] = {1 / all, 6 / all, 2 / all, 4 / all};
    for (size_t i = 0; i < 8; ++i) CHECK(std::abs(chance(list.lights[i]) - want[i / 2] / 2) < 1e-6);
    CHECK(list.lights[0].flags == kLightOneSided);
    CHECK(list.lights[4].flags == (kLightOneSided | kLightMirrored));
    CHECK(list.lights[6].flags == 0);
    CHECK(list.lights[3].corner == glm::vec3(0) && list.lights[3].edge1 == glm::vec3(2, 3, 0) && list.lights[3].edge2 == glm::vec3(0, 3, 0));
}

// Left half black, right half white. A square that shows only the left half
// does not count, one that shows both counts half.
void check_textures()
{
    TextureData half = {.width = 256, .height = 256, .srgb = true};
    for (int i = 0; i < 256 * 256; ++i) {
        const uint8_t v = i % 256 < 128 ? 0 : 255;
        half.rgba.insert(half.rgba.end(), {v, v, v, 255});
    }
    for (const bool baked : {false, true}) {
        ModelData data;
        data.textures.push_back(half);
        if (baked) {
            data.textures[0].baked = texture_bake({half.rgba.data(), 256, 256}, true, {.uses = kUseColor}, {}, true);
            data.textures[0].rgba.clear();
        }
        MaterialData textured = glowing(glm::vec3(1));
        textured.tex_emissive = 0;
        add_square(data, textured, glm::mat4(1.0f));
        add_square(data, glowing(glm::vec3(1)), glm::mat4(1.0f));
        const LightListData list = checked("textures", data);
        CHECK(list.lights.size() == 4);
        if (list.lights.size() != 4) return;
        const double of_textured = chance(list.lights[0]) + chance(list.lights[1]);
        std::printf("a half white square, %s: chosen with chance %.4f, 0.3333 expected\n", baked ? "compressed" : "as in the file", of_textured);
        CHECK(std::abs(of_textured - 1.0 / 3) < 0.01);
        // The lower triangle (0 0, 1 0, 1 1) lies in the white half for three quarters.
        CHECK(std::abs(chance(list.lights[0]) / of_textured - 0.75) < 0.02);
        CHECK((list.lights[0].flags & kLightVaries) != 0);

        for (ModelVertex& v : data.vertices) v.u *= 0.45f;
        const LightListData dark = checked("dark half", data);
        CHECK(dark.lights.size() == 4 && dark.lights[0].density == 0 && dark.lights[1].density == 0);
    }
}

void check_nothing()
{
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    CHECK(checked("nothing at all", {}).lights.empty());
    ModelData dull;
    add_square(dull, MaterialData{}, glm::mat4(1.0f));
    CHECK(checked("nothing glows", dull).first.empty());
    for (const glm::vec3 light : {glm::vec3(nan), glm::vec3(inf), glm::vec3(1, -1, 1)}) {
        ModelData data;
        add_square(data, glowing(light), glm::mat4(1.0f));
        CHECK(checked("no plain light", data).lights.empty());
    }
    ModelData flat;
    add_square(flat, glowing(glm::vec3(1)), scaled(1, 0, 1));
    CHECK(checked("no size", flat).lights.empty());

    ModelData absurd;                      // a float cannot hold its chance per square metre
    add_square(absurd, glowing(glm::vec3(1)), scaled(1e30f, 1e30f, 1));
    CHECK(checked("larger than the universe", absurd).lights.empty());

    // Among good ones they keep their place and are never chosen.
    ModelData mixed;
    add_square(mixed, glowing(glm::vec3(1)), scaled(1, 0, 1));
    add_square(mixed, glowing(glm::vec3(1)), scaled(nan, 1, 1));
    add_square(mixed, glowing(glm::vec3(1e-30f)), scaled(1e-3f, 1e-3f, 1));
    add_square(mixed, glowing(glm::vec3(1)), glm::mat4(1.0f));
    const LightListData list = checked("mixed", mixed);
    CHECK(list.lights.size() == 8);
    for (size_t i = 0; i < std::min<size_t>(list.lights.size(), 4); ++i) CHECK(list.lights[i].density == 0);
}

void check_many()
{
    std::mt19937 random(3);
    std::uniform_real_distribution<float> size(-6, 1);
    ModelData data;
    add_square(data, glowing(glm::vec3(1)), glm::mat4(1.0f));
    data.instances.clear();
    for (uint64_t i = 0; i < kMaxLights / 2; ++i) data.instances.push_back({0, scaled(std::exp(size(random)), std::exp(size(random)), 1)});
    const LightListData list = checked("very many", data);
    CHECK(list.lights.size() == kMaxLights);
    double sum = 0;
    for (const LightTriangle& l : list.lights) sum += chance(l);
    std::printf("%zu lights: all chances together %.7f\n", list.lights.size(), sum);
    data.instances.push_back({0, glm::mat4(1.0f)});
    CHECK(checked("too many", data).lights.empty());
}

// What must never reach a GPU is noticed.
void check_damage()
{
    ModelData data;
    for (int i = 1; i < 5; ++i) add_square(data, glowing(glm::vec3(static_cast<float>(i * i))), glm::mat4(1.0f));
    const LightListData good = checked("before the damage", data);
    const std::pair<const char*, std::function<void(LightListData&)>> damages[] = {
        {"slot leads out", [](LightListData& l) { l.table[2].other = 8; }},
        {"no share", [](LightListData& l) { l.table[2].own = std::numeric_limits<float>::quiet_NaN(); }},
        {"share above 1", [](LightListData& l) { l.table[2].own = 1.5f; }},
        {"wrong share", [](LightListData& l) { l.table[0].own *= 0.9f; }},
        {"wrong density", [](LightListData& l) { l.lights[3].density *= 1.1f; }},
        {"density not a number", [](LightListData& l) { l.lights[3].density = std::numeric_limits<float>::quiet_NaN(); }},
        {"instance out of range", [](LightListData& l) { l.lights[7].instance = 4; }},
        {"triangle out of range", [](LightListData& l) { l.lights[7].triangle = 2; }},
        {"first out of range", [](LightListData& l) { l.first[3] = 7; }},
        {"instance forgotten", [](LightListData& l) { l.first[3] = kNoLight; }},
        {"table too short", [](LightListData& l) { l.table.pop_back(); }},
        {"first too short", [](LightListData& l) { l.first.pop_back(); }},
        {"tables without lights", [](LightListData& l) { l.lights.clear(); }},
    };
    for (const auto& [name, damage] : damages) {
        LightListData list = good;
        damage(list);
        if (!light_list_problem(data, list).empty()) continue;
        std::printf("FAIL not noticed: %s\n", name);
        ++g_failures;
    }
}

// ---- Lamps that move ---------------------------------------------------------

struct MovingLamps {
    ModelData data;
    LightListData list;
    MovingScene scene;
    MovingLamps(const char* name, const std::string& file)
    {
        CHECK(model_load(file, data));
        list = checked(name, data);
        scene = moving_scene(data, std::vector<GpuInstance>(data.moving_instances), {});
        moving_lamps(scene, data, list);
    }
    // The list as shaders see it: its last part is brought up to date.
    LightListData now() const
    {
        LightListData l = list;
        std::copy(scene.lamps.begin(), scene.lamps.end(), l.lights.begin() + scene.first_lamp);
        return l;
    }
    // Made from nothing, with everything where it is now.
    LightListData fresh() const
    {
        ModelData there = data;
        for (size_t i = 0; i < scene.objects.size(); ++i) {
            for (uint32_t k = 0; k < scene.objects[i].count; ++k) there.instances[scene.first_instance + scene.objects[i].first + k].world = scene.worlds[i];
        }
        return light_list_build(there);
    }
};

double furthest(const LightListData& a, const LightListData& b)
{
    double most = 0;
    CHECK(a.lights.size() == b.lights.size());
    for (size_t i = 0; i < std::min(a.lights.size(), b.lights.size()); ++i) {
        const LightTriangle &l = a.lights[i], &m = b.lights[i];
        CHECK(l.instance == m.instance && l.triangle == m.triangle && l.flags == m.flags && l.light == m.light);
        CHECK(std::abs(l.density - m.density) <= 1e-5f * m.density);
        for (const glm::vec3 off : {l.corner - m.corner, l.edge1 - m.edge1, l.edge2 - m.edge2}) most = std::max(most, double(glm::length(off)));
    }
    return most;
}

// What moves changes its place in the list with it, and nothing else. A lamp
// that keeps its size makes the same list as one built for its new place.
void check_moving(const std::string& models)
{
    for (const char* file : {"/moving_lamps.gltf", "/moving_scene.gltf"}) {
        MovingLamps m(file, models + file);
        CHECK(m.scene.lamps.size() == 12 && m.list.lights.size() == (m.scene.first_lamp + 12));     // boxes
        CHECK(furthest(m.now(), m.list) == 0);
        double most = 0, way = 0;
        for (int i = 0; i < 40; ++i) {
            moving_step(m.scene, 0.17 * i, false);
            const LightListData now = m.now();
            CHECK(light_list_problem(m.data, now).empty());
            most = std::max(most, furthest(now, m.fresh()));
            way = std::max(way, double(glm::length(now.lights.back().corner - m.list.lights.back().corner)));
        }
        CHECK(most < 1e-5 && way > 0.5);
        std::printf("%s: lamps up to %.2f m from their first place, off by %.2g m\n", file, way, most);

        const LightListData there = m.now();
        moving_step(m.scene, 0.17, false, kBreakMovingLamps);       // 109: they stay where they were
        CHECK(furthest(m.now(), there) == 0);
    }

    // A lamp that grows is chosen as often as before, but on more square
    // metres. Light that is chosen where a lamp no longer is would be a
    // mistake, so one that cannot be seen has no chance at all.
    MovingLamps m("two lamps, one moves", models + "/moving_lamps.gltf");
    const glm::mat4 place = m.scene.worlds[0];
    m.scene.worlds[0] = place * scaled(2, 3, 0.7f);
    moving_lamps_step(m.scene);
    CHECK(light_list_problem(m.data, m.now()).empty() && std::abs(area(m.now().lights.back()) - area(m.list.lights.back())) > 1e-3);
    m.scene.worlds[0] = place * scaled(-1, 1, 1);
    moving_lamps_step(m.scene);
    CHECK(furthest(m.now(), m.fresh()) < 1e-5 && (m.now().lights.back().flags & kLightMirrored) && !(m.list.lights.back().flags & kLightMirrored));
    m.scene.shown[0] = 0;
    moving_lamps_step(m.scene);
    const LightListData gone = m.now();
    for (size_t i = 0; i < gone.lights.size(); ++i) CHECK((gone.lights[i].density == 0) == (i >= m.scene.first_lamp));
    m.scene.shown[0] = 1;
    m.scene.worlds[0] = place;
    moving_lamps_step(m.scene);
    CHECK(furthest(m.now(), m.list) < 1e-5);

    // Nothing that moves glows, or nothing moves: nothing to do.
    ModelData still;
    CHECK(model_load(models + "/reference/lamps.gltf", still));
    MovingScene none = moving_scene(still, {}, {});
    moving_lamps(none, still, light_list_build(still));
    CHECK(none.lamps.empty());

    // Something moves, but a fire is all that glows. Flames belong to no instance, so they are no lamps that move.
    const LightTriangle flame = {.corner = {0, 5, 0}, .edge1 = {1, 0, 0}, .edge2 = {0, 1, 0}, .light = glm::vec3(4)};
    const LightTriangle flames[] = {flame, flame};
    ModelData dark = m.data;
    for (MaterialData& material : dark.materials) material.emissive = glm::vec3(0);
    const LightListData fire = light_list_build(dark, flames);
    MovingScene by_the_fire = moving_scene(dark, std::vector<GpuInstance>(dark.moving_instances), {});
    moving_lamps(by_the_fire, dark, fire);
    CHECK(by_the_fire.objects.size() == 1 && fire.lights.size() == 2 && by_the_fire.lamps.empty() && by_the_fire.first_lamp == 2);
    // Beside the flames a lamp that moves, and none that stands still: only that one.
    ModelData lit = m.data;
    for (size_t i = 0; i < m.scene.first_instance; ++i) lit.materials[lit.primitives[lit.instances[i].primitive].material].emissive = glm::vec3(0);
    const LightListData both = light_list_build(lit, flames);
    moving_lamps(m.scene, lit, both);
    CHECK(both.lights.size() == 14 && m.scene.lamps.size() == 12 && m.scene.first_lamp == 2);

    // What it costs a frame, with as many lamps as the whole night lane has.
    MovingLamps many("many", models + "/moving_lamps.gltf");
    while (many.scene.lamps.size() < 9090) {
        many.scene.lamps.push_back(many.scene.lamps[many.scene.lamps.size() % 12]);
        many.scene.lamp_shapes.push_back(many.scene.lamp_shapes[many.scene.lamp_shapes.size() % 12]);
    }
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 100; ++i) moving_lamps_step(many.scene);
    std::printf("%zu lamps that move: %.1f microseconds per frame\n", many.scene.lamps.size(),
                std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / 100);
}

// ---- Regions -----------------------------------------------------------------

LightRegionsData checked_regions(const char* name, const LightListData& list, glm::vec3 lo, glm::vec3 hi)
{
    LightRegionsData regions = light_regions_build(list, lo, hi);
    const std::string problem = light_regions_problem(list, regions);
    if (!problem.empty()) {
        std::printf("FAIL regions of %s: %s\n", name, problem.c_str());
        ++g_failures;
    }
    return regions;
}

// The chance that a lamp is chosen by somebody at `at`, by following the
// tables as the shader does.
double chance_at(const LightListData& list, const LightRegionsData& r, glm::vec3 at, uint32_t light)
{
    const glm::vec3 place = glm::clamp((at - r.corner) * r.per_metre, glm::vec3(0), glm::vec3(r.size) - 1.0f);
    const glm::uvec3 cell(place);
    const size_t region = (size_t{cell.z} * r.size.y + cell.y) * r.size.x + cell.x, count = r.groups.size();
    double sum = 0;
    for (size_t i = 0; i < count; ++i) {
        const RegionSlot& s = r.slots[region * count + i];
        for (const auto& [group, share] : {std::pair<size_t, double>(i, s.own), {s.other, 1 - double(s.own)}}) {
            const LightGroup& g = r.groups[group];
            if (share == 0 || light < g.first || light >= g.first + g.count) continue;
            for (uint32_t m = g.first; m < g.first + g.count; ++m) {
                const LightSlot& t = r.members[m];
                sum += share / double(count) / g.count * ((m == light ? t.own : 0) + (t.other == light ? 1 - t.own : 0));
            }
        }
    }
    (void)list;
    return sum;
}

// Houses at the end of the world, to which nobody goes, must not make the regions coarser.
void check_far_things()
{
    // The lane, a town of 160 000 glowing triangles, and 64 lanes.
    static_assert(light_groups_for(9090) == 128 && light_regions_for(9090) == 4096);
    static_assert(light_groups_for(160'000) == 625 && light_regions_for(160'000) == 8192 && light_groups_for(581'760) == 1024);
    static_assert(light_regions_use(0) == 0 && light_regions_use(light_groups_for(9090)) == 1 && light_regions_use(light_groups_for(160'000)) == 2);
    ModelData data;
    add_square(data, glowing(glm::vec3(1)), glm::mat4(1.0f));
    const LightListData list = checked("a lamp", data);
    const float alone = light_regions_build(list, data).per_metre;
    MaterialData houses;
    houses.sheltered = true;
    add_square(data, houses, scaled(5000, 5000, 1));
    const float among_others = light_regions_build(checked("a lamp and far houses", data), data).per_metre;
    std::printf("%.2f regions per metre, with houses far away %.2f\n", alone, among_others);
    CHECK(among_others == alone);
}

void check_regions()
{
    CHECK(checked_regions("nothing", {}, glm::vec3(0), glm::vec3(1)).slots.empty());
    // Forty equal lamps in a row, 1 m apart. From everywhere each is as likely
    // as the others; beside the first one, the first must be, by remote.
    ModelData data;
    add_square(data, glowing(glm::vec3(1)), glm::mat4(1.0f));
    data.instances.clear();
    for (int i = 0; i < 40; ++i) {
        glm::mat4 world = scaled(0.1f, 0.1f, 1);
        world[3] = glm::vec4(static_cast<float>(i), 0, 0, 1);
        data.instances.push_back({0, world});
    }
    const LightListData list = checked("a row", data);
    const LightRegionsData regions = checked_regions("a row", list, {-1, -1, -1}, {41, 1, 1});
    CHECK(!regions.slots.empty() && regions.size.x > regions.size.y);
    if (regions.slots.empty()) return;
    const double beside = chance_at(list, regions, {0, 0, 0}, 0), remote = chance_at(list, regions, {0, 0, 0}, 78);
    std::printf("beside the first of 40 lamps it is chosen with chance %.3f, the last with %.5f; everywhere: %.4f\n", beside, remote, chance(list.lights[0]));
    CHECK(beside > 5 * chance(list.lights[0]) && remote > 0.1 * chance(list.lights[78]) && remote < 0.5 * chance(list.lights[78]));
    // What it says and what it does, in a region and outside of all.
    for (const glm::vec3 at : {glm::vec3(20, 0, 0), glm::vec3(-500, 3, 2), glm::vec3(1e9f, 0, 0)}) {
        double sum = 0;
        for (uint32_t i = 0; i < list.lights.size(); ++i) sum += chance_at(list, regions, at, i);
        CHECK(std::abs(sum - 1) < 1e-5);
    }

    const std::pair<const char*, std::function<void(LightRegionsData&)>> damages[] = {
        {"slot leads out", [](LightRegionsData& r) { r.slots[5].other = static_cast<uint32_t>(r.groups.size()); }},
        {"share above 1", [](LightRegionsData& r) { r.slots[5].own = 1.5f; }},
        {"share not a number", [](LightRegionsData& r) { r.slots[5].own = std::numeric_limits<float>::quiet_NaN(); }},
        {"wrong factor", [](LightRegionsData& r) { r.slots[5].factor *= 1.1f; }},
        {"wrong factor in the last region", [](LightRegionsData& r) { r.slots.back().factor = 0; }},
        {"region forgotten", [](LightRegionsData& r) { r.slots.resize(r.slots.size() - r.groups.size()); }},
        {"more regions than there are", [](LightRegionsData& r) { ++r.size.y; }},
        {"no region", [](LightRegionsData& r) { r.size.z = 0; }},
        {"so many that they cannot be counted", [](LightRegionsData& r) { r.size = glm::uvec3(1u << 31); }},
        {"no size", [](LightRegionsData& r) { r.per_metre = std::numeric_limits<float>::infinity(); }},
        {"group too long", [](LightRegionsData& r) { ++r.groups.back().count; }},
        {"group overlaps", [](LightRegionsData& r) { --r.groups[1].first; }},
        {"wrong group", [](LightRegionsData& r) { r.group_of[0] = 1; }},
        {"member of another group", [](LightRegionsData& r) { r.members[0] = {0.5f, static_cast<uint32_t>(r.members.size() - 1)}; }},
        {"wrong member", [](LightRegionsData& r) { r.members[0].own *= 0.5f; r.members[0].other = 1; }},
        {"member forgotten", [](LightRegionsData& r) { r.members.pop_back(); }},
    };
    for (const auto& [name, damage] : damages) {
        LightRegionsData damaged = regions;
        damage(damaged);
        if (!light_regions_problem(list, damaged).empty()) continue;
        std::printf("FAIL not noticed in regions: %s\n", name);
        ++g_failures;
    }
    // Spaces nobody can divide.
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    const std::pair<glm::vec3, glm::vec3> spaces[] = {{glm::vec3(0), glm::vec3(0)}, {glm::vec3(1), glm::vec3(-1)}, {glm::vec3(nan), glm::vec3(1)},
                                                      {glm::vec3(0), glm::vec3(inf)}, {glm::vec3(-1e30f), glm::vec3(1e30f)}, {{0, 0, 0}, {1000, 0, 0}}};
    for (const auto& [lo, hi] : spaces) checked_regions("an odd space", list, lo, hi);
}

}   // namespace

// Lamps that are no part of the model (flames): first in the list, marked, chosen by their light, and nobody's instance.
void check_unseen()
{
    ModelData data;
    add_square(data, glowing(glm::vec3(1)), glm::mat4(1.0f));
    const LightListData plain = light_list_build(data);
    const LightTriangle flame = {.corner = {0, 5, 0}, .edge1 = {1, 0, 0}, .edge2 = {0, 1, 0}, .light = glm::vec3(4)};
    const LightTriangle flames[] = {flame, flame};
    const LightListData list = light_list_build(data, flames);
    CHECK(plain.unseen == 0 && list.unseen == 2 && list.lights.size() == plain.lights.size() + 2);
    double sum = 0;
    for (size_t i = 0; i < list.lights.size(); ++i) {
        const LightTriangle& l = list.lights[i];
        CHECK(((l.flags & kLightUnseen) != 0) == (i < 2) && (l.instance == kNoLight) == (i < 2));
        sum += chance(l);
    }
    CHECK(std::abs(sum - 1) < 1e-5);
    // Rays that hit the model's lamps still find them in the list.
    CHECK(plain.first[0] == 0 && list.first[0] == 2);
    // A flame of half a square metre that is four times as bright: as likely as two of the square's halves.
    CHECK(std::abs(chance(list.lights[0]) / chance(list.lights[2]) - 4 * area(flame) / area(list.lights[2])) < 1e-4);
    CHECK(light_list_build(ModelData{}, flames).lights.size() == 2);         // a scene with no other lamp
}

// A fire in a town: flames come first in the list, and more groups are cut from it than in one street. Beside the fire it must be
// found, as often as the shader is told, and so must a lamp of the model there.
void check_fire_in_a_town()
{
    ModelData data;
    add_square(data, glowing(glm::vec3(1)), glm::mat4(1.0f));
    data.instances.clear();
    for (uint32_t i = 0; i < 20'000; ++i) data.instances.push_back({0, glm::translate(glm::mat4(1.0f), glm::vec3(i % 100 * 2.0f, i / 10'000 * 4.0f, i / 100 % 100 * 2.0f)) * scaled(0.1f, 0.1f, 1)});
    const glm::vec3 fire(101, 1, 51);
    const LightTriangle flame = {.corner = fire, .edge1 = {0.3f, 0, 0}, .edge2 = {0, 0.3f, 0}, .light = glm::vec3(20)};
    const LightTriangle flames[] = {flame, flame};
    const LightListData list = light_list_build(data, flames);
    const LightRegionsData r = light_regions_build(list, data);
    CHECK(list.unseen == 2 && list.lights.size() == 40'002 && light_list_problem(data, list).empty() && light_regions_problem(list, r).empty());
    CHECK(r.groups.size() > kLeastLightGroups && light_regions_use(r.groups.size()) == 2);
    const glm::uvec3 cell(glm::clamp((fire - r.corner) * r.per_metre, glm::vec3(0), glm::vec3(r.size) - 1.0f));
    const size_t slots = ((size_t{cell.z} * r.size.y + cell.y) * r.size.x + cell.x) * r.groups.size();
    const uint32_t beside = list.first[25 * 100 + 50], far_away = list.first[99 * 100];         // the squares at (100, 0, 50) and (0, 0, 198)
    for (const uint32_t light : {0u, 1u, beside, far_away}) {
        const double told = chance(list.lights[light]) * r.slots[slots + r.group_of[light]].factor, drawn = chance_at(list, r, fire, light);
        std::printf("beside a fire in a town, lamp %u: drawn with chance %.3g, the shader is told %.3g, everywhere %.3g\n", light, drawn, told, chance(list.lights[light]));
        CHECK(std::abs(told / drawn - 1) < 1e-3);
    }
    CHECK(chance_at(list, r, fire, 0) > 20 * chance(list.lights[0]));
    // A fifth of the choice is the same everywhere (kEverywhere). Of the rest a lamp close by gets far more than one that is 180 m away.
    const auto by_place = [&](uint32_t light) { return chance_at(list, r, fire, light) - 0.2 * chance(list.lights[light]); };
    CHECK(by_place(beside) > 5 * by_place(far_away));
}

// What glows as the body of a lamp without triangles (LampData) is not among the lights: that lamp gives its light.
void check_bodies()
{
    MaterialData glows;
    glows.emissive = {3, 2, 1};
    ModelData data;
    add_square(data, glows, glm::mat4(1));
    add_square(data, glows, glm::mat4(2));
    add_square(data, MaterialData{}, glm::mat4(1));
    for (uint32_t i = 0; i < 3; ++i) {
        data.meshes.push_back({.first_primitive = i, .primitive_count = 1});
        data.nodes.push_back({.mesh = i, .first_instance = i, .body = i == 1 ? 0.0f : 0.05f});
    }
    LightListData list = checked("one body", data);
    CHECK(list.lights.size() == 2 && list.lights[0].instance == 1 && list.bodies == 1);
    CHECK(list.first[0] == light_first_of_body(0.05f) && list.first[1] == 0 && list.first[2] == kNoLight);       // what does not glow is no body either
    CHECK((list.first[0] & 0xffff0000u) == kLightBodies && std::abs(glm::unpackHalf1x16(static_cast<uint16_t>(list.first[0])) - 0.05f) < 1e-4f);
    list.bodies = 0;
    CHECK(!light_list_problem(data, list).empty());

    data.nodes[1].body = 0.05f;
    list = checked("bodies only", data);
    CHECK(list.lights.empty() && list.table.empty() && list.bodies == 2 && list.first.size() == 3 && list.first[2] == kNoLight);
    for (const float radius : {0.001f, 10.0f, 1e9f}) CHECK(light_first_of_body(radius) > kLightBodies && light_first_of_body(radius) != kNoLight);
}

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    check_sizes();
    check_textures();
    check_nothing();
    check_unseen();
    check_bodies();
    check_fire_in_a_town();
    check_many();
    check_damage();
    check_moving(argv[1]);
    check_regions();
    check_far_things();
    for (const char* file : {"/showcase/showcase.gltf", "/test_scene.gltf", "/reference/panel.gltf", "/reference/lamps.gltf", "/night_alley/night_alley.gltf"}) {
        ModelData data;
        CHECK(model_load(std::string(argv[1]) + file, data));
        const LightListData list = checked(file, data);
        CHECK(!list.lights.empty());
        glm::vec3 lo(1e30f), hi(-1e30f);
        for (const LightTriangle& l : list.lights) {
            lo = glm::min(lo, l.corner);
            hi = glm::max(hi, l.corner);
        }
        CHECK(light_regions_problem(list, light_regions_build(list, data)).empty());
        const auto start = std::chrono::steady_clock::now();
        const LightRegionsData regions = checked_regions(file, list, lo - 2.0f, hi + 2.0f);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        const size_t bytes = regions.slots.size() * sizeof(RegionSlot) + list.lights.size() * (sizeof(LightSlot) + sizeof(uint32_t));
        std::printf("%s: %zu lights in %zu groups, %u x %u x %u regions, %.1f ms, %.2f MiB\n", file, list.lights.size(), regions.groups.size(), regions.size.x,
                    regions.size.y, regions.size.z, ms, double(bytes) / (1024 * 1024));
    }
    if (g_failures == 0) std::printf("all light list tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
