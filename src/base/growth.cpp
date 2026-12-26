#include "base/growth.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kHangsOver = 0.25f;

uint64_t scrambled(uint64_t x)
{
    x = (x ^ (x >> 33)) * 0xff51afd7ed558ccdull;
    x = (x ^ (x >> 33)) * 0xc4ceb9fe1a85ec53ull;
    return x ^ (x >> 33);
}

// Grid, size, and the square's number along both axes of the grid.
uint64_t place_of(size_t grid, int size, glm::ivec2 cell)
{
    constexpr int kMiddle = 1 << 27;
    return static_cast<uint64_t>(grid) << 58 | static_cast<uint64_t>(size) << 56 | static_cast<uint64_t>(cell.x + kMiddle) << 28 | static_cast<uint64_t>(cell.y + kMiddle);
}

// Whoever looks at squares of one grid. Places are in its own axes: along the rows and across them.
struct Chooser {
    const GrowthMap& map;
    const GrowthGrid& grid;
    size_t number;
    glm::vec2 eye;
    const GrowthReach& reach;
    std::vector<GrownSquare>& out;
    int mistake;

    glm::vec2 world(glm::vec2 in) const { return grid.rows * in.x + glm::vec2(-grid.rows.y, grid.rows.x) * in.y; }

    // book-begin: growth-fits
    // Whether a larger square may stand there. Its middle must be its own, and all the rest of it as well: over a road or a bed nothing may hang. Only where nobody is close enough
    // to see it may it reach into what grows beside it, and with `bare`, a share of itself, over ground where nothing does.
    bool fits(glm::vec2 middle, float metres, bool far_away, float bare = 0) const
    {
        const uint32_t own = growth_at(map, world(middle));
        if (!grid.has[own]) return false;
        if (mistake == kBreakOverRoads) return true;
        const uint32_t family = map.kinds[own - 1].family;
        const int n = static_cast<int>(std::ceil(metres));
        if (alone(middle, metres, own)) return true;
        int others = 0, nothing = 0;
        for (int j = 0; j < n; ++j) {
            for (int i = 0; i < n; ++i) {
                const uint32_t what = growth_at(map, world(middle + metres * ((glm::vec2(i, j) + 0.5f) / static_cast<float>(n) - 0.5f)));
                if (what == own || (what != 0 && grid.has[what] && map.kinds[what - 1].family == family)) continue;
                if (!far_away || (what == 0 && static_cast<float>(++nothing) > bare * static_cast<float>(n * n))) return false;
                ++others;
            }
        }
        return 2 * others < n * n;
    }
    // book-end: growth-fits

    // Quickly asked: whether it lies in pieces of the map in which nothing else grows.
    bool alone(glm::vec2 middle, float metres, uint32_t own) const
    {
        const glm::vec2 at = world(middle) - glm::vec2(map.corner);
        const glm::ivec2 low = glm::ivec2(glm::floor((at - 0.72f * metres) / static_cast<float>(kGrowthPiece))), high = glm::ivec2(glm::floor((at + 0.72f * metres) / static_cast<float>(kGrowthPiece)));
        if (low.x < 0 || low.y < 0 || high.x >= map.pieces.x || high.y >= map.pieces.y) return false;
        for (int z = low.y; z <= high.y; ++z) for (int x = low.x; x <= high.x; ++x) if (map.piece[static_cast<size_t>(z) * static_cast<size_t>(map.pieces.x) + static_cast<size_t>(x)] != own) return false;
        return true;
    }

    void put(int size, glm::vec2 middle) const
    {
        const glm::vec2 at = world(middle);
        const uint32_t what = growth_at(map, at);
        if (!grid.has[what]) return;
        const GrowthKind& kind = map.kinds[what - 1];
        const uint64_t place = place_of(number, size, glm::ivec2(glm::floor(middle / grid.metres[size]))), any = scrambled(mistake == kBreakOtherBlades ? place + out.size() : place);
        GrownSquare square = {.place = place, .at = at, .kind = static_cast<uint8_t>(what - 1), .size = static_cast<uint8_t>(size)};
        square.quarters = static_cast<uint8_t>(kind.turns == 4 ? any % 4 : kind.turns == 2 ? 2 * (any % 2) : 0);
        const GrowthKind::Size& of = kind.sizes[size];
        square.mesh = map.meshes[of.first + (any >> 8) % of.count];
        if (size == 0 && kind.lanes > 0) {
            // Wheels run half a metre and a metre and a half to both sides of the middle of a lane.
            const float across = middle.y - kind.lanes * std::round(middle.y / kind.lanes), aside = std::abs(across);
            const bool inner = std::abs(aside - 0.5f) < 0.1f, outer = std::abs(aside - 1.5f) < 0.1f;
            if (inner || outer) square.mesh = map.meshes[kind.first_lane + (outer ? 1 : 0)], square.quarters = across < 0 ? 2 : 0;
        }
        out.push_back(square);
    }

    // book-begin: growth-squares
    void choose() const
    {
        const float large = grid.metres[2], middle = grid.metres[1], fine = grid.metres[0];
        const int parts = static_cast<int>(std::lround(middle / fine));
        const glm::vec2 own(glm::dot(eye, grid.rows), glm::dot(eye, glm::vec2(-grid.rows.y, grid.rows.x)));
        const glm::ivec2 low = glm::ivec2(glm::floor((own - reach.far) / large)), high = glm::ivec2(glm::floor((own + reach.far) / large));
        for (int z = low.y; z <= high.y; ++z) {
            for (int x = low.x; x <= high.x; ++x) {
                const glm::vec2 at = (glm::vec2(x, z) + 0.5f) * large;
                const float away = glm::distance(at, own);
                if (away > reach.far) continue;
                if (away > reach.middle && fits(at, large, true)) {
                    put(2, at);
                    if (mistake != kBreakGrowsTwice) continue;
                }
                for (const glm::vec2 side : {glm::vec2(-1, -1), {1, -1}, {-1, 1}, {1, 1}}) {
                    const glm::vec2 quarter = at + side * (middle / 2);
                    const float from = glm::distance(quarter, own);
                    if (from > reach.fine && fits(quarter, middle, from > reach.middle, kHangsOver)) {
                        put(1, quarter);
                        continue;
                    }
                    // Far away an edge may end up to three metres too early: what the land is painted with has the same colour.
                    if (from > reach.middle && mistake != kBreakGrowsTwice) continue;
                    for (int j = 0; j < parts; ++j) for (int i = 0; i < parts; ++i) put(0, quarter + fine * (glm::vec2(i, j) + 0.5f) - middle / 2);
                }
            }
        }
    }
    // book-end: growth-squares
};

constexpr uint64_t kThings = uint64_t{1} << 63;
const GrowthThing& thing_of(const GrowthMap& map, const GrownSquare& square) { return map.things[square.place & ~kThings]; }

void choose_things(const GrowthMap& map, glm::vec2 eye, std::vector<GrownSquare>& out)
{
    if (map.things.empty()) return;
    const glm::vec2 at = eye - glm::vec2(map.corner);
    const glm::ivec2 low = glm::max(glm::ivec2(glm::floor((at - map.farthest) / static_cast<float>(kGrowthPiece))), 0), high = glm::min(glm::ivec2(glm::floor((at + map.farthest) / static_cast<float>(kGrowthPiece))), map.pieces - 1);
    for (int z = low.y; z <= high.y; ++z) {
        for (int x = low.x; x <= high.x; ++x) {
            const size_t piece = static_cast<size_t>(z) * static_cast<size_t>(map.pieces.x) + static_cast<size_t>(x);
            for (uint32_t i = map.first_thing[piece]; i < map.first_thing[piece + 1]; ++i) {
                const GrowthThing& t = map.things[i];
                const glm::vec2 stands(t.rows[0].w, t.rows[2].w);
                if (glm::distance(stands, eye) < t.reach) out.push_back({.place = kThings | i, .at = stands, .mesh = map.meshes[t.mesh], .kind = kSmallThing});
            }
        }
    }
}

}   // namespace

float growth_sways(const GrowthMap& map, const GrownSquare& square) { return square.kind == kSmallThing ? thing_of(map, square).sways : map.kinds[square.kind].sways; }

std::vector<GrowthGrid> growth_grids(const GrowthMap& map)
{
    std::vector<GrowthGrid> grids;
    for (size_t i = 0; i < map.kinds.size(); ++i) {
        const GrowthKind& kind = map.kinds[i];
        const auto same = [&](const GrowthGrid& g) { return g.rows == kind.rows && g.metres[0] == kind.sizes[0].metres && g.metres[1] == kind.sizes[1].metres && g.metres[2] == kind.sizes[2].metres; };
        auto on = std::ranges::find_if(grids, same);
        if (on == grids.end()) {
            grids.push_back({.rows = kind.rows, .metres = {kind.sizes[0].metres, kind.sizes[1].metres, kind.sizes[2].metres}, .has = std::vector<uint8_t>(map.kinds.size() + 1, 0)});
            on = grids.end() - 1;
        }
        on->has[i + 1] = 1;
    }
    return grids;
}

void growth_squares(const GrowthMap& map, const std::vector<GrowthGrid>& grids, glm::vec2 eye, const GrowthReach& reach, std::vector<GrownSquare>& out, int mistake)
{
    out.clear();
    if (map.empty()) return;
    for (size_t i = 0; i < grids.size(); ++i) Chooser{map, grids[i], i, eye, reach, out, mistake}.choose();
    choose_things(map, eye, out);
    std::ranges::sort(out, {}, &GrownSquare::place);
}

GrowthChange growth_change(const std::vector<GrownSquare>& before, const std::vector<GrownSquare>& after)
{
    GrowthChange change;
    size_t b = 0, a = 0;
    while (b < before.size() || a < after.size()) {
        if (a == after.size() || (b < before.size() && before[b].place < after[a].place)) change.goes.push_back(static_cast<uint32_t>(b++));
        else if (b == before.size() || after[a].place < before[b].place) change.comes.push_back(static_cast<uint32_t>(a++));
        else ++a, ++b;
    }
    return change;
}

glm::vec2 growth_step(glm::vec2 last, glm::vec2 eye, float metres_a_second)
{
    // On a grid, so that two who come to the same place from different sides see the same; and only once the eye has really left the last one, or somebody who
    // stands on a border would change a whole ring of squares with every breath.
    const float step = std::max(0.5f, std::exp2(std::ceil(std::log2(std::max(metres_a_second, 0.0f) * 0.1f + 1e-6f))));
    if (glm::distance(last, eye) <= step) return last;
    return glm::round(eye / 0.5f) * 0.5f;
}

glm::mat4 growth_stands(const GrowthMap& map, const GrownSquare& square, const std::function<float(glm::vec2)>& ground, int mistake)
{
    if (square.kind == kSmallThing) {
        const glm::vec4* const r = thing_of(map, square).rows;
        return glm::transpose(glm::mat4(r[0], r[1], r[2], glm::vec4(0, 0, 0, 1)));
    }
    const GrowthKind& kind = map.kinds[square.kind];
    const float half = kind.sizes[square.size].metres / 2;
    const glm::vec2 lean = kind.leans * growth_lean(map, square.at);
    const float tall = glm::mix(kind.least, kind.most, growth_tall(map, square.at));
    glm::vec2 slope(0);
    if (mistake != kBreakGrowsLevel) {
        slope = {ground(square.at + glm::vec2(half, 0)) - ground(square.at - glm::vec2(half, 0)), ground(square.at + glm::vec2(0, half)) - ground(square.at - glm::vec2(0, half))};
        slope /= 2 * half;
    }
    // Its X axis along the rows, then on by quarters; Z is to the right of it, seen from above.
    glm::vec2 x = kind.rows;
    for (int i = 0; i < square.quarters; ++i) x = {x.y, -x.x};
    const glm::vec2 z(-x.y, x.x);
    return {glm::vec4(x.x, glm::dot(slope, x), x.y, 0), glm::vec4(lean.x * tall, tall, lean.y * tall, 0), glm::vec4(z.x, glm::dot(slope, z), z.y, 0),
            glm::vec4(square.at.x, ground(square.at), square.at.y, 1)};
}
