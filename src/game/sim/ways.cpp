#include "game/sim/ways.h"

#include "game/sim/world.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <optional>

namespace {

using glm::dvec3;

constexpr double kEverywhere = 36;       // metres between two places from which one looks for the middle of what is free
constexpr double kEnough = 50;           // metres to all walls: nobody needs more
constexpr double kOutsideApart = 190;    // between two nodes outside; inside they are as far apart as there is room
constexpr double kSees = 700;            // metres: beyond that a wall does not make an inside

// 14 directions: the sides and the corners of a cube.
constexpr double kC = 0.57735026918962576;
constexpr dvec3 kAround[] = {{kC, kC, kC}, {-kC, -kC, -kC}, {kC, -kC, kC}, {-kC, kC, -kC}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}, {kC, kC, -kC}, {-kC, -kC, kC}, {-kC, kC, kC}, {kC, -kC, -kC}};
constexpr int kOpenAbove = 4;            // so many free ones: it is outside

bool sees(const Station& s, const dvec3& from, const dvec3& to, double radius)
{
    const dvec3 off = to - from;
    const double length = glm::length(off);
    return length < 1e-6 || ray_to_station(s, from, off / length, length, radius) >= length;
}
bool walls_around(const Station& s, const dvec3& at)
{
    int open = 0;
    for (const dvec3& d : kAround)
        if (ray_to_station(s, at, d, kSees, 0) >= kSees && ++open > kOpenAbove) return false;
    return true;
}

// book-begin: ways
Ways found(const std::shared_ptr<const HullShape>& shape)
{
    const Station s = {.shape = shape};                                     // at rest, in its own space
    Ways w;
    const dvec3 low = shape->low, size = dvec3(shape->cells) * static_cast<double>(shape->cell);
    for (double z = kEverywhere / 2; z < size.z; z += kEverywhere)
        for (double y = kEverywhere / 2; y < size.y; y += kEverywhere)
            for (double x = kEverywhere / 2; x < size.x; x += kEverywhere) {
                // Away from the nearest wall, until another one is as close: the middle of a cave.
                dvec3 at = low + dvec3(x, y, z);
                double room = station_distance(s, at);
                if (room < 0 || room >= kEnough) continue;                  // in the rock, or far from everything
                for (int i = 0; i < 40 && room < kEnough; ++i) {
                    const dvec3 further = at + station_normal(s, at) * 4.0;
                    const double there = station_distance(s, further);
                    if (there <= room + 0.2) break;
                    at = further, room = there;
                }
                if (room < kWayWide + 1) continue;
                const auto taken = [&](bool inside, double apart) { return std::ranges::any_of(w.nodes, [&](const Ways::Node& n) { return n.inside == inside && glm::distance(n.at, at) < apart; }); };
                if (taken(true, 0.95 * room)) continue;
                const bool inside = walls_around(s, at);
                if (!inside && taken(false, kOutsideApart)) continue;
                w.nodes.push_back({at, room, inside});
            }
    const size_t n = w.nodes.size();
    if (n >= Ways::kNoWay) return {};
    w.next.assign(n * n, Ways::kNoWay), w.far.assign(n * n, 1e30f);
    std::vector<float> cost(n * n, 1e30f);                                  // metres, and narrow ones count more
    for (size_t a = 0; a < n; ++a) {
        cost[a * n + a] = w.far[a * n + a] = 0, w.next[a * n + a] = static_cast<uint16_t>(a);
        for (size_t b = a + 1; b < n; ++b) {
            const double away = glm::distance(w.nodes[a].at, w.nodes[b].at);
            if (away > (w.nodes[a].inside && w.nodes[b].inside ? 260 : 620) || !sees(s, w.nodes[a].at, w.nodes[b].at, kWayWide)) continue;
            cost[a * n + b] = cost[b * n + a] = static_cast<float>(away * (1 + 14 / std::min(w.nodes[a].room, w.nodes[b].room)));
            w.far[a * n + b] = w.far[b * n + a] = static_cast<float>(away);
            w.next[a * n + b] = static_cast<uint16_t>(b), w.next[b * n + a] = static_cast<uint16_t>(a);
        }
    }
    // From a to b, by way of c if that is shorter: for all c, one after the other (Floyd and Warshall).
    for (size_t c = 0; c < n; ++c)
        for (size_t a = 0; a < n; ++a) {
            const float first = cost[a * n + c];
            if (first >= 1e30f) continue;
            for (size_t b = 0; b < n; ++b)
                if (const float both = first + cost[c * n + b]; both < cost[a * n + b]) cost[a * n + b] = both, w.far[a * n + b] = w.far[a * n + c] + w.far[c * n + b], w.next[a * n + b] = w.next[a * n + c];
        }
    return w;
}
// book-end: ways

dvec3 own_of(const Station& s, const dvec3& at) { return (at - s.place) * s.stands; }
Station at_rest(const Station& s) { return {.shape = s.shape}; }

// The nearest node that one sees from there. to: the one of those close by from which it is shortest to that node, all in all; the nearest alone may lead back, and from there forth again, for ever.
std::optional<size_t> node_at(const Station& rests, const Ways& w, const dvec3& own, double radius, std::optional<size_t> to = {})
{
    constexpr size_t kAsked = 12;
    std::array<std::pair<double, size_t>, kAsked> near;
    near.fill({1e300, 0});
    for (size_t i = 0; i < w.nodes.size(); ++i) {
        const double away = glm::distance(w.nodes[i].at, own);
        if (away >= near.back().first) continue;
        near.back() = {away, i};
        std::ranges::sort(near);
    }
    std::optional<size_t> best;
    double shortest = 1e300;
    for (const auto& [away, i] : near) {
        if (away >= 1e300) break;
        const double all = to ? away + static_cast<double>(w.far[i * w.nodes.size() + *to]) : away;
        if (all >= shortest || !sees(rests, own, w.nodes[i].at, radius)) continue;
        if (!to) return i;
        best = i, shortest = all;
    }
    if (best) return best;
    if (near[0].first < 60 && radius < 8) return near[0].second;            // pressed into a corner: out of it, wherever that is
    return {};
}

}   // namespace

std::shared_ptr<const Ways> ways_of(const std::shared_ptr<const HullShape>& shape)
{
    static std::mutex lock;
    static std::map<const HullShape*, std::pair<std::weak_ptr<const HullShape>, std::shared_ptr<const Ways>>> known;
    if (!shape) return {};
    const std::scoped_lock hold(lock);
    std::erase_if(known, [](const auto& k) { return k.second.first.expired(); });
    auto& [of, ways] = known[shape.get()];
    if (!ways) of = shape, ways = std::make_shared<const Ways>(found(shape));
    return ways;
}

Route way_to(const Station& station, const glm::dvec3& from, const glm::dvec3& to, double half)
{
    Route way;
    if (sees(station, from, to, half + 1)) return {.found = true, .straight = true, .next = to, .length = glm::distance(from, to)};
    if (!station.ways) return way;
    const Ways& w = *station.ways;
    const Station rests = at_rest(station);
    const dvec3 me = own_of(station, from), other = own_of(station, to);
    const std::optional<size_t> last = node_at(rests, w, other, 1);
    std::optional<size_t> first = node_at(rests, w, me, half + 1, last);
    if (!first) first = node_at(rests, w, me, 0.6 * half, last);                 // in a tight corner
    const size_t n = w.nodes.size();
    if (!first || !last || w.next[*first * n + *last] == Ways::kNoWay) return way;
    way.found = true;
    way.length = glm::distance(me, w.nodes[*first].at) + static_cast<double>(w.far[*first * n + *last]) + glm::distance(w.nodes[*last].at, other);
    // Not from node to node, but to the farthest one of the next few that he sees.
    size_t at = *first, best = *first;
    for (int i = 0; i < 6 && at != *last; ++i) {
        at = w.next[at * n + *last];
        if (!sees(rests, me, w.nodes[at].at, half + 2)) break;
        best = at;
    }
    way.next = station.place + station.stands * w.nodes[best].at;
    if (best == *last && glm::distance(me, w.nodes[best].at) < 20) way.next = to;
    return way;
}

std::vector<glm::dvec3> way_all(const Station& station, const glm::dvec3& from, const glm::dvec3& to, double half)
{
    std::vector<dvec3> out;
    dvec3 at = from;
    for (int i = 0; i < 40; ++i) {
        const Route way = way_to(station, at, to, half);
        if (!way.found) return {};
        out.push_back(way.next);
        if (way.straight || glm::distance(way.next, to) < 1e-6) return out;
        if (glm::distance(way.next, at) < 1) break;             // it does not get on
        at = way.next;
    }
    return {};
}

bool way_inside(const Station& station, const glm::dvec3& at)
{
    if (!station.ways || !station.shape || glm::distance(at, station.place) > static_cast<double>(station.shape->reach)) return false;
    const Station rests = at_rest(station);
    const std::optional<size_t> node = node_at(rests, *station.ways, own_of(station, at), 0);
    return node && station.ways->nodes[*node].inside;
}

glm::dvec3 way_aside(const Station& station, const glm::dvec3& from, const glm::dvec3& other, double least, double most, uint64_t& chance)
{
    if (!station.ways) return from;
    const Ways& w = *station.ways;
    const Station rests = at_rest(station);
    const std::optional<size_t> me = node_at(rests, w, own_of(station, from), 1), him = node_at(rests, w, own_of(station, other), 1);
    if (!me) return from;
    const size_t n = w.nodes.size();
    size_t found = *me, seen = 0;
    for (size_t i = 0; i < n; ++i) {
        const double away = static_cast<double>(w.far[*me * n + i]);
        if (!w.nodes[i].inside || w.nodes[i].room < 22 || away < least || away > most || (him && static_cast<double>(w.far[*him * n + i]) < least)) continue;
        if (chance_share(chance) * static_cast<double>(++seen) < 1) found = i;       // each of them equally often
    }
    return station.place + station.stands * w.nodes[found].at;
}
