// Where water drips (base/drips.h), without a GPU: roofs whose rain can be
// counted, things that must not drip, and the edges of our lane.
#include "base/drips.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

namespace {

int g_failures = 0;
void expect(bool ok, const std::string& what)
{
    std::printf("%s %s\n", ok ? "  ok" : "FAIL", what.c_str());
    if (!ok) ++g_failures;
}
std::string text(const char* format, auto... values)
{
    char line[256];
    std::snprintf(line, sizeof(line), format, values...);
    return line;
}

void add(ModelData& data, const std::vector<glm::vec3>& corners, const std::vector<uint32_t>& indices)
{
    const uint32_t first = static_cast<uint32_t>(data.vertices.size()), index = static_cast<uint32_t>(data.indices.size());
    for (const glm::vec3& p : corners) data.vertices.push_back({.position = p});
    data.indices.insert(data.indices.end(), indices.begin(), indices.end());
    data.materials.push_back({});
    data.primitives.push_back({index, static_cast<uint32_t>(indices.size()), first, static_cast<uint32_t>(corners.size()), static_cast<uint32_t>(data.materials.size() - 1)});
    data.instances.push_back({static_cast<uint32_t>(data.primitives.size() - 1)});
}
// A box from a corner along three sides; the third one upwards, more or less. Faces look outwards.
void box(ModelData& data, glm::vec3 o, glm::vec3 a, glm::vec3 b, glm::vec3 up)
{
    std::vector<glm::vec3> p;
    for (int i = 0; i < 8; ++i) p.push_back(o + float(i & 1) * a + float(i >> 1 & 1) * b + float(i >> 2) * up);
    std::vector<uint32_t> faces = {0, 1, 3, 0, 3, 2, 4, 7, 5, 4, 6, 7, 0, 5, 1, 0, 4, 5, 2, 3, 7, 2, 7, 6, 0, 2, 6, 0, 6, 4, 1, 5, 7, 1, 7, 3};
    if (glm::dot(glm::cross(a, b), up) > 0) {
        for (size_t i = 0; i < faces.size(); i += 3) std::swap(faces[i + 1], faces[i + 2]);
    }
    add(data, p, faces);
}
ModelData ground()
{
    ModelData data;
    add(data, {{-4, 0, -4}, {-4, 0, 4}, {4, 0, 4}, {4, 0, -4}}, {0, 1, 2, 0, 2, 3});
    return data;
}
std::vector<Drip> find(const ModelData& data, uint32_t mistake = 0) { return drips_find(data, rain_map_build(data), mistake); }
double per_second(const std::vector<Drip>& drips)
{
    double sum = 0;
    for (const Drip& d : drips) sum += d.rate;
    return sum;
}

void roofs()
{
    // An awning 3 m wide and 1 m deep, 2 cm thick, that falls by 20 cm towards +z, before a wall 4 m high.
    ModelData data = ground();
    box(data, {-1.5f, 0, -1}, {3, 0, 0}, {0, 0, 0.5f}, {0, 4, 0});
    box(data, {-1.5f, 2.70f, -0.5f}, {3, 0, 0}, {0, -0.2f, 1}, {0, 0.02f, 0});
    const std::vector<Drip> drips = find(data);
    double off = 0, closest = 1e9;
    size_t in_front = 0;
    for (const Drip& a : drips) {
        in_front += a.from.z > 0.49f;
        off = std::max({off, std::abs(a.from.z - 0.5), std::abs(a.from.y - 2.5), std::abs(double(a.lands))});
        for (const Drip& b : drips) closest = a.own == b.own ? closest : std::min(closest, double(glm::distance(a.from, b.from)));
    }
    expect(drips.size() > 12 && drips.size() < 32 && in_front == drips.size(), text("an awning drips from its lower edge, in %zu strings", drips.size()));
    expect(off < 0.011, text("from its underside, just outside, down to the ground: %.1f mm off at most", 1000 * off));
    expect(closest > 0.09, text("no two strings closer than %.0f cm", 100 * closest));
    expect(std::abs(per_second(drips) / (60 * 3 * 1) - 1) < 0.1, text("%.0f drops a second, 60 for each square metre of the awning: 180", per_second(drips)));
    const std::vector<Drip> walls = find(data, kBreakDripsFromWalls), anywhere = find(data, kBreakDripsAnywhere);
    expect(walls.size() > 1.5 * double(drips.size()), text("drops along walls (310): %zu strings", walls.size()));
    expect(std::abs(per_second(anywhere) / 180 - 1) > 0.3, text("water does not gather (311): %.0f drops a second", per_second(anywhere)));

    // Below half of the edge stands a table, 1 m high: there drops land on it.
    box(data, {0.1f, 0, 0.2f}, {2, 0, 0}, {0, 0, 1}, {0, 1, 0});
    double on_table = 0, on_ground = 0;
    for (const Drip& d : find(data)) {
        if (d.from.y < 1.5f) continue;                      // of the table itself: a wall
        (d.from.x > 0.15f ? on_table : on_ground) += std::abs(d.lands - (d.from.x > 0.15f ? 1.0f : 0.0f)) < 0.001f || std::abs(d.from.x - 0.1f) < 0.06f ? 0 : 1;
    }
    expect(on_table == 0 && on_ground == 0, "drops land on what is below");

    // A roof without any fall, with a hollow in it: all water finds a way out.
    ModelData level = ground();
    box(level, {-1, 2, -1}, {2, 0, 0}, {0, 0, 2}, {0, 0.05f, 0});
    box(level, {-0.5f, 2.05f, -0.5f}, {1, 0, 0}, {0, 0, 0.1f}, {0, 0.1f, 0});
    expect(std::abs(per_second(find(level)) / (60 * 4) - 1) < 0.12, text("a level roof of 4 m2 with a beam on it: %.0f drops a second, of 240", per_second(find(level))));

    // An umbrella: one sheet, eight parts, 1 m across.
    ModelData umbrella = ground();
    std::vector<glm::vec3> p = {{0, 2.2f, 0}};
    std::vector<uint32_t> sides;
    for (uint32_t i = 0; i < 8; ++i) {
        const float a = 6.2831853f * float(i) / 8;
        p.push_back({0.5f * std::cos(a), 2.0f, 0.5f * std::sin(a)});
        sides.insert(sides.end(), {0, 1 + (i + 1) % 8, 1 + i});
    }
    add(umbrella, p, sides);
    const std::vector<Drip> rim = find(umbrella);
    double least = 1e9, most = 0;
    for (const Drip& d : rim) least = std::min(least, double(glm::length(glm::vec2(d.from.x, d.from.z)))), most = std::max(most, double(glm::length(glm::vec2(d.from.x, d.from.z))));
    expect(rim.size() == 8 && std::abs(per_second(rim) / (60 * 0.707) - 1) < 0.2 && least > 0.45 && most < 0.51, text("an umbrella drips from its rim, in %zu strings, %.2f to %.2f m from its middle", rim.size(), least, most));
}

void nothing()
{
    ModelData data = ground();
    expect(find(data).empty(), "level ground does not drip");
    box(data, {-1, 0, -1}, {2, 0, 0}, {0, 0, 2}, {0, 3, 0});
    expect(find(data).empty(), "nor does a house: water clings to its walls");
    ModelData wire = ground();
    box(wire, {-3, 3, 0}, {6, 0, 0}, {0, 0, 0.01f}, {0, 0.01f, 0});
    box(wire, {-3, 3, 1}, {6, 0, 0}, {0, 0, 0.06f}, {0, 0.06f, 0});
    expect(find(wire).empty(), "nor wires");
    ModelData damaged = ground();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    add(damaged, {{nan, 2, 0}, {1, 2, 0}, {1, 2, 1}, {1e30f, 2, 0}, {0, 2, 0}, {0, 2, 0}}, {0, 1, 2, 3, 4, 5, 4, 4, 5});
    find(damaged);
    expect(find({}).empty(), "nor an empty scene");
}

// Each place looks at the triangles around it, which it is told of by squares of the map. How
// large they are must not matter: the same roofs cut into many pieces drip in the same places.
void pieces()
{
    const auto town = [](int parts) {
        ModelData data = ground();
        const auto roof = [&](glm::vec3 o, glm::vec3 a, glm::vec3 b, float thick) {
            a /= float(parts), b /= float(parts);
            for (int i = 0; i < parts * parts; ++i) box(data, o + float(i % parts) * a + float(i / parts) * b, a, b, {0, thick, 0});
        };
        roof({-3, 2.6f, -3}, {2.4f, 0, 0}, {0, -0.25f, 1.3f}, 0.03f);
        roof({0.3f, 3.1f, -2}, {1.1f, -0.2f, 0.4f}, {-0.3f, 0, 1.7f}, 0.05f);
        roof({-2, 2.2f, 1}, {1.7f, 0, 0}, {0, 0.3f, 1.2f}, 0.02f);
        return data;
    };
    const std::vector<Drip> whole = find(town(1)), cut = find(town(8)), wrong = find(town(1), kBreakDripsFirstSquare);
    const auto off = [&](const std::vector<Drip>& a) {
        double most = a.size() == cut.size() ? 0 : 1e9;
        for (size_t i = 0; i < a.size() && most < 1e9; ++i) most = std::max(most, double(glm::distance(a[i].from, cut[i].from)));
        return most;
    };
    expect(whole.size() > 30 && off(whole) < 0.002, text("three roofs drip in %zu places, whole or cut into 64 pieces: %.1f mm apart at most", whole.size(), 1000 * off(whole)));
    expect(wrong.size() < whole.size() / 2, text("a triangle known only in its first square (440): %zu places are left", wrong.size()));
}

void nearby()
{
    std::vector<Drip> all;
    for (uint32_t i = 0; i < 2000; ++i) all.push_back({.from = {0.05f * float(i % 40), 2, -0.5f * float(i / 40)}, .rate = 1, .own = i});
    const DripsNear ahead = drips_near(all, {1, 1.5f, -8}, {0, 0, -1});
    const std::vector<Drip>&close = ahead.drips, up = drips_near(all, {1, 1.5f, -8}, {0, 1, 0}).drips;
    bool sorted = true, before = true;
    for (size_t i = 0; i < close.size(); ++i) {
        const float distance = glm::distance(glm::vec2(close[i].from.x, close[i].from.z), {1, -8});
        sorted = sorted && (i == 0 || distance >= glm::distance(glm::vec2(close[i - 1].from.x, close[i - 1].from.z), {1, -8}) - 1e-5f);
        before = before && (close[i].from.z < -7.9f || distance < 1.01f) && distance <= kDripsSeenTo;
    }
    expect(close.size() == kMostDrips && up.size() == kMostDrips && sorted && before, "only the closest 512 before the camera, sorted");
    expect(drips_near(all, {100, 1, 0}, {0, 0, -1}).drips.empty(), "none from far away");
    // Whoever looks past a string or its splash finds it in the sector of that direction.
    int missing = 0;
    double most = 0;
    for (size_t i = 0; i < close.size(); ++i) {
        const float reach = glm::distance(glm::vec2(close[i].from.x, close[i].from.z), {1, -8}) < kSplashesSeenTo ? 0.25f : 0.02f;
        for (const glm::vec2 aside : {glm::vec2(0), {reach, 0}, {-reach, 0}, {0, reach}, {0, -reach}}) {
            const uint32_t sector = std::min(static_cast<uint32_t>(compass(glm::vec2(close[i].from.x, close[i].from.z) + aside - glm::vec2(1, -8)) * (kDripSectors / 4.0f)), kDripSectors - 1);
            bool found = false;
            for (uint32_t k = ahead.sectors[sector]; k < ahead.sectors[sector + 1]; ++k) found = found || ahead.sectors[kDripSectors + 1 + k] == i;
            missing += !found;
        }
    }
    for (uint32_t s = 0; s < kDripSectors; ++s) most = std::max(most, double(ahead.sectors[s + 1] - ahead.sectors[s]));
    expect(missing == 0 && ahead.sectors.size() <= kDripSectors + 1 + kMostInSectors, text("each is found in its sector of the compass; %.0f in one at most", most));
}

void lane(const std::string& models)
{
    ModelData data;
    if (!model_load(models + "/night_alley/night_alley.gltf", data)) return expect(false, "the lane cannot be read");
    const RainMap map = rain_map_build(data);
    const auto start = std::chrono::steady_clock::now();
    const std::vector<Drip> drips = drips_find(data, map);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    size_t canopy = 0;
    double off = 0;
    for (const Drip& d : drips) {       // the bar's canopy ends at x = -1.22, 2.6 m up
        if (d.from.z > -0.95f || d.from.z < -6.15f || std::abs(d.from.x + 1.2f) > 0.06f || std::abs(d.from.y - 2.65f) > 0.15f) continue;
        ++canopy;
        off = std::max(off, std::abs(d.from.x + 1.215));
    }
    std::printf("the lane: %zu places drip, %.0f drops a second; found in %.0f ms\n", drips.size(), per_second(drips), ms);
    expect(canopy > 20 && canopy < 40 && off < 0.02, text("%zu strings along the bar's canopy, 5.4 m long; %.0f mm beside each other at most", canopy, 1000 * off));
}

}   // namespace

int main(int argc, char** argv)
{
    roofs();
    nothing();
    pieces();
    nearby();
    if (argc == 2) lane(argv[1]);
    std::printf("%s\n", g_failures == 0 ? "drips ok" : "drips WRONG");
    return g_failures == 0 ? 0 : 1;
}
