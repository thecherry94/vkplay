// Where everything stands. How finely a thing is made depends on how close to the track it is, not to the camera: whoever walks there sees each thing from about
// the same distance. (Something that changes with the camera would have to do so without being noticed.)
#include "outskirts.h"

#include "../paint.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <fstream>
#include <initializer_list>
#include <map>
#include <string>
#include <tuple>

namespace land {

namespace {

std::map<std::tuple<int, float, std::string>, std::vector<Place>> g_standing;       // by mesh, how far it sways, and name

}   // namespace

glm::quat turned(float degrees) { return glm::angleAxis(glm::radians(degrees), vec3(0, 1, 0)); }

void stand(const std::string& name, int mesh, const Place& place, float sways)
{
    g_standing[{mesh, sways, name}].push_back(place);
}

void each_standing(const std::function<void(const std::string&, int, const Place&, float)>& each)
{
    for (const auto& [of, places] : g_standing) for (const Place& p : places) each(std::get<2>(of), std::get<0>(of), p, std::get<1>(of));
}

bool grows() { static const bool is = std::getenv("VKPLAY_GROWS") != nullptr; return is; }
void forget_standing(const std::function<bool(const std::string&)>& which)
{
    std::erase_if(g_standing, [&](const auto& standing) { return which(std::get<2>(standing.first)); });
}

void all_stand()
{
    for (const auto& [of, places] : g_standing) file().many(std::get<2>(of), std::get<0>(of), places, std::get<1>(of));
    g_standing.clear();
}

Place on_slope(vec2 at, float size, float turn, float tall, vec2 lean)
{
    const bool ours = glm::length(at) < 400;
    const auto h = [&](vec2 p) { return ours ? ground_height(p) : mesh_height(p); };
    const float e = size / 2;
    return {.at = {at.x, h(at), at.y}, .turn = turned(turn), .scale = {1, tall, 1},
            .slope = {(h(at + vec2(e, 0)) - h(at - vec2(e, 0))) / size, (h(at + vec2(0, e)) - h(at - vec2(0, e))) / size}, .lean = lean};
}

namespace {

// What grows where: patches of 5 to 30 metres that run into each other. Two kinds side by side are not equally high, so towards their border
// each takes on the mean of both, by `rise`: else it looks as if somebody had laid turf.
std::array<float, 6> likes(vec2 at)
{
    return {0.13f, noise2(at / 17.0f, 0, 0, 63) * 1.15f - 0.07f, noise2(at / 27.0f, 0, 0, 64) * 1.25f - 0.08f, noise2(at / 21.0f, 0, 0, 71) * 1.25f - 0.10f, noise2(at / 19.0f, 0, 0, 72) * 1.2f - 0.12f,
            noise2(at / 13.0f, 0, 0, 73) * 1.2f - 0.12f};
}
// Metres, where `most` grows.
float height_of(const std::array<float, 6>& likes, size_t most)
{
    size_t beside = most == 0 ? 1 : 0;
    for (size_t k = 0; k < 6; ++k) if (k != most && likes[k] > likes[beside]) beside = k;
    return glm::mix(0.5f * (kMeadowHigh[most] + kMeadowHigh[beside]), kMeadowHigh[most], ramp(-0.05f, 0.30f, likes[most] - likes[beside]));
}
struct Growth { Sward kind; float rise; };
Growth growing(vec2 at, Rng& rng)
{
    const std::array<float, 6> grows = likes(at);
    size_t most = 0;
    float best = -1;
    for (size_t k = 0; k < 6; ++k) if (const float g = grows[k] + rng.in(-0.14f, 0.14f); g > best) best = g, most = k;
    return {static_cast<Sward>(most), height_of(grows, most) / kMeadowHigh[most]};
}
float tallness(vec2 at) { return 0.95f + 0.38f * noise2(at / 22.0f, 0, 0, 61) + 0.20f * noise2(at / 6.0f, 0, 0, 62); }

// Rain and wind have laid some of it down.
vec2 leaning(vec2 at, Sward kind)
{
    const float down = (kind == Sward::Dry ? 0.3f : 0.62f) * ramp(0.12f, 0.72f, noise2(at / 19.0f, 0, 0, 74)), a = 5 * noise2(at / 45.0f, 0, 0, 75);
    return down * vec2(std::cos(a), std::sin(a)) + vec2(0.05f, 0.02f);
}

}   // namespace

Sward growing_at(vec2 at)
{
    Rng dice(static_cast<uint64_t>((static_cast<int64_t>(std::floor(at.x)) + 65536) * 131072 + static_cast<int64_t>(std::floor(at.y)) + 65536));
    return growing(at, dice).kind;
}
float meadow_height(vec2 at)
{
    const std::array<float, 6> grows = likes(at);
    return tallness(at) * height_of(grows, static_cast<size_t>(std::ranges::max_element(grows) - grows.begin()));
}
vec2 laid_down(vec2 at) { return leaning(at, Sward::Tall); }

// Where cameras stand. yaw: 0 looks north, 90 west.
struct Pose { const char *name, *what; vec2 at; float eye, yaw, pitch; };
constexpr Pose kPoses[] = {
    {"track", "from the south, towards the lime tree", {-1.6f, 40}, 1.65f, -9, 1},
    {"crown", "up into the lime tree, against the sun", {17.5f, -27.0f}, 1.6f, 128, 46},
    {"flowers", "among them, against the light", {-12, 14}, 0.75f, 52, 1},
    {"valley", "where the land falls away", {8, -112}, 1.65f, 12, -4},
    {"rocks", "beside the track", {-3.2f, 13.5f}, 1.35f, 44, -10},
    {"hamlet", "from the other end of the track, back to the hill", kLookout, 1.65f, -160, 3},
};
// Metres to where an eye may come so close to the grass that it sees single grains.
static float from_eyes(vec2 at)
{
    float nearest = std::abs(beside_track(at).across);
    for (const Pose& p : kPoses) nearest = std::min(nearest, glm::distance(at, p.at));
    return nearest;
}

int short_grass(uint64_t any)
{
    static std::vector<int> made;
    for (uint64_t i = made.size(); i < 8; ++i) {
        std::vector<Part> parts;
        sward(parts, Sward::Short, 1, 9000 + i);
        made.push_back(file().mesh("short grass", parts));
        file().bends_in_wind(made.back(), 1);
    }
    return made[any % made.size()];
}

// book-begin: meadow
void meadow()
{
    ModelFile& f = file();
    Rng rng(21);
    // Each kind in a few squares: close up, near, from twelve metres on, further, far.
    struct Fine { float size, density; Look look; int different; };
    static constexpr Fine fines[] = {{1, 1, Look::Close, 3}, {1, 1, Look::Near, 3}, {1, 0.55f, Look::Near, 2}, {2, 0.36f, Look::Far, 2}, {4, 0.30f, Look::Far, 2}, {8, 0.075f, Look::Far, 1}};
    constexpr int kOneMetre = 2, kDetails = 6;      // the last of those that are one metre wide
    std::vector<int> made[kDetails][6];
    for (int d = 0; d < kDetails && !grows(); ++d) {
        for (int k = 0; k < 6; ++k) {
            for (int i = 0; i < fines[d].different; ++i) {
                std::vector<Part> parts;
                sward(parts, static_cast<Sward>(k), fines[d].size, static_cast<uint64_t>(1000 * d + 100 * k + i), fines[d].density, fines[d].look);
                made[d][k].push_back(f.mesh("meadow", parts));
                if (d <= kOneMetre) f.bends_in_wind(made[d][k].back(), 1);
            }
        }
    }
    const auto grow = [&](int d, vec2 at, float shorter = 1) {
        const auto [kind, rise] = growing(at, rng);
        const std::vector<int>& of = made[d][static_cast<int>(kind)];
        const float turn = 90.0f * static_cast<float>(rng.next() % 4);
        const vec2 lean = shorter < 1 ? vec2(0) : leaning(at, kind);
        stand("meadow", of[rng.next() % of.size()], on_slope(at, fines[d].size, turn, tallness(at) * rise * shorter, lean), kind == Sward::Dry ? 0.55f : 0.85f);
    };
    // From squares of 8 metres down to the size that the distance asks for: so none overlaps and none is missing.
    // A square that does not fit at the edge is divided as well.
    const auto fill = [&](const auto& again, int d, vec2 low, float side, const auto& grows) -> void {
        const float size = fines[d].size;
        for (float dz = size / 2; dz < side; dz += size) {
            for (float dx = size / 2; dx < side; dx += size) {
                const vec2 at = low + vec2(dx, dz);
                if (!grows(at, size)) {
                    if (d > kOneMetre) again(again, d - 1, at - size / 2, size, grows);
                } else if (d > kOneMetre) {
                    grow(d, at);
                } else if (const float beside = std::abs(beside_track(at).across); beside > 1.80f + 0.30f * noise2(at / 1.7f, 0, 0, 67)) {
                    const float eyes = std::min(from_eyes(at), from_ways(at));
                    grow(eyes < 5 ? 0 : eyes < 12 ? 1 : 2, at, ramp(1.0f, 4.5f, beside));
                }
            }
        }
    };
    const auto cover = [&](vec2 low, vec2 high, const auto& where) {
        if (grows()) return;
        for (float z = low.y; z < high.y; z += 8) {
            for (float x = low.x; x < high.x; x += 8) {
                const float away = from_ways({x + 4, z + 4});
                fill(fill, away > 66 ? 5 : away > 30 ? 4 : kOneMetre, {x, z}, 8, where);
            }
        }
    };
    // Our meadow, and those fields beside the ways that are meadows as well.
    const auto ours = [](vec2 at, float size) {
        const float inside = inside_meadow(at);
        if (inside > 0.4f * size) return true;
        if (const Ground of = ground_at(at); of != Ground::Wild) {
            if (of != Ground::Orchard || beside_roads(at, 9) < 0.5f * size - 0.05f) return false;
            if (size < 2) return true;
            // Larger squares may hang over a lawn a little, but not over gravel, walls and beds.
            const float h = 0.5f * size - 0.05f, g = 0.33f * size;
            const auto corners = [&](float reach, const auto& is) { return is(ground_at(at + vec2(reach, reach))) && is(ground_at(at + vec2(-reach, reach))) && is(ground_at(at + vec2(reach, -reach))) && is(ground_at(at - vec2(reach, reach))); };
            return corners(g, [](Ground of) { return of == Ground::Orchard; }) && corners(h, [](Ground of) { return of == Ground::Orchard || of == Ground::Lawn || of == Ground::Wild; });
        }
        if (from_ways(at) > kFieldsReach || wooded(at) > 0.05f || !(size < 2 ? beside_roads(at) > 0.2f && clear_of_sites(at, 0.7f) : clear_of_houses(at, 0.7f * size))) return false;      // a single metre may touch the grass of a farm
        if (from_sites(at) < 15) return size < 3;       // around a town nobody sows up to the houses
        const Acre acre = field_at(at);
        return acre.crop == Crop::Meadow ? acre.edge > 0.8f * size - 0.8f : size < 2 && (acre.edge < 1.2f || !clear_of_houses(at, 0.8f));        // between two fields grass grows, and where a field ends at a farm
    };
    cover({-312, -1040}, {272, 240}, ours);

    // Around the outskirts of the other two quarters grass grows as well; the one beside the hamlet lies in the piece above.
    for (size_t i = 1; i < sites().size(); ++i) {
        const vec2 corner = glm::floor(sites()[i].road.front() / 8.0f) * 8.0f;
        cover(corner + vec2(-56, 8), corner + vec2(56, 112), [&](vec2 at, float size) {
            const vec2 off = at - corner;           // an edge that wavers, for who looks down from the air
            const float wavers = 12 * noise2(at / 17.0f, 0, 0, 9405);
            return std::max(std::abs(off.x) - 42, off.y - 92) < wavers && ours(at, size);
        });
    }

    // Lawns. On the same grid as the meadow, so that nothing is left between the two; over the edge of gravel it hangs a little. Away from where people walk in larger pieces.
    Rng dice(27);                                   // of their own: what grows beside the track does not ask how large a lawn is
    std::vector<int> mown[2];                       // of 4 and of 2 metres
    for (uint64_t i = 0; i < 2 && !grows(); ++i) {
        for (int k = 0; k < 2; ++k) {
            std::vector<Part> parts;
            sward(parts, Sward::Short, k ? 2.0f : 4.0f, 9100 + i + 10 * static_cast<uint64_t>(k), k ? 0.36f : 0.20f, Look::Far);
            mown[k].push_back(f.mesh("mown grass", parts));
        }
    }
    const auto lawn_at = [](vec2 at, bool alone) {
        const Ground of = ground_at(at);
        if (of == Ground::Lawn) return true;
        return alone && of == Ground::Yard && std::ranges::any_of(std::initializer_list<vec2>{{0.4f, 0}, {-0.4f, 0}, {0, 0.4f}, {0, -0.4f}}, [&](vec2 off) { return ground_at(at + off) == Ground::Lawn; });
    };
    const auto mow = [&](const auto& again, vec2 low, float size) -> void {
        const vec2 at = low + 0.5f * size;
        const float half = 0.5f * size - 0.1f, tall = 0.70f + 0.24f * noise2(at / 3.1f, 0, 0, 852);
        const bool free = beside_roads(at, 9) > 0.5f * size - 0.05f && std::abs(beside_track(at).across) > 1.9f + 0.5f * size;
        if (size > 1) {
            bool whole = free && from_ways(at) > (size > 2 ? 36 : 21);
            for (const vec2 c : {vec2(half, half), {-half, half}, {half, -half}, {-half, -half}, {0, 0}}) whole = whole && lawn_at(at + c, false);
            if (!whole || grows()) {
                for (const vec2 c : {vec2(0, 0), {0.5f, 0}, {0, 0.5f}, {0.5f, 0.5f}}) again(again, low + size * c, size / 2);
                return;
            }
            const std::vector<int>& pieces = mown[size > 2 ? 0 : 1];
            stand("mown grass", pieces[dice.next() % pieces.size()], on_slope(at, size, 90.0f * static_cast<float>(dice.next() % 4), tall), 0.4f);
            return;
        }
        if (!lawn_at(at, true) || !free || (grows() && ground_at(at) == Ground::Lawn)) return;         // the map has all of it but its edges
        Place piece = on_slope(at, 1, 90.0f * static_cast<float>(dice.next() % 4), tall);
        if (ground_at(at) != Ground::Lawn) {                // over the edge of gravel: turned by any angle, or it is an edge of steps
            const float wide = dice.in(0.65f, 0.95f);
            piece.turn = piece.turn * turned(dice.in(0, 90)), piece.scale.x *= wide, piece.scale.z *= wide;
        }
        stand("short grass", short_grass(dice.next()), piece, 0.4f);
        if (dice.unit() < 0.10f && from_ways(at) < 30) {
            const vec2 beside = at + vec2(dice.in(-0.5f, 0.5f), dice.in(-0.5f, 0.5f));
            stand("clump", clump_mesh(dice.unit() < 0.5f ? Clump::Clover : Clump::Dandelion, dice.next()), {.at = {beside.x, mesh_height(beside), beside.y}, .turn = turned(dice.in(0, 360)), .scale = vec3(dice.in(0.7f, 1.1f))}, 0.55f);
        }
    };
    for (float z = -872; z < -632; z += 4) for (float x = -312; x < 144; x += 4) mow(mow, {x, z}, 4);
    for (const Site& s : sites()) {
        const vec2 corner = glm::floor(s.road.front() / 4.0f) * 4.0f;
        for (float z = 8; z < 84; z += 4) for (float x = -48; x < 52; x += 4) mow(mow, corner + vec2(x, z), 4);
    }

    // Beside the track grass is trodden and short. What grows in it: track.cpp.
    rng = Rng(28);                                  // so that a change to a field far away moves nothing here
    for (float along = 0; along < track_length(); along += 0.92f) {
        vec2 way;
        const vec2 on = on_track(along, way), right(way.y, -way.x);
        if (inside_meadow(on) < -6 && (wooded(on) > 0.05f || !clear_of_buildings(on, 1) || beside_roads(on) < 1)) continue;
        for (const float side : {-2.40f, -1.62f, 1.62f, 2.40f}) {
            const float wavy = 0.18f * noise2({along / 2.3f, side < 0 ? 1.5f : 7.5f}, 0, 0, 65);
            const vec2 at = on + right * (side + wavy + rng.in(-0.05f, 0.05f)) + way * rng.in(-0.1f, 0.1f);
            if (ground_at(at) == Ground::Yard) continue;
            const float grows = 0.9f + 0.9f * (std::abs(side) - 1.5f);
            stand("short grass", short_grass(rng.next()), on_slope(at, 1, glm::degrees(std::atan2(-way.y, way.x)) + 180.0f * static_cast<float>(rng.next() % 2), grows, {}), 0.4f);
        }
    }
}
// book-end: meadow

// A boulder: a ball from which planes have cut pieces, and frost the edges.
static MeshData boulder(uint64_t seed, int fine)
{
    Rng rng(seed);
    MeshData m = mesh_sphere(1, static_cast<uint32_t>(fine * 2), static_cast<uint32_t>(fine));
    std::vector<glm::vec4> cuts;
    for (int i = 0; i < 17; ++i) cuts.push_back(glm::vec4(anywhere_on_ball(rng), rng.in(0.52f, 0.86f)));
    const vec3 wide(rng.in(0.9f, 1.4f), rng.in(0.6f, 0.85f), rng.in(0.8f, 1.1f));
    const auto number = static_cast<uint32_t>(seed);
    for (Vertex& v : m.vertices) {
        vec3 p = v.position;
        for (const glm::vec4& c : cuts) if (const float out = glm::dot(p, vec3(c)) - c.w; out > 0) p -= vec3(c) * out * 0.93f;
        p *= 1 + 0.10f * noise3(p * 2.1f, number) + 0.050f * noise3(p * 5.5f, number + 1) + 0.020f * noise3(p * 14.0f, number + 2);
        v.position = p * wide;
    }
    return m;
}

// A picture `wide` metres wide laid onto each face from the side it looks to most: from one side alone it would be drawn out into streaks on all faces that look elsewhere.
static MeshData pictured(const MeshData& m, float wide)
{
    MeshData out;
    std::map<std::pair<uint32_t, int>, uint32_t> number;
    for (size_t i = 0; i < m.indices.size(); i += 3) {
        const vec3 a = m.vertices[m.indices[i]].position, n = glm::abs(glm::cross(m.vertices[m.indices[i + 1]].position - a, m.vertices[m.indices[i + 2]].position - a));
        const int side = n.x > n.y && n.x > n.z ? 0 : n.y > n.z ? 1 : 2;
        for (size_t k = 0; k < 3; ++k) {
            const uint32_t v = m.indices[i + k];
            const auto [found, isnew] = number.try_emplace({v, side}, static_cast<uint32_t>(out.vertices.size()));
            if (isnew) {
                Vertex copy = m.vertices[v];
                const vec3 p = copy.position;
                copy.uv = (side == 0 ? vec2(p.z, p.y) : side == 1 ? vec2(p.x, p.z) + 0.37f : vec2(p.x, p.y) + 0.71f) / wide;
                out.vertices.push_back(copy);
            }
            out.indices.push_back(found->second);
        }
    }
    return out;
}

// How far a mesh reaches at a height of its own, in each direction: the largest radius among the corners near by.
static std::function<float(float)> outline(const MeshData& m, float y, float size, float turned)
{
    constexpr int kBins = 24;
    std::vector<float> reach(kBins, 0.0f);
    for (const Vertex& v : m.vertices) {
        if (std::abs(v.position.y - y) > 0.12f) continue;
        const float a = std::atan2(v.position.z, v.position.x) / (2 * kPi) * kBins;
        float& r = reach[static_cast<size_t>((static_cast<int>(std::floor(a)) + kBins) % kBins)];
        r = std::max(r, glm::length(vec2(v.position.x, v.position.z)));
    }
    return [reach, size, turned](float a) {
        const float x = (a + turned) / (2 * kPi) * kBins - 0.5f, cell = std::floor(x);
        const auto at = [&](float i) { return reach[static_cast<size_t>(((static_cast<int>(i) % kBins) + kBins) % kBins)]; };
        return size * glm::mix(at(cell), at(cell + 1), x - cell);
    };
}

void settle(vec2 at, const std::function<float(float)>& reach, uint64_t seed)
{
    Rng rng(seed * 17 + 400);
    MeshData heap;
    constexpr int kAround = 30, kRings = 5;
    float mean = 0;
    for (int i = 0; i < kAround; ++i) mean += reach(2 * kPi * static_cast<float>(i) / kAround) / kAround;
    const float high = std::clamp(0.17f * mean, 0.05f, 0.13f), wide = std::clamp(0.45f * mean, 0.15f, 0.40f);
    for (int ring = 0; ring < kRings; ++ring) {
        const float t = static_cast<float>(ring) / (kRings - 1);
        for (int i = 0; i <= kAround; ++i) {
            const float a = 2 * kPi * static_cast<float>(i % kAround) / kAround, r = std::max(reach(a) - 0.10f, 0.02f) + (wide + 0.10f) * t;
            const vec2 p = at + r * vec2(std::cos(a), std::sin(a));
            const float lumps = 1 + 0.55f * noise2(p / 0.23f, 0, 0, 218) + 0.35f * noise2(p / 0.09f, 0, 0, 219);
            heap.vertices.push_back({{p.x, mesh_height(p) + high * lumps * (1 - t) * (1 - 0.35f * t) - 0.035f * t, p.y}, {}, p / 2.0f});
        }
    }
    constexpr uint32_t kRow = kAround + 1;
    for (uint32_t j = 0; j + 1 < kRings; ++j) for (uint32_t i = 0; i < kAround; ++i) heap.indices.insert(heap.indices.end(), {j * kRow + i, j * kRow + i + 1, (j + 1) * kRow + i + 1, j * kRow + i, (j + 1) * kRow + i + 1, (j + 1) * kRow + i});
    set_normals(heap, 80);
    if (heap.vertices[heap.indices[0]].normal.y < 0) {
        for (size_t i = 0; i < heap.indices.size(); i += 3) std::swap(heap.indices[i + 1], heap.indices[i + 2]);
        for (Vertex& v : heap.vertices) v.normal = -v.normal;
    }
    file().object("heap", {{"soil", heap}});
    for (float a = rng.in(0, 0.2f); a < 2 * kPi; a += 0.13f / std::max(mean, 0.12f) * rng.in(0.6f, 1.4f)) {
        const float r = reach(a) + 0.03f + 0.20f * rng.unit() * rng.unit();
        const vec2 p = at + r * vec2(std::cos(a), std::sin(a));
        const float u = rng.unit(), size = rng.in(0.55f, 1.05f);
        stand("clump", clump_mesh(u < 0.62f ? Clump::Tall : u < 0.85f ? Clump::Rye : Clump::Turf, rng.next()),
              {.at = {p.x, mesh_height(p) + 0.25f * high * (1 - (r - reach(a)) / wide), p.y}, .turn = turned(rng.in(0, 360)), .scale = vec3(size), .lean = 0.18f * vec2(std::cos(a), std::sin(a))}, 0.55f);
    }
}

void rocks()
{
    ModelFile& f = file();
    std::vector<int> kinds;
    std::vector<MeshData> shapes;
    for (uint64_t i = 0; i < 5; ++i) {
        MeshData m = boulder(40 + i, 44);
        set_normals(m, 75);
        m = pictured(m, 1.6f);
        kinds.push_back(f.mesh("rock", {{"rock", m}}));
        shapes.push_back(m);
    }
    Rng rng(27);
    struct Stone { vec2 at; float size, sunk; };
    for (const Stone s : {Stone{{-7.2f, 9.5f}, 1.05f, 0.30f}, {{-9.1f, 7.6f}, 0.62f, 0.25f}, {{-5.9f, 7.4f}, 0.34f, 0.12f}, {{-7.0f, 12.0f}, 0.42f, 0.16f}, {{9.4f, -44}, 0.8f, 0.3f}, {{10.9f, -45.3f}, 0.45f, 0.2f}, {{0.2f, 47}, 0.38f, 0.12f},
                          {{-17, -30}, 0.9f, 0.4f}, {{23, 22}, 1.2f, 0.5f}, {{-26, 38}, 0.7f, 0.3f}, {{21, -72}, 1.3f, 0.5f}, {{23, -70}, 0.7f, 0.3f}}) {
        const size_t which = rng.next() % kinds.size();
        const float degrees = rng.in(0, 360), tilts = rng.in(-0.25f, 0.25f);
        stand("rock", kinds[which], {.at = {s.at.x, ground_height(s.at) + 0.45f * s.size - s.sunk, s.at.y}, .turn = turned(degrees) * glm::angleAxis(tilts, vec3(1, 0, 0)), .scale = vec3(s.size)});
        settle(s.at, outline(shapes[which], (s.sunk - 0.45f * s.size) / s.size, s.size, glm::radians(degrees)), 30 + which + static_cast<uint64_t>(10 * s.size));
    }
}

bool write_poses(const std::filesystem::path& dir)
{
    std::string text = "# name | camera, for vkplay --model land.gltf --camera ...\n";
    for (const Pose& p : kPoses) {
        const float floor = glm::length(p.at) < 400 ? ground_height(p.at) : mesh_height(p.at);
        text += std::format("{} | {:.2f},{:.2f},{:.2f},{:g},{:g} | {}\n", p.name, p.at.x, floor + p.eye, p.at.y, p.yaw, p.pitch, p.what);
    }
    // Somebody walks 1.35 m a second, in one of the ruts, and looks where the way goes, now and then to the side.
    std::string walk = "# Along the track. seconds x y z yaw pitch\n";
    const float begins = beside_track({5, 84}).along;
    for (int i = 0; i <= 45; ++i) {
        const float seconds = 3.0f * static_cast<float>(i), along = begins + 1.35f * seconds;
        vec2 way, ahead;
        const vec2 on = on_track(along, way), next = on_track(along + 7, ahead), at = on - 0.72f * vec2(way.y, -way.x), to = glm::normalize(next - on);
        const float aside = 16 * std::sin(0.13f * seconds) + 6 * std::sin(0.31f * seconds + 1);
        walk += std::format("{:.1f} {:.2f} {:.2f} {:.2f} {:.1f} {:.1f}\n", seconds, at.x, track_height(at, beside_track(at)) + 1.65f, at.y, glm::degrees(std::atan2(-to.x, -to.y)) + aside, 1 + 3 * std::sin(0.21f * seconds));
    }
    std::ofstream(dir / "poses.txt", std::ios::binary) << text;
    std::ofstream(dir / "walk.txt", std::ios::binary) << walk;
    return std::filesystem::exists(dir / "walk.txt");
}

}   // namespace land
