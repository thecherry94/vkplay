#include "game/sim/touch.h"

#include "game/sim/tuning.h"

#include <algorithm>
#include <cmath>

// ---- Which rocks are close -----------------------------------------------------------

RockGrid::RockGrid(std::vector<Rock> all) : rocks(std::move(all))
{
    if (rocks.empty()) return;
    glm::dvec3 lowest(1e300), highest(-1e300);
    for (const Rock& r : rocks) {
        lowest = glm::min(lowest, r.place - static_cast<double>(r.size));
        highest = glm::max(highest, r.place + static_cast<double>(r.size));
    }
    // Cubes of 250 m, larger ones if somebody has spread the rocks far.
    const glm::dvec3 room = highest - lowest;
    low = lowest;
    cell = std::max(250.0, std::max({room.x, room.y, room.z}) / 128);
    cells = glm::ivec3(room / cell) + 1;
    const auto each_cube = [&](auto&& what) {
        for (uint32_t i = 0; i < rocks.size(); ++i) {
            const glm::ivec3 from = glm::ivec3((rocks[i].place - static_cast<double>(rocks[i].size) - low) / cell);
            const glm::ivec3 to = glm::min(glm::ivec3((rocks[i].place + static_cast<double>(rocks[i].size) - low) / cell), cells - 1);
            for (int z = from.z; z <= to.z; ++z)
                for (int y = from.y; y <= to.y; ++y)
                    for (int x = from.x; x <= to.x; ++x) what(static_cast<size_t>((z * cells.y + y) * cells.x + x), i);
        }
    };
    // First how many lie in each cube, then where each cube's list begins, then the lists.
    first.assign(static_cast<size_t>(cells.x) * static_cast<size_t>(cells.y) * static_cast<size_t>(cells.z) + 1, 0);
    each_cube([&](size_t cube, uint32_t) { ++first[cube + 1]; });
    for (size_t i = 1; i < first.size(); ++i) first[i] += first[i - 1];
    held.resize(first.back());
    std::vector<uint32_t> next(first.begin(), first.end() - 1);
    each_cube([&](size_t cube, uint32_t rock) { held[next[cube]++] = rock; });
}

void RockGrid::rocks_beside(glm::dvec3 from, glm::dvec3 to, float radius, std::vector<uint32_t>& out) const
{
    out.clear();
    if (rocks.empty()) return;
    const glm::dvec3 way = to - from;
    const double length = glm::length(way);
    // The box around a long way that goes across is mostly beside it. So a long way is taken in pieces.
    const int pieces = std::clamp(static_cast<int>(length / cell) + 1, 1, 1000);
    int looked = 0;
    for (int piece = 0; piece < pieces; ++piece) {
        const glm::dvec3 a = from + way * (static_cast<double>(piece) / pieces) - low, b = from + way * (static_cast<double>(piece + 1) / pieces) - low;
        const glm::dvec3 lowest = glm::min(a, b) - static_cast<double>(radius), highest = glm::max(a, b) + static_cast<double>(radius);
        if (glm::any(glm::lessThan(highest, glm::dvec3(0))) || glm::any(glm::greaterThanEqual(lowest, glm::dvec3(cells) * cell))) continue;
        const glm::ivec3 least = glm::ivec3(glm::max(lowest / cell, glm::dvec3(0))), most = glm::ivec3(glm::min(highest / cell, glm::dvec3(cells - 1)));
        for (int z = least.z; z <= most.z; ++z)
            for (int y = least.y; y <= most.y; ++y)
                for (int x = least.x; x <= most.x; ++x, ++looked) {
                    const size_t cube = static_cast<size_t>((z * cells.y + y) * cells.x + x);
                    for (uint32_t i = first[cube]; i < first[cube + 1]; ++i) {
                        const Rock& rock = rocks[held[i]];
                        const glm::dvec3 off = rock.place - from;
                        const double t = length > 0 ? std::clamp(glm::dot(off, way) / (length * length), 0.0, 1.0) : 0;
                        const glm::dvec3 apart = off - way * t;
                        const double reach = static_cast<double>(radius) + rock.size;
                        if (glm::dot(apart, apart) <= reach * reach) out.push_back(held[i]);
                    }
                }
    }
    if (looked > 1) {        // a large rock lies in several cubes
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
    }
}

float ray_to_rock(const RockGrid& grid, const glm::dvec3& from, const glm::dvec3& direction, float length, float radius, uint32_t* which)
{
    thread_local std::vector<uint32_t> beside;
    const glm::dvec3 way = direction * static_cast<double>(length);
    grid.rocks_beside(from, from + way, radius, beside);
    double first = 1;
    for (const uint32_t i : beside) {
        const double t = touches_after(from - grid.rocks[i].place, way, static_cast<double>(radius) + grid.rocks[i].size);
        if (t >= first) continue;
        first = t;
        if (which) *which = i;
    }
    float free = static_cast<float>(first) * length;
    if (grid.station)
        if (const double t = ray_to_station(*grid.station, from, direction, static_cast<double>(free), static_cast<double>(radius)); t < static_cast<double>(free)) {
            free = static_cast<float>(t);
            if (which) *which = kTheStation;
        }
    for (size_t i = 0; i < grid.others.size(); ++i)
        if (const double t = ray_to_station(grid.others[i], from, direction, static_cast<double>(free), static_cast<double>(radius)); t < static_cast<double>(free)) {
            free = static_cast<float>(t);
            if (which) *which = kTheStation - 1 - static_cast<uint32_t>(i);
        }
    return free;
}

glm::dvec3 normal_of(const RockGrid& grid, uint32_t which, const glm::dvec3& at)
{
    if (is_station(which) && which != kTheStation) return station_normal(grid.others[kTheStation - 1 - which], at);
    return which == kTheStation ? station_normal(*grid.station, at) : glm::normalize(at - grid.rocks[which].place);
}

// ---- Balls that move --------------------------------------------------------------------

Balls ship_balls(const Ship& ship, const Tuning& tuning)
{
    Balls out;
    if (const HullShape* shape = tuning.hulls.of[static_cast<size_t>(ship.kind)].get()) {
        const glm::dmat3 turned = glm::mat3_cast(stands(ship));
        for (const HullBall& b : shape->balls) out.all[out.count++] = {ship.place + turned * glm::dvec3(b.place), static_cast<double>(b.radius)};
        return out;
    }
    const double length = static_cast<double>(tuning.ships[static_cast<size_t>(ship.kind)].length);
    const glm::dvec3 third = nose_of(ship) * (length / 3);
    for (const glm::dvec3& at : {ship.place + third, ship.place, ship.place - third}) out.all[out.count++] = {at, length / 6};
    return out;
}

float ship_reach(const Ship& ship, const Tuning& tuning)
{
    const HullShape* shape = tuning.hulls.of[static_cast<size_t>(ship.kind)].get();
    return shape ? shape->reach : tuning.ships[static_cast<size_t>(ship.kind)].length / 2;
}

// book-begin: sweep
double touches_after(const glm::dvec3& from, const glm::dvec3& way, double radius)
{
    // |from + t way| = radius, the smaller t of the two.
    const double a = glm::dot(way, way), b = glm::dot(from, way), c = glm::dot(from, from) - radius * radius;
    if (b >= 0) return 2;                                // it goes away from the ball, or nowhere
    if (c <= 0) return 0;
    const double under = b * b - a * c;
    if (under < 0) return 2;
    const double t = c / (std::sqrt(under) - b);         // the usual formula loses its digits where the way is short
    return t <= 1 ? t : 2;
}
// book-end: sweep

namespace {

constexpr double kApart = 1e-3;          // m: so far one is put away from what one has touched

// Speeds after a ship has met something with this normal, which points at the ship. Returns how much its own speed has changed, m/s.
double thrown_back(Ship& ship, const glm::dvec3& normal, double into, double share, const TouchNumbers& numbers)
{
    ship.speed += normal * (into * share * (1 + static_cast<double>(numbers.bounce)));
    return into * share;
}

void hurt(Ship& ship, uint32_t other, double stopped, const glm::dvec3& at, const glm::dvec3& normal, const TouchNumbers& numbers, std::vector<Event>& events)
{
    if (stopped < 3) return;             // it slides along; nobody needs to hear of that in each step
    const float lost = static_cast<float>(std::max(0.0, stopped - numbers.safe_speed)) * numbers.hull_per_speed;
    ship.hull = std::max(0.0f, ship.hull - lost);
    Event e;
    e.what = other ? Event::What::HitHull : Event::What::HitRock;
    e.ship = ship.id, e.other = other;
    e.from = e.at = at, e.normal = normal, e.strength = lost;
    events.push_back(e);
}

void put(Ship& ship, const glm::dvec3& place) { ship.place = place, ship.rest = {}; }

void ships_against_ships(World& world, std::span<const Before> before, const Tuning& tuning, std::vector<Event>& events)
{
    for (size_t i = 0; i < world.ships.size(); ++i)
        for (size_t k = i + 1; k < world.ships.size(); ++k) {
            Ship &a = world.ships[i], &b = world.ships[k];
            if (a.rides || b.rides) continue;                 // the ship that carries it is there already
            if ((a.led && on_rails(b.kind)) || (b.led && on_rails(a.kind))) continue;
            const ShipNumbers &na = tuning.ships[static_cast<size_t>(a.kind)], &nb = tuning.ships[static_cast<size_t>(b.kind)];
            const glm::dvec3 way_a = a.place - before[i].place, way_b = b.place - before[k].place, way = way_a - way_b;
            const double reach = static_cast<double>(ship_reach(a, tuning)) + ship_reach(b, tuning) + glm::length(way);
            const glm::dvec3 off = a.place - b.place;
            if (glm::dot(off, off) > reach * reach) continue;
            if (!flies(a.kind) && !flies(b.kind)) continue;
            const double share_a = !flies(b.kind) ? 1 : !flies(a.kind) ? 0 : nb.mass / (static_cast<double>(na.mass) + nb.mass), share_b = 1 - share_a;      // the lighter one gets the larger share, and what stands gets none

            // Balls fill 700 metres badly. A giant is met by its measured hull: whoever has got into it is put back to its skin.
            if (giant(a.kind) || giant(b.kind)) {
                if (giant(a.kind) && giant(b.kind)) continue;
                Ship &large = giant(a.kind) ? a : b, &small = giant(a.kind) ? b : a;
                const HullShape* hull = tuning.hulls.of[static_cast<size_t>(large.kind)].get();
                if (!hull) continue;
                const glm::dquat stand = stands(large), back = glm::inverse(stand);
                double deepest = 0;
                glm::dvec3 normal = {}, at = {};
                for (const Ball& p : ship_balls(small, tuning)) {
                    glm::dvec3 slope;
                    const double in = p.radius - hull_distance(*hull, back * (p.place - large.place), slope);
                    if (in > deepest && glm::length(slope) > 1e-6) deepest = in, normal = stand * glm::normalize(slope), at = p.place - normal * p.radius;
                }
                if (deepest <= 0) continue;
                put(small, small.place + normal * (deepest + kApart));
                if (const double into = -glm::dot(small.speed - large.speed, normal); into > 0) hurt(small, large.id, thrown_back(small, normal, into, 1, tuning.touch), at, normal, tuning.touch, events);
                continue;
            }

            // They meet on their way: both stay where they have met.
            const Balls ends_a = ship_balls(a, tuning), ends_b = ship_balls(b, tuning);
            double first = 2;
            glm::dvec3 normal = {}, at = {};
            for (const Ball& p : ends_a)
                for (const Ball& q : ends_b) {
                    const double radius = p.radius + q.radius, t = touches_after(p.place - q.place - way, way, radius);
                    if (t >= first) continue;
                    first = t;
                    const glm::dvec3 between = p.place - q.place - way * (1 - t);
                    normal = glm::length(between) > 1e-9 ? glm::normalize(between) : glm::dvec3(0, 1, 0);
                    at = q.place - way_b * (1 - t) + normal * q.radius;
                }
            if (first <= 1) {
                put(a, a.place - way_a * (1 - first));
                put(b, b.place - way_b * (1 - first));
                if (const double into = -glm::dot(a.speed - b.speed, normal); into > 0) {
                    hurt(a, b.id, thrown_back(a, normal, into, share_a, tuning.touch), at, normal, tuning.touch, events);
                    hurt(b, a.id, thrown_back(b, -normal, into, share_b, tuning.touch), at, -normal, tuning.touch, events);
                }
            }
            // And whoever has turned into the other is pushed out.
            for (int again = 0; again < 16; ++again) {
                double deep = 0;
                const Balls now_a = ship_balls(a, tuning), now_b = ship_balls(b, tuning);
                for (const Ball& p : now_a)
                    for (const Ball& q : now_b) {
                        const glm::dvec3 between = p.place - q.place;
                        const double apart = glm::length(between), in = p.radius + q.radius - apart;
                        if (in > deep) deep = in, normal = apart > 1e-9 ? between / apart : glm::dvec3(0, 1, 0);
                    }
                if (deep <= 0) break;
                put(a, a.place + normal * ((deep + kApart) * share_a));
                put(b, b.place - normal * ((deep + kApart) * share_b));
            }
        }
}

void ship_against_rocks(Ship& ship, const Before& before, const RockGrid& grid, const Tuning& tuning, std::vector<Event>& events)
{
    thread_local std::vector<uint32_t> beside;
    const float reach = ship_reach(ship, tuning);
    grid.rocks_beside(before.place, ship.place, reach + 1, beside);
    if (beside.empty()) return;

    // The first rock on the way stops it there.
    const glm::dvec3 way = ship.place - before.place;
    double first = 2;
    glm::dvec3 normal = {}, at = {};
    for (const Ball& ball : ship_balls(ship, tuning))
        for (const uint32_t i : beside) {
            const Rock& rock = grid.rocks[i];
            const glm::dvec3 off = ball.place - way - rock.place;
            const double t = touches_after(off, way, ball.radius + rock.size);
            if (t >= first) continue;
            first = t;
            normal = glm::normalize(off + way * t);
            at = rock.place + normal * static_cast<double>(rock.size);
        }
    if (first <= 1) {
        put(ship, before.place + way * first + normal * kApart);
        if (const double into = -glm::dot(ship.speed, normal); into > 0) hurt(ship, 0, thrown_back(ship, normal, into, 1, tuning.touch), at, normal, tuning.touch, events);
    }

    // book-begin: out-again
    // It has also turned, and may have been pushed: out of whatever it is in, the deepest first.
    for (int again = 0; again < 16; ++again) {
        double deep = 0;
        for (const Ball& ball : ship_balls(ship, tuning))
            for (const uint32_t i : beside) {
                const glm::dvec3 between = ball.place - grid.rocks[i].place;
                const double apart = glm::length(between), in = ball.radius + grid.rocks[i].size - apart;
                if (in > deep) deep = in, normal = apart > 1e-9 ? between / apart : glm::dvec3(0, 1, 0);
            }
        if (deep <= 0) return;
        put(ship, ship.place + normal * (deep + kApart));
        if (const double into = -glm::dot(ship.speed, normal); into > 0) ship.speed += normal * into;
    }
    // A gap that is too narrow for it. It came from somewhere, and there it had room.
    put(ship, before.place);
    ship.facing = before.facing;
    ship.speed = {}, ship.spin = {};
    // book-end: out-again
}

// As with rocks, but this one has corners and halls, and it moves: a spoke comes along with 75 m/s at the most.
void ship_against_station(Ship& ship, const Before& before, const Station& station, const Tuning& tuning, std::vector<Event>& events)
{
    const glm::dvec3 way = ship.place - before.place;
    const double length = glm::length(way);
    if (station_distance(station, ship.place) > 2 * static_cast<double>(ship_reach(ship, tuning)) + length + 2) return;
    const auto meets = [&](const glm::dvec3& normal, const glm::dvec3& at) {
        if (const double into = -glm::dot(ship.speed - station_speed(station, at), normal); into > 0) hurt(ship, 0, thrown_back(ship, normal, into, 1, tuning.touch), at, normal, tuning.touch, events);
    };

    if (length > 0) {
        double first = length;
        glm::dvec3 at = {};
        for (const Ball& ball : ship_balls(ship, tuning)) {
            const glm::dvec3 from = ball.place - way;
            if (const double t = ray_to_station(station, from, way / length, first, ball.radius); t < first) first = t, at = from + way / length * t;
        }
        if (first < length) {
            const glm::dvec3 normal = station_normal(station, at);
            put(ship, before.place + way * (first / length) + normal * kApart);
            meets(normal, at - normal * station_distance(station, at));
        }
    }
    // It has turned, or the station has: out of it, the deepest first.
    for (int again = 0; again < 32; ++again) {
        double deep = 0;
        Ball most;
        for (const Ball& ball : ship_balls(ship, tuning))
            if (const double in = ball.radius - station_distance(station, ball.place); in > deep) deep = in, most = ball;
        if (deep <= 0) return;
        const glm::dvec3 normal = station_normal(station, most.place);
        put(ship, ship.place + normal * (deep + kApart));
        meets(normal, most.place - normal * (most.radius - deep));
    }
    // A corner that is too narrow for it. Back to where it had room, and away from there with whatever moves.
    put(ship, before.place);
    ship.facing = before.facing;
    ship.speed = station_speed(station, ship.place), ship.spin = {};
}

}   // namespace

void touch_step(World& world, std::span<const Before> before, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events)
{
    // Rocks last: they never give way.
    ships_against_ships(world, before, tuning, events);
    for (size_t i = 0; i < world.ships.size(); ++i) {
        if (!flies(world.ships[i].kind)) continue;             // it stands on them
        ship_against_rocks(world.ships[i], before[i], rocks, tuning, events);
        if (rocks.station) ship_against_station(world.ships[i], before[i], *rocks.station, tuning, events);
        for (const Station& s : rocks.others) ship_against_station(world.ships[i], before[i], s, tuning, events);
    }
}
