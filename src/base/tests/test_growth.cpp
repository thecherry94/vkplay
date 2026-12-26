// What grows around somebody: a made-up piece of land with a meadow of two kinds, corn whose rows lie askew, maize, a road and a bed in which nothing grows. Asks at many places by chance
// whether each spot is covered exactly once, whether a place looks the same whichever way one came, and whether files that are damaged are refused. Without a GPU.
//   test_growth            all of it, and whether each deliberate mistake is noticed
#include "base/growth.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <random>
#include <string>

using glm::vec2, glm::mat4;

namespace {

int g_wrong = 0;
bool g_quiet = false;

#define CHECK(cond, ...)                                             \
    do {                                                             \
        if (!(cond)) {                                               \
            ++g_wrong;                                               \
            if (!g_quiet) std::printf("FAIL %s:%d  %s   ", __FILE__, __LINE__, #cond), std::printf(__VA_ARGS__), std::printf("\n"); \
        }                                                            \
    } while (0)

constexpr vec2 kRows(0.90230f, 0.43110f);
constexpr int kSide = 24 * kGrowthPiece;            // metres
constexpr glm::ivec2 kCorner(-300, -400);
enum What : uint8_t { Nothing, Grass, Sorrel, Wheat, Maize };

// Which way the ground rises: a hill, so that slopes differ.
float ground(vec2 at) { return 6 * std::sin(at.x / 40) + 4 * std::cos(at.y / 55); }

uint8_t grows(vec2 at)
{
    const vec2 in = at - vec2(kCorner);
    if (std::abs(in.x - 0.3f * in.y - 250) < 3) return Nothing;                         // a road
    if (in.x > 420 && in.x < 431 && in.y > 300 && in.y < 306) return Nothing;           // a bed
    if (in.x < 200) return Wheat;
    if (in.y > 560) return Maize;
    return std::sin(at.x / 7) + std::sin(at.y / 9) > 0.8f ? Sorrel : Grass;
}

GrowthMap made_up()
{
    std::vector<uint8_t> what;
    for (int z = 0; z < kSide; ++z) for (int x = 0; x < kSide; ++x) what.push_back(grows(vec2(kCorner) + vec2(x, z) + 0.5f));
    GrowthMap map = growth_map_of(kCorner, glm::ivec2(kSide / kGrowthPiece), what);
    uint32_t mesh = 0;
    const auto kind = [&](GrowthKind k, float fine, float middle, uint32_t lanes) {
        for (int s = 0; s < 3; ++s) {
            k.sizes[s] = {s == 0 ? fine : s == 1 ? middle : 2 * middle, static_cast<uint32_t>(map.meshes.size()), 3u - static_cast<uint32_t>(s)};
            for (int i = 0; i < 3 - s; ++i) map.meshes.push_back(mesh++);
        }
        k.first_lane = static_cast<uint32_t>(map.meshes.size());
        for (uint32_t i = 0; i < lanes; ++i) map.meshes.push_back(mesh++);
        map.kinds.push_back(k);
    };
    kind({.family = 1, .turns = 4, .sways = 0.85f, .leans = 1, .least = 0.6f, .most = 1.4f}, 1, 4, 0);
    kind({.family = 1, .turns = 4, .sways = 0.85f, .leans = 1, .least = 0.5f, .most = 1.2f}, 1, 4, 0);
    kind({.rows = kRows, .family = 2, .turns = 2, .sways = 0.5f, .least = 0.9f, .most = 1.1f, .lanes = 18, .wall = 1}, 1, 4, 2);
    kind({.rows = {-kRows.y, kRows.x}, .family = 3, .turns = 2, .sways = 0.3f, .least = 0.7f, .most = 1.3f}, 1.5f, 4.5f, 0);
    for (size_t i = 0; i < map.tall.size(); ++i) map.tall[i] = static_cast<uint8_t>(i * 37 % 256);
    // Tufts and stones by chance, some of them outside.
    std::mt19937 rng(17);
    std::vector<GrowthThing> things;
    for (int i = 0; i < 4000; ++i) {
        const vec2 at = vec2(kCorner) + static_cast<float>(kSide + 40) * vec2(rng() % 10000, rng() % 10000) / 10000.0f - 20.0f;
        things.push_back({.rows = {{1, 0, 0, at.x}, {0, 1.5f, 0, ground(at)}, {0, 0, 1, at.y}}, .mesh = static_cast<uint32_t>(rng() % 3), .sways = 0.5f, .reach = i % 2 ? 60.0f : 25.0f});
    }
    growth_put(map, things);
    for (size_t i = 0; i < map.lean.size(); ++i) map.lean[i] = {static_cast<int8_t>(i * 13 % 90), static_cast<int8_t>(-static_cast<int>(i * 7 % 60))};
    map.names = {growth_name("something that grows")};
    return map;
}

bool same(const GrownSquare& a, const GrownSquare& b) { return a.place == b.place && a.at == b.at && a.mesh == b.mesh && a.kind == b.kind && a.size == b.size && a.quarters == b.quarters; }

void test_squares(int mistake)
{
    const GrowthMap map = made_up();
    CHECK(growth_problem(map, 100).empty(), "%s", growth_problem(map, 100).c_str());
    const std::vector<GrowthGrid> grids = growth_grids(map);
    CHECK(grids.size() == 3, "%zu grids", grids.size());
    const GrowthReach reach = {.last = 200};
    std::mt19937 rng(3);
    const auto unit = [&] { return static_cast<float>(rng() >> 8) / 16777216.0f; };
    std::map<uint64_t, GrownSquare> known;
    size_t most = 0;
    for (int round = 0; round < 12; ++round) {
        // The first ones beside the road, the bed and the borders between two kinds, the others anywhere.
        const vec2 eye = vec2(kCorner) + (round == 0 ? vec2(425, 240) : round == 1 ? vec2(290, 280) : round == 2 ? vec2(205, 500) : round == 3 ? vec2(420, 555) : vec2(150 + 470 * unit(), 150 + 470 * unit()));
        std::vector<GrownSquare> squares;
        growth_squares(map, grids, eye, reach, squares, mistake);
        most = std::max(most, squares.size());
        CHECK(!squares.empty(), "nothing grows");
        CHECK(std::ranges::is_sorted(squares, {}, &GrownSquare::place), "not sorted");
        CHECK(std::ranges::adjacent_find(squares, {}, &GrownSquare::place) == squares.end(), "a place twice");
        for (const GrownSquare& s : squares) {
            if (s.kind == kSmallThing) continue;
            const auto [found, isnew] = known.try_emplace(s.place, s);
            CHECK(isnew || same(found->second, s), "a place that looks different when one comes back");
            const float away = glm::distance(s.at, eye), wide = map.kinds[s.kind].sizes[s.size].metres;
            CHECK(s.size == 0 || away > (s.size == 1 ? reach.fine : reach.middle) - wide, "a large square %.1f m away", away);
        }
        // Small things: all that are close enough, and no others.
        size_t near_by = 0, there = 0;
        for (const GrowthThing& t : map.things) near_by += glm::distance(vec2(t.rows[0].w, t.rows[2].w), eye) < t.reach;
        for (const GrownSquare& s : squares) {
            if (s.kind != kSmallThing) continue;
            ++there;
            const glm::mat4 stands = growth_stands(map, s, ground);
            CHECK(vec2(stands[3].x, stands[3].z) == s.at && stands[1].y == 1.5f && std::abs(stands[3].y - ground(s.at)) < 1e-4f && growth_sways(map, s) == 0.5f, "a small thing stands somewhere else");
        }
        CHECK(there == near_by && there > 0, "%zu small things, and %zu are close by", there, near_by);
        // Spots by chance: how many squares lie on each?
        int bare = 0, twice = 0, over = 0, asked = 0;
        for (int i = 0; i < 3000; ++i) {
            const float a = 6.2831853f * unit(), r = (i % 2 ? 85 : reach.last - 12) * std::sqrt(unit());
            const vec2 spot = eye + r * vec2(std::cos(a), std::sin(a));
            const uint32_t what = growth_at(map, spot);
            int on = 0;
            bool seam = false;              // between two squares, where rounding decides
            for (const GrownSquare& s : squares) {
                if (s.kind == kSmallThing) continue;
                const GrowthKind& kind = map.kinds[s.kind];
                const vec2 off = spot - s.at, z(-kind.rows.y, kind.rows.x);
                const float half = kind.sizes[s.size].metres / 2;
                const float out = std::max(std::abs(glm::dot(off, kind.rows)), std::abs(glm::dot(off, z)));
                on += out < half, seam = seam || std::abs(out - half) < 1e-3f;
            }
            // At a border between two grids squares end in steps. Close by these are a metre high at most, further out half of a large square.
            const float edges = what == Wheat ? reach.middle : 0.5f * (reach.fine + reach.middle), margin = r > edges - 8 ? 6.0f : r > reach.fine - 4 ? 3.0f : 1.1f;
            bool inside = true, road = true;
            for (int k = 0; k < 16; ++k) {
                for (const float share : {1.0f, 0.5f}) {
                    const uint32_t there = growth_at(map, spot + share * margin * vec2(std::cos(0.3927f * static_cast<float>(k)), std::sin(0.3927f * static_cast<float>(k))));
                    inside = inside && there != 0 && (there <= Sorrel) == (what <= Sorrel) && (there == what || what <= Sorrel);
                }
                road = road && growth_at(map, spot + 0.75f * vec2(std::cos(0.3927f * static_cast<float>(k)), std::sin(0.3927f * static_cast<float>(k)))) == 0;
            }
            if (what == 0) {
                over += road && on > 0 && r < edges - 3;
                continue;
            }
            if (!inside || seam) continue;
            ++asked;
            bare += on == 0, twice += on > 1;
        }
        CHECK(asked > 500, "only %d spots", asked);
        CHECK(bare == 0 && twice == 0, "round %d: of %d spots %d are bare and %d are covered twice", round, asked, bare, twice);
        CHECK(over == 0, "round %d: something hangs over a road or a bed at %d spots", round, over);

        // Feet on the ground: the corners of small squares, and that nothing leans or grows by itself.
        for (size_t i = 0; i < squares.size(); i += 97) {
            const GrownSquare& s = squares[i];
            if (s.kind == kSmallThing) continue;
            const glm::mat4 stands = growth_stands(map, s, ground, mistake);
            const float half = map.kinds[s.kind].sizes[s.size].metres / 2;
            float worst = 0;
            for (const vec2 c : {vec2(-half, 0), {half, 0}, {0, -half}, {0, half}}) {
                const glm::vec4 foot = stands * glm::vec4(c.x, 0, c.y, 1);
                worst = std::max(worst, std::abs(foot.y - ground({foot.x, foot.z})));
            }
            CHECK(worst < 0.01f + 0.004f * half * half, "feet %.3f m beside the ground under a square of %.1f m", worst, 2 * half);
            const vec2 lean = map.kinds[s.kind].leans * growth_lean(map, s.at);
            CHECK(stands[1].y >= map.kinds[s.kind].least - 1e-4f && stands[1].y <= map.kinds[s.kind].most + 1e-4f && glm::distance(vec2(stands[1].x, stands[1].z), lean * stands[1].y) < 1e-4f, "wrong height or leaning");
            CHECK(glm::determinant(glm::mat3(stands)) > 0, "turned inside out");
        }
    }
    CHECK(most < kMostGrown, "%zu squares at one place", most);
}

void test_wheels()
{
    const GrowthMap map = made_up();
    std::vector<GrownSquare> squares;
    growth_squares(map, growth_grids(map), vec2(kCorner) + vec2(100, 300), {}, squares);
    const uint32_t first = map.meshes[map.kinds[Wheat - 1].first_lane];
    int marks = 0;
    for (const GrownSquare& s : squares) {
        if (s.kind != Wheat - 1 || s.size != 0) continue;
        const float across = glm::dot(s.at, vec2(-kRows.y, kRows.x)), aside = std::abs(across - 18 * std::round(across / 18));
        const uint32_t wants = std::abs(aside - 0.5f) < 0.1f ? first : std::abs(aside - 1.5f) < 0.1f ? first + 1 : UINT32_MAX;
        CHECK(wants == UINT32_MAX ? s.mesh < first || s.mesh > first + 1 : s.mesh == wants, "a square %.1f m beside a lane has mesh %u", aside, s.mesh);
        marks += wants != UINT32_MAX;
    }
    CHECK(marks > 200, "only %d marks of wheels", marks);

    // Rows of hay, eight metres apart: one runs along the edge of every square of four metres, and of each square of one metre beside it, and it has to be the edge at which the mesh has it.
    GrowthMap hay = map;
    hay.kinds[Wheat - 1].lanes = 8;
    growth_squares(hay, growth_grids(hay), vec2(kCorner) + vec2(100, 300), {}, squares);
    int rows = 0;
    for (const GrownSquare& s : squares) {
        if (s.kind != Wheat - 1 || !(s.size == 1 || (s.size == 0 && s.mesh == first))) continue;
        const glm::mat4 stands = growth_stands(hay, s, ground);
        const vec2 edge = s.at - 0.5f * hay.kinds[s.kind].sizes[s.size].metres * vec2(stands[2].x, stands[2].z);
        const float across = glm::dot(edge, vec2(-kRows.y, kRows.x));
        CHECK(std::abs(across - 8 * std::round(across / 8)) < 0.01f, "a row of hay lies %.1f m beside its place in a square of size %d", across - 8 * std::round(across / 8), s.size);
        ++rows;
    }
    CHECK(rows > 200, "only %d squares beside hay", rows);
}

void test_steps()
{
    // Somebody walks a circle: the squares of each step, put together from what came and went, are those of the place.
    const GrowthMap map = made_up();
    const std::vector<GrowthGrid> grids = growth_grids(map);
    vec2 stands = vec2(kCorner) + vec2(380, 380), before = stands;
    std::vector<GrownSquare> now, next;
    growth_squares(map, grids, stands, {}, now);
    int steps = 0;
    size_t most = 0;
    for (int i = 1; i <= 2400; ++i) {
        const float a = 0.0025f * static_cast<float>(i);
        const vec2 eye = before + 25.0f * vec2(std::sin(a), 1 - std::cos(a));
        const vec2 to = growth_step(stands, eye, 3.75f);
        CHECK(glm::distance(to, eye) < 0.9f, "the squares are chosen for a place %.2f m away", glm::distance(to, eye));
        if (to == stands) continue;
        stands = to, ++steps;
        if (steps % 8) continue;
        growth_squares(map, grids, stands, {}, next);
        const GrowthChange change = growth_change(now, next);
        std::vector<GrownSquare> made;
        for (uint32_t k = 0; k < now.size(); ++k) if (!std::ranges::binary_search(change.goes, k)) made.push_back(now[k]);
        for (const uint32_t k : change.comes) made.push_back(next[k]);
        std::ranges::sort(made, {}, &GrownSquare::place);
        CHECK(made.size() == next.size() && std::equal(made.begin(), made.end(), next.begin(), same), "what came and went does not lead there");
        most = std::max(most, change.comes.size());
        now = next;
    }
    CHECK(steps > 150 && steps < 330, "%d steps on 150 m", steps);
    CHECK(most > 0 && most < 3000, "%zu squares came at once", most);
    // Whoever only breathes changes nothing, and who runs changes less often.
    vec2 at = growth_step({1000, 1000}, {10.26f, 5}, 0);
    const vec2 first = at;
    for (int i = 0; i < 100; ++i) at = growth_step(at, {10.26f + 0.2f * std::sin(static_cast<float>(i)), 5.1f}, 0.3f);
    CHECK(at == first, "somebody who stands changes the squares");
    const GrowthReach usual;
    CHECK(growth_from_above(usual, -3) == usual && growth_from_above(usual, 12) == usual, "a hill is no flight");
    CHECK(growth_from_above(usual, 30).fine == 0 && growth_from_above(usual, 30).middle > 60 && growth_from_above(usual, 60).middle == 0 && growth_from_above(usual, 60).last > 290 && growth_from_above(usual, 400).last == 0, "wrong squares below a flight");
    CHECK(growth_step({0, 0}, {3.5f, 0}, 30) == vec2(0, 0) && growth_step({0, 0}, {4.5f, 0}, 30) == vec2(4.5f, 0), "wrong steps in a car");
}

// Ground of uneven triangles, and heights asked for at places by chance.
void test_ground()
{
    const GrowthMap map = made_up();
    ModelData data;
    const mat4 place = glm::translate(mat4(1), {5, -2, 3});
    const auto at = [&](int i, int j) { return vec2(kCorner) - 40.0f + 7.3f * vec2(i, j) + 1.5f * vec2(std::sin(static_cast<float>(i * j)), std::cos(static_cast<float>(i + 2 * j))); };
    constexpr int kRow = 120;
    for (int j = 0; j <= kRow; ++j) for (int i = 0; i <= kRow; ++i) data.vertices.push_back({.position = {at(i, j).x - 5, ground(at(i, j)) + 2, at(i, j).y - 3}});
    for (uint32_t j = 0; j < kRow; ++j) for (uint32_t i = 0; i < kRow; ++i) { const uint32_t a = j * (kRow + 1) + i, c = a + kRow + 1; data.indices.insert(data.indices.end(), {a, c, c + 1, a, c + 1, a + 1}); }
    data.primitives.push_back({.index_count = static_cast<uint32_t>(data.indices.size()), .vertex_count = static_cast<uint32_t>(data.vertices.size())});
    data.meshes.push_back({.first_primitive = 0, .primitive_count = 1});
    const GrowthGround found = growth_ground(map, data, 0, place);
    float worst = 0;
    for (int i = 0; i < 20000; ++i) {
        const vec2 p = vec2(kCorner) + vec2(static_cast<float>(i * 37 % 7680), static_cast<float>(i * 101 % 7680)) / 10.0f;
        worst = std::max(worst, std::abs(found(p) - ground(p)));
    }
    CHECK(worst < 0.09f, "the ground is %.3f m off", worst);              // what triangles of seven metres leave of these hills
    CHECK(found(vec2(kCorner) - 5.0f) == 0, "ground outside of the map");
}

void test_files()
{
    const GrowthMap map = made_up();
    const std::vector<uint8_t> bytes = growth_bytes(map);
    GrowthMap back;
    CHECK(growth_parse(bytes, back).empty(), "it does not read its own file");
    CHECK(growth_bytes(back) == bytes, "the file has changed on the way");
    size_t mixed = 0;
    for (int i = 0; i < 20000; ++i) {
        const vec2 at = vec2(kCorner) + vec2(i * 37 % kSide, i * 101 % kSide) + 0.5f;
        mixed += growth_at(back, at) != grows(at);
    }
    CHECK(mixed == 0, "%zu cells are others", mixed);
    CHECK(growth_at(back, vec2(kCorner) - 0.1f) == 0 && growth_at(back, vec2(kCorner) + static_cast<float>(kSide) + 0.1f) == 0, "something grows outside of the map");

    // Damaged: whatever is accepted must be safe to use.
    std::mt19937 rng(9);
    int refused = 0, used = 0;
    for (int i = 0; i < 3000; ++i) {
        std::vector<uint8_t> hurt = bytes;
        const size_t head = std::min<size_t>(bytes.size(), 48 + map.kinds.size() * sizeof(GrowthKind) + map.meshes.size() * 4 + 16 + map.piece.size() * 4);
        for (uint32_t k = 0; k < 1 + rng() % 3; ++k) hurt[(rng() % 4 ? rng() % head : rng() % hurt.size())] = static_cast<uint8_t>(rng());
        if (rng() % 10 == 0) hurt.resize(rng() % hurt.size());
        GrowthMap read;
        if (!growth_parse(hurt, read).empty() || !growth_problem(read, 100).empty()) {
            ++refused;
            continue;
        }
        if (++used % 40) continue;
        std::vector<GrownSquare> squares;
        growth_squares(read, growth_grids(read), vec2(read.corner) + 200.0f, {.fine = 10, .middle = 20, .last = 60}, squares);
        for (const GrownSquare& s : squares) CHECK(s.mesh < 100 && (s.kind < read.kinds.size() || (s.kind == kSmallThing && std::abs(glm::determinant(growth_stands(read, s, ground))) > 0)), "a square points outside");
    }
    CHECK(refused > 1000 && used > 100, "%d refused, %d used", refused, used);
}

}   // namespace

int main()
{
    test_squares(0), test_wheels(), test_steps(), test_ground(), test_files();
    if (g_wrong > 0) return std::printf("%d wrong\n", g_wrong), 1;
    for (const int mistake : {kBreakGrowsTwice, kBreakOverRoads, kBreakOtherBlades, kBreakGrowsLevel}) {
        g_quiet = true, g_wrong = 0;
        test_squares(mistake);
        g_quiet = false;
        if (g_wrong == 0) return std::printf("nobody notices mistake %d\n", mistake), 1;
    }
    std::printf("all right\n");
    return 0;
}
