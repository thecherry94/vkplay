// Where everything stands. How finely a thing is made depends on how close to the track it is, not to the camera: whoever walks there sees each thing from about
// the same distance. (Something that changes with the camera would have to do so without being noticed.)
#include "land.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <format>
#include <fstream>

namespace land {

namespace {

// Lays a flat square on sloping ground: plants stay upright, only their feet go up and down.
mat4 on_slope(vec2 at, float size, float turned, vec3 scale)
{
    const float h = ground_height(at), e = size / 2;
    const float sx = (ground_height(at + vec2(e, 0)) - ground_height(at - vec2(e, 0))) / size, sz = (ground_height(at + vec2(0, e)) - ground_height(at - vec2(0, e))) / size;
    mat4 slope(1);
    slope[0][1] = sx, slope[2][1] = sz;
    return glm::translate(mat4(1), {at.x, h, at.y}) * slope * turn_y(turned) * glm::scale(mat4(1), scale);
}

// How high the grass is here, and whether flowers stand in it: both in patches.
float tallness(vec2 at) { return 0.92f + 0.30f * noise2(at / 13.0f, 0, 0, 61) + 0.16f * noise2(at / 4.0f, 0, 0, 62); }
bool flowery(vec2 at) { return noise2(at / 17.0f, 0, 0, 63) + 0.6f * noise2(at / 5.0f, 0, 0, 64) > 0.05f; }

float quarter(Rng& rng) { return 90.0f * static_cast<float>(rng.next() % 4); }

}   // namespace

void meadow()
{
    ModelFile& f = file();
    Rng rng(21);
    const auto kinds = [&](const char* name, Sward kind, int count, float size, float density, int pieces) {
        std::vector<int> made;
        for (int i = 0; i < count; ++i) {
            std::vector<Part> parts;
            sward(parts, kind, size, 100 * static_cast<uint64_t>(size) + static_cast<uint64_t>(i) + 31 * static_cast<uint64_t>(kind), density, pieces);
            made.push_back(f.mesh(name, parts));
        }
        return made;
    };
    const auto one_of = [&](const std::vector<int>& of) { return of[rng.next() % of.size()]; };

    // Beside the track and between its ruts grass is trodden and short.
    const std::vector<int> low = kinds("short grass", Sward::Short, 8, 1, 1, 3);
    for (float along = 30; along < 318; along += 0.92f) {
        vec2 way;
        const vec2 on = on_track(along, way), right(way.y, -way.x);
        for (const float side : {-2.35f, -1.5f, 0.0f, 1.5f, 2.35f}) {
            const float wavy = 0.18f * noise2({along / 2.3f, side < 0 ? 1.5f : side > 0 ? 7.5f : 4.5f}, 0, 0, 65);
            const vec2 at = on + right * (side + wavy + rng.in(-0.05f, 0.05f)) + way * rng.in(-0.1f, 0.1f);
            const float grows = side == 0 ? 0.62f + 0.5f * noise2({along / 3.1f, 0.5f}, 0, 0, 66) : 0.9f + 0.9f * (std::abs(side) - 1.5f);
            f.node("short grass", one_of(low), on_slope(at, 1, glm::degrees(std::atan2(-way.y, way.x)) + 180.0f * static_cast<float>(rng.next() % 2), {1, grows, side == 0 ? 0.62f : 1.0f}));
        }
    }

    // Three rings. Where a square touches the one before, the finer one stays.
    struct Ring { float size, from, to, density; int pieces; };
    for (const Ring ring : {Ring{2, 0, 26, 1, 4}, {4, 26, 62, 0.30f, 2}, {8, 62, 230, 0.075f, 1}}) {
        const std::vector<int> tall = kinds("tall grass", Sward::Tall, 5, ring.size, ring.density, ring.pieces), with_flowers = kinds("flowers", Sward::Flowers, 5, ring.size, ring.density, ring.pieces);
        const std::vector<int> small = ring.from == 0 ? kinds("tall grass by the track", Sward::Tall, 6, 1, 1, 4) : std::vector<int>();
        const float reach = 420;
        for (float z = -reach + ring.size / 2; z < reach; z += ring.size) {
            for (float x = -reach + ring.size / 2; x < reach; x += ring.size) {
                const vec2 at(x, z);
                const float far = std::abs(beside_track(at).across);
                if (far < ring.from - 0.5f * ring.size || far > ring.to || wooded(at) > 0.5f) continue;
                if (ring.from == 0 && far < 4.2f) {         // near the track in smaller squares, so that its edge is not made of steps
                    for (const vec2 off : {vec2(-0.5f), {0.5f, -0.5f}, {-0.5f, 0.5f}, vec2(0.5f)}) {
                        const float away = std::abs(beside_track(at + off).across);
                        if (away > 2.15f + 0.45f * noise2((at + off) / 1.7f, 0, 0, 67)) f.node("tall grass", one_of(small), on_slope(at + off, 1, quarter(rng), {1, tallness(at + off) * ramp(1.2f, 4.5f, away), 1}));
                    }
                    continue;
                }
                f.node("meadow", one_of(flowery(at) ? with_flowers : tall), on_slope(at, ring.size, quarter(rng), {1, tallness(at), 1}));
            }
        }
    }
}

void trees()
{
    ModelFile& f = file();
    Rng rng(22);
    constexpr int kSame = 3;                // different limes
    std::vector<Tree> limes;
    for (int i = 0; i < kSame; ++i) limes.push_back(grow(kLime, 1 + static_cast<uint64_t>(i)));
    // From the track, from the next field, from the other side of the valley.
    static constexpr Detail details[] = {{}, {2, 0.5f, 0.008f, 8}, {2, 0.06f, 0.03f, 5}, {2, 0.010f, 0.10f, 3}};
    std::vector<int> meshes[4];
    for (int d = 0; d < 4; ++d) {
        for (int i = 0; i < (d == 0 ? 2 : d == 1 ? kSame : 8); ++i) {
            const Tree& t = limes[static_cast<size_t>(i % kSame)];
            Detail detail = details[d];
            if (d > 1) detail.picture = 4 + i % 4;          // from afar no two crowns have the same green
            meshes[d].push_back(f.mesh("lime", {{"bark", wood(t, detail)}, {d > 1 ? "far leaves" : "lime leaves", foliage(t, detail)}}));
        }
    }
    const auto plant = [&](vec2 at, float size, float turned) {
        const float far = std::abs(beside_track(at).across) + std::max(std::abs(at.y) - 170, 0.0f);
        const std::vector<int>& of = meshes[far < 32 ? 0 : far < 140 ? 1 : far < 520 ? 2 : 3];
        f.node("lime", of[rng.next() % of.size()], glm::translate(mat4(1), {at.x, ground_height(at) - 0.05f, at.y}) * turn_y(turned) * glm::scale(mat4(1), vec3(size, size * rng.in(0.92f, 1.2f), size)));
    };
    plant({13.5f, -22}, 1.0f, 40);          // the one that stands by itself
    for (const vec2 at : {vec2(-46, -70), {-55, -78}, {-49, -88}, {58, -120}, {66, -112}, {74, -124}, {-38, 74}, {44, 60}, {52, 52}}) plant(at, rng.in(0.7f, 1.05f), rng.in(0, 360));
    // Along the edges of fields, and scattered as cattle has left them.
    for (int i = 0; i < 900; ++i) {
        const float a = rng.in(0, 2 * kPi), far = 170 + 1500 * rng.unit() * rng.unit();
        const vec2 at = far * vec2(std::cos(a), std::sin(a));
        const bool edge = std::abs(noise2(at / 210.0f, 0, 0, 68)) < 0.045f;
        if ((edge || rng.unit() < 0.05f) && wooded(at) < 0.5f && std::abs(beside_track(at).across) > 60) plant(at, rng.in(0.45f, 1.0f), rng.in(0, 360));
    }

    // Woods: on this side of the valley tree by tree, further away in pieces of 48 metres, each some forty trees that are one mesh.
    constexpr float kPiece = 48, kApart = 8;
    constexpr int kPieces = 8, kSide = 6;
    std::vector<int> woods[2];
    for (int d = 0; d < 2; ++d) {
        for (int i = 0; i < kPieces; ++i) {
            MeshData leaves;
            Rng here(300 + static_cast<uint64_t>(i));
            for (int j = 0; j < kSide * kSide; ++j) {
                const vec2 cell(static_cast<float>(j % kSide) + here.in(0.1f, 0.9f), static_cast<float>(j / kSide) + here.in(0.1f, 0.9f));
                const int picture = 4 + static_cast<int>(here.next() % 4);
                const mat4 place = at(cell.x * kApart - kPiece / 2, -0.3f, cell.y * kApart - kPiece / 2) * turn_y(here.in(0, 360)) * glm::scale(mat4(1), vec3(0.8f, here.in(0.95f, 1.5f), 0.8f) * here.in(0.7f, 1.15f));
                append(leaves, moved(foliage(limes[here.next() % kSame], {2, d == 0 ? 0.012f : 0.0035f, 9, 3, picture}), place));
            }
            woods[d].push_back(f.mesh("wood", {{"far leaves", leaves}}));
        }
    }
    int pieces = 0;
    for (float z = -6600; z < 3000; z += kPiece) {
        for (float x = -5600; x < 5600; x += kPiece) {
            const vec2 at(x, z);
            const float far = glm::length(at);
            if (far > 700) {
                if (wooded(at) < 0.5f) continue;
                f.node("wood", woods[far > 1500][rng.next() % kPieces], on_slope(at, kPiece, quarter(rng), vec3(1)));
                ++pieces;
                continue;
            }
            for (int j = 0; j < kSide * kSide; ++j) {
                const vec2 one = at - kPiece / 2 + kApart * vec2(static_cast<float>(j % kSide) + rng.in(0.1f, 0.9f), static_cast<float>(j / kSide) + rng.in(0.1f, 0.9f));
                if (wooded(one) > rng.unit()) plant(one, rng.in(0.6f, 1.05f), rng.in(0, 360));
            }
        }
    }
    std::printf("%d pieces of wood\n", pieces);
}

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
        p *= 1 + 0.07f * noise3(p * 2.1f, number) + 0.030f * noise3(p * 5.5f, number + 1) + 0.014f * noise3(p * 14.0f, number + 2);
        v.position = p * wide;
    }
    return m;
}

void rocks()
{
    ModelFile& f = file();
    std::vector<int> kinds;
    for (uint64_t i = 0; i < 5; ++i) {
        MeshData m = boulder(40 + i, 44);
        for (Vertex& v : m.vertices) v.uv = vec2(v.position.x + 0.3f * v.position.z, v.position.y + 0.5f * v.position.z) / 1.6f;
        set_normals(m, 75);
        kinds.push_back(f.mesh("rock", {{"rock", m}}));
    }
    Rng rng(23);
    struct Stone { vec2 at; float size, sunk; };
    for (const Stone s : {Stone{{-7.2f, 9.5f}, 1.05f, 0.30f}, {{-9.1f, 7.6f}, 0.62f, 0.25f}, {{-5.9f, 7.4f}, 0.34f, 0.12f}, {{-7.0f, 12.0f}, 0.42f, 0.16f}, {{9.4f, -44}, 0.8f, 0.3f}, {{10.9f, -45.3f}, 0.45f, 0.2f}, {{0.2f, 47}, 0.38f, 0.12f},
                          {{-17, -30}, 0.9f, 0.4f}, {{23, 22}, 1.2f, 0.5f}, {{-26, 38}, 0.7f, 0.3f}, {{21, -72}, 1.3f, 0.5f}, {{23, -70}, 0.7f, 0.3f}}) {
        f.node("rock", kinds[rng.next() % kinds.size()], glm::translate(mat4(1), {s.at.x, ground_height(s.at) + 0.45f * s.size - s.sunk, s.at.y}) * turn_y(rng.in(0, 360)) * turn(rng.in(-14, 14), {1, 0, 0}) * glm::scale(mat4(1), vec3(s.size)));
    }
}

bool write_poses(const std::filesystem::path& dir)
{
    // yaw: 0 looks north, 90 west.
    struct Pose { const char *name, *what; vec2 at; float eye, yaw, pitch; };
    static constexpr Pose poses[] = {
        {"track", "from the south, towards the lime tree", {-1.6f, 40}, 1.65f, -9, 1},
        {"crown", "up into the lime tree", {9.6f, -17.5f}, 1.6f, -35, 50},
        {"flowers", "among them, against the light", {-12, 14}, 0.75f, 52, 1},
        {"valley", "where the land falls away", {8, -112}, 1.65f, 12, -4},
        {"rocks", "beside the track", {-3.2f, 13.5f}, 1.35f, 44, -10},
    };
    std::string text = "# name | camera, for vkplay --model land.gltf --camera ...\n";
    for (const Pose& p : poses) text += std::format("{} | {:.2f},{:.2f},{:.2f},{:g},{:g} | {}\n", p.name, p.at.x, ground_height(p.at) + p.eye, p.at.y, p.yaw, p.pitch, p.what);
    // Somebody walks 1.35 m a second, in one of the ruts, and looks where the way goes, now and then to the side.
    std::string walk = "# Along the track. seconds x y z yaw pitch\n";
    for (int i = 0; i <= 40; ++i) {
        const float seconds = 3.0f * static_cast<float>(i), along = 118 + 1.35f * seconds;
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
