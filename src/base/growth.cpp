#include "base/growth.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kHangsOver = 0.25f;
constexpr float kGroundCell = 8;             // metres
constexpr uint32_t kFewTriangles = 24, kFineParts = 32, kFineCells = 1u << 31;       // a cell with more than a few triangles is cut into 32 by 32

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
    // Whether corn and something else meet there. The front of a field is dark or bright, and grass stands before it: if either ends in another place, or lets more light through, one sees it from further away.
    // So both stay as they are up to GrowthReach::middle.
    bool at_a_wall(glm::vec2 middle, float metres) const
    {
        const auto wall = [&](uint32_t what) { return what != 0 && map.kinds[what - 1].wall != 0; };
        const uint32_t own = growth_at(map, world(middle));
        if (alone(middle, metres, own)) return false;
        bool some = false, others = false;
        const int n = static_cast<int>(std::ceil(metres));
        for (int j = 0; j < n; ++j) {
            for (int i = 0; i < n; ++i) {
                const uint32_t what = growth_at(map, world(middle + metres * ((glm::vec2(i, j) + 0.5f) / static_cast<float>(n) - 0.5f)));
                some = some || wall(what), others = others || !wall(what);
            }
        }
        return some && others;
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
        // Or a lane runs along one edge of every square of the second size: it has to be the right one.
        if (size == 1 && kind.lanes == 2 * grid.metres[1]) square.quarters = middle.y - kind.lanes * std::round(middle.y / kind.lanes) < 0 ? 2 : 0;
        out.push_back(square);
    }

    // book-begin: growth-squares
    void choose() const
    {
        const float large = grid.metres[2], middle = grid.metres[1], fine = grid.metres[0], edges = 0.5f * (reach.fine + reach.middle);
        const int parts = static_cast<int>(std::lround(middle / fine));
        const glm::vec2 own(glm::dot(eye, grid.rows), glm::dot(eye, glm::vec2(-grid.rows.y, grid.rows.x)));
        const glm::ivec2 low = glm::ivec2(glm::floor((own - reach.last) / large)), high = glm::ivec2(glm::floor((own + reach.last) / large));
        for (int z = low.y; z <= high.y; ++z) {
            for (int x = low.x; x <= high.x; ++x) {
                const glm::vec2 at = (glm::vec2(x, z) + 0.5f) * large;
                const float away = glm::distance(at, own);
                if (away > reach.last) continue;
                if (away > reach.middle && fits(at, large, true)) {
                    put(2, at);
                    if (mistake != kBreakGrowsTwice) continue;
                }
                for (const glm::vec2 side : {glm::vec2(-1, -1), {1, -1}, {-1, 1}, {1, 1}}) {
                    const glm::vec2 quarter = at + side * (middle / 2);
                    const float from = glm::distance(quarter, own);
                    const bool wall = from > reach.fine && from < reach.middle && at_a_wall(quarter, middle + 2), coarse = from > edges && !wall;
                    if (from > reach.fine && !wall && fits(quarter, middle, coarse, kHangsOver)) {
                        put(1, quarter);
                        continue;
                    }
                    // Not close by an edge may end up to three metres too early: what the land is painted with has the same colour.
                    if (coarse && mistake != kBreakGrowsTwice) continue;
                    for (int j = 0; j < parts; ++j) for (int i = 0; i < parts; ++i) put(0, quarter + fine * (glm::vec2(i, j) + 0.5f) - middle / 2);
                }
            }
        }
    }
    // book-end: growth-squares
};

constexpr uint64_t kThings = uint64_t{1} << 63;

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

const GrowthThing& growth_thing(const GrowthMap& map, const GrownSquare& square) { return map.things[square.place & ~kThings]; }
float growth_sways(const GrowthMap& map, const GrownSquare& square) { return square.kind == kSmallThing ? growth_thing(map, square).sways : map.kinds[square.kind].sways; }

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

GrowthReach growth_from_above(const GrowthReach& reach, float above)
{
    constexpr float kStep = 8;
    const float high = kStep * std::floor(std::max(above, 0.0f) / kStep);
    const auto nearer = [&](float metres, float by) { return std::sqrt(std::max(metres * metres - by * by, 0.0f)); };
    return high > kStep ? GrowthReach{nearer(reach.fine, 2 * high), nearer(reach.middle, 2 * high), nearer(reach.last, high)} : reach;
}

glm::vec2 growth_step(glm::vec2 last, glm::vec2 eye, float metres_a_second)
{
    // On a grid, so that two who come to the same place from different sides see the same; and only once the eye has really left the last one, or somebody who
    // stands on a border would change a whole ring of squares with every breath.
    const float step = std::max(0.5f, std::exp2(std::ceil(std::log2(std::max(metres_a_second, 0.0f) * 0.1f + 1e-6f))));
    if (glm::distance(last, eye) <= step) return last;
    return glm::round(eye / 0.5f) * 0.5f;
}

// book-begin: growth-ground
float GrowthGround::operator()(glm::vec2 at) const
{
    const glm::vec2 in = (at - corner) / kGroundCell, cell = glm::floor(in);
    if (!(cell.x >= 0 && cell.y >= 0 && cell.x < static_cast<float>(cells.x) && cell.y < static_cast<float>(cells.y))) return 0;
    uint32_t c = number[static_cast<size_t>(cell.y) * static_cast<size_t>(cells.x) + static_cast<size_t>(cell.x)];
    if (c >= kFineCells) {                                          // many small triangles: beside a track, in a yard
        const glm::uvec2 part = glm::min(glm::uvec2((in - cell) * static_cast<float>(kFineParts)), glm::uvec2(kFineParts - 1));
        c = c - kFineCells + part.y * kFineParts + part.x;
    }
    float highest = -INFINITY;
    for (uint32_t i = first[c]; i < first[c + 1]; ++i) {
        const glm::vec3 *const t = &corners[size_t{in_cell[i]} * 3], a = t[1] - t[0], b = t[2] - t[0];
        const glm::vec2 p = at - glm::vec2(t[0].x, t[0].z);
        const float area = a.x * b.z - a.z * b.x, u = (p.x * b.z - p.y * b.x) / area, v = (a.x * p.y - a.z * p.x) / area;
        if (u >= -1e-4f && v >= -1e-4f && u + v <= 1 + 2e-4f) highest = std::max(highest, t[0].y + u * a.y + v * b.y);
    }
    return std::isfinite(highest) ? highest : 0;
}

GrowthGround growth_ground(const GrowthMap& map, const ModelData& data, uint32_t mesh, const glm::mat4& place)
{
    GrowthGround ground = {.corner = glm::vec2(map.corner), .cells = map.pieces * (kGrowthPiece / static_cast<int>(kGroundCell))};
    // The box of a triangle, in cells and from the corner of the map; f(x, z) for each cell of `parts` in a large one that it touches.
    const auto each = [&](const glm::vec3* t, float parts, glm::ivec2 low, glm::ivec2 high, const auto& f) {
        const glm::vec2 a(t[0].x, t[0].z), b(t[1].x, t[1].z), c(t[2].x, t[2].z);
        const glm::vec2 from = glm::floor((glm::min(a, glm::min(b, c)) - ground.corner) / kGroundCell * parts), to = glm::floor((glm::max(a, glm::max(b, c)) - ground.corner) / kGroundCell * parts);
        const glm::ivec2 begin = glm::ivec2(glm::clamp(from, glm::vec2(low), glm::vec2(high))), end = glm::ivec2(glm::clamp(to, glm::vec2(low - 1), glm::vec2(high - 1)));
        for (int z = begin.y; z <= end.y; ++z) for (int x = begin.x; x <= end.x; ++x) f(x, z);
    };
    const auto cell = [&](int x, int z) { return static_cast<size_t>(z) * static_cast<size_t>(ground.cells.x) + static_cast<size_t>(x); };
    std::vector<uint32_t> many(static_cast<size_t>(ground.cells.x) * static_cast<size_t>(ground.cells.y), 0);
    for (uint32_t p = 0; p < data.meshes[mesh].primitive_count; ++p) {
        const Primitive& part = data.primitives[data.meshes[mesh].first_primitive + p];
        for (uint32_t i = 0; i + 2 < part.index_count; i += 3) {
            glm::vec3 c[3];
            for (uint32_t k = 0; k < 3; ++k) c[k] = place * glm::vec4(data.vertices[part.first_vertex + data.indices[part.first_index + i + k]].position, 1);
            const glm::vec3 a = c[1] - c[0], b = c[2] - c[0];
            if (!(std::abs(a.x * b.z - a.z * b.x) > 1e-6f)) continue;         // it stands upright
            bool inside = false;
            each(c, 1, {0, 0}, ground.cells, [&](int x, int z) { inside = true, ++many[cell(x, z)]; });
            if (inside) ground.corners.insert(ground.corners.end(), c, c + 3);
        }
    }
    uint32_t lists = 0;
    for (const uint32_t n : many) {
        ground.number.push_back(n > kFewTriangles ? kFineCells + lists : lists);
        lists += n > kFewTriangles ? kFineParts * kFineParts : 1;
    }
    // Twice: how many there are in each list, and then which.
    ground.first.assign(size_t{lists} + 1, 0);
    std::vector<uint32_t> next;
    for (const bool counts : {true, false}) {
        for (size_t t = 0; t < ground.corners.size() / 3; ++t) {
            const auto put = [&](uint32_t list) { if (counts) ++ground.first[list + 1]; else ground.in_cell[next[list]++] = static_cast<uint32_t>(t); };
            each(&ground.corners[t * 3], 1, {0, 0}, ground.cells, [&](int x, int z) {
                const uint32_t list = ground.number[cell(x, z)];
                if (list < kFineCells) return put(list);
                const glm::ivec2 low = glm::ivec2(x, z) * static_cast<int>(kFineParts);
                each(&ground.corners[t * 3], static_cast<float>(kFineParts), low, low + static_cast<int>(kFineParts), [&](int i, int j) { put(list - kFineCells + static_cast<uint32_t>(j - low.y) * kFineParts + static_cast<uint32_t>(i - low.x)); });
            });
        }
        if (!counts) break;
        for (size_t c = 1; c < ground.first.size(); ++c) ground.first[c] += ground.first[c - 1];
        ground.in_cell.resize(ground.first.back());
        next.assign(ground.first.begin(), ground.first.end() - 1);
    }
    return ground;
}
// book-end: growth-ground

glm::mat4 growth_upright(const GrowthMap& map, const GrownSquare& square, float height, glm::vec2 slope)
{
    if (square.kind == kSmallThing) {
        const glm::vec4* const r = growth_thing(map, square).rows;
        return glm::transpose(glm::mat4(r[0], r[1], r[2], glm::vec4(0, 0, 0, 1)));
    }
    const GrowthKind& kind = map.kinds[square.kind];
    const glm::vec2 lean = kind.leans * growth_lean(map, square.at);
    const float tall = glm::mix(kind.least, kind.most, growth_tall(map, square.at));
    // Its X axis along the rows, then on by quarters; Z is to the right of it, seen from above.
    glm::vec2 x = kind.rows;
    for (int i = 0; i < square.quarters; ++i) x = {x.y, -x.x};
    const glm::vec2 z(-x.y, x.x);
    return {glm::vec4(x.x, glm::dot(slope, x), x.y, 0), glm::vec4(lean.x * tall, tall, lean.y * tall, 0), glm::vec4(z.x, glm::dot(slope, z), z.y, 0), glm::vec4(square.at.x, height, square.at.y, 1)};
}
