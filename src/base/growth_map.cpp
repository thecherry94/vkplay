#include "base/growth_map.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <type_traits>

namespace {

constexpr std::array<char, 8> kSign = {'v', 'k', 'g', 'r', 'o', 'w', '0', '1'};
constexpr int kMostPieces = 512;                    // 16 km along each side
constexpr size_t kMostKinds = 255, kMostMeshes = 4096;
constexpr size_t kMostThings = 1u << 22, kMostNames = 256;
constexpr float kFarthest = 100'000, kMostTall = 8, kMostReach = 1000;

struct Head {
    std::array<char, 8> sign;
    glm::ivec2 corner, pieces;
    uint32_t kinds, meshes, mixed, things, ground, names;
};
static_assert(sizeof(Head) == 48 && sizeof(GrowthKind) == 80 && sizeof(GrowthThing) == 64 && std::is_trivially_copyable_v<GrowthKind>);

glm::ivec2 corners(glm::ivec2 pieces, int every) { return pieces * (kGrowthPiece / every) + 1; }
size_t count(glm::ivec2 n) { return static_cast<size_t>(n.x) * static_cast<size_t>(n.y); }

// Between the four numbers around a place; `read` makes something that can be mixed out of one of them.
template <typename T, typename F> auto between(const GrowthMap& map, const std::vector<T>& numbers, int every, glm::vec2 at, const F& read)
{
    const glm::ivec2 n = corners(map.pieces, every);
    const glm::vec2 on = glm::clamp((at - glm::vec2(map.corner)) / static_cast<float>(every), glm::vec2(0), glm::vec2(n - 1) - 0.001f), cell = glm::floor(on), in = on - cell;
    const size_t first = static_cast<size_t>(cell.y) * static_cast<size_t>(n.x) + static_cast<size_t>(cell.x), below = first + static_cast<size_t>(n.x);
    return glm::mix(glm::mix(read(numbers[first]), read(numbers[first + 1]), in.x), glm::mix(read(numbers[below]), read(numbers[below + 1]), in.x), in.y);
}

// The piece of the map in which that is, or as many as there are if it is outside.
size_t piece_of(const GrowthMap& map, glm::vec2 at)
{
    const glm::vec2 piece = glm::floor((at - glm::vec2(map.corner)) / static_cast<float>(kGrowthPiece));
    if (!(piece.x >= 0 && piece.y >= 0 && piece.x < static_cast<float>(map.pieces.x) && piece.y < static_cast<float>(map.pieces.y))) return map.piece.size();
    return static_cast<size_t>(piece.y) * static_cast<size_t>(map.pieces.x) + static_cast<size_t>(piece.x);
}
glm::vec2 stands_at(const GrowthThing& thing) { return {thing.rows[0].w, thing.rows[2].w}; }

}   // namespace

GrowthName growth_name(std::string_view text)
{
    GrowthName name = {};
    std::copy_n(text.begin(), std::min(text.size(), name.size() - 1), name.begin());
    return name;
}

float growth_tall(const GrowthMap& map, glm::vec2 at)
{
    return between(map, map.tall, kTallEvery, at, [](uint8_t v) { return static_cast<float>(v) / 255; });
}

glm::vec2 growth_lean(const GrowthMap& map, glm::vec2 at)
{
    return between(map, map.lean, kLeanEvery, at, [](glm::i8vec2 v) { return glm::vec2(v) / 127.0f; });
}

GrowthMap growth_map_of(glm::ivec2 corner, glm::ivec2 pieces, std::span<const uint8_t> what)
{
    GrowthMap map = {.corner = corner, .pieces = pieces};
    map.tall.assign(count(corners(pieces, kTallEvery)), 0);
    map.lean.assign(count(corners(pieces, kLeanEvery)), glm::i8vec2(0));
    const size_t row = static_cast<size_t>(pieces.x) * kGrowthPiece;
    for (int z = 0; z < pieces.y; ++z) {
        for (int x = 0; x < pieces.x; ++x) {
            const uint8_t* const first = what.data() + static_cast<size_t>(z) * kGrowthPiece * row + static_cast<size_t>(x) * kGrowthPiece;
            bool one = true;
            for (size_t j = 0; j < kGrowthPiece && one; ++j) one = std::all_of(first + j * row, first + j * row + kGrowthPiece, [&](uint8_t v) { return v == *first; });
            if (one) {
                map.piece.push_back(*first);
                continue;
            }
            map.piece.push_back(kMixedPiece + static_cast<uint32_t>(map.cells.size() / (kGrowthPiece * kGrowthPiece)));
            for (size_t j = 0; j < kGrowthPiece; ++j) map.cells.insert(map.cells.end(), first + j * row, first + j * row + kGrowthPiece);
        }
    }
    map.first_thing.assign(map.piece.size() + 1, 0);
    return map;
}

void growth_put(GrowthMap& map, std::vector<GrowthThing> things)
{
    std::erase_if(things, [&](const GrowthThing& t) { return piece_of(map, stands_at(t)) == map.piece.size(); });
    std::ranges::stable_sort(things, {}, [&](const GrowthThing& t) { return piece_of(map, stands_at(t)); });
    map.first_thing.assign(map.piece.size() + 1, 0);
    for (const GrowthThing& t : things) ++map.first_thing[piece_of(map, stands_at(t)) + 1];
    for (size_t i = 0; i < map.piece.size(); ++i) map.first_thing[i + 1] += map.first_thing[i];
    map.things = std::move(things);
    for (const GrowthThing& t : map.things) map.farthest = std::max(map.farthest, t.reach);
}

// book-begin: growth-problem
std::string growth_problem(const GrowthMap& map, size_t meshes)
{
    if (map.pieces.x < 1 || map.pieces.y < 1 || map.pieces.x > kMostPieces || map.pieces.y > kMostPieces) return "a map of an impossible size";
    if (std::abs(static_cast<float>(map.corner.x)) > kFarthest || std::abs(static_cast<float>(map.corner.y)) > kFarthest) return "a map that is too far away";
    if (map.kinds.empty() || map.kinds.size() > kMostKinds) return std::format("{} kinds of plants, and 1 to {} are possible", map.kinds.size(), kMostKinds);
    if (map.piece.size() != count(map.pieces) || map.tall.size() != count(corners(map.pieces, kTallEvery)) || map.lean.size() != count(corners(map.pieces, kLeanEvery)) ||
        map.cells.size() % (kGrowthPiece * kGrowthPiece) != 0) {
        return "a part of the map is missing";
    }
    const size_t mixed = map.cells.size() / (kGrowthPiece * kGrowthPiece);
    for (const uint32_t piece : map.piece) {
        if (piece < kMixedPiece ? piece > map.kinds.size() : piece - kMixedPiece >= mixed) return "a piece of the map that is not there";
    }
    if (std::ranges::any_of(map.cells, [&](uint8_t v) { return v > map.kinds.size(); })) return "something grows that is not in the list";
    if (map.first_thing.size() != map.piece.size() + 1 || map.first_thing.front() != 0 || map.first_thing.back() != map.things.size() || !std::ranges::is_sorted(map.first_thing)) return "the list of small things is broken";
    for (size_t p = 0; p < map.piece.size(); ++p) {
        for (uint32_t i = map.first_thing[p]; i < map.first_thing[p + 1]; ++i) {
            const GrowthThing& t = map.things[i];
            const auto bad = [&](const char* what) { return std::format("small thing {}: {}", i, what); };
            for (const glm::vec4& row : t.rows) for (int k = 0; k < 4; ++k) if (!(std::abs(row[k]) <= (k == 3 ? 2 * kFarthest : 100.0f))) return bad("an impossible place");
            const glm::vec3 x(t.rows[0].x, t.rows[1].x, t.rows[2].x), y(t.rows[0].y, t.rows[1].y, t.rows[2].y), z(t.rows[0].z, t.rows[1].z, t.rows[2].z);
            if (!(std::abs(glm::dot(x, glm::cross(y, z))) > 1e-9f)) return bad("it is flat");
            if (piece_of(map, stands_at(t)) != p) return bad("it stands in another piece");
            if (t.mesh >= map.meshes.size() || t.name >= map.names.size()) return bad("without a mesh or a name");
            if (!(t.sways >= 0 && t.sways <= 4) || !(t.reach > 0 && t.reach <= kMostReach)) return bad("impossible numbers");
        }
    }
    if (map.names.size() > kMostNames || std::ranges::any_of(map.names, [](const GrowthName& name) { return name.back() != 0; })) return "names without an end";
    if (map.ground >= meshes) return "it stands on a mesh that is not there";
    for (const uint32_t mesh : map.meshes) if (mesh >= meshes) return std::format("mesh {} of {}", mesh, meshes);
    for (size_t i = 0; i < map.kinds.size(); ++i) {
        const GrowthKind& k = map.kinds[i];
        const auto bad = [&](const char* what) { return std::format("kind {}: {}", i + 1, what); };
        const auto there = [&](uint32_t first, uint32_t many) { return uint64_t{first} + many <= map.meshes.size(); };
        for (int s = 0; s < 3; ++s) {
            if (k.sizes[s].count < 1 || !there(k.sizes[s].first, k.sizes[s].count)) return bad("a size without a mesh");
            // Each size must be cut out of the next one: two by two, and then into whole ones.
            if (!(k.sizes[s].metres >= 0.5f && k.sizes[s].metres <= 32)) return bad("squares of an impossible size");
        }
        const float fine = k.sizes[1].metres / k.sizes[0].metres;
        if (k.sizes[2].metres != 2 * k.sizes[1].metres || std::abs(fine - std::round(fine)) > 1e-4f || fine < 1.5f || fine > 8.5f) return bad("squares that do not fit into each other");
        if (!(std::abs(glm::dot(k.rows, k.rows) - 1) < 1e-3f)) return bad("rows without a direction");
        if (k.turns != 1 && k.turns != 2 && k.turns != 4) return bad("it cannot be turned like that");
        if (!(k.sways >= 0 && k.sways <= 4) || !(k.leans >= 0 && k.leans <= 1) || !(k.least > 0 && k.least <= kMostTall) || !(k.most > 0 && k.most <= kMostTall)) return bad("impossible numbers");
        if (!(k.lanes == 0 || (k.lanes >= 6 && k.lanes <= 100)) || (k.lanes > 0 && !there(k.first_lane, 2))) return bad("impossible lanes");
        if (k.wall > 1) return bad("impossible numbers");
    }
    return {};
}
// book-end: growth-problem

std::vector<uint8_t> growth_bytes(const GrowthMap& map)
{
    std::vector<uint8_t> out;
    const auto put = [&](const auto* from, size_t many) {
        const auto* const bytes = reinterpret_cast<const uint8_t*>(from);
        out.insert(out.end(), bytes, bytes + many * sizeof(*from));
    };
    const Head head = {kSign, map.corner, map.pieces, static_cast<uint32_t>(map.kinds.size()), static_cast<uint32_t>(map.meshes.size()),
                       static_cast<uint32_t>(map.cells.size() / (kGrowthPiece * kGrowthPiece)), static_cast<uint32_t>(map.things.size()), map.ground, static_cast<uint32_t>(map.names.size())};
    put(&head, 1);
    put(map.kinds.data(), map.kinds.size()), put(map.meshes.data(), map.meshes.size()), put(map.names.data(), map.names.size()), put(map.piece.data(), map.piece.size());
    put(map.cells.data(), map.cells.size()), put(map.tall.data(), map.tall.size()), put(map.lean.data(), map.lean.size());
    put(map.first_thing.data(), map.first_thing.size()), put(map.things.data(), map.things.size());
    return out;
}

std::string growth_parse(std::span<const uint8_t> bytes, GrowthMap& out)
{
    Head head;
    if (bytes.size() < sizeof(head)) return "it is too short";
    std::memcpy(&head, bytes.data(), sizeof(head));
    bytes = bytes.subspan(sizeof(head));
    if (head.sign != kSign) return "it is no map of what grows, or one of another version";
    if (head.pieces.x < 1 || head.pieces.y < 1 || head.pieces.x > kMostPieces || head.pieces.y > kMostPieces || head.kinds > kMostKinds || head.meshes > kMostMeshes || head.mixed > count(head.pieces) || head.things > kMostThings || head.names > kMostNames) {
        return "impossible sizes";
    }
    GrowthMap map = {.corner = head.corner, .pieces = head.pieces, .ground = head.ground};
    // Every size is known to be small now, so their sum cannot overflow.
    const auto take = [&](auto& to, size_t many) {
        const size_t size = many * sizeof(to[0]);
        if (bytes.size() < size) return false;
        to.resize(many);
        if (size > 0) std::memcpy(to.data(), bytes.data(), size);
        bytes = bytes.subspan(size);
        return true;
    };
    if (!take(map.kinds, head.kinds) || !take(map.meshes, head.meshes) || !take(map.names, head.names) || !take(map.piece, count(head.pieces)) || !take(map.cells, size_t{head.mixed} * kGrowthPiece * kGrowthPiece) ||
        !take(map.tall, count(corners(head.pieces, kTallEvery))) || !take(map.lean, count(corners(head.pieces, kLeanEvery))) ||
        !take(map.first_thing, count(head.pieces) + 1) || !take(map.things, head.things)) {
        return "it ends too early";
    }
    if (!bytes.empty()) return "there is something behind its end";
    for (const GrowthThing& t : map.things) if (t.reach > map.farthest) map.farthest = t.reach;       // growth_problem says whether it is possible
    out = std::move(map);
    return {};
}
