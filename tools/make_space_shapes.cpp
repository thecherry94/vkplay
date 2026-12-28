// Writes assets/models/space/shapes.gltf: plain shapes for the fight in space, by which one judges how it flies. Real ships come later.
//   make_space_shapes <folder>
// One object for each, side by side; a game takes only their names (StageWish::only_patterns). Ships look along -Z, as the camera does. Rocks have a radius of about 1.
#include "model_file.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>

using glm::vec2;
using glm::vec3;

namespace {

constexpr float kPi = 3.14159265358979f;

// Between two outlines with the same number of corners, one behind the other along Z, and closed at both ends. Counter-clockwise, seen from the front (-Z).
struct Slice {
    float z;
    std::vector<vec2> outline;
};
MeshData loft(const std::vector<Slice>& slices)
{
    MeshData m;
    const auto corner = [&](const Slice& s, size_t i) { m.vertices.push_back({vec3(s.outline[i % s.outline.size()], s.z), vec3(0), vec2(0)}); return static_cast<uint32_t>(m.vertices.size() - 1); };
    const size_t n = slices[0].outline.size();
    for (size_t k = 0; k + 1 < slices.size(); ++k) {
        for (size_t i = 0; i < n; ++i) {
            const uint32_t a = corner(slices[k], i), b = corner(slices[k], i + 1), c = corner(slices[k + 1], i + 1), d = corner(slices[k + 1], i);
            m.indices.insert(m.indices.end(), {a, b, c, a, c, d});
        }
    }
    for (const bool front : {true, false}) {
        const Slice& s = front ? slices.front() : slices.back();
        for (size_t i = 1; i + 1 < n; ++i) {
            const uint32_t a = corner(s, 0), b = corner(s, i), c = corner(s, i + 1);
            if (front) m.indices.insert(m.indices.end(), {a, c, b});
            else m.indices.insert(m.indices.end(), {a, b, c});
        }
    }
    return m;
}
// An outline with cut corners.
std::vector<vec2> hull(float half_wide, float half_high, float up = 0, float cut = 0.35f)
{
    const float x = half_wide, y = half_high, cx = x * (1 - cut), cy = y * (1 - cut);
    std::vector<vec2> o = {{x, -cy}, {x, cy}, {cx, y}, {-cx, y}, {-x, cy}, {-x, -cy}, {-cx, -y}, {cx, -y}};
    for (vec2& p : o) p.y += up;
    std::reverse(o.begin(), o.end());
    return o;
}
// A flat wing: four corners seen from above (x, z), its root first, and how thick it is there and at its tip.
MeshData wing(vec2 root_front, vec2 root_back, vec2 tip_back, vec2 tip_front, float thick_root, float thick_tip, float up_root, float up_tip)
{
    MeshData m;
    const auto p = [&](vec2 at, float up) { m.vertices.push_back({{at.x, up, at.y}, vec3(0), vec2(0)}); };
    for (const float s : {1.0f, -1.0f}) {
        p(root_front, up_root + s * thick_root * 0.3f), p(root_back, up_root + s * thick_root * 0.5f), p(tip_back, up_tip + s * thick_tip * 0.5f), p(tip_front, up_tip + s * thick_tip * 0.3f);
    }
    for (const auto& f : {std::array<uint32_t, 4>{0, 1, 2, 3}, {7, 6, 5, 4}, {0, 4, 5, 1}, {1, 5, 6, 2}, {2, 6, 7, 3}, {3, 7, 4, 0}}) m.indices.insert(m.indices.end(), {f[0], f[1], f[2], f[0], f[2], f[3]});
    return m;
}
// On the other side as well.
MeshData both_sides(const MeshData& mesh)
{
    MeshData all = mesh, other = mesh;
    for (Vertex& v : other.vertices) v.position.x = -v.position.x;
    for (size_t i = 0; i < other.indices.size(); i += 3) std::swap(other.indices[i], other.indices[i + 1]);
    append(all, other);
    return all;
}
// Every triangle for itself: edges stay hard.
MeshData hard(const MeshData& mesh) { return finish(mesh, 20); }

// Its volume tells which way round the corners go: outwards it is positive.
MeshData outwards(MeshData mesh)
{
    double volume = 0;
    for (size_t i = 0; i < mesh.indices.size(); i += 3) {
        const vec3 a = mesh.vertices[mesh.indices[i]].position, b = mesh.vertices[mesh.indices[i + 1]].position, c = mesh.vertices[mesh.indices[i + 2]].position;
        volume += static_cast<double>(glm::dot(a, glm::cross(b, c)));
    }
    if (volume < 0) for (size_t i = 0; i < mesh.indices.size(); i += 3) std::swap(mesh.indices[i], mesh.indices[i + 1]);
    return mesh;
}
Part part(const char* material, const MeshData& mesh) { return {material, hard(outwards(mesh))}; }

MeshData pipe(float radius, float from, float to, vec2 at_xy, float narrower = 1)
{
    std::vector<Slice> s = {{from, {}}, {to, {}}};
    for (int k = 0; k < 2; ++k) {
        for (int i = 0; i < 16; ++i) {
            const float a = 2 * kPi * static_cast<float>(i) / 16, r = k ? radius * narrower : radius;
            s[static_cast<size_t>(k)].outline.push_back(at_xy + r * vec2(std::cos(a), std::sin(a)));
        }
    }
    return outwards(loft(s));
}
MeshData pipes(float radius, float from, float to, vec2 at_xy, float narrower = 1) { return both_sides(pipe(radius, from, to, at_xy, narrower)); }

// 18 m long, and those of the others a little more pointed.
std::vector<Part> fighter(const char* paint, const char* glow, bool pointed)
{
    const float w = pointed ? 0.8f : 1.0f;
    std::vector<Part> parts;
    parts.push_back(part(paint, loft({{-9.5f, hull(0.25f, 0.2f, -0.3f)}, {-5, hull(1.1f * w, 0.8f, -0.1f)}, {0, hull(1.7f * w, 1.25f)}, {5, hull(1.8f * w, 1.2f)}, {7.6f, hull(1.2f * w, 0.8f)}})));
    parts.push_back(part("canopy", loft({{-5.2f, hull(0.35f, 0.1f, 0.65f)}, {-3.4f, hull(0.62f, 0.45f, 0.95f)}, {-1.2f, hull(0.6f, 0.4f, 1.15f)}, {0.8f, hull(0.35f, 0.1f, 1.2f)}})));
    if (pointed) {
        parts.push_back(part("steel", both_sides(outwards(wing({1.2f, -1}, {1.2f, 6}, {6.8f, -3.5f}, {6.8f, -6}, 0.5f, 0.15f, 0, 1.4f)))));          // swept forward
        parts.push_back(part(paint, both_sides(outwards(wing({1.2f, 2}, {1.2f, 6.5f}, {4.6f, 8}, {4.6f, 6}, 0.4f, 0.12f, 0, -1.9f)))));
    } else {
        parts.push_back(part("steel", both_sides(outwards(wing({1.4f, -2}, {1.4f, 5.5f}, {7.2f, 6.5f}, {7.2f, 3.5f}, 0.55f, 0.15f, -0.2f, -0.6f)))));
        parts.push_back(part(paint, both_sides(outwards(wing({0.9f, 3}, {0.9f, 7}, {2.6f, 8.6f}, {2.6f, 6.8f}, 0.35f, 0.1f, 0.9f, 3.0f)))));
    }
    const vec2 engine = {2.3f, -0.1f};
    parts.push_back(part("steel", pipes(0.95f, 0.5f, 7.4f, engine)));
    parts.push_back(part("dark", pipes(0.8f, 7.4f, 8.5f, engine, 1.15f)));
    parts.push_back(part(glow, pipes(0.7f, 8.45f, 8.56f, engine, 0.9f)));
    parts.push_back(part("dark", pipes(0.16f, -6.6f, -1, {pointed ? 1.4f : 3.6f, -0.45f})));        // guns
    return parts;
}
// 35 m, broad and slow.
std::vector<Part> heavy()
{
    std::vector<Part> parts;
    parts.push_back(part("paint theirs", loft({{-17.5f, hull(1.6f, 0.9f, -0.8f)}, {-10, hull(4.0f, 2.2f, -0.3f)}, {2, hull(5.2f, 3.0f)}, {12, hull(5.0f, 3.1f)}, {15.5f, hull(3.6f, 2.2f)}})));
    parts.push_back(part("steel", loft({{-6, hull(1.4f, 0.8f, 3.0f)}, {-3, hull(2.0f, 1.3f, 3.6f)}, {5, hull(2.0f, 1.3f, 3.8f)}, {8, hull(1.5f, 0.8f, 3.3f)}})));
    parts.push_back(part("canopy", loft({{-6.4f, hull(0.9f, 0.3f, 3.4f)}, {-4.6f, hull(1.3f, 0.5f, 4.1f)}, {-2.8f, hull(1.2f, 0.4f, 4.6f)}})));
    parts.push_back(part("steel", both_sides(outwards(wing({4.6f, 0}, {4.6f, 11}, {11, 13}, {11, 6}, 1.4f, 0.6f, -0.4f, -1.8f)))));
    parts.push_back(part("steel", pipes(1.9f, 4, 14.5f, {7.4f, -1.1f})));
    parts.push_back(part("dark", pipes(1.6f, 14.5f, 16.4f, {7.4f, -1.1f}, 1.15f)));
    parts.push_back(part("glow theirs", pipes(1.45f, 16.35f, 16.5f, {7.4f, -1.1f}, 0.9f)));
    parts.push_back(part("dark", pipe(1.5f, 15.5f, 17.2f, {0, 0.2f}, 1.15f)));
    parts.push_back(part("glow theirs", pipe(1.35f, 17.15f, 17.3f, {0, 0.2f}, 0.9f)));
    parts.push_back(part("dark", pipes(0.35f, -15, -6, {3.2f, -1.6f})));
    return parts;
}

// An icosahedron whose triangles are cut in four five times: 20,480.
MeshData ball()
{
    const float g = (1 + std::sqrt(5.0f)) / 2;
    std::vector<vec3> p = {{-1, g, 0}, {1, g, 0}, {-1, -g, 0}, {1, -g, 0}, {0, -1, g}, {0, 1, g}, {0, -1, -g}, {0, 1, -g}, {g, 0, -1}, {g, 0, 1}, {-g, 0, -1}, {-g, 0, 1}};
    std::vector<uint32_t> t = {0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8, 3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1};
    for (vec3& v : p) v = glm::normalize(v);
    for (int cut = 0; cut < 5; ++cut) {
        std::map<std::pair<uint32_t, uint32_t>, uint32_t> middles;
        const auto middle = [&](uint32_t a, uint32_t b) {
            const auto [it, fresh] = middles.try_emplace({std::min(a, b), std::max(a, b)}, static_cast<uint32_t>(p.size()));
            if (fresh) p.push_back(glm::normalize(p[a] + p[b]));
            return it->second;
        };
        std::vector<uint32_t> finer;
        for (size_t i = 0; i < t.size(); i += 3) {
            const uint32_t a = t[i], b = t[i + 1], c = t[i + 2], ab = middle(a, b), bc = middle(b, c), ca = middle(c, a);
            finer.insert(finer.end(), {a, ab, ca, ab, b, bc, ca, bc, c, ab, bc, ca});
        }
        t = std::move(finer);
    }
    MeshData m;
    for (const vec3& v : p) m.vertices.push_back({v, v, vec2(0)});
    m.indices = std::move(t);
    return m;
}
// A body that was broken out of a larger one, and hit ever since: flat faces with worn edges, ledges, craters with rims, cracks. Nothing of it is farther out than 1: that is the ball by which the game knows it.
MeshData rock(uint32_t number)
{
    Rng chance(number + 1000);
    MeshData m = ball();
    const vec3 stretch = {1, chance.in(0.60f, 0.92f), chance.in(0.60f, 0.92f)}, shift = vec3(chance.in(-50, 50), chance.in(-50, 50), chance.in(-50, 50));
    const auto any = [&] {
        const float y = chance.in(-1, 1), a = chance.in(0, 2 * kPi), r = std::sqrt(1 - y * y);
        return vec3(r * std::cos(a), y, r * std::sin(a));
    };
    std::vector<glm::vec4> faces, craters;
    for (int i = 0; i < 17; ++i) faces.push_back({any(), chance.in(0.72f, 1.05f)});
    const int hits = 16 + static_cast<int>(chance.in(0, 14));
    for (int i = 0; i < hits; ++i) craters.push_back({any(), 0.05f + 0.42f * std::pow(chance.unit(), 2.6f)});
    const auto ridges = [&](vec3 p, uint32_t seed) { return 1 - std::abs(noise3(p, seed)); };
    float most = 0;
    for (Vertex& v : m.vertices) {
        const vec3 d = v.position, bent = d + 0.13f * vec3(noise3(d * 2.3f + shift, number + 50), noise3(d * 2.3f + shift, number + 51), noise3(d * 2.3f + shift, number + 52));
        // The closest of all faces, and edges that are worn round.
        float sum = 0;
        for (const glm::vec4& f : faces) {
            const float along = glm::dot(glm::normalize(bent), vec3(f));
            if (along > 0.05f) sum += std::pow(along / f.w, 22.0f);
        }
        float high = std::pow(std::max(sum, 1e-6f), -1.0f / 22);
        high = std::min(high, 1.5f);
        // Ledges and lumps, coarse to fine; ridges are what is left standing between pieces that broke off.
        const vec3 p = d * 1.0f + shift;
        high += 0.17f * noise3(p * 1.7f, number) + 0.085f * (ridges(p * 3.4f, number + 7) - 0.7f) + 0.045f * noise3(p * 7.1f, number + 13) + 0.026f * (ridges(p * 13.0f, number + 17) - 0.7f) + 0.011f * noise3(p * 27.0f, number + 19);
        const float crack = ridges(bent * 2.1f + shift + 9.0f, number + 23);
        if (crack > 0.93f) high -= 0.75f * (crack - 0.93f);
        for (const glm::vec4& c : craters) {
            const float away = glm::length(d - vec3(c)) / c.w * (1 + 0.16f * noise3(d * 6.0f + shift, number + 29));
            if (away < 1.6f) high += c.w * (away < 1 ? -0.26f * (1 - away * away) + 0.055f : 0.055f * std::pow((1.6f - away) / 0.6f, 2.0f));
        }
        v.position = d * stretch * std::max(high, 0.25f);
        v.uv = {6 * std::atan2(d.x, d.z) / kPi, 6 * d.y};           // only what a mirror shows of it asks for these
        most = std::max(most, glm::length(v.position));
    }
    for (Vertex& v : m.vertices) v.position /= most;
    return finish(m, 75);
}

// A ring of 1.2 km with six spokes and a hub, whose axis is Z; one flies through it.
std::vector<Part> station()
{
    MeshData ring, trim, windows, hub, spokes, lights;
    constexpr int kSides = 48;
    const auto bent = [](float from, float to, float inner, float outer, float half) {       // a piece of the ring between two angles
        std::vector<Slice> s;
        MeshData m;
        for (const float a : {from, to}) for (const vec2 c : {vec2(inner, -half), vec2(outer, -half * 0.7f), vec2(outer, half * 0.7f), vec2(inner, half)}) m.vertices.push_back({{c.x * std::cos(a), c.x * std::sin(a), c.y}, vec3(0), vec2(0)});
        for (const auto& f : {std::array<uint32_t, 4>{0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}, {3, 2, 1, 0}, {4, 5, 6, 7}}) m.indices.insert(m.indices.end(), {f[0], f[1], f[2], f[0], f[2], f[3]});
        return outwards(m);
    };
    for (int i = 0; i < kSides; ++i) {
        const float step = 2 * kPi / kSides, a = step * static_cast<float>(i);
        append(ring, bent(a, a + step, 530, 600, 45));
        if (i % 4 == 0) append(trim, bent(a, a + step * 0.5f, 515, 612, 55));
        for (int k = 0; k < 6; ++k) {
            if ((i * 7 + k * 5) % 9 < 3) continue;                       // not all are at home
            const float b = a + step * (0.12f + 0.14f * static_cast<float>(k));
            for (const float z : {-22.0f, 0.0f, 22.0f}) append(windows, moved(bent(b, b + step * 0.07f, 528, 531, 3.5f), at(0, 0, z)));
        }
    }
    for (int i = 0; i < 6; ++i) append(spokes, moved(rounded_box({470, 26, 30}, 2, {}), turn(60.0f * static_cast<float>(i), {0, 0, 1}) * at(300, 0, 0)));
    append(hub, pipe(95, -190, 190, {0, 0}));
    append(hub, pipe(130, -60, 60, {0, 0}));
    append(hub, pipe(60, 190, 330, {0, 0}, 0.6f));
    for (int i = 0; i < 12; ++i) append(lights, moved(rounded_box({3, 14, 120}, 0.5f, {}), turn(30.0f * static_cast<float>(i) + 15, {0, 0, 1}) * at(94.6f, 0, 100)));
    return {{"hull", hard(ring)}, {"steel", hard(trim)}, {"window", hard(windows)}, {"hull", hard(spokes)}, {"steel", hard(hub)}, {"window", hard(lights)}};
}

// What is left of a ship: torn plates.
MeshData piece(uint32_t number)
{
    Rng chance(number + 77);
    const float half = chance.in(0.5f, 1.4f), thick = chance.in(0.12f, 0.5f);
    std::vector<Slice> s;
    const int corners = 6;
    for (const float z : {-thick, thick}) {
        Rng same(number + 500);
        std::vector<vec2> o;
        for (int i = 0; i < corners; ++i) {
            const float a = -2 * kPi * (static_cast<float>(i) + same.in(-0.3f, 0.3f)) / corners, r = half * same.in(0.5f, 1.3f);
            o.push_back({r * std::cos(a) * 1.5f, r * std::sin(a)});
        }
        s.push_back({z, o});
    }
    MeshData m = outwards(loft(s));
    displace(m, [&](vec3 p) { return vec3(0, 0, 0.25f * noise3(p * 0.9f, number)); });
    return m;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 2) return std::printf("make_space_shapes <folder>\n"), 2;
    g_round_within = 0;
    ModelFile file;
    file.material({.name = "paint ours", .color = {0.10f, 0.24f, 0.52f}, .roughness = 0.45f});
    file.material({.name = "paint theirs", .color = {0.62f, 0.20f, 0.05f}, .roughness = 0.5f});
    file.material({.name = "steel", .color = {0.42f, 0.43f, 0.45f}, .roughness = 0.42f, .metallic = 0.85f});
    file.material({.name = "hull", .color = {0.50f, 0.50f, 0.48f}, .roughness = 0.7f});
    file.material({.name = "dark", .color = {0.05f, 0.05f, 0.055f}, .roughness = 0.6f});
    file.material({.name = "canopy", .color = {0.015f, 0.018f, 0.022f}, .roughness = 0.08f});
    // One photograph for all (Poly Haven, "Rock Face 03", CC0), three kinds of stone.
    for (const char* name : {"rock grey", "rock dark", "rock red"}) file.stone.insert(name), file.tangents[name] = [](const Vertex&) { return glm::vec4(1, 0, 0, 1); };
    const Material stone = {.name = "rock grey", .color = {0.185f, 0.170f, 0.155f}, .roughness = 1, .base = "rock_diff.jpg", .normal = "rock_nor_gl.jpg", .orm = "rock_arm.jpg"};
    file.material(stone);
    Material other = stone;
    other.name = "rock dark", other.color = {0.075f, 0.072f, 0.072f};
    file.material(other);
    other.name = "rock red", other.color = {0.205f, 0.125f, 0.080f};
    file.material(other);
    file.material({.name = "glow ours", .color = glm::vec3(0.02f), .emissive = {3, 9, 24}});
    file.material({.name = "glow theirs", .color = glm::vec3(0.02f), .emissive = {26, 8, 2}});
    file.material({.name = "window", .color = glm::vec3(0.1f), .emissive = {5, 3.8f, 2.4f}});
    float x = 0;
    const auto shape = [&](const std::string& name, const std::vector<Part>& parts, float room) {
        file.object(name, parts, at(x + room / 2, 0, 0));
        x += room;
    };
    shape("fighter", fighter("paint ours", "glow ours", false), 20);
    shape("fighter_enemy", fighter("paint theirs", "glow theirs", true), 20);
    shape("heavy_enemy", heavy(), 30);
    for (uint32_t i = 0; i < 20; ++i) shape("rock_" + std::to_string(i), {{i % 5 == 1 || i % 5 == 3 ? "rock dark" : i % 5 == 4 ? "rock red" : "rock grey", rock(i)}}, 3);
    for (uint32_t i = 0; i < 8; ++i) shape("piece_" + std::to_string(i), {part(i % 2 ? "dark" : "steel", piece(i))}, 5);
    shape("missile", {part("steel", pipe(0.18f, -1.4f, 1.2f, {0, 0})), part("paint theirs", pipe(0.18f, -1.9f, -1.4f, {0, 0}, 1)), part("glow theirs", pipe(0.15f, 1.2f, 1.25f, {0, 0}))}, 3);
    shape("station", station(), 1300);
    if (!file.write(argv[1], "shapes", "make_space_shapes")) return 1;
    std::printf("%zu triangles\n", file.triangles_stored);
    return 0;
}
