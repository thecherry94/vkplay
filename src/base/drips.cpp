#include "base/drips.h"

#include "base/share_work.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include <queue>
#include <tuple>

namespace {

constexpr float kFalls = 0.4f;              // metres to the next lower thing: less is a step, over which water runs
constexpr float kSameRoof = 0.3f;           // from one square to the next; more is another roof, or a wall
constexpr float kThickest = 0.35f;          // of a roof with air below
constexpr float kClings = 0.05f;            // so far from a wall a drop must let go, or it runs down the wall instead
constexpr float kGathers = 0.13f;           // so far along an edge water runs together into one string of drops
constexpr float kLeast = 0.03f;             // square metres that must feed a place: wires, boxes and handles hardly drip
// 40 mm of rain in an hour on a square metre are 11 cm3 in a second: 170 drops of
// 5 mm. No eye can count them; a third is shown, and never more than
// kMostDropsPerSecond from one place.
constexpr float kDropsPerArea = 60.0f;      // per second and square metre, before the limit
constexpr size_t kMostPlaces = 20000;       // the best fed ones; the night lane has 900
constexpr size_t kNowhere = SIZE_MAX;

struct Flow {
    std::vector<float> area;                // square metres whose rain arrives in each square, its own included
    std::vector<size_t> falls;              // squares that have no other way for it than over an edge
};

// book-begin: flow
// How rain runs off. First every place where water could stand is filled up: from
// the edges inwards, always going on from the lowest square reached so far, and
// among equals from the one closest to its edge. (Barnes, Lehman and Mulla,
// "Priority-flood", 2014.) Then each square hands its water to the neighbour to which
// it falls off most steeply; where all is level, to the one from which it was reached.
Flow run_off(const RainMap& map)
{
    const int wide = static_cast<int>(map.size.x), high = static_cast<int>(map.size.y);
    const auto height = [&](size_t square) { return map.squares[square].height; };
    const auto around = [&](size_t square, const auto& ask) {       // the eight neighbours, and how many squares away
        const int x = static_cast<int>(square) % wide, z = static_cast<int>(square) / wide;
        for (int k = 0; k < 9; ++k) {
            const int at_x = x + k % 3 - 1, at_z = z + k / 3 - 1;
            if (k != 4 && at_x >= 0 && at_z >= 0 && at_x < wide && at_z < high) ask(static_cast<size_t>(at_z) * map.size.x + at_x, k % 2 == 1 ? 1.0f : 1.4142f);
        }
    };
    constexpr float kDry = 1e9f;
    std::vector<float> level(map.squares.size(), kDry);             // of the water
    std::vector<size_t> back(map.squares.size(), kNowhere), order;
    using Next = std::tuple<float, float, size_t>;                  // level, squares from the edge, which one
    std::priority_queue<Next, std::vector<Next>, std::greater<>> next;
    for (size_t i = 0; i < map.squares.size(); ++i) {
        bool edge = false;
        around(i, [&](size_t other, float away) { edge = edge || (away == 1 && height(other) > kNoGround && height(i) - height(other) > kFalls); });
        if (!edge) continue;
        level[i] = height(i);
        next.push({level[i], 0.0f, i});
    }
    while (!next.empty()) {
        const auto [at, way, square] = next.top();
        next.pop();
        order.push_back(square);
        around(square, [&, at = at, way = way, square = square](size_t other, float away) {
            if (level[other] != kDry || std::abs(height(other) - height(square)) > kSameRoof) return;
            level[other] = std::max(at, height(other));
            back[other] = square;
            next.push({level[other], way + away, other});
        });
    }
    Flow flow = {.area = std::vector<float>(map.squares.size(), 1 / (map.per_metre * map.per_metre)), .falls = {}};
    // Who gives comes later in this order than who takes.
    for (size_t i = order.size(); i-- > 0;) {
        const size_t square = order[i];
        size_t to = back[square];
        float steepest = 0.001f;            // metres per square; less counts as level
        around(square, [&](size_t other, float away) {
            const float falls = (level[square] - level[other]) / away;
            if (falls <= steepest || std::abs(height(other) - height(square)) > kSameRoof) return;
            steepest = falls;
            to = other;
        });
        if (to == kNowhere) flow.falls.push_back(square);
        else flow.area[to] += flow.area[square];
    }
    return flow;
}
// book-end: flow

// ---- Where exactly the edge is -------------------------------------------------------

using Triangle = RainTriangle;

// What lies above each other at one place: heights, from the top down, and whether they face up.
struct Surface {
    float height;
    bool up;
};
std::vector<Surface> surfaces_at(std::span<const Triangle> triangles, glm::vec2 at)
{
    std::vector<Surface> found;
    for (const Triangle& t : triangles) {
        const glm::vec2 a(t[0].x, t[0].z), b = glm::vec2(t[1].x, t[1].z) - a, c = glm::vec2(t[2].x, t[2].z) - a, p = at - a;
        const float area = b.x * c.y - b.y * c.x;
        if (std::abs(area) < 1e-10f) continue;
        const float u = (p.x * c.y - p.y * c.x) / area, v = (b.x * p.y - b.y * p.x) / area;
        if (u < 0 || v < 0 || u + v > 1) continue;
        found.push_back({t[0].y + u * (t[1].y - t[0].y) + v * (t[2].y - t[0].y), area < 0});
    }
    std::sort(found.begin(), found.end(), [](const Surface& x, const Surface& y) { return x.height > y.height; });
    return found;
}

// book-begin: underside
// The lowest point of what one sees on top: a roof with all that is fixed close below
// it, such as boards and rafters.
float underside(std::span<const Surface> surfaces)
{
    const float top = surfaces[0].height;
    float height = top;
    for (size_t i = 0; i + 1 < surfaces.size(); ++i) {
        const Surface &above = surfaces[i], &below = surfaces[i + 1];
        const bool solid = above.up && !below.up;
        if ((!solid && above.height - below.height > 0.05f) || top - below.height > kThickest) break;
        height = below.height;
    }
    return height;
}
// How far behind a place something stands, looking from there towards the roof; more
// than kClings: nothing does.
float stands_behind(std::span<const Triangle> triangles, glm::vec3 from, glm::vec2 out)
{
    const glm::vec3 way = {-out.x, 0, -out.y};
    float closest = 1;
    for (const Triangle& t : triangles) {
        const glm::vec3 a = t[1] - t[0], b = t[2] - t[0], n = glm::cross(a, b);
        const float towards = glm::dot(n, way), away = glm::dot(n, t[0] - from) / towards;
        if (std::abs(towards) < 1e-9f || !(away >= 0 && away < closest)) continue;
        const glm::vec3 p = from + away * way - t[0];
        const float size = glm::dot(n, n), u = glm::dot(glm::cross(p, b), n) / size, v = glm::dot(glm::cross(a, p), n) / size;
        if (u >= 0 && v >= 0 && u + v <= 1) closest = away;
    }
    return closest;
}
// Water runs down what stands just behind the edge, and falls from its lower end: from
// the board at the front of an awning, for instance. False: that is a wall.
bool lets_go(std::span<const Triangle> triangles, glm::vec3& from, glm::vec2 out)
{
    constexpr float kStep = 0.01f;
    glm::vec3 at = from;
    for (float lower = kStep; lower < kThickest; lower += kStep) {
        const float behind = stands_behind(triangles, from - glm::vec3(0, lower, 0), out);
        if (behind > kClings) {
            from = at;
            return true;
        }
        at = from - glm::vec3(0, lower, 0) - glm::vec3(out.x, 0, out.y) * std::max(behind - 0.004f, 0.0f);
    }
    return false;
}
// book-end: underside

struct Place {
    size_t square;
    float area;
    glm::vec2 out;                          // away from the roof
    std::vector<Triangle> triangles;        // of everything around
};

glm::vec2 middle(const RainMap& map, size_t square)
{
    return map.corner + (glm::vec2(square % map.size.x, square / map.size.x) + 0.5f) / map.per_metre;
}

// book-begin: find-triangles
// The map only knows to a square where the edge is. The triangles around know it exactly.
// Each place gets those that come closer to the middle of its square than anybody will
// look: 10 cm outwards, or 5 cm back. In the order of the model, whoever finds them.
void find_triangles(const ModelData& data, const RainMap& map, std::vector<Place>& places, uint32_t mistake)
{
    constexpr float kLooks = 0.12f;
    const int wide = static_cast<int>(map.size.x), high = static_cast<int>(map.size.y);
    const auto square_of = [&](float at, float corner, int count) { return std::clamp(static_cast<int>(std::floor((at - corner) * map.per_metre)), 0, count - 1); };
    struct Area {
        glm::vec2 least, most;
        glm::ivec2 first, last;         // squares
    };
    const auto area_of = [&](glm::vec2 least, glm::vec2 most) {
        return Area{least, most, {square_of(least.x, map.corner.x, wide), square_of(least.y, map.corner.y, high)}, {square_of(most.x, map.corner.x, wide), square_of(most.y, map.corner.y, high)}};
    };
    const auto each_square = [&](glm::ivec2 first, glm::ivec2 last, const auto& ask) {
        for (int z = first.y; z <= last.y; ++z) {
            for (int x = first.x; x <= last.x; ++x) ask(static_cast<size_t>(z) * map.size.x + x, glm::ivec2(x, z));
        }
    };
    // Which places ask about each square: their numbers one behind the other, and where those of each square begin.
    std::vector<Area> looks(places.size());
    std::vector<uint32_t> begins(map.squares.size() + 1), asks;
    for (size_t i = 0; i < places.size(); ++i) {
        const glm::vec2 at = middle(map, places[i].square);
        looks[i] = area_of(at - kLooks, at + kLooks);
        each_square(looks[i].first, looks[i].last, [&](size_t square, glm::ivec2) { ++begins[square + 1]; });
    }
    for (size_t i = 1; i < begins.size(); ++i) begins[i] += begins[i - 1];
    asks.resize(begins.back());
    std::vector<uint32_t> next(begins.begin(), begins.end() - 1);
    for (uint32_t i = 0; i < places.size(); ++i) each_square(looks[i].first, looks[i].last, [&](size_t square, glm::ivec2) { asks[next[square]++] = i; });

    struct Found {
        uint32_t place;
        Triangle triangle;
    };
    const RainTriangles triangles(data);
    std::vector<std::vector<Found>> found(triangles.objects());
    share_work(triangles.objects(), work_threads(), [&](uint32_t object) {
        triangles.of(object, [&](const Triangle& t) {
            const auto [least_x, most_x] = std::minmax({t[0].x, t[1].x, t[2].x});
            const auto [least_z, most_z] = std::minmax({t[0].z, t[1].z, t[2].z});
            const Area own = area_of({least_x, least_z}, {most_x, most_z});
            each_square(own.first, own.last, [&](size_t square, glm::ivec2 at) {
                for (uint32_t i = begins[square]; i < begins[square + 1]; ++i) {
                    const Area& look = looks[asks[i]];
                    // Both may share several squares. The first of them counts.
                    if (at != (mistake == kBreakDripsFirstSquare ? own.first : glm::max(own.first, look.first))) continue;
                    if (glm::any(glm::greaterThan(own.least, look.most)) || glm::any(glm::lessThan(own.most, look.least))) continue;
                    found[object].push_back({asks[i], t});
                }
            });
        });
    });
    for (const std::vector<Found>& of_object : found) {
        for (const Found& f : of_object) places[f.place].triangles.push_back(f.triangle);
    }
}
// book-end: find-triangles

}   // namespace

// book-begin: drips-find
std::vector<Drip> drips_find(const ModelData& data, const RainMap& map, uint32_t mistake)
{
    std::vector<Drip> drips;
    if (map.squares.empty()) return drips;
    const int wide = static_cast<int>(map.size.x);
    const Flow flow = run_off(map);

    // The squares of an edge that get the most water keep it, and draw in what
    // arrives beside them.
    std::vector<size_t> edges = flow.falls;
    std::sort(edges.begin(), edges.end(), [&](size_t a, size_t b) { return flow.area[a] != flow.area[b] ? flow.area[a] > flow.area[b] : a < b; });
    std::vector<bool> open(map.squares.size());
    for (const size_t square : edges) open[square] = true;
    std::vector<Place> places;
    const int reach = static_cast<int>(kGathers * map.per_metre);
    for (const size_t square : edges) {
        if (!open[square]) continue;
        if (places.size() == kMostPlaces) break;
        float area = 0;
        const int x = static_cast<int>(square) % wide, z = static_cast<int>(square) / wide;
        for (int at_z = std::max(z - reach, 0); at_z <= std::min(z + reach, static_cast<int>(map.size.y) - 1); ++at_z) {
            for (int at_x = std::max(x - reach, 0); at_x <= std::min(x + reach, wide - 1); ++at_x) {
                const size_t other = static_cast<size_t>(at_z) * map.size.x + at_x;
                if (!open[other] || std::abs(map.squares[other].height - map.squares[square].height) > kSameRoof) continue;
                open[other] = false;
                area += flow.area[other];
            }
        }
        if (mistake == kBreakDripsAnywhere) area = 0.1f;
        if (area < kLeast) continue;
        glm::vec2 out(0);
        for (const glm::ivec2 way : {glm::ivec2(1, 0), {-1, 0}, {0, 1}, {0, -1}}) {
            const int at_x = x + way.x, at_z = z + way.y;
            if (at_x < 0 || at_z < 0 || at_x >= wide || at_z >= static_cast<int>(map.size.y)) continue;
            if (map.squares[square].height - map.squares[static_cast<size_t>(at_z) * map.size.x + at_x].height > kFalls) out += glm::vec2(way);
        }
        if (glm::dot(out, out) > 0) places.push_back({.square = square, .area = area, .out = glm::normalize(out), .triangles = {}});
    }

    find_triangles(data, map, places, mistake);
    std::vector<std::optional<Drip>> found(places.size());
    share_work(static_cast<uint32_t>(places.size()), work_threads(), [&](uint32_t number) {
        const Place& place = places[number];
        const float roof = map.squares[place.square].height, step = 0.004f;
        glm::vec2 edge = middle(map, place.square);
        std::vector<Surface> there = surfaces_at(place.triangles, edge);
        for (int i = 1; i < 26; ++i) {              // up to 10 cm outwards
            const glm::vec2 further = edge + step * place.out;
            std::vector<Surface> next = surfaces_at(place.triangles, further);
            if (next.empty() || roof - next[0].height > 0.15f) break;
            edge = further;
            there = std::move(next);
        }
        if (there.empty()) return;
        const glm::vec2 falls = edge + 0.004f * place.out;
        glm::vec3 from = {falls.x, underside(there), falls.y};
        if (!lets_go(place.triangles, from, place.out) && mistake != kBreakDripsFromWalls) return;
        // On whatever is highest below. The first square outside may still have the edge in it.
        float lands = kNoGround;
        for (const float outside : {0.02f, 0.05f, 0.08f}) {
            const glm::vec2 below = (falls + outside * place.out - map.corner) * map.per_metre;
            if (!(below.x >= 0 && below.y >= 0 && below.x < static_cast<float>(map.size.x) && below.y < static_cast<float>(map.size.y))) break;
            const float height = map.squares[static_cast<size_t>(below.y) * map.size.x + static_cast<size_t>(below.x)].height;
            if (height > from.y - 0.2f) continue;
            lands = height;
            break;
        }
        if (lands <= kNoGround) return;
        found[number] = Drip{.from = from, .lands = lands, .rate = std::round(16 * std::min(kDropsPerArea * place.area, kMostDropsPerSecond)) / 16, .own = number};
    });
    for (const std::optional<Drip>& drip : found) {
        if (drip) drips.push_back(*drip);
    }
    return drips;
}
// book-end: drips-find

float compass(glm::vec2 d)
{
    const float share = std::abs(d.y) / (std::abs(d.x) + std::abs(d.y));
    if (d.y >= 0) return d.x > 0 ? share : 2 - share;
    return d.x < 0 ? 2 + share : 4 - share;
}

// book-begin: drips-near
DripsNear drips_near(std::span<const Drip> drips, glm::vec3 eye, glm::vec3 ahead)
{
    std::vector<std::pair<float, const Drip*>> close;
    for (const Drip& drip : drips) {
        const glm::vec2 to = glm::vec2(drip.from.x, drip.from.z) - glm::vec2(eye.x, eye.z);
        const float distance = glm::length(to);
        // Not behind the camera, unless one looks steeply up or down, or stands below it.
        if (distance > kDripsSeenTo || (distance > 1.0f && glm::dot(to, glm::vec2(ahead.x, ahead.z)) < 0 && std::abs(ahead.y) < 0.5f)) continue;
        close.push_back({distance, &drip});
    }
    std::sort(close.begin(), close.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : a.second->own < b.second->own; });
    close.resize(std::min<size_t>(close.size(), kMostDrips));

    DripsNear out;
    std::vector<uint32_t> in_sector[kDripSectors];
    uint32_t all = 0;
    for (const auto& [distance, drip] : close) {
        const uint32_t number = static_cast<uint32_t>(out.drips.size());
        out.drips.push_back(*drip);
        // As far as splashes are seen, with its splash and with how far the leaning rain shifts that: 40 cm to both sides.
        const glm::vec2 to = glm::vec2(drip->from.x, drip->from.z) - glm::vec2(eye.x, eye.z);
        const glm::vec2 aside = (distance < kSplashesSeenTo + 0.5f ? 0.4f : 0.05f) * glm::vec2(-to.y, to.x) / std::max(distance, 1e-6f);
        const auto sector = [](glm::vec2 d) { return static_cast<int>(compass(d) * (kDripSectors / 4.0f)); };
        const bool around = distance < 0.45f;
        const int first = around ? 0 : sector(to - aside), last = around ? static_cast<int>(kDripSectors) - 1 : sector(to + aside);
        for (int s = first; all < kMostInSectors; ++s) {
            in_sector[s % kDripSectors].push_back(number);
            ++all;
            if (s % static_cast<int>(kDripSectors) == last % static_cast<int>(kDripSectors)) break;
        }
    }
    out.sectors.push_back(0);
    for (const std::vector<uint32_t>& numbers : in_sector) out.sectors.push_back(out.sectors.back() + static_cast<uint32_t>(numbers.size()));
    for (const std::vector<uint32_t>& numbers : in_sector) out.sectors.insert(out.sectors.end(), numbers.begin(), numbers.end());
    return out;
}
// book-end: drips-near
