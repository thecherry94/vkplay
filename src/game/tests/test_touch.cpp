// Rocks and ships that meet, and how quickly one finds which rocks are close.
#include "game/fight.h"
#include "game/sim/touch.h"
#include "game/tests/check.h"
#include "game/tests/numbers.h"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace {

const Tuning g_tuning = committed_tuning();

// ---- Where rocks are ----------------------------------------------------------------
void scattered()
{
    const std::vector<Rock> rocks = rocks_scatter(1);
    CHECK(rocks.size() == 5000, "%zu rocks", rocks.size());
    CHECK(rocks == rocks_scatter(1), "the same seed gives the same rocks");
    CHECK(rocks != rocks_scatter(2), "another seed gives others");

    // The same on every system: places to the centimetre and sizes to the millimetre, as one number.
    uint64_t sum = 0;
    for (const Rock& r : rocks) {
        for (int k = 0; k < 3; ++k) sum = sum * 1099511628211ull + static_cast<uint64_t>(std::llround(r.place[k] * 100));
        sum = sum * 1099511628211ull + static_cast<uint64_t>(std::llround(r.size * 1000.0));
    }
    std::printf("checksum of the rocks of seed 1: %016llx\n", static_cast<unsigned long long>(sum));
    CHECK(sum == 0x46801bd8c91cde50ull, "the rocks have changed, or this system makes others");

    for (const uint64_t seed : {1ull, 2ull, 3ull, 99ull}) {
        const std::vector<Rock> field = rocks_scatter(seed);
        const std::vector<glm::dvec3> clumps = field_clumps(seed);
        CHECK(clumps.size() == static_cast<size_t>(kClumps), "%zu clumps", clumps.size());
        std::vector<int> in_clump(clumps.size());
        int large = 0;
        for (const Rock& r : field) {
            CHECK(std::abs(r.place.x) <= 10000 && std::abs(r.place.y) <= 2000 && std::abs(r.place.z) <= 10000, "a rock outside");
            CHECK(r.size >= 1 && r.size <= 200, "a rock of %f m", r.size);
            CHECK(std::abs(glm::length(r.turned) - 1) < 1e-5f, "a rotation of length %f", glm::length(r.turned));
            CHECK(glm::length(r.place - kStart) - r.size >= 300, "a rock at the start");
            CHECK(glm::length(r.place - kStation) - r.size >= 1500, "a rock at the station");
            large += r.size > 50;
            for (size_t c = 0; c < clumps.size(); ++c) in_clump[c] += glm::length(r.place - clumps[c]) <= kClumpRadius;
        }
        int all = 0;
        for (const int n : in_clump) {
            all += n;
            CHECK(n > 5000 * 0.85 / kClumps * 0.7, "a clump of only %d rocks", n);
        }
        CHECK(all >= 5000 * 0.84 && all <= 5000 * 0.9, "%d of 5000 rocks are in clumps", all);
        CHECK(large > 100, "only %d rocks behind which one can hide", large);
        double closest = 1e9;
        for (size_t i = 0; i < field.size(); ++i)
            for (size_t k = i + 1; k < field.size(); ++k)
                closest = std::min(closest, glm::length(field[i].place - field[k].place) - field[i].size - field[k].size);
        CHECK(closest >= kRockGap, "two rocks are %.2f m apart", closest);
    }
}

// ---- Finding them ----------------------------------------------------------------------
double distance_to_way(const glm::dvec3& p, const glm::dvec3& from, const glm::dvec3& to)
{
    const glm::dvec3 way = to - from;
    const double square = glm::dot(way, way), t = square > 0 ? std::clamp(glm::dot(p - from, way) / square, 0.0, 1.0) : 0;
    return glm::length(from + way * t - p);
}

void found(const glm::dvec3& middle)
{
    std::vector<Rock> rocks = rocks_scatter(5);
    for (Rock& r : rocks) r.place += middle;
    const RockGrid grid(rocks);
    uint64_t chance = 3;
    std::vector<uint32_t> beside;
    size_t all = 0;
#ifdef NDEBUG
    constexpr int kWays = 10000;
#else
    constexpr int kWays = 1000;                 // a search through all rocks takes its time there
#endif
    for (int i = 0; i < kWays; ++i) {
        // Short ways as ships have, long ones as lasers have, and some outside of the field.
        const glm::dvec3 anywhere = middle + chance_ball(chance) * glm::dvec3(12000, 3000, 12000);
        const glm::dvec3 from = i % 5 == 0 ? anywhere : rocks[chance_next(chance) % rocks.size()].place + chance_ball(chance) * 250.0;
        const double length = i % 3 == 0 ? 3 : i % 3 == 1 ? 200 : 4000;
        const glm::dvec3 to = i % 100 == 0 ? from : from + chance_ball(chance) * length;
        const float radius = static_cast<float>(chance_in(chance, 0, i % 4 == 0 ? 400 : 60));
        grid.rocks_beside(from, to, radius, beside);
        std::vector<uint32_t> truth;
        for (uint32_t k = 0; k < rocks.size(); ++k)
            if (distance_to_way(rocks[k].place, from, to) <= static_cast<double>(radius) + rocks[k].size) truth.push_back(k);
        CHECK(beside == truth, "way %d: %zu rocks instead of %zu", i, beside.size(), truth.size());
        all += truth.size();

        // And the first of them that a ray meets.
        const glm::dvec3 way = to - from;
        if (glm::length(way) < 1e-3) continue;
        double first = glm::length(way);
        for (const uint32_t k : truth) {
            const double t = touches_after(from - rocks[k].place, way, static_cast<double>(radius) + rocks[k].size);
            if (t <= 1) first = std::min(first, t * glm::length(way));
        }
        uint32_t which = 0;
        const float met = ray_to_rock(grid, from, glm::normalize(way), static_cast<float>(glm::length(way)), radius, &which);
        CHECK(std::abs(met - first) < 0.01, "ray %d: %.3f m instead of %.3f", i, met, first);
    }
    CHECK(all > kWays / 2, "%zu rocks met in all: too few to say anything", all);
    // Nothing to find, and nothing to stumble over.
    const RockGrid nothing;
    nothing.rocks_beside({}, {0, 0, 1e6}, 10, beside);
    CHECK(beside.empty(), "rocks in an empty field");
    CHECK(ray_to_rock(nothing, {}, {0, 0, 1}, 500) == 500, "a ray in an empty field");
    grid.rocks_beside(middle + glm::dvec3(1e7, 0, 0), middle + glm::dvec3(1e7, 1, 0), 10, beside);
    CHECK(beside.empty(), "rocks far outside");
}

void ways()
{
    CHECK(std::abs(touches_after({10, 0, 0}, {-10, 0, 0}, 2) - 0.8) < 1e-12, "straight at it");
    CHECK(touches_after({10, 0, 0}, {-7, 0, 0}, 2) > 1, "it ends before");
    CHECK(touches_after({10, 0, 0}, {10, 0, 0}, 2) > 1, "away from it");
    CHECK(touches_after({10, 2.1, 0}, {-20, 0, 0}, 2) > 1, "past it");
    CHECK(touches_after({1, 0, 0}, {-0.1, 0, 0}, 2) == 0, "inside and deeper");
    CHECK(touches_after({1, 0, 0}, {0.1, 0, 0}, 2) > 1, "inside and out again");
    CHECK(touches_after({1, 0, 0}, {0, 0, 0}, 2) > 1 && touches_after({5, 0, 0}, {0, 0, 0}, 2) > 1, "no way at all");
}

// ---- Ships against rocks ------------------------------------------------------------------
double deepest(const World& world, const RockGrid& grid)
{
    double deep = -1e9;
    for (const Ship& ship : world.ships)
        for (const Ball& ball : ship_balls(ship, g_tuning.ships[static_cast<int>(ship.kind)]))
            for (const Rock& rock : grid.rocks) deep = std::max(deep, ball.radius + rock.size - glm::length(ball.place - rock.place));
    return deep;
}

Rock rock_at(glm::dvec3 place, float size)
{
    Rock rock;
    rock.place = place, rock.size = size;
    return rock;
}

// Straight at a rock with that speed: the hull that is left after they have met for the first time.
float ram(double speed, float size, double aside, bool boost = false)
{
    const double z = -(size + 12 + speed * 0.3);
    const RockGrid grid({rock_at({aside, 0, z}, size)});
    World world;
    Ship& ship = world_add(world, g_tuning, ShipKind::Fighter, 0, {});
    ship.speed = {0, 0, -speed};
    ship.throttle = static_cast<float>(std::min(1.0, speed / 180));
    std::vector<Event> events;
    ShipInput in;
    in.boost = boost;
    const Command command = {ship.id, in};
    double lowest = 1e9;
    float left = 1;
    for (int i = 0; i < 240; ++i) {
        world_step(world, grid, g_tuning, {&command, 1}, events);
        if (left == 1) left = world.ships.empty() ? 0 : world.ships[0].hull;
        CHECK(deepest(world, grid) < 1e-6, "%.0f m/s at a rock of %.0f m: %.4f m inside", speed, size, deepest(world, grid));
        if (!world.ships.empty()) lowest = std::min(lowest, world.ships[0].place.z);
        else return left;
    }
    if (aside == 0) CHECK(lowest > z, "it has passed through a rock of %.0f m with %.0f m/s", size, speed);
    if (left < 1)
        CHECK(std::any_of(events.begin(), events.end(), [](const Event& e) { return e.what == Event::What::HitRock && e.strength > 0 && e.normal.z > 0.5f; }), "nobody was told");
    return left;
}

void rammed()
{
    const float rate = g_tuning.touch.hull_per_speed, safe = g_tuning.touch.safe_speed;
    CHECK(safe == 20, "the design's 20 m/s");
    CHECK(ram(15, 20, 0) == 1, "a touch at 15 m/s costs nothing");
    for (const double speed : {60.0, 120.0, 180.0}) {
        const double lost = 1 - ram(speed, 20, 0), wanted = (speed - safe) * rate;
        CHECK(std::abs(lost - wanted) < wanted * 0.1, "%.0f m/s cost %.3f instead of %.3f", speed, lost, wanted);
    }
    for (const float size : {1.0f, 2.0f, 5.0f, 200.0f}) CHECK(ram(400, size, 0, true) < 0.6f, "400 m/s at a rock of %.0f m", size);
    // Grazing it costs less than hitting it.
    CHECK(ram(180, 20, 18) > ram(180, 20, 0) + 0.05f, "grazing");

    // Somebody caught between six large rocks, who pushes and turns wildly for a minute. It fits in only aslant, so that
    // pushing it out of one rock often pushes it into the next.
    std::vector<Rock> around;
    for (int k = 0; k < 6; ++k) {
        glm::dvec3 at = {};
        at[k / 2] = k % 2 ? 206.5 : -206.5;
        around.push_back(rock_at(at, 200));
    }
    const RockGrid cage(around);
    World world;
    world_add(world, g_tuning, ShipKind::Fighter, 0, {}, glm::rotation(glm::dvec3(0, 0, -1), glm::normalize(glm::dvec3(1, 1, 1))));
    std::vector<Event> events;
    uint64_t chance = 9;
    ShipInput in;
    int touched = 0;
    for (int i = 0; i < 7200; ++i) {
        if (i % 40 == 0) in.turn = chance_ball(chance) * 2.0, in.thrust = chance_ball(chance) * 2.0, in.boost = i % 80 == 0;
        world.ships[0].hull = 1;
        const Command command = {1, in};
        world_step(world, cage, g_tuning, {&command, 1}, events);
        const double deep = deepest(world, cage);
        touched += deep > -0.01;
        if (deep > 1e-6 || glm::length(world.ships[0].place) > 20) {
            CHECK(false, "step %d: %.4f m inside, %.1f m from the middle", i, deep, glm::length(world.ships[0].place));
            break;
        }
    }
    CHECK(touched > 500, "it has touched them only in %d steps", touched);
}

// ---- Ships against ships ---------------------------------------------------------------------
void collided()
{
    const auto meet = [](ShipKind a, ShipKind b, double speed) {
        World world;
        world_add(world, g_tuning, a, 0, {0.5, 0, 100}).speed = {0, 0, -speed};
        world_add(world, g_tuning, b, 1, {0, 0, -100}, glm::angleAxis(glm::radians(180.0), glm::dvec3(0, 1, 0))).speed = {0, 0, speed};
        for (Ship& s : world.ships) s.throttle = static_cast<float>(std::min(1.0, speed / (s.kind == ShipKind::Heavy ? 120 : 180)));
        std::vector<Event> events;
        const RockGrid nothing;
        for (int i = 0; i < 360 && world.ships.size() == 2; ++i) {
            world_step(world, nothing, g_tuning, {}, events);
            if (world.ships.size() < 2) break;
            double deep = -1e9;
            for (const Ball& p : ship_balls(world.ships[0], g_tuning.ships[static_cast<int>(a)]))
                for (const Ball& q : ship_balls(world.ships[1], g_tuning.ships[static_cast<int>(b)]))
                    deep = std::max(deep, p.radius + q.radius - glm::length(p.place - q.place));
            CHECK(deep < 1e-6, "step %d: %.4f m inside each other", i, deep);
        }
        return world;
    };
    const World slow = meet(ShipKind::Fighter, ShipKind::Fighter, 8);
    CHECK(slow.ships.size() == 2 && slow.ships[0].hull == 1 && slow.ships[1].hull == 1, "a touch at 8 m/s each costs nothing");
    const World equal = meet(ShipKind::Fighter, ShipKind::Fighter, 100);
    CHECK(equal.ships.size() == 2 && equal.ships[0].hull < 0.9f && std::abs(equal.ships[0].hull - equal.ships[1].hull) < 0.02f, "both lose the same");
    const World heavy = meet(ShipKind::Fighter, ShipKind::Heavy, 100);
    CHECK(heavy.ships.size() == 2 && heavy.ships[0].hull < heavy.ships[1].hull - 0.05f, "the lighter one loses more");
    meet(ShipKind::Fighter, ShipKind::Fighter, 400);
}

}   // namespace

int main()
{
    ways();
    scattered();
    found({});
    found({1e12, -3e11, 7});
    rammed();
    collided();
    return all_checked("touch");
}
