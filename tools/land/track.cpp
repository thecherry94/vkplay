// The field track. Wheels have pressed two ruts into it, flat below and with soft shoulders; what they throw out lies beside them, and where they do not go things grow. The picture of its ground is painted
// (floors.cpp); every stone above two centimetres is one that lies there, as deep as it does in nature: a wheel has pressed it in, or rain has washed it half free.
#include "land.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace land {

namespace {

// ---- Stones ---------------------------------------------------------------------------------------

// A ball of triangles about as large as each other, one across. `fine` 0: 20 of them, then four times as many each time.
MeshData ball_of_triangles(int fine)
{
    const float g = 1.6180340f;
    std::vector<vec3> points = {{-1, g, 0}, {1, g, 0}, {-1, -g, 0}, {1, -g, 0}, {0, -1, g}, {0, 1, g}, {0, -1, -g}, {0, 1, -g}, {g, 0, -1}, {g, 0, 1}, {-g, 0, -1}, {-g, 0, 1}};
    std::vector<uint32_t> of = {0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8, 3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1};
    for (vec3& p : points) p = glm::normalize(p);
    for (int round = 0; round < fine; ++round) {
        std::vector<uint32_t> next;
        const auto middle = [&](uint32_t a, uint32_t b) {
            const vec3 p = glm::normalize(points[a] + points[b]);
            for (size_t i = points.size(); i-- > 0;) if (glm::distance(points[i], p) < 1e-4f) return static_cast<uint32_t>(i);
            points.push_back(p);
            return static_cast<uint32_t>(points.size()) - 1;
        };
        for (size_t i = 0; i < of.size(); i += 3) {
            const uint32_t a = of[i], b = of[i + 1], c = of[i + 2], ab = middle(a, b), bc = middle(b, c), ca = middle(c, a);
            next.insert(next.end(), {a, ab, ca, b, bc, ab, c, ca, bc, ab, bc, ca});
        }
        of = next;
    }
    MeshData m;
    for (const vec3 p : points) m.vertices.push_back({0.5f * p, p, {}});
    m.indices = of;
    return m;
}

enum class Stone { Round, Broken, Flat };

// Half a stone: what lies deeper than `keeps` below its middle is left out, since nobody will ever see it. Its longest side is 1.
MeshData stone(Stone kind, uint64_t seed, int fine, float keeps = -0.30f)
{
    Rng rng(seed * 61 + 3);
    MeshData m = ball_of_triangles(fine);
    std::vector<glm::vec4> cuts;            // planes: a stone that broke has faces, one that was rolled only a few worn ones
    const int faces = kind == Stone::Round ? 3 : 11;
    for (int i = 0; i < faces; ++i) cuts.push_back(glm::vec4(anywhere_on_ball(rng), kind == Stone::Round ? rng.in(0.38f, 0.48f) : rng.in(0.22f, 0.43f)));
    if (kind == Stone::Flat) cuts.push_back({glm::normalize(vec3(rng.in(-0.15f, 0.15f), 1, rng.in(-0.15f, 0.15f))), 0.16f});
    const vec3 wide(1, kind == Stone::Flat ? 0.75f : rng.in(0.60f, 0.85f), rng.in(0.62f, 0.92f));
    const auto number = static_cast<uint32_t>(seed);
    const float rough = kind == Stone::Round ? 0.10f : 0.05f;
    for (Vertex& v : m.vertices) {
        vec3 p = v.position;
        for (const glm::vec4& c : cuts) if (const float out = glm::dot(p, vec3(c)) - c.w; out > 0) p -= vec3(c) * out;
        p *= 1 + rough * noise3(p * 4.0f, number) + 0.5f * rough * noise3(p * 9.0f, number + 9);
        v.position = p * wide;
    }
    MeshData half;
    const vec2 tile(static_cast<float>(seed % 4), static_cast<float>(seed / 4 % 4));
    for (size_t i = 0; i < m.indices.size(); i += 3) {
        const vec3 a = m.vertices[m.indices[i]].position, b = m.vertices[m.indices[i + 1]].position, c = m.vertices[m.indices[i + 2]].position;
        if (std::max({a.y, b.y, c.y}) < keeps) continue;
        const auto uv = [&](vec3 p) { return (tile + 0.5f + 0.80f * vec2(p.x + 0.25f * p.y, p.z + 0.35f * p.y)) / 4.0f; };
        triangle(half, a, b, c, uv(a), uv(b), uv(c));
    }
    // Corners in the same place become one, so that normals know which faces are beside each other.
    MeshData welded;
    for (const uint32_t i : half.indices) {
        const Vertex& v = half.vertices[i];
        const auto same = std::ranges::find_if(welded.vertices, [&](const Vertex& o) { return o.position == v.position; });
        welded.indices.push_back(static_cast<uint32_t>(same - welded.vertices.begin()));
        if (same == welded.vertices.end()) welded.vertices.push_back(v);
    }
    set_normals(welded, kind == Stone::Round ? 80.0f : 38.0f);
    return welded;
}

// A handful of grit that lies together, 8 to 20 millimetres each: as one thing, or there would be a hundred thousand.
MeshData handful(uint64_t seed)
{
    Rng rng(seed + 900);
    MeshData m;
    std::vector<glm::vec3> lie;             // x, z and radius of those that are there
    for (int tries = 0; tries < 160 && lie.size() < 24; ++tries) {
        const float a = rng.in(0, 2 * kPi), r = 0.17f * std::sqrt(rng.unit()) * rng.in(0.5f, 1), size = 0.008f + 0.013f * rng.unit() * rng.unit();
        const vec3 at(r * std::cos(a), r * std::sin(a), size / 2);
        if (std::ranges::any_of(lie, [&](vec3 o) { return glm::distance(vec2(o), vec2(at)) < o.z + at.z; })) continue;
        lie.push_back(at);
        const Stone kind = rng.unit() < 0.35f ? Stone::Round : rng.unit() < 0.7f ? Stone::Broken : Stone::Flat;
        append(m, moved(stone(kind, rng.next() % 4096, 1, -0.02f), land::frame({at.x, rng.in(0.05f, 0.22f) * size, at.y}, {std::cos(3 * a), rng.in(-0.2f, 0.2f), std::sin(3 * a)}, {rng.in(-0.2f, 0.2f), 1, 0}, size)));
    }
    return m;
}

MeshData clod(uint64_t seed)
{
    const auto number = static_cast<uint32_t>(seed);
    MeshData m = ball_of_triangles(2);
    for (Vertex& v : m.vertices) {
        const vec3 p = v.position;
        v.position = p * vec3(1, 0.7f, 0.85f) * (1 + 0.55f * noise3(p * 3.1f, number) + 0.35f * noise3(p * 7.5f, number + 1) + 0.20f * noise3(p * 15.0f, number + 2));
        v.uv = vec2(p.x + 0.4f * p.y, p.z + 0.3f * p.y) * 0.02f + 0.13f * static_cast<float>(seed);       // three metres of soil are one picture, and this is five centimetres
    }
    set_normals(m, 50);
    return m;
}

// ---- Where they lie ------------------------------------------------------------------------------------

constexpr float kBegins = 130, kFineTo = 520;       // metres along it: where the wood ends, and where the meadow does

// What lies there already, so that no stone sits in another.
struct Taken {
    std::vector<vec3> all;                  // how far along, how far across, radius
    bool free(float along, float across, float radius)
    {
        for (size_t i = all.size(); i-- > 0 && all.size() - i < 160;) if (glm::distance(vec2(all[i]), vec2(along, across)) < all[i].z + radius) return false;
        all.push_back({along, across, radius});
        return true;
    }
};

struct Spot { vec2 at; float high; vec2 slope; float yaw; };        // yaw: of the way, in degrees
Spot spot(float along, float across)
{
    vec2 way;
    const vec2 on = on_track(along, way), right(-way.y, way.x);
    const auto height = [&](float a, float s) { return on_track_mesh({s, a}); };
    const float e = 0.05f, up_right = (height(along, across + e) - height(along, across - e)) / (2 * e), up_way = (height(along + e, across) - height(along - e, across)) / (2 * e);
    return {on + right * across, height(along, across), right * up_right + way * up_way, glm::degrees(std::atan2(-way.y, way.x))};
}

float some_side(Rng& rng) { return rng.unit() < 0.5f ? -1.0f : 1.0f; }

}   // namespace

void track()
{
    ModelFile& f = file();
    f.object("track", {{"track", track_mesh()}});

    struct Kept { int mesh; float low, high; };
    std::vector<Kept> stones[3];
    for (uint64_t i = 0; i < 27; ++i) {     // the last nine are for the large ones
        const MeshData m = stone(static_cast<Stone>(i % 3), 100 + 5 * i, i < 18 ? 2 : 3);
        const auto [low, high] = std::ranges::minmax_element(m.vertices, {}, [](const Vertex& v) { return v.position.y; });
        stones[i % 3].push_back({f.mesh("stone", {{"pebbles", m}}), low->position.y, high->position.y});
    }
    std::vector<int> handfuls, clods, straws;
    for (uint64_t i = 0; i < 7; ++i) handfuls.push_back(f.mesh("gravel", {{"pebbles", handful(i)}}));
    for (uint64_t i = 0; i < 6; ++i) clods.push_back(f.mesh("clod", {{"clods", clod(i)}}));
    for (uint64_t i = 0; i < 6; ++i) straws.push_back(f.mesh("straw", {{"meadow", strewn(i, 9, i < 3 ? 1 : 4, 0.22f)}}));
    std::vector<int> grows[static_cast<int>(Clump::Count)];
    for (int k = 0; k < static_cast<int>(Clump::Count); ++k) {
        for (uint64_t i = 0; i < (k == static_cast<int>(Clump::Beside) ? 5u : 3u); ++i) grows[k].push_back(f.mesh("clump", {{"meadow", clump(static_cast<Clump>(k), i)}}));     // they lean in the wind and do not tremble: too low
    }

    Rng rng(25);
    Taken taken;
    const float end = track_length();
    // book-begin: stones
    size_t lie = 0;
    for (float along = kBegins; along < end; along += (along < kFineTo ? 0.021f : 0.11f)) {
        const float u = rng.unit(), sideways = some_side(rng), heaps = 0.65f + 0.9f * noise2({along / 2.9f, sideways * 3}, 0, 0, 201);
        if (rng.unit() > heaps) continue;
        // Where: beside the ruts most of all, then in the middle and at the edges, and the fewest in the ruts themselves.
        const bool in_rut = u < 0.16f;
        const float across = in_rut ? sideways * (kRut + rng.in(-0.17f, 0.17f)) : u < 0.58f ? sideways * (kRut + some_side(rng) * rng.in(0.20f, 0.38f)) : u < 0.76f ? rng.in(-0.40f, 0.40f) : sideways * rng.in(1.05f, 1.42f);
        const float usual = 0.031f * std::exp(0.62f * (rng.unit() + rng.unit() + rng.unit() - 1.5f) * 2), size = rng.unit() < 0.016f && !in_rut ? rng.in(0.09f, 0.16f) : std::clamp(usual, 0.018f, 0.090f);
        const float place = along + rng.in(-0.05f, 0.05f);
        if (!taken.free(place, across, 0.45f * size)) continue;
        // How deep: a wheel presses it in with a flat side up; elsewhere a third to two thirds of it look out.
        const Spot on = spot(place, across);
        const auto kind = static_cast<size_t>(in_rut ? 1 + rng.next() % 2 : rng.next() % 3);
        const Kept& one = stones[kind][size > 0.055f ? 6 + rng.next() % 3 : rng.next() % 6];
        const float tilts = in_rut ? 0.08f : 0.30f, looks_out = std::min((in_rut ? rng.in(0.04f, 0.12f) : rng.in(0.14f, 0.42f)) * size, (one.high - one.low) * size - 0.006f);
        stand("stone", one.mesh, {.at = {on.at.x, on.high + looks_out - one.high * size, on.at.y},
                                  .turn = turned(rng.in(0, 360)) * glm::angleAxis(rng.in(-tilts, tilts), vec3(1, 0, 0)) * glm::angleAxis(rng.in(-tilts, tilts), vec3(0, 0, 1)), .scale = vec3(size), .slope = on.slope});
        ++lie;
    }
    // book-end: stones
    for (float along = kBegins; along < end; along += (along < kFineTo ? 0.09f : 0.45f)) {
        const float sideways = some_side(rng), across = sideways * (kRut + some_side(rng) * rng.in(0.20f, 0.36f));
        if (noise2({along / 1.9f, sideways * 5}, 0, 0, 202) + rng.in(-0.3f, 0.3f) < -0.05f) continue;
        const Spot on = spot(along, across);
        stand("gravel", handfuls[rng.next() % handfuls.size()], {.at = {on.at.x, on.high, on.at.y}, .turn = turned(rng.in(0, 360)), .scale = vec3(rng.in(0.8f, 1.15f)), .slope = on.slope});
    }
    for (float along = kBegins; along < end; along += (along < kFineTo ? 0.22f : 0.7f)) {
        const float across = some_side(rng) * (rng.unit() < 0.3f ? rng.in(0.0f, 0.45f) : rng.in(1.02f, 1.50f)), size = 0.022f + 0.050f * rng.unit() * rng.unit();
        if (!taken.free(along, across, 0.45f * size)) continue;
        const Spot on = spot(along, across);
        stand("clod", clods[rng.next() % clods.size()], {.at = {on.at.x, on.high + 0.10f * size, on.at.y}, .turn = turned(rng.in(0, 360)) * glm::angleAxis(rng.in(-0.5f, 0.5f), vec3(1, 0, 0)), .scale = vec3(size), .slope = on.slope});
    }
    for (float along = kBegins; along < end; along += (along < kFineTo ? 0.40f : 1.2f)) {
        const float across = some_side(rng) * rng.in(0.0f, 1.45f);
        const Spot on = spot(along, across);
        const bool under_the_lime = glm::distance(on.at, vec2(13.5f, -22)) < 16;
        stand("straw", straws[under_the_lime ? 3 + rng.next() % 3 : rng.next() % 3], {.at = {on.at.x, on.high, on.at.y}, .turn = turned(rng.in(0, 360)), .slope = on.slope});
    }

    // What grows: in the middle in patches, and from both sides over the edge, the further in the smaller.
    const auto plant = [&](Clump kind, float along, float across, float size, float yaw) {
        const Spot on = spot(along, across);
        const std::vector<int>& of = grows[static_cast<int>(kind)];
        stand("clump", of[rng.next() % of.size()], {.at = {on.at.x, on.high - 0.004f, on.at.y}, .turn = turned(kind == Clump::Beside ? on.yaw + yaw : rng.in(0, 360)), .scale = vec3(size, size * rng.in(0.85f, 1.2f), size), .slope = on.slope}, 0.35f);
    };
    for (float along = kBegins; along < end; along += (along < kFineTo ? 0.044f : 0.10f)) {
        const float across = 0.22f * (rng.unit() + rng.unit() + rng.unit() - 1.5f) * 1.6f + 0.08f * noise2({along / 2.2f, 0.5f}, 0, 0, 203), thick = noise2({along / 3.4f, 0.5f}, 0, 0, 66) + 0.5f * noise2({along / 0.9f, 0.5f}, 0, 0, 204);
        if (thick + rng.in(-0.25f, 0.25f) < -0.42f + 1.1f * std::max(std::abs(across) - 0.24f, 0.0f)) continue;
        const float u = rng.unit();
        plant(u < 0.26f ? Clump::Rye : u < 0.64f ? Clump::Turf : u < 0.80f ? Clump::Plantain : u < 0.95f ? Clump::Clover : Clump::Dandelion, along, across, rng.in(0.65f, 1.15f) * (1 - 0.8f * std::max(std::abs(across) - 0.2f, 0.0f)), 0);
    }
    for (const float side : {-1.0f, 1.0f}) {
        for (float along = kBegins; along < end; along += (along < kFineTo ? 0.13f : 0.30f)) {
            const float comes = 1.20f + 0.24f * noise2({along / 1.7f, side * 6}, 0, 0, 205) + 0.10f * noise2({along / 0.45f, side * 6}, 0, 0, 206);       // so far in the meadow comes
            const float across = comes + 0.30f * rng.unit() * rng.unit(), u = rng.unit();
            if (u < 0.55f) plant(Clump::Beside, along, side * across, rng.in(0.6f, 1.1f) * (0.75f + 0.6f * (across - comes) / 0.3f), side > 0 ? 90.0f + rng.in(-25, 25) : -90.0f + rng.in(-25, 25));
            else plant(u < 0.70f ? Clump::Rye : u < 0.80f ? Clump::Turf : u < 0.89f ? Clump::Plantain : u < 0.97f ? Clump::Clover : Clump::Dandelion, along, side * (across - 0.10f * rng.unit()), rng.in(0.7f, 1.2f), 0);
        }
    }
    std::printf("%zu stones on the track\n", lie);
}

}   // namespace land
