// What grows where, as a map for the engine (base/growth_map.h): one number for each square metre of three by three kilometres. It asks the same rules as the plants that this program
// places itself, so both agree where they meet.
#include "home.h"

#include "../paint.h"
#include "base/growth_map.h"
#include "base/share_work.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <string>

namespace land {

namespace {

constexpr glm::ivec2 kGrowsFrom(-1504, -1696), kGrowsPieces(94, 94);
constexpr float kLowest = 0.35f, kTallest = 1.20f;         // metres of a meadow where the map says 0 and 255
constexpr int kCrops = 5;
constexpr float kLeftToRoads = 1.7f;                       // metres of the grass beside a road that road.cpp lays
// Numbers of the map: 0 nothing, 1 to 6 the meadows, 7 lawn, then each crop twice, for both ways that rows run.
constexpr int number_of(Crop crop, bool crosses) { return 1 + kFirstCrop + 2 * (static_cast<int>(crop) - static_cast<int>(Crop::Mown)) + (crosses ? 1 : 0); }

// Whether a road, the track or something that belongs to a farm or a town can be in a piece of the map, so that not every metre of it has to ask.
struct Around {
    bool roads, track, tended;
};

// book-begin: what-grows
uint8_t what_grows(vec2 at, const Around& around)
{
    const float in = inside_meadow(at), road = around.roads ? beside_roads(at, 9) : 9.0f, across = around.track ? std::abs(beside_track(at).across) : 1e9f;
    const auto meadow = [&] { return static_cast<uint8_t>(1 + static_cast<int>(growing_at(at))); };
    if (across < 1.80f + 0.30f * noise2(at / 1.7f, 0, 0, 67) || under_water(at)) return 0;
    const Ground ground = around.tended ? ground_at(at) : Ground::Wild;
    if (around.tended && ground != Ground::Built && ground != Ground::Yard) {        // a strip between a wall and a yard: there is a door, and people go in and out
        for (const vec2 off : {vec2(1.2f, 0), {-1.2f, 0}, {0, 1.2f}, {0, -1.2f}}) if (ground_at(at + off) == Ground::Built && ground_at(at - off) == Ground::Yard) return 0;
    }
    if (ground == Ground::Lawn) return road > 0.45f ? 1 + kLawn : 0;
    if (ground == Ground::Orchard) return road > 0.45f && clear_of_sites(at, 0.7f) ? meadow() : 0;
    if (ground != Ground::Wild || road <= 0.2f || !clear_of_sites(at, 0.7f)) return 0;
    if (in > -3) return meadow();
    if (wooded(at) > 0.05f) return 0;
    if (from_sites(at) < 15) return meadow();
    const Acre acre = field_at(at);
    if (acre.crop == Crop::Meadow || acre.edge < 1.2f) return meadow();
    if (road < 0.8f) return meadow();                       // a single metre may touch a verge
    if (road < kLeftToRoads + 0.5f) return acre.edge > 2 && from_walked_roads(at) < road + 4 && (!around.tended || clear_of_houses(at, 1)) ? 0 : meadow();       // only where people walk a road has a verge of its own
    if (around.tended && !clear_of_houses(at, 0.5f)) return meadow();
    if (across < 2.4f) return 0;
    return static_cast<uint8_t>(number_of(acre.crop, acre.crosses));
}
// book-end: what-grows

// Small things, and from how far away nobody misses one of them.
float reach_of(const std::string& name)
{
    static const std::map<std::string, float> reach = {{"stone", 30.0f}, {"gravel", 30.0f}, {"clod", 30.0f}, {"grit", 30.0f}, {"straw", 30.0f}, {"clump", 60.0f}, {"grass row", 110.0f}, {"short grass", 90.0f}, {"corn beside a way", 300.0f}};
    const auto found = reach.find(name);
    return found == reach.end() ? 0 : found->second;
}

// As model_places.cpp puts it together.
GrowthThing thing_of(const Place& p, uint32_t mesh, float sways, float reach)
{
    mat4 shear(1);
    shear[0][1] = p.slope.x, shear[2][1] = p.slope.y, shear[1][0] = p.lean.x, shear[1][2] = p.lean.y;
    mat4 at = shear * glm::mat4_cast(glm::normalize(p.turn)) * glm::scale(mat4(1), p.scale);
    at[3] = glm::vec4(p.at, 1);
    const mat4 rows = glm::transpose(at);
    return {.rows = {rows[0], rows[1], rows[2]}, .mesh = mesh, .sways = sways, .reach = reach};
}

// The kinds of land.h that are wanted, in that order, with all their meshes.
void kinds_grow(GrowthMap& map, const std::function<bool(int kind)>& wanted)
{
    const auto kind = [&](int of, vec2 rows, GrowthKind k) {
        if (!wanted(of)) return;
        for (int s = 0; s < 3; ++s) {
            const GrownSize size = grown_size(of, s);
            k.sizes[s] = {size.metres, static_cast<uint32_t>(map.meshes.size()), static_cast<uint32_t>(size.different)};
            for (int i = 0; i < size.different; ++i) map.meshes.push_back(static_cast<uint32_t>(grown_mesh(of, s, i)));
        }
        if (k.lanes > 0) {
            k.first_lane = static_cast<uint32_t>(map.meshes.size());
            for (const int wheel : {1, 2}) map.meshes.push_back(static_cast<uint32_t>(grown_mesh(of, 0, 0, wheel)));
        }
        k.rows = rows;
        map.kinds.push_back(k);
    };
    for (int i = 0; i < 6; ++i) {
        const bool dry = static_cast<Sward>(i) == Sward::Dry;
        kind(i, {1, 0}, {.family = 1, .turns = 4, .sways = dry ? 0.55f : 0.85f, .leans = dry ? 0.5f : 1.0f, .least = kLowest / kMeadowHigh[i], .most = kTallest / kMeadowHigh[i]});
    }
    kind(kLawn, {1, 0}, {.family = 2, .turns = 4, .sways = 0.4f, .least = 0.60f, .most = 0.94f});
    for (int i = 0; i < kCrops; ++i) {
        const Crop crop = static_cast<Crop>(static_cast<int>(Crop::Mown) + i);
        const bool corn = crop == Crop::Wheat || crop == Crop::Barley, maize = crop == Crop::Maize;
        for (const bool crosses : {false, true}) {
            kind(kFirstCrop + i, crosses ? vec2(-kRowsRun.y, kRowsRun.x) : kRowsRun,
                 {.family = 3 + static_cast<uint32_t>(2 * i + crosses), .turns = 2, .sways = corn ? 0.5f : 0.3f, .least = corn ? 0.92f : maize ? 0.8f : 1.0f, .most = corn ? 1.06f : maize ? 1.25f : 1.0f, .lanes = crop == Crop::Hay ? kSwathsApart : corn ? 18.0f : 0.0f, .wall = corn || maize ? 1u : 0u});
        }
    }
}

// Everything that has been put there one by one and is small.
void small_things(GrowthMap& map)
{
    std::map<int, uint32_t> number;
    std::vector<GrowthThing> things;
    each_standing([&](const std::string& name, int mesh, const Place& place, float sways) {
        const float reach = reach_of(name);
        if (reach == 0) return;
        const auto [found, isnew] = number.try_emplace(mesh, static_cast<uint32_t>(map.meshes.size()));
        if (isnew) map.meshes.push_back(static_cast<uint32_t>(mesh));
        const auto called = std::ranges::find(map.names, growth_name(name));
        const auto name_number = static_cast<uint32_t>(called - map.names.begin());
        if (called == map.names.end()) map.names.push_back(growth_name(name));
        things.push_back(thing_of(place, found->second, sways, reach));
        things.back().name = name_number;
    });
    growth_put(map, std::move(things));
}

bool write_map(const GrowthMap& map, const std::filesystem::path& file_name)
{
    if (const std::string wrong = growth_problem(map, static_cast<size_t>(file().mesh_count)); !wrong.empty()) {
        std::printf("make_land: the map of what grows is wrong: %s\n", wrong.c_str());
        return false;
    }
    const std::vector<uint8_t> bytes = growth_bytes(map);
    forget_standing([](const std::string& name) { return reach_of(name) > 0; });
    std::ofstream out(file_name, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(out);
}

}   // namespace

bool write_growth(const std::filesystem::path& dir)
{
    constexpr int kWide = kGrowsPieces.x * kGrowthPiece, kDeep = kGrowsPieces.y * kGrowthPiece;
    std::vector<uint8_t> what(static_cast<size_t>(kWide) * kDeep);
    share_work(static_cast<uint32_t>(kGrowsPieces.x * kGrowsPieces.y), work_threads(), [&](uint32_t number) {
        const glm::ivec2 piece(static_cast<int>(number) % kGrowsPieces.x, static_cast<int>(number) / kGrowsPieces.x), low = kGrowsFrom + piece * kGrowthPiece;
        const vec2 middle = vec2(low) + 0.5f * kGrowthPiece;
        const float reach = 0.71f * kGrowthPiece + 1;
        const Around around = {.roads = beside_roads(middle, 2 * reach) < reach + 9, .track = std::abs(beside_track(middle).across) < reach + 3,
                               .tended = glm::distance(middle, kHamlet) < 420 || from_sites(middle) < 160 + reach};
        for (int z = 0; z < kGrowthPiece; ++z) {
            for (int x = 0; x < kGrowthPiece; ++x) {
                const size_t to = static_cast<size_t>(piece.y * kGrowthPiece + z) * kWide + static_cast<size_t>(piece.x * kGrowthPiece + x);
                what[to] = what_grows(vec2(low + glm::ivec2(x, z)) + 0.5f, around);
            }
        }
    });
    // Single metres of corn between other things: its squares lie askew, and might miss them. There is grass instead.
    const std::vector<uint8_t> sown = what;
    for (int z = 1; z + 1 < kDeep; ++z) {
        for (int x = 1; x + 1 < kWide; ++x) {
            const size_t at = static_cast<size_t>(z) * kWide + static_cast<size_t>(x);
            if (sown[at] <= 1 + kLawn) continue;
            int same = 0;
            for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i) same += sown[at + static_cast<size_t>(j * kWide + i)] == sown[at];
            if (same < 6) what[at] = static_cast<uint8_t>(1 + static_cast<int>(growing_at(vec2(kGrowsFrom) + vec2(x, z) + 0.5f)));
        }
    }
    GrowthMap map = growth_map_of(kGrowsFrom, kGrowsPieces, what);
    const auto corners = [&](int every, const auto& write) {
        const int row = kWide / every + 1, rows = kDeep / every + 1;
        share_work(static_cast<uint32_t>(rows), work_threads(), [&](uint32_t z) {
            for (int x = 0; x < row; ++x) write(static_cast<size_t>(z) * static_cast<size_t>(row) + static_cast<size_t>(x), vec2(kGrowsFrom) + static_cast<float>(every) * vec2(x, z));
        });
    };
    corners(kTallEvery, [&](size_t to, vec2 at) { map.tall[to] = byte((meadow_height(at) - kLowest) / (kTallest - kLowest)); });
    corners(kLeanEvery, [&](size_t to, vec2 at) { map.lean[to] = glm::i8vec2(glm::round(glm::clamp(laid_down(at), -1.0f, 1.0f) * 127.0f)); });

    kinds_grow(map, [](int) { return true; });
    small_things(map);
    map.ground = static_cast<uint32_t>(g_ground_mesh);
    if (!write_map(map, dir / "land.growth")) return false;
    std::printf("what grows: %.1f MB for %d x %d m, %zu of %zu pieces are mixed, %zu small things\n", static_cast<double>(growth_bytes(map).size()) / 1e6, kWide, kDeep, map.cells.size() / (kGrowthPiece * kGrowthPiece), map.piece.size(), map.things.size());
    return true;
}

// 128 metres of hills with a little of everything: two meadows that grow into each other, a lawn, barley, a path where nothing grows, stones, and clumps of grass on the path.
bool write_growing(const std::filesystem::path& dir)
{
    constexpr int kSide = 128;
    constexpr float kHalf = kSide / 2.0f;
    const auto height = [](vec2 at) { return 2.2f * std::sin(at.x / 17) * std::cos(at.y / 23) + 0.03f * at.x; };
    const auto from_path = [](vec2 at) { return std::abs(at.x - 9 - 6 * std::sin(at.y / 19)); };
    g_ground_mesh = file().mesh_count;
    file().object("ground", {{"soil", finish(sheet(kSide / 2, kSide / 2, [&](float u, float v) { const vec2 at = 2 * kHalf * vec2(u, 1 - v) - kHalf; return vec3(at.x, height(at), at.y); },
                                                                         [](float u, float v) { return vec2(u, v) * kHalf; }))}});
    std::vector<uint8_t> what(static_cast<size_t>(kSide) * kSide);
    for (int z = 0; z < kSide; ++z) {
        for (int x = 0; x < kSide; ++x) {
            const vec2 at = vec2(x, z) + 0.5f - kHalf;
            const bool barley = at.x > 24 && at.y < 20;
            what[static_cast<size_t>(z) * kSide + static_cast<size_t>(x)] = from_path(at) < 1.6f ? 0 : barley ? 4 : at.x < -20 && at.y > 0 ? 3 : noise2(at / 9.0f, 0, 0, 5) > 0 ? 2 : 1;
        }
    }
    GrowthMap map = growth_map_of(glm::ivec2(-kSide / 2), glm::ivec2(kSide / kGrowthPiece), what);
    for (size_t i = 0; i < map.tall.size(); ++i) map.tall[i] = static_cast<uint8_t>(60 + 37 * i % 150);
    for (size_t i = 0; i < map.lean.size(); ++i) map.lean[i] = glm::i8vec2(static_cast<int>(11 * i % 60) - 30, static_cast<int>(17 * i % 60) - 30);
    kinds_grow(map, [](int kind) { return kind < 2 || kind == kLawn || kind == kFirstCrop + 2; });
    Rng rng(11);
    std::vector<int> clumps, pebbles;
    for (uint64_t i = 0; i < 3; ++i) clumps.push_back(clump_mesh(Clump::Turf, i)), pebbles.push_back(gravel_mesh(i));
    for (float z = -60; z < 60; z += 0.8f) {
        const vec2 at(9 + 6 * std::sin(z / 19) + rng.in(-1, 1), z);
        const bool grass = rng.unit() < 0.5f;
        stand(grass ? "clump" : "gravel", (grass ? clumps : pebbles)[rng.next() % 3], {.at = {at.x, height(at), at.y}, .turn = turned(rng.in(0, 360))}, grass ? 0.35f : 0.0f);
    }
    small_things(map);
    map.ground = static_cast<uint32_t>(g_ground_mesh);
    if (!write_map(map, dir / "growing.growth")) return false;
    all_stand();
    return file().write(dir, "growing", "make_land");
}

}   // namespace land
