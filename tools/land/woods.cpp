// Trees where people have planted or left them: one beside the track, a hedge around the meadow, hedges between fields, and the woods.
#include "land.h"

#include "../paint.h"
#include "base/share_work.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <map>
#include <tuple>

namespace land {

namespace {

// Each kind has grown a few times, all beside each other; whatever is seen from afar takes one of those.
constexpr int kDifferent = 3;
const Tree& grown(const TreeKind& kind, int which)
{
    static const TreeKind kinds[] = {kLime, kOak, kBirch, kSpruce, kBush, kApple};
    static const std::vector<Tree> all = [] {
        std::vector<Tree> trees(std::size(kinds) * kDifferent);
        share_work(static_cast<uint32_t>(trees.size()), work_threads(), [&](uint32_t i) { trees[i] = grow(kinds[i / kDifferent], 1 + i % kDifferent); });
        ++trees[1].kind.far_picture;            // limes have two greens
        return trees;
    }();
    size_t k = 0;
    while (std::string(kinds[k].name) != kind.name) ++k;
    return all[k * kDifferent + static_cast<size_t>(which)];
}

void plant(const TreeKind& kind, vec2 at, float size, Rng& rng)
{
        stand(kind.name, tree_for(kind, from_people(at), rng), {.at = {at.x, mesh_height(at) - 0.06f, at.y}, .turn = turned(rng.in(0, 360)), .scale = vec3(size, size * rng.in(0.90f, 1.14f), size)}, tree_sways(kind, from_people(at)));
}

const TreeKind& any_broad(Rng& rng)
{
    const float u = rng.unit();
    return u < 0.45f ? kLime : u < 0.80f ? kOak : kBirch;
}

}   // namespace

int tree_for(const TreeKind& kind, float away, Rng& rng)
{
    static std::map<std::tuple<std::string, int, int>, int> made;
    const int d = away < 18 ? 0 : away < 130 ? 1 : away < 480 ? 2 : 3, different = d < 2 ? 1 : d == 2 ? 2 : kDifferent, which = static_cast<int>(rng.next() % static_cast<uint32_t>(different));
    const auto [found, isnew] = made.try_emplace({kind.name, d, which});
    if (isnew) {
        found->second = file().mesh(kind.name, tree_parts(grown(kind, which), kDetails[d]));
        if (d < 2) file().bends_in_wind(found->second, kind.habit == Habit::Conifer ? 3 : 2);
    }
    return found->second;
}

// Beyond the hedges nobody sees a tree lean.
float tree_sways(const TreeKind& kind, float away)
{
    if (away > 330) return 0;
    return kind.habit == Habit::Bush ? 0.12f : kind.habit == Habit::Weeping ? 0.10f : kind.habit == Habit::Conifer ? 0.045f : 0.035f;
}

void woods()
{
    ModelFile& f = file();
    Rng rng(22);
    plant(kLime, {13.5f, -22}, 1.0f, rng);          // the one that stands by itself
    settle({13.5f, -22}, [](float) { return 0.62f; }, 77);
    for (const vec2 at : {vec2(-33, -66), {-36.5f, -61}}) plant(kBirch, at, rng.in(0.9f, 1.1f), rng), settle(at, [](float) { return 0.21f; }, 78);
    plant(kOak, {47, -92}, 1.05f, rng);
    settle({47, -92}, [](float) { return 0.68f; }, 79);
    for (const vec2 at : {vec2(-34, -71), {-31, -58}, {49, -84}, {12, 63}, {15, 66}}) plant(kBush, at, rng.in(0.6f, 1.0f), rng);
    for (const vec2 at : {vec2(-88, -40), {-97, -31}, {92, 10}}) plant(rng.unit() < 0.5f ? kLime : kOak, at, rng.in(0.7f, 0.95f), rng);

    // The hedge around the meadow, with gaps, and a tree in it now and then. To the south there is the wood.
    for (float a = 0; a < 2 * kPi; a += 0.0095f) {
        vec2 at(4, -30);
        const vec2 out(std::cos(a), std::sin(a));
        for (int i = 0; i < 12; ++i) at += out * inside_meadow(at);
        at += out * (2.0f + rng.in(-0.7f, 0.7f));
        if (wooded(at + 14.0f * out) > 0.5f || noise2(at / 24.0f, 0, 0, 76) > 0.30f || std::abs(beside_track(at).across) < 4) continue;
        plant(kBush, at, rng.in(0.65f, 1.25f), rng);
        if (rng.unit() < 0.075f) plant(any_broad(rng), at, rng.in(0.55f, 0.95f), rng);
    }

    // Hedges between fields, found by walking over all of them.
    int bushes = 0;
    for (float z = -1700; z < 700; z += 3.2f) {
        for (float x = -1500; x < 1500; x += 3.2f) {
            const vec2 at = vec2(x, z) + vec2(rng.in(-1, 1), rng.in(-1, 1));
            const Acre field = field_at(at);
            if (!field.hedge || field.edge > 1.5f || inside_meadow(at) > -22 || wooded(at) > 0.1f || glm::distance(at, kHamlet) < 170 || std::abs(beside_track(at).across) < 5 || !clear_of_houses(at, 6)) continue;
            if (noise2(at / 50.0f, 0, 0, 77) < 0.34f) plant(kBush, at, rng.in(0.6f, 1.35f), rng), ++bushes;
            if (rng.unit() < 0.055f) plant(any_broad(rng), at, rng.in(0.5f, 0.95f), rng);
        }
    }

    // Woods. Near by tree by tree on a loose grid, smaller ones and bushes at the edge.
    constexpr float kApart = 7.6f, kPiece = 6 * kApart, kNear = 950;
    int single = 0;
    for (float z = -kNear; z < kNear; z += kApart) {
        for (float x = -kNear; x < kNear; x += kApart) {
            const vec2 at = vec2(x, z) + kApart * vec2(rng.in(0.08f, 0.92f), rng.in(0.08f, 0.92f));
            const vec2 piece = glm::floor(at / kPiece) * kPiece + kPiece / 2;
            if (glm::length(piece) > kNear) continue;
            const float w = wooded(at);
            if (w <= 0 || (at.y > 100 && std::abs(beside_track(at).across) < 3.2f)) continue;       // the track comes out of it
            ++single;
            if (w < 0.95f) plant(rng.unit() < 0.6f ? kBush : kBirch, at, rng.in(0.6f, 1.2f), rng);
            else if (in_spruces(at)) plant(kSpruce, at, rng.in(0.75f, 1.15f), rng);
            else plant(rng.unit() < 0.06f ? kSpruce : any_broad(rng), at, rng.in(0.72f, 1.1f), rng);
        }
    }

    // Further away in pieces of 46 metres, 36 trees that are one mesh, and at the edges in pieces of 15.
    constexpr Detail afar[2] = {{false, 0, 0, 0.0020f, 9, 3, true}, {false, 0, 0, 0.0003f, 9, 3, true}};
    struct Piece { int remote, kind, small; MeshData leaves; };        // kind: broad, mixed, spruce
    std::vector<Piece> made;
    constexpr int kPieces = 2;                   // of each sort
    for (int i = 0; i < 2 * 3 * 2 * kPieces; ++i) made.push_back({i / (6 * kPieces), i / (2 * kPieces) % 3, i / kPieces % 2, {}});
    grown(kLime, 0);
    share_work(static_cast<uint32_t>(made.size()), work_threads(), [&](uint32_t i) {
        Piece& p = made[i];
        const int side = p.small ? 2 : 6;
        Rng here(300 + i % (6 * kPieces));       // the same trees from near and far
        for (int j = 0; j < side * side; ++j) {
            const vec2 cell(static_cast<float>(j % side) + here.in(0.1f, 0.9f), static_cast<float>(j / side) + here.in(0.1f, 0.9f)), off = (cell - static_cast<float>(side) / 2) * kApart;
            const TreeKind& of = p.kind == 2 || (p.kind == 1 && here.unit() < 0.4f) ? kSpruce : any_broad(here);
            const float size = here.in(0.72f, 1.12f), high = size * here.in(0.9f, 1.2f), turn = here.in(0, 360);
            append(p.leaves, moved(foliage(grown(of, static_cast<int>(here.next() % 2)), afar[p.remote]), at(off.x, -0.4f, off.y) * turn_y(turn) * glm::scale(mat4(1), vec3(size, high, size))));
        }
    });
    std::vector<int> pieces[2][3][2];
    for (const Piece& p : made) pieces[p.remote][p.kind][p.small].push_back(f.mesh("wood", {{"far leaves", p.leaves}}));
    int large = 0, little = 0;
    for (float z = -6600; z < 4300; z += kPiece) {
        for (float x = -5700; x < 5700; x += kPiece) {
            const vec2 piece = (glm::floor(vec2(x, z) / kPiece) + 0.5f) * kPiece;
            const float remote = glm::length(piece);
            if (remote <= kNear) continue;
            int in = 0;
            for (const vec2 c : {vec2(0), {-0.45f, -0.45f}, {0.45f, -0.45f}, {-0.45f, 0.45f}, {0.45f, 0.45f}}) in += wooded(piece + c * kPiece) > 0.5f;
            if (in == 0) continue;
            const auto put = [&](vec2 at, float size, int small) {
                const std::vector<int>& of = pieces[remote > 2000][in_spruces(at) ? 2 : noise2(at / 330.0f, 0, 0, 78) > 0.1f ? 1 : 0][small];
                const float e = size / 2;
                stand("wood", of[rng.next() % of.size()], {.at = {at.x, mesh_height(at), at.y}, .turn = turned(90.0f * static_cast<float>(rng.next() % 4)),
                                                          .slope = {(mesh_height(at + vec2(e, 0)) - mesh_height(at - vec2(e, 0))) / size, (mesh_height(at + vec2(0, e)) - mesh_height(at - vec2(0, e))) / size}});
            };
            if (in == 5) {
                put(piece, kPiece, 0), ++large;
                continue;
            }
            for (int j = 0; j < 9; ++j) {
                const vec2 at = piece + (vec2(j % 3, j / 3) - 1.0f) * (kPiece / 3);
                if (wooded(at) > 0.5f) put(at, kPiece / 3, 1), ++little;
            }
        }
    }
    std::printf("%d bushes between fields; woods: %d trees, %d large and %d small pieces\n", bushes, single, large, little);
}

}   // namespace land
