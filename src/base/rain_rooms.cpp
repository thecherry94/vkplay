#include "base/rain_rooms.h"

#include "base/share_work.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>

namespace {

constexpr int kLayers = 64;                     // 6.4 m: above that all is free
constexpr int kLowRoom = 6, kCrack = 2;         // layers; lower spaces, as under a bench, are not looked at; no rain through cracks
constexpr uint32_t kDirections = 16;            // of the compass
constexpr float kNoWall = 0.2f;                 // whatever keeps out less of the rain than this is none
constexpr uint64_t kMostCuts = uint64_t{1} << 25;   // half a second; the night lane needs a fourteenth of it

int layer_of(float height)                      // also for heights that are absurd, or no numbers
{
    return static_cast<int>(std::floor((height > -1e6f ? std::min(height, 1e6f) : -1e6f) / kLayer));
}
// Layers from `low` up to, not including, `high`.
uint64_t layers(int low, int high)
{
    const uint64_t below_high = high >= kLayers ? ~uint64_t{0} : (uint64_t{1} << std::max(high, 0)) - 1;
    return low >= kLayers ? 0 : below_high & (~uint64_t{0} << std::max(low, 0));
}

// ---- Where something is --------------------------------------------------------

// Which layers of a square have something in them, one bit for each. They are
// counted from the square's lowest surface, so that a scene may lie on a slope.
struct Full {
    std::vector<uint64_t> bits;
    std::vector<int> first;

    // The same, counted from another layer.
    uint64_t seen_from(int layer, size_t square) const
    {
        const int up = first[square] - layer;
        if (up >= kLayers || up <= -kLayers) return 0;
        return up >= 0 ? bits[square] << up : bits[square] >> -up;
    }
};

// book-begin: full
// Cuts a triangle along the middle of each row of squares that it crosses
// (axis 2), or of each column (axis 0), and marks what the cuts run through.
// Whoever goes from the middle of one square to the middle of the next then
// cannot slip through a wall, however thin. Returns the number of marks.
uint64_t mark(const RainMap& map, const RainTriangle& t, int axis, const std::vector<int>& first, std::vector<uint64_t>& bits)
{
    const int along = 2 - axis, rows = static_cast<int>(axis == 2 ? map.size.y : map.size.x), length = static_cast<int>(axis == 2 ? map.size.x : map.size.y);
    const auto in_squares = [&](const glm::vec3& v, int k) { return (v[k] - (k == 0 ? map.corner.x : map.corner.y)) * map.per_metre; };
    const auto [least, most] = std::minmax({in_squares(t[0], axis), in_squares(t[1], axis), in_squares(t[2], axis)});
    const int first_row = std::max(static_cast<int>(std::ceil(least - 0.5f)), 0), last_row = std::min(static_cast<int>(std::floor(most - 0.5f)), rows - 1);
    if (first_row > last_row) return 0;         // most triangles are small, and lie between two middles
    glm::vec3 p[3];                             // x and z in squares
    for (int i = 0; i < 3; ++i) p[i] = {in_squares(t[i], 0), t[i].y, in_squares(t[i], 2)};
    uint64_t marks = 0;
    for (int row = first_row; row <= last_row; ++row) {
        const float middle = static_cast<float>(row) + 0.5f;
        glm::vec2 ends[2];                      // of the cut: place along the row, height
        int found = 0;
        for (int i = 0; i < 3 && found < 2; ++i) {
            const glm::vec3 &a = p[i], &b = p[(i + 1) % 3];
            if ((a[axis] <= middle) == (b[axis] <= middle)) continue;
            ends[found++] = glm::mix(glm::vec2(a[along], a.y), glm::vec2(b[along], b.y), (middle - a[axis]) / (b[axis] - a[axis]));
        }
        if (found < 2) continue;
        if (ends[0].x > ends[1].x) std::swap(ends[0], ends[1]);
        const float slope = ends[1].x - ends[0].x > 1e-6f ? (ends[1].y - ends[0].y) / (ends[1].x - ends[0].x) : 0;
        const int from = std::max(static_cast<int>(ends[0].x), 0), to = std::min(static_cast<int>(ends[1].x), length - 1);
        for (int k = from; k <= to; ++k, ++marks) {
            const float enters = k == from ? ends[0].y : ends[0].y + slope * (static_cast<float>(k) - ends[0].x);
            const float leaves = k == to ? ends[1].y : ends[0].y + slope * (static_cast<float>(k + 1) - ends[0].x);
            const size_t square = axis == 2 ? static_cast<size_t>(row) * map.size.x + k : static_cast<size_t>(k) * map.size.x + row;
            const uint64_t cut = layers(layer_of(std::min(enters, leaves)) - first[square], layer_of(std::max(enters, leaves)) - first[square] + 1);
            // Others may be marking the same square. Most of the time all of it is marked already.
            std::atomic_ref<uint64_t> shared(bits[square]);
            if ((cut & ~shared.load(std::memory_order_relaxed)) != 0) shared.fetch_or(cut, std::memory_order_relaxed);
        }
    }
    return marks;
}
// book-end: full

bool find_full(const RainMap& map, const std::vector<float>& lowest, const RainTriangles& triangles, Full& full)
{
    // Beside the ground, where only the edge of something reaches in, the deepest place of all has to do.
    const float deepest = *std::ranges::min_element(lowest);
    full.first.resize(lowest.size());
    std::ranges::transform(lowest, full.first.begin(), [&](float height) { return layer_of(height < kNothingBelow ? height : deepest); });
    full.bits.resize(lowest.size());
    std::atomic<uint64_t> cuts[2] = {};         // along columns, along rows
    share_work(triangles.objects(), work_threads(), [&](uint32_t object) {
        const uint64_t before[2] = {cuts[0], cuts[1]};
        uint64_t own[2] = {before[0], before[1]};
        triangles.of(object, [&](const RainTriangle& t) {
            for (int i = 0; i < 2; ++i) own[i] += own[i] < kMostCuts ? mark(map, t, 2 * i, full.first, full.bits) : 0;
        });
        for (int i = 0; i < 2; ++i) cuts[i] += own[i] - before[i];
    });
    return cuts[0] < kMostCuts && cuts[1] < kMostCuts;
}

// ---- Ways out --------------------------------------------------------------------

// A line from the middle of a square outwards, from square to square, each
// entered through a side it shares with the one before.
struct Step {
    int x, z;
    float enters, leaves;       // metres from where the line begins
};
std::vector<Step> steps_towards(float turn, float per_metre)
{
    const glm::vec2 way(std::cos(turn), std::sin(turn)), each = 1.0f / glm::max(glm::abs(way), 1e-6f);
    glm::vec2 next = 0.5f * each;
    glm::ivec2 square(0);
    std::vector<Step> steps;
    for (float at = 0; at < kFarthest * per_metre;) {
        const int axis = next.x < next.y ? 0 : 1;
        at = next[axis];
        next[axis] += each[axis];
        square[axis] += way[axis] < 0 ? -1 : 1;
        steps.push_back({square.x, square.y, at / per_metre, std::min(next.x, next.y) / per_metre});
    }
    return steps;
}

// Layers without anything in them, one above the other: a room, or the air
// between a bench and an awning.
struct Space {
    int low = 0, high = 0;      // up to, not including, `high`
};
// Goes on from `was` into the next square: into the widest space there that has a layer in
// common with it. A lantern on the way then hardly matters, whether one looks
// past it above or below.
bool goes_on(uint64_t free, Space& was)
{
    const uint64_t before = layers(was.low, was.high);
    if ((free & layers(was.low - 1, was.high + 1)) == before) return true;      // nothing has changed
    Space widest;
    while (free != 0) {
        const int low = std::countr_zero(free), high = low + std::countr_one(free >> low);
        const uint64_t here = layers(low, high);
        if ((here & before) != 0 && high - low > widest.high - widest.low) widest = {low, high};
        free &= ~here;
    }
    was = widest;
    return widest.high - widest.low >= kCrack;
}

struct WayIn {
    float gust = 1.5f;          // how strong it must be, as a share of the strongest; at 1.5 none is, wherever the noise shifts the border
    float metres = 0;           // how far it carries the rain
    float lintel = 0;           // the height of what the rain must pass below
    float sill = 1e9f;          // no way in for the floor: the wall that is in the way ends here, and rain falls over it
};

// book-begin: way-in
// How rain gets to the floor of a space from one side, looked for from the
// inside. Every ceiling on the way asks for a gust that is strong enough to
// carry the rain in from below its far edge, and every wall for one that is
// not so strong that it carries the rain over the floor.
WayIn way_in(const RainMap& map, const Full& full, glm::ivec2 from, Space space, const std::vector<Step>& steps, float farthest)
{
    const size_t start = static_cast<size_t>(from.y) * map.size.x + from.x;
    const int first = full.first[start], floor = space.low;
    const float roof = map.squares[start].height;
    const auto top = [&](const Space& s) { return s.high >= kLayers ? roof : std::min(static_cast<float>(first + s.high) * kLayer, roof); };
    const float low = static_cast<float>(first + floor) * kLayer, half = 0.5f / map.per_metre;
    WayIn in = {.gust = half / rain_reach(top(space) - low), .metres = half, .lintel = top(space)};
    float strongest = 1e9f;
    int wall = floor;
    for (const Step& step : steps) {
        const int x = from.x + step.x, z = from.y + step.z;
        if (x < 0 || z < 0 || x >= static_cast<int>(map.size.x) || z >= static_cast<int>(map.size.y) || step.enters > farthest) return {};
        const size_t square = static_cast<size_t>(z) * map.size.x + x;
        if (!goes_on(~full.seen_from(first, square), space)) return {};
        wall = std::max(wall, space.low);
        const float sill = static_cast<float>(first + wall - 1) * kLayer;       // the wall ends in the layer above this
        if (space.low > floor) strongest = std::min(strongest, step.enters / (0.12f * std::max(static_cast<float>(space.low - 1 - floor) * kLayer, 0.01f)));
        if (layer_of(map.squares[square].height) - first + 1 < space.high) {        // the open air
            if (in.gust <= strongest) return in;
            const bool falls_over = step.enters < rain_reach(in.lintel - sill);
            return {.sill = falls_over ? sill : 1e9f};
        }
        const float gust = step.leaves / rain_reach(top(space) - low);
        if (gust > in.gust) in = {.gust = gust, .metres = step.leaves, .lintel = top(space)};
    }
    return {};
}
// book-end: way-in

RainSquare below_lintel(const WayIn& in)
{
    return {.height = in.lintel, .shelter = static_cast<uint16_t>(std::lround(std::min(in.metres / kFarthest, 1.0f) * 65535.0f))};
}
// `lid` for so many steps below the roof.
uint8_t lid_at(float steps) { return static_cast<uint8_t>(std::clamp(steps, 0.0f, 127.0f)); }

enum class Found : uint8_t { Nothing, Wall, Room };     // Wall: the square is full of it

// book-begin: rooms
// Goes up from the lowest space of a square to the first that rain gets into.
// All below that is indoors. If it is the lowest one already, where people
// walk, what is above is left to the roof.
Found look_around(RainMap& map, const Full& full, glm::ivec2 at, const std::vector<std::vector<Step>>& compass)
{
    const size_t number = static_cast<size_t>(at.y) * map.size.x + at.x;
    RainSquare& square = map.squares[number];
    const int first = full.first[number];
    const auto height = [&](int layer) { return layer >= kLayers ? square.height : std::min(static_cast<float>(first + layer) * kLayer, square.height); };
    // Safely below the layer in which something ends: what lies on top of it is not indoors.
    const auto indoors_below = [&](float top) { return static_cast<uint8_t>(lid_at(std::ceil((square.height - top) / kLayer + 0.01f)) | kIndoors); };
    uint64_t free = ~full.bits[number] & layers(0, layer_of(square.height) - first);
    Found found = Found::Wall;
    while (free != 0) {
        const int low = std::countr_zero(free), high = low + std::countr_one(free >> low);
        free &= ~layers(low, high);
        if (high - low < (found == Found::Wall ? kLowRoom : kCrack)) continue;
        const float floor = height(low), farthest = 1.5f * rain_reach(height(high) - floor), below_roof = rain_blown_in(square, floor);
        WayIn best;
        float sill = best.sill;
        for (const std::vector<Step>& steps : compass) {
            const WayIn in = way_in(map, full, at, {low, high}, steps, farthest);
            sill = std::min(sill, in.sill);
            if (in.gust >= best.gust) continue;
            best = in;
            if (found == Found::Room) {
                square.lid = indoors_below(height(low - 1));
                return found;
            }
            // Nearly as much as if there were only the roof: no wall, only things that stand or hang about.
            if (rain_blown_in(below_lintel(best), floor) >= below_roof - kNoWall) return Found::Nothing;
        }
        if (best.gust < WayIn().gust) {
            square.shelter = below_lintel(best).shelter;
            square.lid = lid_at(std::round((square.height - best.lintel) / kLayer));
            return Found::Nothing;
        }
        found = Found::Room;
        if (sill < height(high)) {
            square.lid = indoors_below(sill);
            return found;
        }
    }
    if (found == Found::Room) square.lid = kIndoors;    // up to the roof
    return found;
}
// book-end: rooms

}   // namespace

bool rain_find_rooms(RainMap& map, const std::vector<float>& lowest, const RainTriangles& triangles)
{
    Full full;
    if (!find_full(map, lowest, triangles, full)) return false;
    // The four axes first: along those walls usually stand, and whoever finds the open air early is done.
    std::vector<std::vector<Step>> compass;
    for (uint32_t i = 0; i < kDirections; ++i) compass.push_back(steps_towards(6.2831853f / kDirections * static_cast<float>(i % 4 * 4 + i / 4), map.per_metre));
    std::vector<Found> found(map.squares.size());
    share_work(map.size.y, work_threads(), [&](uint32_t z) {
        for (uint32_t x = 0; x < map.size.x; ++x) {
            const size_t square = size_t{z} * map.size.x + x;
            const float floor = static_cast<float>(full.first[square]) * kLayer;
            // Most squares lie in the open, or so deep under a roof that no gust gets there.
            const bool dry = map.squares[square].height > floor + kLayer && rain_blown_in(map.squares[square], floor, -0.5f) == 0;
            if (map.squares[square].shelter < 65535) found[square] = dry ? Found::Room : look_around(map, full, {x, z}, compass);
        }
    });
    // A square full of wall belongs to the rain if there is any beside it, otherwise to the room.
    for (uint32_t z = 1; z + 1 < map.size.y; ++z) {
        for (uint32_t x = 1; x + 1 < map.size.x; ++x) {
            const size_t square = size_t{z} * map.size.x + x;
            if (found[square] != Found::Wall || map.squares[square].shelter == 65535) continue;
            bool room = false, rains = false;
            for (int i = 0; i < 9; ++i) {
                const size_t beside = square + (i % 3 - 1) + (i / 3 - 1) * static_cast<ptrdiff_t>(map.size.x);
                room = room || found[beside] == Found::Room;
                rains = rains || found[beside] == Found::Nothing;
            }
            if (room && !rains) map.squares[square].lid = kIndoors;
        }
    }
    return true;
}
