// Writes the showcase scene, "the dyer's court": <dir>/showcase.gltf,
// showcase.bin and the pictures in <dir>/textures.
//   make_showcase <dir> [<sources>]
// <sources>: the downloaded pictures (cmake -P scripts/fetch-showcase-sources.cmake).
// Without it only the geometry is written.
//
// An original design. A dyer's workshop around a covered court, late in the
// afternoon. Looking along -Z:
//
//      z -4.40  +-----------------------------------------+
//               | pots on shelves | vat, fire | yarn       |  gallery, ceiling at 3.3 m
//      z -1.40  +==arch==[pier]==arch==[pier]==arch=======+
//               | cloths on a pole                  plant  |
//               |            +--------+             lattice|  court, ceiling at 4.4 m with
//               |            |  pool  |             table  |  an opening to the sky over the pool
//               | plant, bench +------+                    |
//      z  4.20  +--------------[ door ]--------------------+
//             x -4.8                                   x 4.8
//
// The sun comes from the right and the front, over the roof's edge and
// through the lattice. Solid things are closed bodies that reach into each
// other: no cracks, and no two surfaces in the same plane.
#include "mesh_builder.h"
#include "model_file.h"
#include "showcase_textures.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <format>
#include <map>
#include <string>
#include <tuple>

using glm::mat4, glm::vec2, glm::vec3;

namespace {

constexpr float kPi = 3.14159265f;

// ---- Helpers ---------------------------------------------------------------

ModelFile g_file;
Rng g_rng(2026);

vec2 anywhere() { const float u = g_rng.unit(); return {u, g_rng.unit()}; }

// Masonry is never flat: the same gentle waves for everything plastered.
vec3 plaster_waves(vec3 p)
{
    return vec3(noise3(p * 1.1f, 1), 0.4f * noise3(p * 1.1f, 2), noise3(p * 1.1f, 3)) * 0.010f +
           vec3(noise3(p * 3.7f, 4), 0.0f, noise3(p * 3.7f, 5)) * 0.0035f;
}
// Hewn wood: crooked by millimetres.
MeshData timber(vec3 size, float bevel = 0.012f, float crooked = 0.011f)
{
    const int longest = size.x >= size.y && size.x >= size.z ? 0 : size.y >= size.z ? 1 : 2;
    glm::ivec3 cuts(1);
    cuts[longest] = std::clamp(static_cast<int>(size[longest] / 0.5f), 1, 14);
    MeshData m = rounded_box(size, bevel, {1.15f, Grain::AlongV, anywhere()}, cuts);
    const uint32_t seed = g_rng.next();
    displace(m, [&](vec3 p) {
        vec3 d = vec3(noise3(p * 2.3f, seed), noise3(p * 2.3f, seed + 1), noise3(p * 2.3f, seed + 2)) * crooked;
        d[longest] = 0;
        return d;
    });
    return finish(std::move(m));
}
MeshData oak(vec3 size, float bevel = 0.004f)
{
    return finish(rounded_box(size, bevel, {1.0f, Grain::AlongU, anywhere()}));
}
MeshData stone(vec3 size, float bevel, float rough, glm::ivec3 cuts)
{
    MeshData m = rounded_box(size, bevel, {1.3f, Grain::None, anywhere()}, cuts);
    const uint32_t seed = g_rng.next();
    displace(m, [&](vec3 p) {
        return vec3(noise3(p * 6.0f, seed), noise3(p * 6.0f, seed + 1), noise3(p * 6.0f, seed + 2)) * rough +
               vec3(noise3(p * 19.0f, seed + 3), noise3(p * 19.0f, seed + 4), noise3(p * 19.0f, seed + 5)) * (rough * 0.35f);
    });
    return finish(std::move(m));
}
const char* any_stone()
{
    static const char* const names[] = {"stone", "stone", "stone pale", "stone warm", "stone dark"};
    return names[g_rng.next() % 5];
}
MeshData rod(vec3 a, vec3 b, float radius, int sides = 10)
{
    return finish(tube({a, b}, [=](float) { return radius; }, sides, false, 0.5f));
}

// ---- The building ----------------------------------------------------------

constexpr float kLeft = -4.8f, kRight = 4.8f, kFront = 4.2f, kBack = -4.4f;
constexpr float kArcade = -1.40f, kArcadeDepth = 0.5f;           // middle and thickness of the wall with the arches
constexpr float kBay = 3.2f, kOpening = 1.27f, kSpring = 1.78f;  // width of a bay, half that of its arch, height of the impost
constexpr float kBand = 1.12f;                                   // up to here the court's walls are painted
constexpr float kRoofLeft = -2.35f, kRoofRight = 3.85f, kRoofBack = -0.65f, kRoofFront = 3.45f;
constexpr float kPoolLeft = -0.75f, kPoolRight = 2.15f, kPoolBack = 0.55f, kPoolFront = 2.35f;
constexpr float kWater = 0.085f;
struct Rect {
    float x0, z0, x1, z1;
};
// Inside of the pool, between its tiles: 26 x 14 of them, 6 rows deep. The water is 50 cm deep.
constexpr float kPoolTile = 0.0885f, kBottom = -0.415f;
constexpr Rect kBasin = {0.70f - 13 * kPoolTile, 1.45f - 7 * kPoolTile, 0.70f + 13 * kPoolTile, 1.45f + 7 * kPoolTile};
// Where the thin stream leaves the spout, how fast (level, along +Z), and how thick it is there.
// It falls in at z = 1.23: assets/models/showcase/water.txt says the same.
constexpr float kSpoutX = 1.44f, kSpoutY = 0.485f, kSpoutZ = 1.03f, kStreamSpeed = 0.70f, kStreamRadius = 0.0125f, kFallsZ = 1.23f;

void outer_wall(const char* name, float from, float to, const mat4& place, const char* above, const char* below, bool window)
{
    const auto xs = window ? steps(from, to, 0.16f, {0.3f, 2.5f}) : steps(from, to, 0.16f);
    const auto ys = window ? steps(-0.35f, 4.7f, 0.16f, {kBand, 1.28f, 3.0f}) : steps(-0.35f, 4.7f, 0.16f, {kBand});
    const auto solid = [&](int i, int j) {
        const float x = (xs[i] + xs[i + 1]) / 2, y = (ys[j] + ys[j + 1]) / 2;
        return !(window && x > 0.3f && x < 2.5f && y > 1.28f && y < 3.0f);
    };
    MeshData m = moved(wall_panel(xs, ys, solid, 0.4f, 0.025f, 2.5f), place);
    displace(m, plaster_waves);
    m = finish(std::move(m));
    // One body, two paints: triangles below the line get the other colour.
    MeshData low = m, high = m;
    low.indices.clear(), high.indices.clear();
    const mat4 back = glm::inverse(place);
    for (size_t t = 0; t < m.indices.size(); t += 3) {
        vec3 middle(0);
        for (size_t k = 0; k < 3; ++k) middle += m.vertices[m.indices[t + k]].position / 3.0f;
        const bool is_low = vec3(back * glm::vec4(middle, 1)).y < kBand;
        for (size_t k = 0; k < 3; ++k) (is_low ? low : high).indices.push_back(m.indices[t + k]);
    }
    const auto compact = [](const MeshData& from_mesh) {   // keep the normals, drop unused vertices
        MeshData out;
        std::map<uint32_t, uint32_t> to_new;
        for (uint32_t i : from_mesh.indices) {
            const auto [it, added] = to_new.try_emplace(i, static_cast<uint32_t>(out.vertices.size()));
            if (added) out.vertices.push_back(from_mesh.vertices[i]);
            out.indices.push_back(it->second);
        }
        return out;
    };
    g_file.object(name, {{above, compact(high)}, {below, compact(low)}});
}

std::vector<vec2> arch_line()
{
    std::vector<vec2> points;
    for (float y : steps(-0.35f, kSpring, 0.18f)) points.push_back({-kOpening, y});
    // A hanging chain turned over: the shape in which an arch only feels pressure.
    const float a = 1.9f, rise = 1.22f;
    const int n = 13;
    for (int i = 1; i <= n; ++i) {
        const float x = -std::cos(static_cast<float>(i) / static_cast<float>(n) * kPi / 2) * kOpening;
        points.push_back({x, kSpring + rise * (1 - (std::cosh(a * x / kOpening) - 1) / (std::cosh(a) - 1))});
    }
    points.back().x = 0;
    for (int i = static_cast<int>(points.size()) - 2; i >= 0; --i) points.push_back({-points[i].x, points[i].y});
    return points;
}

void arcade()
{
    const std::vector<vec2> arch = arch_line();
    // The fan of strips needs one that ends exactly in the wall's upper corner.
    std::vector<vec2> line;
    const vec2 to_corner = glm::normalize(vec2(-kBay / 2, 4.6f - kSpring));
    for (size_t i = 0; i < arch.size(); ++i) {
        line.push_back(arch[i]);
        if (i + 1 == arch.size()) break;
        for (float side : {1.0f, -1.0f}) {
            const vec2 c(to_corner.x * side, to_corner.y), a = arch[i] - vec2(0, kSpring), b = arch[i + 1] - vec2(0, kSpring);
            const float da = a.x * c.y - a.y * c.x, db = b.x * c.y - b.y * c.x;
            if (a.y >= 0 && b.y >= 0 && (da < 0) != (db < 0) && std::abs(da) > 1e-5f && std::abs(db) > 1e-5f) {
                line.push_back(arch[i] + (arch[i + 1] - arch[i]) * (da / (da - db)));
            }
        }
    }
    MeshData wall;
    for (int bay = -1; bay <= 1; ++bay) {
        append(wall, moved(arch_bay(line, kSpring, kBay / 2, 4.6f, 9, kArcadeDepth, 0.03f, 2.5f), at(static_cast<float>(bay) * kBay, 0, kArcade)));
    }
    for (Vertex& v : wall.vertices) {   // its ends reach into the side walls
        if (std::abs(v.position.x) > kRight - 0.001f) v.position.x = std::copysign(kRight + 0.15f, v.position.x);
    }
    displace(wall, plaster_waves);
    g_file.object("arcade", {{"limewash", finish(std::move(wall))}});

    // A rim of bricks around each arch, on both sides of the wall.
    std::vector<Part> bricks;
    std::vector<vec2> smooth;
    for (const vec2& p : arch) {
        if (p.y >= kSpring - 1e-4f) smooth.push_back(p);
    }
    float length = 0;
    for (size_t i = 0; i + 1 < smooth.size(); ++i) length += glm::distance(smooth[i], smooth[i + 1]);
    const int count = 43;
    for (int i = 0; i < count; ++i) {
        float want = (static_cast<float>(i) + 0.5f) / count * length;
        size_t k = 0;
        while (k + 2 < smooth.size() && want > glm::distance(smooth[k], smooth[k + 1])) want -= glm::distance(smooth[k], smooth[k + 1]), ++k;
        const vec2 d = glm::normalize(smooth[k + 1] - smooth[k]), p = smooth[k] + d * want, out(-d.y, d.x);
        for (float side : {1.0f, -1.0f}) {
            const float high = 0.23f + g_rng.in(-0.006f, 0.006f), stands_out = g_rng.in(0.018f, 0.026f);
            MeshData b = rounded_box({length / count - 0.010f, high, 0.10f}, 0.006f, {0.9f, Grain::None, anywhere()});
            const mat4 place = at(p.x + out.x * (high / 2 - 0.012f), p.y + out.y * (high / 2 - 0.012f), side * (kArcadeDepth / 2 + stands_out - 0.05f)) *
                               turn(glm::degrees(std::atan2(d.y, d.x)) + g_rng.in(-0.8f, 0.8f), {0, 0, 1});
            bricks.push_back({g_rng.next() % 3 ? "brick" : "brick pale", finish(moved(b, place))});
        }
    }
    const int rim = g_file.mesh("arch bricks", bricks);
    for (int bay = -1; bay <= 1; ++bay) g_file.node("arch bricks", rim, at(static_cast<float>(bay) * kBay, 0, kArcade));

    // Imposts: the stones on which the arches stand. Those at the ends reach into the side walls.
    const int impost = g_file.mesh("impost", {{"stone pale", stone({0.80f, 0.13f, 0.62f}, 0.022f, 0.004f, {6, 2, 5})}});
    for (float x : {-1.5f, -0.5f, 0.5f, 1.5f}) g_file.node("impost", impost, at(x * kBay, kSpring - 0.045f, kArcade) * turn_y(x < 0 ? 180.f : 0.f));
}

// A patch of glazed tiles in the x-y plane, facing +Z, starting at the
// lower left. Every tile sits a little differently: that makes the glitter.
constexpr float kTile = 0.15f;
std::vector<Part> glazed(int nx, int ny, const std::function<const char*(int, int)>& color)
{
    std::vector<Part> parts;
    const float w = static_cast<float>(nx) * kTile, h = static_cast<float>(ny) * kTile;
    MeshData bed = rounded_box({w + (nx > 30 ? 0.12f : 0.006f), h + 0.006f, 0.08f}, 0.004f, {2.5f, Grain::None, anywhere()});
    parts.push_back({"mortar", finish(moved(bed, at(w / 2, h / 2, -0.013f)))});
    for (int j = 0; j < ny; ++j) {
        for (int i = 0; i < nx; ++i) {
            const float out = 0.0335f + g_rng.in(-0.0008f, 0.0008f), lean_x = g_rng.in(-0.7f, 0.7f), lean_y = g_rng.in(-0.7f, 0.7f);
            const mat4 place = at((static_cast<float>(i) + 0.5f) * kTile, (static_cast<float>(j) + 0.5f) * kTile, out) *
                               turn(lean_y, {0, 1, 0}) * turn(90 + lean_x, {1, 0, 0});
            parts.push_back({color(i, j), finish(moved(tile(kTile - 0.004f, kTile - 0.004f, 0.014f, 0.0035f, {0.6f, Grain::None, anywhere()}), place), 30)});
        }
    }
    return parts;
}

// Waves of light and dark blue in a green-blue field, a cream line on top.
const char* tile_color(int i, int j)
{
    const int wave = std::abs((i % 8 + 8) % 8 - 4) / 2 + 1;       // 3 2 2 1 1 1 2 2 ...
    if (j == wave) return "tile cream";
    if (j == wave + 1 || j == wave - 1) return "tile blue";
    if (g_rng.next() % 9 == 0) return "tile green";
    return "tile teal";
}

void tiles()
{
    const int rows = 7;
    const float height = static_cast<float>(rows) * kTile - 0.032f;   // the lowest row stands in the floor
    const int back = g_file.mesh("gallery tiles", glazed(64, rows, tile_color));
    g_file.node("gallery tiles", back, at(kLeft, -0.012f, kBack));
    const int side = g_file.mesh("gallery side tiles", glazed(18, rows, [](int i, int j) { return tile_color(i + 4, j); }));
    g_file.node("gallery side tiles", side, at(kLeft, -0.0105f, kArcade - kArcadeDepth / 2 - 0.015f) * turn_y(90));
    g_file.node("gallery side tiles", side, at(kRight, -0.0105f, kArcade - kArcadeDepth / 2 - 18 * kTile - 0.015f) * turn_y(-90));

    // Piers: 0.66 m wide and 0.5 m deep between two arches.
    const auto pier_color = [](int i, int j) { return j == 5 ? "tile cream" : j == 6 ? "tile blue" : tile_color(i * 3 + j, 9); };
    const int broad = g_file.mesh("pier tiles broad", glazed(4, rows, pier_color));
    const int narrow = g_file.mesh("pier tiles narrow", glazed(3, rows, pier_color));
    for (float x : {-kBay / 2, kBay / 2}) {
        g_file.node("pier tiles broad", broad, at(x - 2 * kTile, -0.012f, kArcade + kArcadeDepth / 2));
        g_file.node("pier tiles broad", broad, at(x + 2 * kTile, -0.012f, kArcade - kArcadeDepth / 2) * turn_y(180));
        g_file.node("pier tiles narrow", narrow, at(x + kBay / 2 - kOpening, -0.0105f, kArcade + 1.5f * kTile) * turn_y(90));
        g_file.node("pier tiles narrow", narrow, at(x - kBay / 2 + kOpening, -0.0105f, kArcade - 1.5f * kTile) * turn_y(-90));
        // A stone ring closes the tiles off above, another one stands on the floor.
        g_file.object("pier ring", {{"stone pale", stone({0.755f, 0.055f, 0.595f}, 0.016f, 0.002f, {4, 1, 4})}}, at(x, height + 0.037f, kArcade));
        g_file.object("pier foot", {{"stone dark", stone({0.80f, 0.16f, 0.64f}, 0.02f, 0.004f, {5, 2, 5})}}, at(x, 0.045f, kArcade));
    }
    // Rails of oak above the wall tiles.
    g_file.object("tile rail", {{"oak", oak({9.7f, 0.045f, 0.075f}, 0.010f)}}, at(0, height + 0.038f, kBack + 0.02f));
    for (float x : {kLeft + 0.02f, kRight - 0.02f}) {
        g_file.object("tile rail", {{"oak", oak({0.075f, 0.046f, 2.70f}, 0.010f)}}, at(x, height + 0.0355f, kArcade - kArcadeDepth / 2 - 1.36f));
    }
}

// Cuts a floor into slabs: always the longer side, never exactly in the middle.
void split_floor(const Rect& r, float limit, std::vector<Rect>& out)
{
    const float w = r.x1 - r.x0, d = r.z1 - r.z0;
    if (std::max(w, d) < limit * g_rng.in(0.85f, 1.35f) && w * d < limit * limit) {
        out.push_back(r);
        return;
    }
    const float t = g_rng.in(0.38f, 0.62f);
    Rect a = r, b = r;
    if (w > d) a.x1 = b.x0 = r.x0 + w * t;
    else a.z1 = b.z0 = r.z0 + d * t;
    split_floor(a, limit, out);
    split_floor(b, limit, out);
}

void floors()
{
    // The ground everything stands on; closes the building below.
    // A wall with a hole for the pool, laid flat.
    const std::vector<float> xs = steps(-5.0f, 5.0f, 0.36f, {kBasin.x0 - 0.17f, kBasin.x1 + 0.17f}), zs = steps(-4.4f, 4.6f, 0.36f, {-kBasin.z0 + 0.14f, -kBasin.z1 - 0.14f});
    MeshData ground = wall_panel(xs, zs, [&](int i, int j) {
        const float x = (xs[i] + xs[i + 1]) / 2, z = -(zs[j] + zs[j + 1]) / 2;
        return !(x > kBasin.x0 - 0.17f && x < kBasin.x1 + 0.17f && z > kBasin.z0 - 0.14f && z < kBasin.z1 + 0.14f);
    }, 0.4f, 0.01f, 1.3f);
    ground = moved(ground, at(0, -0.2195f, 0) * turn(-90, {1, 0, 0}));
    displace(ground, [](vec3 p) { return vec3(0, 0.006f * noise3(p * 5.0f, 11), 0); });
    g_file.object("ground", {{"mortar", finish(std::move(ground))}});

    // Slabs in the court, around the pool.
    std::vector<Rect> slabs;
    const float back = kArcade + kArcadeDepth / 2 + 0.04f;
    for (const Rect& r : {Rect{kLeft - 0.03f, back, kPoolLeft, kFront + 0.03f}, Rect{kPoolRight, back, kRight + 0.03f, kFront + 0.03f},
                          Rect{kPoolLeft, back, kPoolRight, kPoolBack}, Rect{kPoolLeft, kPoolFront, kPoolRight, kFront + 0.03f}}) {
        split_floor(r, 0.78f, slabs);
    }
    std::vector<Part> parts;
    for (const Rect& r : slabs) {
        const float w = r.x1 - r.x0 - 0.012f, d = r.z1 - r.z0 - 0.012f, high = g_rng.in(-0.004f, 0.004f), lean_x = g_rng.in(-0.35f, 0.35f);
        const mat4 place = at((r.x0 + r.x1) / 2, high - 0.04f, (r.z0 + r.z1) / 2) * turn(lean_x, {1, 0, 0}) * turn(g_rng.in(-0.35f, 0.35f), {0, 0, 1});
        MeshData m = rounded_box({w, 0.08f, d}, 0.011f, {1.3f, Grain::None, anywhere()}, {std::max(static_cast<int>(w / 0.17f), 2), 1, std::max(static_cast<int>(d / 0.17f), 2)});
        m = moved(m, place);
        // Trodden hollow towards the door, uneven everywhere; edges not quite straight.
        displace(m, [](vec3 p) {
            return vec3(0.005f * noise3(p * 4.0f, 14), 0.0045f * noise3(p * 3.1f, 12) + 0.0020f * noise3(p * 11.0f, 13), 0.005f * noise3(p * 4.0f, 15));
        });
        parts.push_back({any_stone(), finish(std::move(m))});
    }
    g_file.object("court floor", parts);

    // Thresholds under the arches.
    for (int bay = -1; bay <= 1; ++bay) {
        std::vector<Part> sill;
        float x = -kOpening - 0.045f;
        for (float w : {0.92f, 0.78f, 0.93f}) {
            sill.push_back({any_stone(), moved(stone({w - 0.008f, 0.16f, kArcadeDepth + 0.10f}, 0.016f, 0.004f, {6, 1, 5}), at(x + w / 2, -0.035f + g_rng.in(-0.002f, 0.002f), 0))});
            x += w;
        }
        g_file.object("threshold", sill, at(static_cast<float>(bay) * kBay, 0, kArcade));
    }

    // Clay tiles in the gallery, laid in shifted rows.
    parts.clear();
    const float size = 0.27f, first_z = kArcade - kArcadeDepth / 2 - 0.05f;
    for (int row = 0; first_z - static_cast<float>(row) * size > kBack; ++row) {
        for (float x = kLeft - size * (row % 2 ? 0.5f : 0.0f); x < kRight; x += size) {
            const float lean = g_rng.in(-0.45f, 0.45f), lean_z = g_rng.in(-0.45f, 0.45f);
            const mat4 place = at(x + size / 2, g_rng.in(-0.003f, 0.003f), first_z - (static_cast<float>(row) + 0.5f) * size) * turn(lean, {1, 0, 0}) * turn(lean_z, {0, 0, 1});
            parts.push_back({g_rng.next() % 4 ? "clay tile" : "clay tile dark", finish(moved(tile(size - 0.008f, size - 0.008f, 0.05f, 0.006f, {1.4f, Grain::None, anywhere()}), place), 30)});
        }
    }
    g_file.object("gallery floor", parts);

    // A low plinth along the court's walls.
    std::vector<Part> plinth;
    const auto run = [&](float length, const mat4& place) {
        for (float x = 0; x < length;) {
            const float w = std::min(g_rng.in(0.55f, 0.95f), length - x + 0.05f);
            plinth.push_back({any_stone(), moved(stone({w - 0.006f, 0.22f, 0.12f}, 0.014f, 0.003f, {std::max(static_cast<int>(w / 0.15f), 2), 2, 1}),
                                                 place * at(x + w / 2, 0.05f + g_rng.in(-0.006f, 0.006f), g_rng.in(-0.004f, 0.004f)))});
            x += w;
        }
    };
    run(5.3f, at(kLeft + 0.02f, 0, kFront + 0.05f) * turn_y(90));
    run(5.3f, at(kRight - 0.02f, 0, kFront - 5.35f) * turn_y(-90));
    run(3.55f, at(kLeft + 0.06f, 0, kFront - 0.02f));
    run(3.50f, at(1.22f, 0, kFront - 0.02f));
    g_file.object("plinth", plinth);
}

void roofs()
{
    // Over the court: beams, boards, and a closed slab above them.
    std::vector<Part> wood;
    const float under = 4.40f;
    for (float x : {-4.15f, -3.25f, 4.4f}) wood.push_back({"beam", moved(timber({0.17f, 0.24f, 5.75f}), at(x, under - 0.113f, 1.46f))});
    for (float x : {-1.2f, 0.0f, 1.2f, 2.3f}) {
        wood.push_back({"beam", moved(timber({0.15f, 0.22f, 1.0f}), at(x, under - 0.104f, kFront - 0.28f))});
    }
    // The frame of the opening, high enough to cover the slab's edge.
    const float mid_x = (kRoofLeft + kRoofRight) / 2, mid_z = (kRoofBack + kRoofFront) / 2, w = kRoofRight - kRoofLeft, d = kRoofFront - kRoofBack;
    wood.push_back({"beam", moved(timber({w + 0.62f, 0.42f, 0.16f}), at(mid_x, 4.545f, kRoofBack - 0.08f))});
    wood.push_back({"beam", moved(timber({w + 0.62f, 0.42f, 0.16f}), at(mid_x, 4.545f, kRoofFront + 0.08f))});
    wood.push_back({"beam", moved(timber({0.16f, 0.405f, d + 0.10f}), at(kRoofLeft - 0.08f, 4.540f, mid_z))});
    wood.push_back({"beam", moved(timber({0.16f, 0.405f, d + 0.10f}), at(kRoofRight + 0.08f, 4.540f, mid_z))});
    // Laths across the opening for the vine and the shade.
    for (float x : {-1.45f, -0.40f, 0.70f, 1.75f, 2.85f}) wood.push_back({"beam", moved(timber({0.075f, 0.11f, d + 0.75f}, 0.008f), at(x + g_rng.in(-0.04f, 0.04f), 4.80f, mid_z + g_rng.in(-0.05f, 0.05f)) * turn_y(g_rng.in(-1.0f, 1.0f)))});

    const float board = 0.225f;
    for (int i = 0; i < 25; ++i) {
        const float z = kArcade + kArcadeDepth / 2 - 0.03f + (static_cast<float>(i) + 0.5f) * board;
        const auto lay = [&](float x0, float x1) {
            wood.push_back({"boards", moved(timber({x1 - x0, 0.035f, board - 0.007f}, 0.005f, 0.0035f), at((x0 + x1) / 2, under + 0.017f + g_rng.in(-0.002f, 0.002f), z))});
        };
        if (z + board / 2 > kRoofBack - 0.12f && z - board / 2 < kRoofFront + 0.12f) {
            lay(kLeft - 0.1f, kRoofLeft - 0.05f);
            lay(kRoofRight + 0.05f, kRight + 0.1f);
        } else {
            const float joint = g_rng.in(-1.5f, 2.0f);
            lay(kLeft - 0.1f, joint);
            lay(joint + 0.004f, kRight + 0.1f);
        }
    }
    g_file.object("court roof", wood);
    const auto xs = steps(-5.05f, 5.05f, 3.0f, {kRoofLeft - 0.07f, kRoofRight + 0.07f}), zs = steps(-4.3f, 4.62f, 3.0f, {-kRoofFront - 0.07f, -kRoofBack + 0.07f});
    MeshData slab = wall_panel(xs, zs, [&](int i, int j) {
        const float x = (xs[i] + xs[i + 1]) / 2, z = -(zs[j] + zs[j + 1]) / 2;
        return !(x > kRoofLeft - 0.07f && x < kRoofRight + 0.07f && z > kRoofBack - 0.07f && z < kRoofFront + 0.07f);
    }, 0.2f, 0.01f, 2.5f);
    g_file.object("roof slab", {{"mortar", finish(moved(slab, at(0, 4.545f, 0) * turn(-90, {1, 0, 0})))}});

    // The gallery's lower ceiling.
    wood.clear();
    const float low = 3.32f, middle = (kBack + kArcade - kArcadeDepth / 2) / 2;
    for (float x = -4.45f; x < 4.6f; x += 0.593f) wood.push_back({"beam", moved(timber({0.10f, 0.15f, 3.0f}, 0.010f), at(x, low - 0.069f, middle))});
    for (int i = 0; i < 13; ++i) {
        const float z = kBack - 0.05f + (static_cast<float>(i) + 0.5f) * board, joint = g_rng.in(-2.5f, 2.5f);
        for (const vec2 span : {vec2(kLeft - 0.1f, joint), vec2(joint + 0.004f, kRight + 0.1f)}) {
            wood.push_back({"boards", moved(timber({span.y - span.x, 0.035f, board - 0.007f}, 0.005f, 0.0035f), at((span.x + span.y) / 2, low + 0.017f + g_rng.in(-0.002f, 0.002f), z))});
        }
    }
    g_file.object("gallery ceiling", wood);
    g_file.object("gallery ceiling slab", {{"mortar", finish(rounded_box({9.9f, 0.08f, 2.95f}, 0.01f, {2.5f}))}}, at(0, low + 0.081f, middle));
}

void window()
{
    // Middle of the opening in the right wall, seen from inside; local x runs along -Z... +Z.
    const float w = 2.2f, h = 1.72f;
    std::vector<Part> parts;
    for (float y : {-1.0f, 1.0f}) parts.push_back({"oak", moved(oak({w + 0.06f, 0.10f, 0.15f}, 0.008f), at(0, y * (h / 2 - 0.025f), 0))});
    for (float x : {-1.0f, 1.0f}) parts.push_back({"oak", moved(oak({0.10f, h - 0.02f, 0.145f}, 0.008f), at(x * (w / 2 - 0.025f), 0, 0))});
    parts.push_back({"oak", moved(oak({0.075f, h - 0.03f, 0.13f}, 0.008f), at(0, 0, 0))});
    // Laths at a slope of three to four in two layers, notched into each other.
    const vec2 half(w / 2 - 0.05f, h / 2 - 0.05f), dir = glm::normalize(vec2(3, 4));
    for (int layer = 0; layer < 2; ++layer) {
        const vec2 d(layer ? -dir.x : dir.x, dir.y), n(-d.y, d.x);
        for (int i = -9; i <= 9; ++i) {
            const vec2 p = n * (static_cast<float>(i) * 0.150f + 0.03f);
            float t0 = -9, t1 = 9;
            for (int k = 0; k < 2; ++k) {
                const float a = (-half[k] - p[k]) / d[k], b = (half[k] - p[k]) / d[k];
                t0 = std::max(t0, std::min(a, b)), t1 = std::min(t1, std::max(a, b));
            }
            if (t1 - t0 < 0.05f) continue;
            const vec2 middle = p + d * ((t0 + t1) / 2);
            parts.push_back({"oak", moved(oak({t1 - t0 + 0.05f, 0.040f, 0.024f}, 0.004f),
                                          at(middle.x, middle.y, layer ? 0.011f : -0.011f) * turn(glm::degrees(std::atan2(d.y, d.x)), {0, 0, 1}))});
        }
    }
    g_file.object("lattice", parts, at(kRight + 0.14f, (1.28f + 3.0f) / 2, 1.4f) * turn_y(-90));
    g_file.object("window sill", {{"stone pale", stone({0.52f, 0.07f, 2.36f}, 0.016f, 0.003f, {4, 1, 14})}}, at(kRight + 0.155f, 1.285f, 1.4f));
}

// The petals on the water, which drift a little in the other file (falling_leaves).
struct Petal {
    int node;
    vec3 at;
    float angle;
};
std::vector<Petal> g_petals;

// A closed box with sharp edges, for water: from one corner to the other.
MeshData sharp_box(vec3 lo, vec3 hi)
{
    MeshData m;
    for (int axis = 0; axis < 3; ++axis) {
        for (const bool upper : {false, true}) {
            const vec3 middle = (lo + hi) * 0.5f, half = (hi - lo) * 0.5f;
            vec3 n(0), u(0), v(0);
            n[axis] = upper ? 1.0f : -1.0f;
            u[(axis + 1) % 3] = 1;
            v = glm::cross(n, u);
            const uint32_t first = static_cast<uint32_t>(m.vertices.size());
            for (const vec2 c : {vec2(-1, -1), vec2(1, -1), vec2(1, 1), vec2(-1, 1)}) m.vertices.push_back({middle + (n + u * c.x + v * c.y) * half, n, (c + 1.0f) * 0.5f});
            m.indices.insert(m.indices.end(), {first, first + 1, first + 2, first, first + 2, first + 3});
        }
    }
    return m;
}

// book-begin: basin
// The inside of the pool: glazed tiles on five sides, around them mortar that nobody sees, and
// the water, a closed body of its own. It reaches 5 mm into the tiles, so that light in it
// always meets a tile and never the water's own side.
void basin()
{
    const float s = kPoolTile / kTile, front = 0.0335f * s;             // the glaze stands that far before the plane of a patch
    const auto scale = glm::scale(mat4(1), vec3(s));
    const auto wall_color = [](int i, int j) { return j == 5 ? "tile blue" : j == 4 ? "tile cream" : (i + j) % 7 == 0 ? "tile green" : "tile teal"; };
    const int along = g_file.mesh("pool wall, long", glazed(26, 6, wall_color)), across = g_file.mesh("pool wall, short", glazed(14, 6, wall_color));
    g_file.node("pool wall", along, at(kBasin.x0, kBottom, kBasin.z0 - front) * scale);
    g_file.node("pool wall", along, at(kBasin.x1, kBottom, kBasin.z1 + front) * turn_y(180) * scale);
    g_file.node("pool wall", across, at(kBasin.x0 - front, kBottom, kBasin.z1) * turn_y(90) * scale);
    g_file.node("pool wall", across, at(kBasin.x1 + front, kBottom, kBasin.z0) * turn_y(-90) * scale);
    // A cream field with a frame, and a diamond in the middle.
    const int bottom = g_file.mesh("pool bottom", glazed(26, 14, [](int i, int j) {
        const int edge = std::min({i, 25 - i, j, 13 - j});
        const float away = std::abs(static_cast<float>(i) - 12.5f) + std::abs(static_cast<float>(j) - 6.5f);
        if (edge == 0) return "tile blue";
        if (edge == 2) return "tile teal";
        return away < 2 ? "tile blue" : away > 3 && away < 5 ? "tile teal" : "tile cream";
    }));
    g_file.node("pool bottom", bottom, at(kBasin.x0, kBottom + 0.002f - front, kBasin.z1) * turn(-90, {1, 0, 0}) * scale);

    std::vector<Part> tub;
    const float out = 0.15f, in = 0.040f, low = kBottom - 0.185f, high = -0.055f;       // `in`: behind the glaze
    const Rect outside = {kBasin.x0 - out, kBasin.z0 - out, kBasin.x1 + out, kBasin.z1 + out};
    const auto block = [&](vec3 lo, vec3 hi) { tub.push_back({"mortar", moved(finish(rounded_box(hi - lo, 0.004f, {1.3f})), glm::translate(mat4(1), (lo + hi) * 0.5f))}); };
    block({outside.x0, low, outside.z0}, {outside.x1, kBottom - 0.030f, outside.z1});
    block({outside.x0 + 0.004f, low + 0.05f, outside.z0 + 0.004f}, {kBasin.x0 - in, high, outside.z1 - 0.004f});
    block({kBasin.x1 + in, low + 0.05f, outside.z0 + 0.004f}, {outside.x1 - 0.004f, high, outside.z1 - 0.004f});
    block({outside.x0 + 0.05f, low + 0.055f, outside.z0 + 0.008f}, {outside.x1 - 0.05f, high - 0.004f, kBasin.z0 - in});
    block({outside.x0 + 0.05f, low + 0.055f, kBasin.z1 + in}, {outside.x1 - 0.05f, high - 0.004f, outside.z1 - 0.008f});
    g_file.object("tub", tub);

    const float into = 0.005f;
    g_file.object("water", {{"water", sharp_box({kBasin.x0 - into, kBottom - into + 0.002f, kBasin.z0 - into}, {kBasin.x1 + into, kWater, kBasin.z1 + into})}});
}
// book-end: basin

// A post of stone on the kerb, a spout of brass, and the water that falls from it into the pool:
// faster and thinner on its way down, because as much has to pass everywhere.
void spout()
{
    const float back = kPoolBack + 0.135f;
    g_file.object("spout's post", {{"stone warm", moved(stone({0.24f, 0.44f, 0.205f}, 0.022f, 0.004f, {4, 6, 3}), at(kSpoutX, 0.40f, back))},
                                   {"stone pale", moved(stone({0.30f, 0.065f, 0.262f}, 0.020f, 0.003f, {5, 1, 4}), at(kSpoutX, 0.645f, back))}});
    const vec3 mouth = {kSpoutX, kSpoutY, kSpoutZ};
    std::vector<Part> brass = {{"brass", finish(turned({{0, 0, true}, {0.046f, 0, true}, {0.048f, 0.007f}, {0.035f, 0.015f}, {0.025f, 0.021f}, {0, 0.021f}}, 32, 3, 1, 0.3f))}};
    brass[0].mesh = moved(brass[0].mesh, at(kSpoutX, kSpoutY + 0.012f, back + 0.099f) * turn(90, {1, 0, 0}));
    const auto line = curve({{kSpoutX, kSpoutY + 0.012f, back + 0.06f}, {kSpoutX, kSpoutY + 0.022f, back + 0.19f}, {kSpoutX, kSpoutY + 0.011f, kSpoutZ - 0.03f}, mouth}, 6);
    brass.push_back({"brass", finish(tube(line, [](float) { return 0.0165f; }, 20, false))});
    g_file.object("spout", brass);

    std::vector<vec3> path;
    const float falls = std::sqrt(2 * (kSpoutY - kWater - 0.0006f) / 9.81f);
    constexpr int kPieces = 24;
    for (int i = 0; i <= kPieces; ++i) {
        const float t = falls * static_cast<float>(i) / kPieces;
        path.push_back(mouth + vec3(0, -0.5f * 9.81f * t * t, kStreamSpeed * t + 0.0005f));
    }
    g_file.object("stream", {{"falling water", finish(tube(path, [&](float along) {
        const float down = 9.81f * falls * along;
        return kStreamRadius * std::sqrt(kStreamSpeed / std::sqrt(kStreamSpeed * kStreamSpeed + down * down));
    }, 20, false), 80)}});
}

void pool()
{
    std::vector<Part> kerb;
    const float wide = 0.27f, top = 0.20f, height = 0.40f;
    const auto side = [&](vec2 from, vec2 to, int count) {
        const vec2 d = (to - from) / static_cast<float>(count);
        for (int i = 0; i < count; ++i) {
            const vec2 c = from + d * (static_cast<float>(i) + 0.5f);
            const bool along_x = std::abs(d.x) > std::abs(d.y);
            const float length = glm::length(d) - 0.006f, y = top - height / 2 + g_rng.in(-0.003f, 0.003f);
            const vec3 size = along_x ? vec3(length, height, wide) : vec3(wide, height, length);
            kerb.push_back({g_rng.next() % 3 ? "stone pale" : "stone warm", moved(stone(size, 0.030f, 0.0045f, along_x ? glm::ivec3(7, 4, 3) : glm::ivec3(3, 4, 7)), at(c.x, y, c.y))});
        }
    };
    const float h = wide / 2;
    side({kPoolLeft + 0.01f, kPoolBack + h}, {kPoolRight - 0.01f, kPoolBack + h}, 4);
    side({kPoolLeft + 0.01f, kPoolFront - h}, {kPoolRight - 0.01f, kPoolFront - h}, 4);
    side({kPoolLeft + h, kPoolBack + wide}, {kPoolLeft + h, kPoolFront - wide}, 2);
    side({kPoolRight - h, kPoolBack + wide}, {kPoolRight - h, kPoolFront - wide}, 2);
    g_file.object("pool kerb", kerb);
    const Rng dice = g_rng;             // what comes later keeps its places
    g_rng = Rng(85);
    basin();
    g_rng = dice;

    // Petals from the vine, floating.
    MeshData petal = finish(sheet(4, 5, [](float u, float v) {
        const float x = (u - 0.5f) * 2, wide_here = std::sin(kPi * std::pow(0.06f + 0.92f * v, 0.7f)) * 0.017f;
        return vec3(x * wide_here, 0.006f * x * x + 0.012f * (v - 0.4f) * (v - 0.4f), (0.5f - v) * 0.05f);
    }, [](float u, float v) { return vec2(u, v) * 0.2f; }));
    int petal_meshes[4];                // of four sizes, because what moves must not be stretched
    for (int k = 0; k < 4; ++k) petal_meshes[k] = g_file.mesh("petal", {{"petal", moved(petal, glm::scale(mat4(1), vec3(0.87f + 0.14f * static_cast<float>(k))))}});
    for (int i = 0; i < 26; ++i) {
        // More of them where the draught pushed them together.
        const float a = std::pow(g_rng.unit(), 1.7f), b = std::pow(g_rng.unit(), 1.5f), angle = g_rng.in(0, 360), size = g_rng.in(0.8f, 1.35f);
        const float x = kPoolLeft + wide + 0.05f + a * (kPoolRight - kPoolLeft - 2 * wide - 0.1f), z = kPoolBack + wide + 0.05f + b * (kPoolFront - kPoolBack - 2 * wide - 0.1f);
        // Not where the stream falls in: there none would stay.
        const vec2 fall(kSpoutX, kFallsZ);
        vec2 place(x, z);
        if (const vec2 off = place - fall; glm::length(off) < 0.30f) place = fall + glm::normalize(off) * 0.30f;
        place = glm::clamp(place, vec2(kBasin.x0, kBasin.z0) + 0.07f, vec2(kBasin.x1, kBasin.z1) - 0.07f);
        const int k = std::clamp(static_cast<int>((size - 0.8f) / 0.1375f), 0, 3);
        const vec3 lies(place.x, kWater + 0.0015f, place.y);
        g_petals.push_back({g_file.node_that_moves("petal", petal_meshes[k], at(lies.x, lies.y, lies.z) * turn_y(angle)), lies, angle});
    }
}

void door()
{
    std::vector<Part> parts;
    const float wide = 2.0f, high = 2.45f;
    for (int i = 0; i < 10; ++i) {
        parts.push_back({"door", moved(timber({wide / 10 - 0.006f, high, 0.06f + g_rng.in(0, 0.006f)}, 0.007f), at((static_cast<float>(i) - 4.5f) * wide / 10, high / 2 + 0.02f, -0.015f))});
    }
    for (float x : {-0.5f, 0.5f}) {
        for (float y : {0.35f, 1.25f, 2.15f}) {
            parts.push_back({"iron", moved(finish(rounded_box({0.90f, 0.055f, 0.012f}, 0.003f, {0.5f})), at(x, y, 0.024f))});
            for (float nail : {-0.38f, -0.19f, 0.0f, 0.19f, 0.38f}) {
                parts.push_back({"iron", moved(finish(turned({{0.016f, 0, true}, {0.013f, 0.008f}, {0, 0.012f}}, 10, 3, 1, 0.1f)), at(x + nail, y, 0.029f) * turn(90, {1, 0, 0}))});
            }
        }
        std::vector<vec3> ring;
        for (int i = 0; i < 20; ++i) ring.push_back({0.055f * std::cos(static_cast<float>(i) * kPi / 10), 0.055f * std::sin(static_cast<float>(i) * kPi / 10), 0});
        parts.push_back({"brass", moved(finish(tube(ring, [](float) { return 0.008f; }, 8, true)), at(x * 0.24f, 1.10f, 0.052f) * turn(12, {1, 0, 0}))});
        parts.push_back({"brass", moved(finish(turned({{0.034f, 0, true}, {0.030f, 0.010f}, {0.012f, 0.016f}, {0.012f, 0.028f}, {0, 0.032f}}, 16, 3, 1, 0.1f)), at(x * 0.24f, 1.155f, 0.020f) * turn(90, {1, 0, 0}))});
    }
    // Frame: posts and a lintel in front of the wall.
    for (float x : {-1.0f, 1.0f}) parts.push_back({"beam", moved(timber({0.17f, high + 0.12f, 0.17f}), at(x * (wide / 2 + 0.0868f), high / 2 + 0.03f, 0))});
    parts.push_back({"beam", moved(timber({wide + 0.62f, 0.22f, 0.21f}), at(0, high + 0.17f, 0))});
    g_file.object("door", parts, at(0, 0, kFront - 0.01f) * turn_y(180));
}

// ---- What is in it ---------------------------------------------------------

void cloths()
{
    // The long pole runs from the arcade to the front wall.
    const float pole_x = -2.75f, pole_y = 3.62f;
    std::vector<Part> parts = {{"oak", rod({pole_x, pole_y, -1.35f}, {pole_x, pole_y + 0.02f, 4.3f}, 0.026f, 14)}};
    for (float z : {-0.55f, 1.15f, 2.95f}) {   // ropes from the beams above
        const float shift = 0.02f;
        parts.push_back({"rope", rod({pole_x, pole_y - 0.035f, z}, {pole_x + shift, 4.42f, z}, 0.007f, 7)});
        std::vector<vec3> knot;
        for (int i = 0; i < 26; ++i) {
            const float a = static_cast<float>(i) / 25 * 6 * kPi;
            knot.push_back({pole_x + 0.032f * std::cos(a), pole_y + 0.002f + 0.032f * std::sin(a), z - 0.022f + 0.044f * static_cast<float>(i) / 25});
        }
        parts.push_back({"rope", finish(tube(knot, [](float) { return 0.007f; }, 7, false, 0.1f))});
    }
    g_file.object("long pole", parts);
    g_file.object("saffron cloth", {{"hung saffron", hung_cloth(1.55f, 3.05f, 1.35f, 0.031f, 201, 0.16f, 0.16f)}}, at(pole_x, pole_y + 0.006f, 0.30f) * turn_y(90));
    g_file.object("red cloth", {{"hung red", hung_cloth(1.60f, 2.60f, 1.75f, 0.031f, 302, 0.16f, 0.16f)}}, at(pole_x, pole_y + 0.011f, 2.06f) * turn_y(90));

    // The tied one on a pole before the right arch.
    const float x = 3.35f, y = 3.15f, z = -0.78f;
    g_file.object("short pole", {{"oak", rod({x - 0.80f, y, z}, {x + 0.80f, y, z}, 0.022f, 12)},
                                 {"rope", rod({x - 0.68f, y - 0.03f, z}, {x - 0.68f, 4.42f, z + 0.03f}, 0.006f, 7)},
                                 {"rope", rod({x + 0.68f, y - 0.03f, z}, {x + 0.68f, 4.42f, z - 0.03f}, 0.006f, 7)}});
    g_file.object("tied cloth", {{"cloth tied", hung_cloth(1.10f, 2.05f, 0.75f, 0.023f, 403, 1, 1, true)}}, at(x, y + 0.004f, z));
}

void vat()
{
    // Round hearth of bricks with a mouth towards the court, embers inside.
    std::vector<Part> parts;
    for (int row = 0; row < 6; ++row) {
        const int count = 22;
        for (int i = 0; i < count; ++i) {
            const float a = (static_cast<float>(i) + (row % 2 ? 0.5f : 0.0f)) * 360.0f / count;
            const float to_mouth = std::abs(std::remainder(a, 360.0f));
            if (row > 0 && row < 5 && to_mouth < (row == 4 ? 20.0f : 29.0f)) continue;
            MeshData b = rounded_box({0.188f, 0.071f, 0.13f}, 0.007f, {0.9f, Grain::None, anywhere()});
            const float in_out = g_rng.in(-0.004f, 0.004f), y = 0.045f + static_cast<float>(row) * 0.079f + g_rng.in(-0.0015f, 0.0015f);
            parts.push_back({g_rng.next() % 3 ? "brick" : "brick pale", finish(moved(b, turn_y(a) * at(0, y, 0.63f + in_out) * turn_y(g_rng.in(-1.5f, 1.5f))))});
        }
    }
    // Mortar ring behind the bricks, with the same mouth.
    const auto xs = steps(-kPi, kPi, 0.13f, {-0.50f, 0.50f}), ys = steps(-0.05f, 0.462f, 0.12f, {0.055f, 0.36f});
    MeshData ring = wall_panel(xs, ys, [&](int i, int j) {
        const float x = (xs[i] + xs[i + 1]) / 2, y = (ys[j] + ys[j + 1]) / 2;
        return !(std::abs(x) < 0.50f && y > 0.055f && y < 0.36f);
    }, 0.09f, 0.006f, 0.9f);
    for (Vertex& v : ring.vertices) {
        const float r = 0.625f + v.position.z, a = v.position.x * 0.9985f;   // the ends do not quite touch
        v.position = {r * std::sin(a), v.position.y, r * std::cos(a)};
    }
    parts.push_back({"soot", finish(std::move(ring))});
    MeshData coals = finish(turned({{0.60f, 0.015f}, {0.55f, 0.075f}, {0.36f, 0.125f}, {0.15f, 0.135f}, {0.0f, 0.15f}}, 48, 7, 4, 0.75f));
    displace(coals, [](vec3 p) { return vec3(0, 0.030f * noise3(p * 17.0f, 91) + 0.018f * noise3(p * 34.0f, 92), 0); });
    parts.push_back({"embers", finish(coals, 50)});
    for (int i = 0; i < 7; ++i) {   // half-burnt logs, drawn out of the fire
        const float a = -34.0f + 11.0f * static_cast<float>(i) + g_rng.in(-3, 3), r = g_rng.in(0.026f, 0.040f), far_end = g_rng.in(0.62f, 0.86f);
        const vec3 d(std::sin(glm::radians(a)), 0, std::cos(glm::radians(a)));
        std::vector<vec3> path;
        for (int k = 0; k < 6; ++k) path.push_back(d * (0.12f + far_end * static_cast<float>(k) / 5) + vec3(0.010f * noise3(vec3(static_cast<float>(k), a, 0), 7), 0.175f - 0.100f * static_cast<float>(k) / 5 + (i % 2 ? 0.045f : 0.0f), 0));
        MeshData log = tube(path, [=](float t) { return r * (0.92f + 0.1f * std::sin(t * 9 + a)); }, 11, false, 0.4f);
        parts.push_back({"charred", finish(log)});
    }

    // The vat: copper, hammered, a rolled rim, two handles; dye inside.
    const MeshData body = finish(turned({{0.0f, 0.44f, true}, {0.30f, 0.45f}, {0.50f, 0.52f}, {0.605f, 0.70f}, {0.62f, 0.90f}, {0.60f, 1.08f}, {0.612f, 1.145f},
                                         {0.648f, 1.172f}, {0.655f, 1.187f}, {0.643f, 1.200f}, {0.620f, 1.196f}, {0.590f, 1.150f}, {0.580f, 1.08f},
                                         {0.598f, 0.90f, true}, {0.0f, 0.895f}},
                                        96, 5, 4, 1.0f));
    parts.push_back({"copper", body});
    for (float a : {58.0f, 238.0f}) {
        std::vector<vec3> handle = curve({{-0.12f, 1.02f, 0.592f}, {-0.105f, 1.03f, 0.660f}, {-0.05f, 1.035f, 0.700f}, {0.05f, 1.035f, 0.700f}, {0.105f, 1.03f, 0.660f}, {0.12f, 1.02f, 0.592f}}, 6);
        parts.push_back({"brass", finish(moved(tube(handle, [](float) { return 0.013f; }, 12, false), turn_y(a)))});
        for (float x : {-0.12f, 0.12f}) parts.push_back({"brass", moved(finish(turned({{0.034f, 0, true}, {0.032f, 0.010f}, {0.018f, 0.016f}, {0, 0.018f}}, 16, 3, 1, 0.2f)), turn_y(a) * at(x, 1.02f, 0.590f) * turn(90, {1, 0, 0}))});
    }
    MeshData dye = sheet(40, 40, [](float u, float v) {
        const float r = std::sqrt(v) * 0.597f, a = u * 2 * kPi;
        const float y = 0.0025f * std::sin(r * 60) * std::exp(-r * 3);
        return vec3(r * std::sin(a), y, r * std::cos(a));
    }, [](float u, float v) { return vec2(u, v); });
    for (Vertex& v : dye.vertices) v.uv = vec2(v.position.x, v.position.z) / 1.2f;
    // u runs around, v outwards: turn the triangles to face up.
    for (size_t i = 0; i < dye.indices.size(); i += 3) {
        const Vertex &a = dye.vertices[dye.indices[i]], &b = dye.vertices[dye.indices[i + 1]], &c = dye.vertices[dye.indices[i + 2]];
        if (glm::cross(b.position - a.position, c.position - a.position).y < 0) std::swap(dye.indices[i + 1], dye.indices[i + 2]);
    }
    parts.push_back({"dye", moved(finish(std::move(dye)), at(0, 1.055f, 0))});
    // A paddle leans in it.
    std::vector<vec3> shaft;
    for (int i = 0; i <= 8; ++i) shaft.push_back(glm::mix(vec3(-0.10f, 0.93f, -0.20f), vec3(0.42f, 1.92f, 0.50f), static_cast<float>(i) / 8));
    parts.push_back({"oak", finish(tube(shaft, [](float t) { return 0.017f + 0.003f * std::sin(t * 11); }, 12, false, 0.5f))});
    g_file.object("vat", parts, at(-0.55f, 0, -3.0f) * turn_y(26));
}

void sign()
{
    // The dyer's sign: a drop, and three waves under it, bent from glowing tubes.
    std::vector<vec3> drop;
    for (int i = 0; i < 72; ++i) {
        const float a = static_cast<float>(i) / 72 * 2 * kPi;   // 0: the tip
        const float r = 0.26f;
        drop.push_back({r * std::sin(a) * std::pow(std::abs(std::sin(a / 2)), 1.25f), r * std::cos(a) * 1.12f + 0.10f * std::pow(std::max(std::cos(a), 0.0f), 6.0f), 0});
    }
    const auto thin = [](float) { return 0.0125f; };
    std::vector<Part> parts = {{"glow rose", moved(finish(tube(drop, thin, 12, true)), at(0, 0.17f, 0.085f))}};
    // Highlight inside the drop.
    std::vector<vec3> spark;
    for (int i = 0; i <= 14; ++i) {
        const float a = glm::radians(200.0f + 62.0f * static_cast<float>(i) / 14);
        spark.push_back({0.155f * std::cos(a), 0.155f * std::sin(a) + 0.115f, 0.085f});
    }
    parts.push_back({"glow rose", finish(tube(spark, [](float) { return 0.010f; }, 10, false))});
    for (int w = 0; w < 3; ++w) {
        std::vector<vec3> wave;
        const float reach = 0.40f - 0.085f * static_cast<float>(w);
        for (int i = 0; i <= 60; ++i) {
            const float x = (static_cast<float>(i) / 30 - 1) * reach;
            wave.push_back({x, -0.255f - 0.085f * static_cast<float>(w) + 0.020f * std::sin(x * 23.0f + static_cast<float>(w) * 1.2f), 0.085f});
        }
        parts.push_back({"glow teal", finish(tube(wave, thin, 12, false))});
        for (float x : {-0.85f, 0.85f}) parts.push_back({"iron", rod({x * reach, -0.255f - 0.085f * static_cast<float>(w) + 0.020f * std::sin(x * reach * 23.0f + static_cast<float>(w) * 1.2f), 0.010f}, {x * reach, -0.255f - 0.085f * static_cast<float>(w) + 0.020f * std::sin(x * reach * 23.0f + static_cast<float>(w) * 1.2f), 0.080f}, 0.006f, 8)});
    }
    for (vec3 p : {vec3(0.24f, 0.17f, 0), vec3(-0.24f, 0.17f, 0), vec3(0, 0.525f, 0)}) parts.push_back({"iron", rod(p + vec3(0, 0, 0.010f), p + vec3(0, 0, 0.082f), 0.006f, 8)});
    // The board behind it: dark, a little shiny.
    parts.push_back({"sign board", finish(rounded_box({1.02f, 1.22f, 0.035f}, 0.010f, {1.0f, Grain::AlongV, anywhere()}))});
    g_file.object("sign", parts, at(-1.95f, 2.22f, kBack + 0.028f));
}

void lanterns()
{
    std::vector<Part> parts;
    parts.push_back({"paper", finish(turned({{0.115f, -0.20f, true}, {0.160f, -0.13f}, {0.180f, 0.0f}, {0.160f, 0.13f}, {0.115f, 0.20f, true}}, 40, 5, 1, 0.42f))});
    // v runs from top to bottom once.
    for (Vertex& v : parts.back().mesh.vertices) v.uv.y = 0.5f - v.position.y / 0.40f;
    parts.push_back({"brass", finish(turned({{0, 0.194f}, {0.146f, 0.194f, true}, {0.146f, 0.208f, true}, {0.140f, 0.222f}, {0.075f, 0.262f}, {0.030f, 0.285f, true}, {0.012f, 0.298f}, {0.022f, 0.315f}, {0.016f, 0.335f}, {0, 0.340f}}, 40, 4, 2, 0.5f))});
    parts.push_back({"brass", finish(turned({{0, -0.262f}, {0.014f, -0.255f}, {0.016f, -0.240f}, {0.05f, -0.228f}, {0.136f, -0.212f, true}, {0.136f, -0.194f, true}, {0, -0.194f}}, 40, 4, 2, 0.5f))});
    for (int i = 0; i < 6; ++i) {
        const float a = static_cast<float>(i) * kPi / 3;
        std::vector<vec3> bar;
        for (int k = 0; k <= 10; ++k) {
            const float y = -0.205f + 0.41f * static_cast<float>(k) / 10, r = 0.131f + 0.058f * std::cos(y / 0.205f * kPi / 2);
            bar.push_back({r * std::sin(a), y, r * std::cos(a)});
        }
        parts.push_back({"brass", finish(tube(bar, [](float) { return 0.0042f; }, 8, false))});
    }
    parts.push_back({"iron", rod({0, 0.33f, 0}, {0, 1.12f, 0}, 0.005f, 8)});
    const int lantern = g_file.mesh("lantern", parts);
    g_file.node("lantern", lantern, at(-3.30f, 2.27f, -2.95f));
    g_file.node("lantern", lantern, at(2.75f, 2.27f, -2.85f) * turn_y(20));
}

// Vessels, each with an inside. Heights from the foot at 0.
MeshData jar(float s) { return finish(turned({{0, 0, true}, {0.085f * s, 0, true}, {0.13f * s, 0.07f * s}, {0.165f * s, 0.19f * s}, {0.14f * s, 0.31f * s}, {0.085f * s, 0.375f * s}, {0.085f * s, 0.405f * s}, {0.105f * s, 0.425f * s}, {0.10f * s, 0.435f * s}, {0.078f * s, 0.415f * s}, {0.072f * s, 0.375f * s}, {0.12f * s, 0.30f * s}, {0.145f * s, 0.19f * s}, {0.09f * s, 0.05f * s, true}, {0, 0.045f * s}}, 36, 4, 1, 0.9f)); }
MeshData bottle(float s) { return finish(turned({{0, 0, true}, {0.065f * s, 0, true}, {0.085f * s, 0.05f * s}, {0.09f * s, 0.14f * s}, {0.06f * s, 0.22f * s}, {0.028f * s, 0.27f * s}, {0.025f * s, 0.35f * s}, {0.036f * s, 0.372f * s}, {0.034f * s, 0.380f * s}, {0.018f * s, 0.37f * s}, {0.017f * s, 0.27f * s, true}, {0, 0.265f * s}}, 28, 4, 1, 0.9f)); }
MeshData bowl(float s) { return finish(turned({{0, 0, true}, {0.055f * s, 0, true}, {0.058f * s, 0.012f * s, true}, {0.11f * s, 0.035f * s}, {0.15f * s, 0.085f * s}, {0.158f * s, 0.110f * s}, {0.153f * s, 0.113f * s}, {0.144f * s, 0.088f * s}, {0.10f * s, 0.042f * s}, {0, 0.026f * s}}, 40, 4, 1, 0.9f)); }
MeshData pot(float s) { return finish(turned({{0, 0, true}, {0.17f * s, 0, true}, {0.185f * s, 0.02f * s}, {0.235f * s, 0.34f * s}, {0.245f * s, 0.352f * s, true}, {0.265f * s, 0.360f * s}, {0.268f * s, 0.41f * s}, {0.258f * s, 0.42f * s}, {0.240f * s, 0.415f * s}, {0.225f * s, 0.36f * s, true}, {0.222f * s, 0.32f * s}}, 48, 4, 2, 0.9f)); }

MeshData heap(float radius, float height, uint32_t seed)
{
    MeshData m = finish(turned({{radius, 0}, {radius * 0.8f, height * 0.28f}, {radius * 0.45f, height * 0.68f}, {radius * 0.15f, height * 0.95f}, {0, height}}, 40, 6, 2, 0.4f));
    displace(m, [=](vec3 p) { return vec3(0, 0.006f * noise3(p * 30.0f, seed) + 0.0025f * noise3(p * 90.0f, seed + 1), 0); });
    return finish(m, 70);
}

void shelves()
{
    // In the left bay: two boards on brackets, jars and bottles on them.
    std::vector<Part> wood;
    for (float y : {1.52f, 2.12f}) {
        wood.push_back({"oak", moved(oak({1.75f, 0.040f, 0.32f}, 0.006f), at(0, y, 0.15f))});
        for (float x : {-0.68f, 0.68f}) {
            wood.push_back({"oak", moved(oak({0.05f, 0.20f, 0.045f}), at(x, y - 0.115f, 0.012f))});
            wood.push_back({"oak", moved(oak({0.046f, 0.045f, 0.24f}), at(x, y - 0.040f, 0.13f))});
            wood.push_back({"oak", moved(oak({0.040f, 0.030f, 0.24f}), at(x, y - 0.115f, 0.105f) * turn(-42, {1, 0, 0}))});
        }
    }
    const mat4 place = at(-3.75f, 0, kBack);
    g_file.object("shelves", wood, place);
    const int jars = g_file.mesh("jar", {{"clay pot", jar(1)}}), jars2 = g_file.mesh("glazed jar", {{"tile green", jar(1)}}), jars3 = g_file.mesh("blue jar", {{"tile blue", jar(1)}});
    const int bottles = g_file.mesh("bottle", {{"tile cream", bottle(1)}}), copper_bottle = g_file.mesh("copper bottle", {{"copper", bottle(1)}});
    const auto put = [&](const char* name, int mesh, float x, float y, float s) {
        g_file.node(name, mesh, place * at(x, y + 0.0185f, 0.155f + g_rng.in(-0.012f, 0.012f)) * turn_y(g_rng.in(0, 360)) * glm::scale(mat4(1), vec3(s)));
    };
    put("jar", jars, -0.66f, 1.52f, 0.86f), put("bottle", bottles, -0.42f, 1.52f, 0.95f), put("blue jar", jars3, -0.15f, 1.52f, 0.80f);
    put("jar", jars, 0.18f, 1.52f, 0.92f), put("copper bottle", copper_bottle, 0.44f, 1.52f, 1.05f), put("glazed jar", jars2, 0.68f, 1.52f, 0.74f);
    put("glazed jar", jars2, -0.62f, 2.12f, 0.95f), put("jar", jars, -0.26f, 2.12f, 0.70f), put("bottle", bottles, 0.0f, 2.12f, 1.1f);
    put("bottle", bottles, 0.20f, 2.12f, 0.85f), put("jar", jars, 0.58f, 2.12f, 1.0f);
    // Large ones on the floor.
    for (const auto& [x, z, s, m] : {std::tuple{-4.35f, -3.95f, 2.1f, jars}, {-3.62f, -4.02f, 1.55f, jars3}, {-3.02f, -4.00f, 1.75f, jars}}) {
        g_file.node("large jar", m, at(x, -0.004f, z) * turn_y(g_rng.in(0, 360)) * glm::scale(mat4(1), vec3(s)));
    }
}

// Yarn: a hank is one long loop of many threads, hung over a rail.
void yarn()
{
    const float y = 2.42f, z = kBack + 0.19f, from = 1.15f, to = 4.05f;
    std::vector<Part> rail = {{"oak", rod({from - 0.15f, y, z}, {to + 0.15f, y, z}, 0.019f, 12)}};
    for (float x : {from - 0.05f, (from + to) / 2 + 0.03f, to + 0.05f}) rail.push_back({"iron", rod({x, y, kBack - 0.02f}, {x, y, z}, 0.009f, 8)});
    g_file.object("yarn rail", rail);
    const char* colors[] = {"cloth saffron", "cloth saffron", "cloth ochre", "cloth red", "cloth red", "cloth plum", "cloth blue", "cloth blue", "cloth green", "cloth green"};
    int i = 0;
    for (const char* color : colors) {
        const float x = from + (to - from) * (static_cast<float>(i) + 0.5f) / 10 + g_rng.in(-0.02f, 0.02f), length = g_rng.in(0.62f, 0.86f);
        std::vector<Part> strands;
        const int n = 30, count = 9;
        for (int k = 0; k < count; ++k) {
            // Strands lie around a common middle and change places on the way.
            const uint32_t seed = g_rng.next();
            const float around = static_cast<float>(k) * 2.4011f, off = 0.021f * std::sqrt((static_cast<float>(k) + 0.3f) / count);
            const float own_length = length * g_rng.in(0.94f, 1.03f), radius = g_rng.in(0.0085f, 0.0115f);
            std::vector<vec3> loop;
            for (int j = 0; j < n; ++j) {
                const float t = static_cast<float>(j) / n, a = t * 2 * kPi, down = (1 - std::cos(a)) / 2, across = std::sin(a);
                const float wind = around + 2.2f * std::sin(a), stray = 0.006f * noise3(vec3(std::cos(a) * 2, std::sin(a) * 2, 0), seed);
                const float side = std::copysign(std::pow(std::abs(across), 0.45f), across);
                loop.push_back({off * std::cos(wind) * (1 + down) + stray, 0.045f + 0.012f * std::sin(wind) - (own_length + 0.045f) * down,
                                side * (0.043f + off * std::sin(wind) * 0.8f)});
            }
            strands.push_back({color, finish(tube(loop, [=](float) { return radius; }, 6, true, 0.16f), 80)});
        }
        // The thread that keeps them together.
        std::vector<vec3> tie;
        for (int j = 0; j < 16; ++j) tie.push_back({0.052f * std::cos(static_cast<float>(j) * kPi / 8), -length * 0.62f, 0.078f * std::sin(static_cast<float>(j) * kPi / 8)});
        strands.push_back({"cloth plain", finish(tube(tie, [](float) { return 0.005f; }, 6, true, 0.16f))});
        g_file.object("yarn", strands, at(x, y, z) * turn_y(g_rng.in(-14, 14)));
        ++i;
    }
}

MeshData stool_leg(vec3 a, vec3 b, float r) { return finish(tube({a, glm::mix(a, b, 0.5f), b}, [=](float t) { return r * (0.85f + 0.3f * std::sin(t * kPi)); }, 12, false, 0.6f)); }

void table()
{
    // Under the lattice: pigments in bowls.
    std::vector<Part> parts;
    const float top = 0.86f, w = 0.74f, l = 2.35f;
    for (int i = 0; i < 4; ++i) parts.push_back({"oak", moved(oak({w / 4 - 0.004f, 0.048f, l + g_rng.in(-0.012f, 0.012f)}, 0.006f), at((static_cast<float>(i) - 1.5f) * w / 4, top - 0.024f + g_rng.in(-0.001f, 0.001f), 0))});
    for (float x : {-0.29f, 0.29f}) {
        for (float z : {-1.0f, 1.0f}) parts.push_back({"oak", moved(oak({0.075f, top - 0.045f, 0.076f}, 0.006f), at(x, (top - 0.045f) / 2, z))});
        parts.push_back({"oak", moved(oak({0.030f, 0.10f, 2.02f}), at(x, top - 0.093f, 0))});
    }
    for (float z : {-1.0f, 1.0f}) parts.push_back({"oak", moved(oak({0.60f, 0.096f, 0.030f}), at(0, top - 0.092f, z))});
    parts.push_back({"oak", moved(oak({0.56f, 0.030f, 2.06f}), at(0, 0.24f, 0))});   // lower shelf
    const mat4 place = at(4.33f, 0.002f, 1.45f);
    g_file.object("table", parts, place);

    const int clay_bowl = g_file.mesh("bowl", {{"tile cream", bowl(1)}}), copper_bowl = g_file.mesh("copper bowl", {{"copper", bowl(1)}});
    struct Dish {
        float x, z, size;
        bool copper;
        const char* powder;
    };
    int n = 0;
    for (const Dish& d : {Dish{-0.16f, 0.92f, 1.0f, false, "powder saffron"}, Dish{0.17f, 0.66f, 0.92f, true, "powder red"}, Dish{-0.15f, 0.46f, 1.08f, false, "powder blue"},
                          Dish{0.16f, 0.22f, 0.95f, false, "powder green"}, Dish{-0.17f, -0.02f, 0.90f, true, "powder saffron"}, Dish{0.15f, -0.26f, 1.0f, false, "powder plum"}}) {
        const mat4 here = place * at(d.x, top - 0.0015f, d.z) * turn_y(g_rng.in(0, 360)) * glm::scale(mat4(1), vec3(d.size));
        g_file.node("bowl", d.copper ? copper_bowl : clay_bowl, here);
        g_file.object("powder", {{d.powder, heap(0.143f, 0.075f + g_rng.in(-0.01f, 0.02f), 500u + static_cast<uint32_t>(n++) * 7)}}, here * at(0, 0.078f, 0));
    }
    // A jug and folded cloth at the far end.
    g_file.object("folded cloth", {{"cloth plain", finish(rounded_box({0.34f, 0.050f, 0.30f}, 0.022f, {0.16f}, {6, 1, 6}))},
                                   {"cloth red", moved(finish(rounded_box({0.33f, 0.046f, 0.29f}, 0.021f, {0.16f}, {6, 1, 6})), at(0.004f, 0.046f, 0.003f) * turn_y(2))},
                                   {"cloth saffron", moved(finish(rounded_box({0.335f, 0.048f, 0.285f}, 0.022f, {0.16f}, {6, 1, 6})), at(-0.004f, 0.091f, -0.002f) * turn_y(-3))},
                                   {"cloth blue", moved(finish(rounded_box({0.32f, 0.046f, 0.28f}, 0.021f, {0.16f}, {6, 1, 6})), at(0.002f, 0.136f, 0.004f) * turn_y(1.5f))}},
                  place * at(0.02f, top + 0.022f, -0.80f) * turn_y(7));
    g_file.object("basin", {{"copper", bowl(2.0f)}}, place * at(0.0f, 0.2535f, 0.45f));
    g_file.object("jug below", {{"clay pot", jar(1.15f)}}, place * at(0.02f, 0.2535f, -0.35f));
}

void ewer()
{
    // Polished brass, on the pool's kerb.
    std::vector<Part> parts = {{"brass", finish(turned({{0, 0, true}, {0.072f, 0, true}, {0.074f, 0.010f}, {0.040f, 0.026f}, {0.034f, 0.040f}, {0.070f, 0.062f}, {0.118f, 0.125f}, {0.122f, 0.180f}, {0.085f, 0.245f}, {0.044f, 0.290f}, {0.038f, 0.340f}, {0.050f, 0.385f}, {0.066f, 0.405f}, {0.064f, 0.411f}, {0.046f, 0.388f}, {0.031f, 0.340f}, {0.034f, 0.290f, true}, {0, 0.285f}}, 64, 6, 1, 1.0f))}};
    parts.push_back({"brass", finish(tube(curve({{0, 0.360f, -0.036f}, {0, 0.400f, -0.085f}, {0, 0.385f, -0.145f}, {0, 0.300f, -0.170f}, {0, 0.215f, -0.140f}, {0, 0.180f, -0.112f}}, 8), [](float t) { return 0.0085f + 0.003f * std::cos(t * 2 * kPi); }, 12, false))});
    parts.push_back({"brass", finish(tube(curve({{0, 0.140f, 0.105f}, {0, 0.175f, 0.165f}, {0, 0.270f, 0.200f}, {0, 0.345f, 0.225f}, {0, 0.375f, 0.262f}}, 8), [](float t) { return 0.021f - 0.012f * t; }, 14, false))});
    g_file.object("ewer", parts, at(-0.33f, 0.197f, 2.215f) * turn_y(64));
}

// Bottles and glasses of real glass: hollow, with walls of 3 to 5 mm and a thick foot. Closed bodies, down the inside and back.
MeshData glass_bottle(float s) { return finish(turned({{0, 0.004f * s, true}, {0.030f * s, 0, true}, {0.042f * s, 0.002f * s}, {0.046f * s, 0.012f * s}, {0.046f * s, 0.165f * s}, {0.040f * s, 0.195f * s}, {0.020f * s, 0.228f * s}, {0.0150f * s, 0.250f * s}, {0.0145f * s, 0.292f * s, true}, {0.0185f * s, 0.294f * s}, {0.0185f * s, 0.306f * s}, {0.0165f * s, 0.310f * s}, {0.0115f * s, 0.309f * s}, {0.0110f * s, 0.250f * s}, {0.0165f * s, 0.226f * s}, {0.0365f * s, 0.192f * s}, {0.0425f * s, 0.163f * s}, {0.0425f * s, 0.016f * s}, {0.036f * s, 0.009f * s, true}, {0, 0.013f * s}}, 40, 4, 1, 0.2f)); }
MeshData tumbler(float s) { return finish(turned({{0, 0, true}, {0.030f * s, 0, true}, {0.0335f * s, 0.003f * s}, {0.041f * s, 0.105f * s}, {0.0402f * s, 0.1075f * s}, {0.0388f * s, 0.1075f * s}, {0.0380f * s, 0.105f * s}, {0.0305f * s, 0.018f * s}, {0.025f * s, 0.0135f * s}, {0, 0.012f * s}}, 48, 4, 1, 0.2f)); }

void glasses()
{
    // y: the height of what it stands on. The smooth outline of a base swings a little below its corners, by up to 5 mm, so its true lowest point counts.
    const auto put = [](const char* name, int mesh, const MeshData& shape, float x, float y, float z, float s) {
        const float lowest = std::ranges::min(shape.vertices, {}, [](const Vertex& v) { return v.position.y; }).position.y;
        g_file.node(name, mesh, at(x, y + 0.0002f - lowest * s, z) * glm::scale(mat4(1), vec3(s)));
    };
    const MeshData bottle = glass_bottle(1), cup = tumbler(1);
    const int green = g_file.mesh("green bottle", {{"glass green", bottle}}), amber = g_file.mesh("amber bottle", {{"glass amber", bottle}});
    const int blue = g_file.mesh("blue bottle", {{"glass blue", bottle}}), clear = g_file.mesh("clear bottle", {{"glass clear", bottle}});
    const int glass = g_file.mesh("tumbler", {{"glass clear", cup}});
    // On the window sill, before the lattice. Stone is uneven by some millimetres: each stands where it is most level, on the highest
    // place below it and not in it (check_glasses in check_showcase.cpp).
    put("green bottle", green, bottle, 4.815f, 1.32015f, 1.02f, 1.05f), put("clear bottle", clear, bottle, 4.760f, 1.32065f, 1.17f, 0.92f), put("amber bottle", amber, bottle, 4.800f, 1.31968f, 1.31f, 0.98f);
    put("blue bottle", blue, bottle, 4.770f, 1.32029f, 1.62f, 0.72f), put("tumbler", glass, cup, 4.760f, 1.32016f, 1.755f, 1.0f);
    // And by the pool, where somebody has been drinking.
    put("tumbler", glass, cup, 0.36f, 0.20250f, 2.225f, 1.0f), put("green bottle", green, bottle, 0.58f, 0.20419f, 2.265f, 0.95f);
}

void bucket_and_bench()
{
    // Bucket of staves by the pool.
    std::vector<Part> parts;
    parts.push_back({"oak", finish(turned({{0, 0.02f, true}, {0.125f, 0.02f, true}, {0.123f, 0, true}, {0.140f, 0, true}, {0.172f, 0.30f, true}, {0.156f, 0.30f, true}, {0.128f, 0.05f, true}, {0, 0.05f}}, 22, 1, 1, 1.0f), 12)});
    for (float y : {0.055f, 0.225f}) {
        const float r = 0.140f + 0.032f * y / 0.30f;
        parts.push_back({"iron", finish(turned({{r - 0.004f, y - 0.004f, true}, {r + 0.0035f, y - 0.003f, true}, {r + 0.0065f, y + 0.028f, true}, {r - 0.002f, y + 0.029f, true}}, 40, 1, 1, 0.5f))});
    }
    std::vector<vec3> handle;
    for (int i = 0; i <= 20; ++i) {
        const float a = static_cast<float>(i) / 20 * kPi;
        handle.push_back({0.171f * std::cos(a), 0.275f + 0.10f * std::sin(a), 0.150f * std::sin(a)});
    }
    parts.push_back({"iron", finish(tube(handle, [](float) { return 0.0045f; }, 8, false))});
    MeshData dye = finish(turned({{0.163f, 0.0f, true}, {0.0f, 0.001f}}, 40, 1, 1, 0.4f));
    parts.push_back({"dye red", moved(dye, at(0, 0.235f, 0))});
    g_file.object("bucket", parts, at(-1.25f, -0.002f, 1.35f) * turn_y(-35));

    // Bench at the front wall, left of the door.
    std::vector<Part> bench = {{"oak", moved(oak({1.55f, 0.050f, 0.36f}, 0.010f), at(0, 0.45f, 0))}};
    for (float x : {-0.62f, 0.62f}) {
        for (float z : {-0.12f, 0.12f}) bench.push_back({"oak", stool_leg({x, 0.44f, z}, {x * 1.10f, -0.004f, z * 1.25f}, 0.024f)});
    }
    g_file.object("bench", bench, at(-2.35f, 0.002f, 3.62f));
    // Stool near the vat.
    std::vector<Part> stool = {{"oak", finish(turned({{0, 0.42f, true}, {0.155f, 0.42f}, {0.168f, 0.435f}, {0.165f, 0.458f}, {0.15f, 0.463f, true}, {0, 0.458f}}, 36, 3, 1, 1.0f))}};
    for (int i = 0; i < 3; ++i) {
        const float a = static_cast<float>(i) * 2 * kPi / 3 + 0.4f;
        stool.push_back({"oak", stool_leg({0.10f * std::sin(a), 0.435f, 0.10f * std::cos(a)}, {0.175f * std::sin(a), -0.004f, 0.175f * std::cos(a)}, 0.018f)});
    }
    g_file.object("stool", stool, at(0.95f, 0, -2.35f));
    g_file.object("bowl on stool", {{"tile blue", bowl(0.8f)}, {"powder red", moved(heap(0.112f, 0.05f, 777), at(0, 0.064f, 0))}}, at(0.94f, 0.4585f, -2.36f));

    // Ladder against the arcade.
    std::vector<Part> ladder;
    for (float x : {-0.21f, 0.21f}) ladder.push_back({"oak", moved(oak({0.055f, 3.05f, 0.032f}), at(x, 1.525f, 0))});
    for (int i = 0; i < 9; ++i) ladder.push_back({"oak", rod({-0.215f, 0.32f + 0.31f * static_cast<float>(i), 0}, {0.215f, 0.32f + 0.31f * static_cast<float>(i), 0}, 0.015f, 10)});
    g_file.object("ladder", ladder, at(4.52f, -0.004f, -0.20f) * turn_y(-3) * turn(-16.0f, {1, 0, 0}));
}

// ---- Plants ----------------------------------------------------------------

// A bent leaf growing from the origin along +Z, its upper side towards +Y.
// `picture`: its part of the texture, (u0, v0) top left to (u1, v1).
MeshData leaf(float length, float width, float droop, float fold, vec2 uv0, vec2 uv1, int across = 4, int along_it = 5)
{
    return finish(sheet(across, along_it, [=](float u, float v) {
        const float x = (u - 0.5f) * width, angle = droop * v;
        const float along = std::abs(angle) < 1e-3f ? v * length : length * std::sin(angle) / droop, down = std::abs(angle) < 1e-3f ? 0 : length * (1 - std::cos(angle)) / droop;
        return vec3(-x, -down + fold * std::abs(x) - 0.4f * fold * x * x / width, along);
    }, [=](float u, float v) { return vec2(glm::mix(uv1.x, uv0.x, u), glm::mix(uv1.y, uv0.y, v)); }), 80);
}

void plants()
{
    const auto potted = [&](const char* name, vec3 where, float size, int count, float pot_size, uint64_t seed) {
        Rng dice(seed);
        std::vector<Part> parts = {{"clay pot", pot(pot_size)}};
        MeshData soil = finish(turned({{0.232f * pot_size, 0, true}, {0.12f * pot_size, 0.018f}, {0, 0.024f}}, 30, 4, 2, 0.4f));
        displace(soil, [](vec3 p) { return vec3(0, 0.012f * noise3(p * 28.0f, 5), 0); });
        parts.push_back({"soil", moved(finish(soil), at(0, 0.355f * pot_size, 0))});
        for (int i = 0; i < count; ++i) {
            const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(count);   // inner leaves stand up, outer ones hang
            const float a = static_cast<float>(i) * 137.5f + dice.in(-12, 12), reach = size * glm::mix(0.16f, 0.60f, t) * dice.in(0.85f, 1.15f);
            const float high = size * glm::mix(1.15f, 0.42f, t * t) * dice.in(0.88f, 1.1f);
            const mat4 around = at(0, 0.36f * pot_size, 0) * turn_y(a);
            const vec3 tip(0, high, reach);
            const std::vector<vec3> stem = curve({{0, -0.02f, 0.02f + 0.05f * t}, {0, high * 0.55f, 0.03f + reach * 0.30f}, tip}, 5);
            parts.push_back({"stem", finish(moved(tube(stem, [=](float s) { return size * (0.0085f - 0.004f * s); }, 7, false, 0.3f), around))});
            const float l = size * dice.in(0.40f, 0.54f);
            const mat4 grow = around * at(tip.x, tip.y - 0.002f, tip.z - 0.012f) * turn(glm::mix(-12.0f, 28.0f, t) + dice.in(-9, 9), {1, 0, 0}) * turn(dice.in(-16, 16), {0, 0, 1});
            parts.push_back({"leaf", moved(leaf(l, l * 0.92f, glm::mix(0.5f, 1.0f, dice.unit()), 0.22f, {0, 0}, {0.5f, 1.0f}), grow)});
        }
        g_file.object(name, parts, at(where.x, where.y, where.z));
    };
    potted("tall plant", {-4.05f, -0.004f, 3.35f}, 1.30f, 21, 1.15f, 11);
    potted("plant at the arcade", {2.36f, -0.004f, -0.72f}, 0.80f, 17, 0.80f, 23);
    potted("plant at the pool", {2.62f, -0.004f, 2.75f}, 0.62f, 15, 0.66f, 37);

    // The vine: hanging shoots, three kinds, along the frame of the opening.
    int shoots[3];
    for (int kind = 0; kind < 3; ++kind) {
        Rng dice(70 + static_cast<uint64_t>(kind));
        std::vector<vec3> points;
        const float length = 0.85f + 0.55f * static_cast<float>(kind);
        for (int k = 0; k <= 6; ++k) {
            const float t = static_cast<float>(k) / 6;
            points.push_back({0.07f * noise3(vec3(t * 3, 0, 0), 60u + kind) * t * 2, 0.06f * std::sin(std::min(t * 6, kPi)) - length * std::max(t - 0.12f, 0.0f) / 0.88f, 0.16f * std::min(t * 5, 1.0f) + 0.08f * noise3(vec3(0, t * 3, 0), 65u + kind)});
        }
        const std::vector<vec3> path = curve(points, 6);
        std::vector<Part> parts = {{"stem", finish(tube(path, [](float t) { return 0.0055f - 0.0035f * t; }, 6, false, 0.3f))}};
        const int count = 17 + 12 * kind;
        for (int i = 0; i < count; ++i) {
            const float t = (static_cast<float>(i) + 0.8f) / static_cast<float>(count);
            const vec3 p = path[std::min(static_cast<size_t>(t * static_cast<float>(path.size() - 1)), path.size() - 1)];
            const float s = dice.in(0.085f, 0.135f) * (1.1f - 0.45f * t);
            const mat4 grow = at(p.x, p.y, p.z) * turn_y(static_cast<float>(i) * 137.5f + dice.in(-25, 25)) * turn(dice.in(8, 62), {1, 0, 0}) * turn(dice.in(-20, 20), {0, 0, 1});
            parts.push_back({"leaf", moved(leaf(s, s * 1.0f, 0.7f, 0.18f, {0.5f, 0}, {1.0f, 0.5f}, 2, 3), grow)});
        }
        shoots[kind] = g_file.mesh(std::format("vine shoot {}", kind + 1), parts);
    }
    const auto along = [&](vec2 from, vec2 to, float facing, int count, float bias) {
        for (int i = 0; i < count; ++i) {
            const float t = (static_cast<float>(i) + g_rng.in(0.1f, 0.9f)) / static_cast<float>(count);
            const vec2 p = glm::mix(from, to, t);
            const int kind = g_rng.unit() < bias ? 2 : static_cast<int>(g_rng.next() % 3);
            g_file.node("vine", shoots[kind], at(p.x, 4.735f + g_rng.in(-0.02f, 0.03f), p.y) * turn_y(facing + g_rng.in(-24, 24)) * glm::scale(mat4(1), vec3(g_rng.in(0.85f, 1.15f))));
        }
    };
    along({kRoofRight + 0.02f, -0.5f}, {kRoofRight + 0.02f, 1.6f}, -90, 10, 0.2f);
    along({1.3f, kRoofBack - 0.02f}, {3.75f, kRoofBack - 0.02f}, 0, 13, 0.35f);
    along({-2.2f, kRoofBack - 0.02f}, {-0.9f, kRoofBack - 0.02f}, 0, 5, 0.0f);
    along({kRoofRight - 0.9f, kRoofFront + 0.02f}, {kRoofRight, kRoofFront + 0.02f}, 180, 4, 0.2f);
    // Woody stems along the frame.
    std::vector<vec3> stem;
    for (int i = 0; i <= 16; ++i) {
        const float t = static_cast<float>(i) / 16;
        const vec3 a(kRoofRight + 0.07f, 4.765f, 2.6f - 3.25f * std::min(t * 2, 1.0f)), b(kRoofRight + 0.07f - 5.8f * std::max(t * 2 - 1, 0.0f), 0, 0);
        stem.push_back({b.x + 0.03f * noise3(vec3(t * 9, 0, 0), 81), a.y + 0.015f * noise3(vec3(0, t * 9, 0), 82), a.z + 0.03f * noise3(vec3(0, 0, t * 9), 83)});
    }
    g_file.object("vine stem", {{"bark", finish(tube(curve(stem, 4), [](float t) { return 0.021f - 0.010f * t; }, 9, false, 0.5f))}});
}

// ---- Leaves that fall ----------------------------------------------------------

// The same court in showcase_leaves.gltf, where now and then a leaf comes loose from the vine, swings to the ground
// like a pendulum that slides down the air, and lies there for a while. Then it hangs in the vine again.
// book-begin: falling-leaf
struct Fall {
    vec3 from, to;                  // in the vine, and where it lies
    float swing, turns, start, about;   // metres to each side, swings per second, where in its swing it starts, which way they go
    float lasts;                    // seconds
};
// Where it is `t` seconds after it came loose.
vec3 fallen(const Fall& f, float t)
{
    const float s = std::clamp(t / f.lasts, 0.0f, 1.0f), wide = f.swing * glm::smoothstep(0.0f, 0.25f, s) * (1 - glm::smoothstep(0.90f, 1.0f, s));
    const float angle = 2 * kPi * f.turns * t + f.start;
    const float down = glm::mix(s * s * 3.0f, s, glm::smoothstep(0.0f, 0.3f, s));         // it takes a moment until the air carries it
    // Lowest and fastest in the middle of a swing, where it glides.
    const float dips = 0.35f * wide * (std::cos(2 * angle) - 1) * (1 - s);
    return glm::mix(f.from, f.to, vec3(s, down, s)) + vec3(std::sin(f.about) * wide * std::sin(angle), dips, std::cos(f.about) * wide * std::sin(angle));
}
glm::quat turned(const Fall& f, float t)
{
    const float s = std::clamp(t / f.lasts, 0.0f, 1.0f), lies = glm::smoothstep(0.93f, 1.0f, s), hangs = 1 - glm::smoothstep(0.0f, 0.12f, s);
    // At the ends of a swing it stands steep, with its edge towards the way back.
    const float tilt = glm::mix(glm::mix(1.0f * std::sin(2 * kPi * f.turns * t + f.start), 1.35f, hangs), 0.06f, lies);
    const vec3 axis(std::cos(f.about), 0, -std::sin(f.about));
    return glm::angleAxis(-tilt, axis) * glm::angleAxis(f.start * 3 + 0.9f * std::min(t, f.lasts), vec3(0, 1, 0));
}
// book-end: falling-leaf

void falling_leaves()
{
    g_file.next_file("_leaves");
    g_file.material({.name = "leaf yellow", .color = {0.62f, 0.37f, 0.045f}, .roughness = 0.55f, .both_sides = true});
    g_file.material({.name = "leaf half yellow", .color = {0.42f, 0.40f, 0.050f}, .roughness = 0.50f, .both_sides = true});
    // The petals on the pool drift in small loops, and turn there and back. That they go up and down is the business
    // of the waves (afloat in src/base/water.cpp).
    {
        constexpr float kAround = 48;
        constexpr int kKeys = 12;
        Rng drift(502);
        std::vector<float> times;
        for (int k = 0; k <= kKeys; ++k) times.push_back(kAround * static_cast<float>(k) / kKeys);
        std::vector<Turning> turnings;
        std::vector<Shifting> shiftings;
        for (const Petal& p : g_petals) {
            const float wide = drift.in(0.012f, 0.040f), start = drift.in(0, 2 * kPi), slim = drift.in(0.4f, 1.0f), turns = glm::radians(drift.in(12, 45)), other = drift.in(0, 2 * kPi);
            Turning turning{p.node, {}, {}};
            Shifting shifting{p.node, {}, {}};
            for (const float t : times) {
                const float a = 2 * kPi * t / kAround, speed = 2 * kPi / kAround;
                const auto turned_by = [&](float b) { return glm::angleAxis(glm::radians(p.angle) + turns * (std::sin(b + other) - std::sin(other)), vec3(0, 1, 0)); };
                shifting.values.push_back(p.at + wide * vec3(std::cos(a + start) - std::cos(start), 0, slim * (std::sin(a + start) - std::sin(start))));
                shifting.slopes.push_back(wide * speed * vec3(-std::sin(a + start), 0, slim * std::cos(a + start)));
                turning.values.push_back(turned_by(a));
                turning.slopes.push_back((turned_by(a + 0.01f) - turned_by(a - 0.01f)) * (speed / 0.02f));
            }
            turnings.push_back(std::move(turning));
            shiftings.push_back(std::move(shifting));
        }
        g_file.animation("petals", times, turnings, shiftings);
    }
    Rng dice(501);
    constexpr float kLoop = 48, kLies = 26, kEvery = 1.0f / 8;
    constexpr int kLeaves = 15;
    // From the edges of the opening, where the vine hangs, to free places on the floor and on the water.
    const std::pair<vec3, vec3> ways[kLeaves] = {
        {{1.75f, 4.35f, -0.60f}, {1.35f, 0.012f, -0.35f}}, {{3.80f, 4.20f, 0.70f}, {3.05f, 0.012f, 1.25f}}, {{-1.20f, 4.40f, -0.60f}, {-0.75f, 0.012f, -0.45f}},
        {{2.60f, 4.10f, -0.58f}, {1.50f, kWater + 0.012f, 1.20f}}, {{3.80f, 4.35f, 0.10f}, {3.35f, 0.012f, -0.25f}}, {{3.10f, 4.30f, -0.60f}, {2.75f, 0.012f, 0.55f}},
        {{-1.80f, 4.25f, -0.60f}, {-1.10f, 0.012f, -0.45f}}, {{3.78f, 4.30f, 1.40f}, {2.70f, 0.012f, 1.70f}}, {{2.20f, 4.35f, -0.60f}, {0.55f, 0.012f, 0.05f}},
        {{3.78f, 4.15f, 1.55f}, {3.45f, 0.012f, 2.35f}}, {{1.50f, 4.20f, -0.60f}, {0.35f, kWater + 0.012f, 1.55f}}, {{3.40f, 4.25f, 3.40f}, {2.90f, 0.012f, 3.35f}},
        {{-1.05f, 4.35f, -0.60f}, {-0.25f, 0.012f, -0.05f}}, {{3.80f, 4.40f, -0.30f}, {3.10f, 0.012f, 0.20f}}, {{1.40f, 4.20f, -0.60f}, {0.80f, 0.012f, -0.50f}},
    };
    for (int i = 0; i < kLeaves; ++i) {
        const float size = dice.in(0.085f, 0.115f);
        const float curled = dice.in(0.5f, 1.4f);
        const MeshData yellowed = finish(sheet(6, 8, [&](float u, float v) {
            const float x = (u - 0.5f) * 2, wide = 0.29f * std::sin(kPi * std::pow(0.02f + 0.96f * v, 0.72f));
            return size * vec3(-x * wide, 0.09f * std::abs(x) - curled * 0.30f * (v - 0.4f) * (v - 0.4f), v - 0.5f);
        }, [](float u, float v) { return vec2(u, v); }), 80);
        const int mesh = g_file.mesh("fallen leaf", {{i % 4 == 1 ? "leaf half yellow" : "leaf yellow", yellowed}});
        const Fall f = {ways[i].first, ways[i].second, dice.in(0.16f, 0.30f), dice.in(0.42f, 0.62f), dice.in(0, 2 * kPi), dice.in(0, 2 * kPi), dice.in(4.6f, 6.2f)};
        const float loose = kLoop * (static_cast<float>(i) + dice.in(0, 0.7f)) / kLeaves;      // on the film's clock
        const float phase0 = std::fmod(kLoop - loose, kLoop);                                   // how long that was ago when the film starts
        // Seconds since it came loose, from phase0 on, once around. A jump back into the vine is two keys right after each other.
        std::vector<std::pair<float, float>> keys;                                              // time in the film, and that
        const auto key = [&](float phase, bool after_jump = false) {
            const float time = std::fmod(phase - phase0 + kLoop, kLoop);
            keys.push_back({time + (after_jump ? 0.0002f : 0.0f), after_jump ? -1.0f : phase});
        };
        for (int k = 0; static_cast<float>(k) * kEvery <= f.lasts + kEvery; ++k) key(static_cast<float>(k) * kEvery);
        key(f.lasts + kLies);
        key(f.lasts + kLies, true);
        const float first = phase0 >= f.lasts + kLies ? -1.0f : phase0;
        keys.push_back({0.0f, first});
        keys.push_back({kLoop, first});
        std::sort(keys.begin(), keys.end());
        keys.erase(std::unique(keys.begin(), keys.end(), [](auto a, auto b) { return b.first - a.first < 0.0001f; }), keys.end());
        if (keys.back().first < kLoop) keys.back().first = kLoop;

        const auto place = [&](float phase) { return phase < 0 ? f.from : fallen(f, phase); };
        const auto rotation = [&](float phase) { return turned(f, std::max(phase, 0.0f)); };
        const int node = g_file.node_that_moves("falling leaf", mesh, at(f.from.x, f.from.y, f.from.z) * glm::mat4_cast(rotation(0)));
        std::vector<float> times;
        Turning turning{node, {}, {}};
        Shifting shifting{node, {}, {}};
        for (const auto& [time, phase] : keys) {
            constexpr float step = 0.01f;
            const bool flies = phase > 0 && phase < f.lasts;
            times.push_back(time);
            turning.values.push_back(rotation(phase));
            turning.slopes.push_back(flies ? (rotation(phase + step) - rotation(phase - step)) / (2 * step) : glm::quat(0, 0, 0, 0));
            shifting.values.push_back(place(phase));
            shifting.slopes.push_back(flies ? (place(phase + step) - place(phase - step)) / (2 * step) : vec3(0));
        }
        g_file.animation(std::format("leaf {}", i + 1), times, {turning}, {shifting});
    }
}

void all_materials()
{
    const auto add = [](const Material& m) { g_file.material(m); };
    const auto photo = [&](const char* name, vec3 color, const char* base, const char* normal, const char* orm, float roughness = 1, float scale = 1) {
        add({.name = name, .color = color, .roughness = roughness, .base = base, .normal = normal, .orm = orm, .normal_scale = scale});
    };
    photo("limewash", vec3(1), "limewash_base.jpg", "limewash_normal.jpg", "limewash_orm.jpg");
    photo("limewash blue", {0.26f, 0.50f, 0.56f}, "limewash_base.jpg", "limewash_normal.jpg", "limewash_orm.jpg", 0.8f);
    photo("mortar", {0.50f, 0.47f, 0.44f}, "limewash_base.jpg", "limewash_normal.jpg", "limewash_orm.jpg");
    photo("red plaster", {0.96f, 0.92f, 0.86f}, "clay_base.jpg", "clay_normal.jpg", "clay_orm.jpg");
    photo("stone", {0.86f, 0.84f, 0.82f}, "stone_base.jpg", "stone_normal.jpg", "stone_orm.jpg", 0.9f);
    photo("stone pale", vec3(1), "stone_base.jpg", "stone_normal.jpg", "stone_orm.jpg", 0.95f);
    photo("stone warm", {0.95f, 0.80f, 0.66f}, "stone_base.jpg", "stone_normal.jpg", "stone_orm.jpg", 0.92f);
    photo("stone dark", {0.55f, 0.55f, 0.57f}, "stone_base.jpg", "stone_normal.jpg", "stone_orm.jpg", 0.75f);
    photo("brick", {0.60f, 0.34f, 0.24f}, "clay_base.jpg", "clay_normal.jpg", "clay_orm.jpg");
    photo("brick pale", {0.70f, 0.47f, 0.34f}, "clay_base.jpg", "clay_normal.jpg", "clay_orm.jpg");
    photo("clay tile", {0.70f, 0.42f, 0.28f}, "clay_base.jpg", "clay_normal.jpg", "clay_orm.jpg", 0.75f);
    photo("clay tile dark", {0.50f, 0.30f, 0.21f}, "clay_base.jpg", "clay_normal.jpg", "clay_orm.jpg", 0.7f);
    photo("clay pot", {0.70f, 0.38f, 0.23f}, "clay_base.jpg", "clay_normal.jpg", "clay_orm.jpg", 0.9f);
    photo("beam", vec3(1), "beam_base.jpg", "beam_normal.jpg", "beam_orm.jpg");
    photo("boards", {0.95f, 0.86f, 0.76f}, "beam_base.jpg", "beam_normal.jpg", "beam_orm.jpg");
    photo("door", {0.55f, 0.78f, 0.74f}, "beam_base.jpg", "beam_normal.jpg", "beam_orm.jpg", 0.85f);
    photo("bark", {0.8f, 0.7f, 0.6f}, "beam_base.jpg", "beam_normal.jpg", "beam_orm.jpg");
    photo("charred", {0.22f, 0.20f, 0.20f}, "beam_base.jpg", "beam_normal.jpg", "beam_orm.jpg");
    photo("oak", vec3(1), "oak_base.jpg", "oak_normal.jpg", "oak_orm.jpg");
    photo("sign board", {0.20f, 0.19f, 0.22f}, "oak_base.jpg", "oak_normal.jpg", "oak_orm.jpg", 0.8f);
    photo("soot", {0.14f, 0.12f, 0.11f}, "limewash_base.jpg", "limewash_normal.jpg", "limewash_orm.jpg");
    const auto glazed_tile = [&](const char* name, vec3 color) { photo(name, color, "glaze_base.jpg", "glaze_normal.jpg", "glaze_orm.jpg"); };
    glazed_tile("tile teal", {0.030f, 0.215f, 0.235f});
    glazed_tile("tile green", {0.060f, 0.260f, 0.170f});
    glazed_tile("tile blue", {0.030f, 0.075f, 0.260f});
    glazed_tile("tile cream", {0.72f, 0.64f, 0.48f});
    const auto cloth = [&](const char* name, vec3 color) {
        add({.name = name, .color = color, .base = "weave_base.jpg", .normal = "weave_normal.jpg", .orm = "weave_orm.jpg", .both_sides = true});
    };
    cloth("cloth saffron", {0.90f, 0.46f, 0.055f});
    cloth("cloth ochre", {0.72f, 0.34f, 0.08f});
    cloth("cloth red", {0.68f, 0.070f, 0.055f});
    cloth("cloth plum", {0.32f, 0.055f, 0.17f});
    cloth("cloth blue", {0.055f, 0.13f, 0.42f});
    cloth("cloth green", {0.22f, 0.38f, 0.12f});
    cloth("cloth plain", {0.86f, 0.80f, 0.68f});
    cloth("rope", {0.62f, 0.48f, 0.30f});
    // What hangs to dry is one thin layer, not wool or a folded pile: light comes through.
    const auto hung = [&](const char* name, vec3 color) {
        add(thin({.name = name, .color = color, .base = "weave_base.jpg", .normal = "weave_normal.jpg", .orm = "weave_orm.jpg", .both_sides = true}, 0.35f));
    };
    hung("hung saffron", {0.90f, 0.46f, 0.055f});
    hung("hung red", {0.68f, 0.070f, 0.055f});
    add(thin({.name = "cloth tied", .roughness = 0.92f, .base = "tied_cloth_base.jpg", .both_sides = true}, 0.35f));
    add({.name = "copper", .metallic = 1, .base = "copper_base.jpg", .normal = "copper_normal.jpg", .orm = "copper_orm.jpg", .normal_scale = 0.8f});
    add({.name = "brass", .color = {0.887f, 0.690f, 0.320f}, .roughness = 0.16f, .metallic = 1});
    add({.name = "iron", .color = {0.40f, 0.38f, 0.37f}, .roughness = 0.52f, .metallic = 1});
    // What a centimetre leaves: after half a metre down and half a metre up 30 % of the red, 78 % of the green.
    add({.name = "water", .color = {0.988f, 0.9975f, 0.9978f}, .roughness = 0.045f, .clear = 1.333f});
    add({.name = "falling water", .color = {0.988f, 0.9975f, 0.9978f}, .roughness = 0.045f, .clear = 1.333f});        // of its own: the pool's pixels are known by theirs
    // Glass of bottles, by the centimetre; their walls are 4 mm thick.
    add({.name = "glass clear", .color = {0.945f, 0.975f, 0.960f}, .roughness = 0.03f, .clear = 1.52f});
    add({.name = "glass green", .color = {0.180f, 0.560f, 0.230f}, .roughness = 0.03f, .clear = 1.52f});
    add({.name = "glass amber", .color = {0.640f, 0.230f, 0.030f}, .roughness = 0.03f, .clear = 1.52f});
    add({.name = "glass blue", .color = {0.055f, 0.200f, 0.700f}, .roughness = 0.03f, .clear = 1.52f});
    add({.name = "dye", .color = {0.020f, 0.030f, 0.085f}, .roughness = 0.07f, .normal = "water_normal.jpg", .normal_scale = 0.5f / kWaterSteeper});
    add({.name = "dye red", .color = {0.20f, 0.022f, 0.020f}, .roughness = 0.07f});
    add({.name = "leaf", .roughness = 0.42f, .base = "leaves_base.png", .normal = "leaves_normal.jpg", .both_sides = true, .holes = true});
    add({.name = "stem", .color = {0.13f, 0.20f, 0.055f}, .roughness = 0.6f});
    add({.name = "petal", .color = {0.80f, 0.36f, 0.10f}, .roughness = 0.7f, .both_sides = true});
    add({.name = "soil", .color = {0.045f, 0.032f, 0.024f}, .roughness = 0.95f});
    const auto powder = [&](const char* name, vec3 color) { add({.name = name, .color = color, .roughness = 1}); };
    powder("powder saffron", {0.85f, 0.42f, 0.040f});
    powder("powder red", {0.58f, 0.055f, 0.040f});
    powder("powder blue", {0.040f, 0.10f, 0.50f});
    powder("powder green", {0.15f, 0.42f, 0.26f});
    powder("powder plum", {0.34f, 0.055f, 0.20f});
    // Emitted light in the unit the sun's strength of 3 is given in: a white
    // wall in the full sun shines with about 0.8.
    // The texture has the colours of real embers. Film shows them yellower the brighter they are, and our tone mapper paler:
    // salmon. So there is less red in ours and more green.
    add({.name = "embers", .base = "embers_base.jpg", .emissive = {1.3f, 2.25f, 0.6f}, .light = "embers_light.jpg"});
    add({.name = "paper", .color = {0.70f, 0.62f, 0.48f}, .roughness = 0.9f, .emissive = vec3(11.0f), .light = "paper_light.jpg"});
    add({.name = "glow rose", .color = {0.6f, 0.3f, 0.35f}, .roughness = 0.3f, .emissive = {9.0f, 0.80f, 1.9f}});
    add({.name = "glow teal", .color = {0.3f, 0.55f, 0.55f}, .roughness = 0.3f, .emissive = {0.35f, 5.2f, 4.6f}});
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 2 && argc != 3) {
        std::printf("usage: make_showcase <dir> [<sources>]\n");
        return 2;
    }
    const std::filesystem::path dir = argv[1];
    std::error_code ec;
    std::filesystem::create_directories(dir / "textures", ec);
    if (argc == 3 && !write_showcase_textures(argv[2], dir / "textures")) return 1;

    // Whoever walks there goes through these; the leaves of the vine have holes and are soft without a word.
    g_file.soft = {"stem", "petal", "leaf yellow", "leaf half yellow", "cloth saffron", "cloth ochre", "cloth red", "cloth plum", "cloth blue", "cloth green", "cloth plain", "cloth tied", "hung saffron", "hung red"};
    all_materials();
    const float half = 0.2f;
    outer_wall("left wall, court", -4.5f, 1.27f, at(kLeft - half, 0, 0) * turn_y(90), "limewash", "limewash blue", false);
    outer_wall("right wall, court", -1.27f, 4.5f, at(kRight + half, 0, 0) * turn_y(-90), "limewash", "limewash blue", true);
    outer_wall("left wall, gallery", 1.53f, 4.7f, at(kLeft - half, -0.002f, 0) * turn_y(90), "red plaster", "red plaster", false);
    outer_wall("right wall, gallery", -4.7f, -1.53f, at(kRight + half, -0.002f, 0) * turn_y(-90), "red plaster", "red plaster", false);
    outer_wall("front wall", -5.0f, 5.0f, at(0, -0.003f, kFront + half) * turn_y(180), "limewash", "limewash blue", false);
    outer_wall("back wall", -5.0f, 5.0f, at(0, -0.003f, kBack - half), "red plaster", "red plaster", false);
    arcade();
    tiles();
    floors();
    roofs();
    window();
    pool();
    {
        const Rng dice = g_rng;
        g_rng = Rng(86);
        spout();
        g_rng = dice;
    }
    door();
    cloths();
    vat();
    sign();
    lanterns();
    shelves();
    yarn();
    table();
    ewer();
    glasses();
    bucket_and_bench();
    plants();
    falling_leaves();
    std::printf("%zu triangles stored, %zu shown; %d materials, %d meshes, %d objects, %d pictures; %.2f MB of geometry\n", g_file.triangles_stored,
                g_file.triangles_shown, g_file.material_count, g_file.mesh_count, g_file.node_count, g_file.image_count, static_cast<double>(g_file.bins[0].size()) / 1e6);
    return g_file.write(dir, "showcase", "make_showcase") ? 0 : 1;
}
