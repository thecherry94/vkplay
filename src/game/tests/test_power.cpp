// Power: what is given is taken from somewhere, and each unit does what it says.
#include "game/sim/burst.h"
#include "game/sim/parts.h"
#include "game/tests/check.h"
#include "game/tests/numbers.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

const Tuning g_tuning = committed_tuning();
const RockGrid g_nothing;

struct Pair {                           // ours, and somebody 400 metres ahead who does nothing
    World world;
    std::vector<Event> events;
    explicit Pair(Powers ours = {2, 2, 2}, Powers theirs = {2, 2, 2})
    {
        world_add(world, g_tuning, ShipKind::Fighter, 0, {}).power = ours;
        world_add(world, g_tuning, ShipKind::Light, 1, {0, 0, -400}).power = theirs;
        us().armed = 1;
    }
    Ship& us() { return world.ships[0]; }
    Ship& them() { return world.ships[1]; }
    void step(const ShipInput& in)
    {
        const Command command = {1, in};
        world_step(world, g_nothing, g_tuning, {&command, 1}, events);
    }
    void go(double seconds, const ShipInput& in) { for (int i = 0; i < std::lround(seconds / kStep) && world.ships.size() == 2; ++i) step(in); }
};
ShipInput asks(int power) { ShipInput in; in.armed = true, in.power = static_cast<uint8_t>(power); return in; }

void shifts()
{
    Powers p = {2, 2, 2};
    CHECK(power_shift(p, Power::Engines) && p == Powers({3, 1.5f, 1.5f}), "half a unit from each");
    CHECK(power_shift(p, Power::Engines) && p == Powers({4, 1, 1}), "and again");
    CHECK(!power_shift(p, Power::Engines) && p == Powers({4, 1, 1}), "no more than four");
    CHECK(power_shift(p, Power::Weapons) && p == Powers({3.5f, 2, 0.5f}), "%.1f %.1f %.1f", static_cast<double>(p[0]), static_cast<double>(p[1]), static_cast<double>(p[2]));
    CHECK(power_shift(p, Power::Weapons) && power_shift(p, Power::Weapons) && p[2] == 0 && p[1] == 4 && p[0] == 2, "whoever has nothing left gives nothing, and the other gives more");
    uint64_t chance = 5;
    for (int i = 0; i < 100000; ++i) {
        (void)power_shift(p, static_cast<Power>(chance_next(chance) % 3));
        if (power_sound(p)) continue;
        CHECK(false, "after %d: %f %f %f", i, static_cast<double>(p[0]), static_cast<double>(p[1]), static_cast<double>(p[2]));
        break;
    }
    CHECK(!power_sound({4, 4, 4}) && !power_sound({7, -1, 0}) && !power_sound({NAN, 3, 3}) && !power_sound({5, 1, 0}), "nonsense out of a file");
}

void keys()
{
    Pair p;
    p.go(0.5, asks(1));
    CHECK(p.us().power == Powers({3, 1.5f, 1.5f}), "held is pressed once");
    p.go(0.1, asks(0)), p.go(0.1, asks(1)), p.go(0.1, asks(3));
    CHECK(p.us().power == Powers({3.5f, 0.5f, 2}), "%.1f %.1f %.1f", static_cast<double>(p.us().power[0]), static_cast<double>(p.us().power[1]), static_cast<double>(p.us().power[2]));
    p.go(0.1, asks(4));
    CHECK(p.us().power == Powers({2, 2, 2}), "evenly");
    CHECK(std::ranges::count(p.events, Event::What::PowerShifts, &Event::what) == 4 && p.them().power == Powers({2, 2, 2}), "each is told, and nobody else's changes");
}

void even_is_as_it_was()
{
    Ship ship;
    const ShipNumbers n = g_tuning.ships[0];
    CHECK(weakened(n, ship, g_tuning.hulls.parts[0]) == n, "with even power nothing is different");
}

void engines()
{
    double fast[3] = {}, burst[3] = {}, back[3] = {};
    const Powers all[3] = {{0, 3, 3}, {2, 2, 2}, {4, 1, 1}};
    for (int i = 0; i < 3; ++i) {
        Pair p(all[i]);
        p.them().place.x = 900;
        ShipInput in;
        in.thrust.z = 1;
        p.go(5, in);
        fast[i] = glm::length(p.us().speed);
        in.burst = true;
        for (int k = 0; k < 220; ++k) p.step(in), burst[i] = std::max(burst[i], glm::length(p.us().speed));
        in.burst = false;
        for (p.us().charges = 0; p.us().charges < 1 && back[i] < 200; back[i] += kStep) p.step(in);
    }
    std::printf("engines with 0, 2, 4: %.0f %.0f %.0f m/s; a burst %.0f %.0f %.0f m/s, stored again in %.0f %.0f %.0f s\n", fast[0], fast[1], fast[2], burst[0], burst[1], burst[2], back[0], back[1], back[2]);
    CHECK(fast[0] < 0.85 * fast[1] && fast[2] > 1.15 * fast[1] && std::abs(fast[1] - 180) < 2, "speed");
    CHECK(burst[0] < 0.75 * burst[1] && burst[2] > 1.25 * burst[1], "bursts: how hard");
    CHECK(back[0] > 3 * back[1] && back[2] < 0.55 * back[1], "and how soon");
}

void weapons_and_shields()
{
    // How long a laser needs for a shield, by who has put his power where.
    const auto until_down = [](Powers ours, Powers theirs) {
        Pair p(ours, theirs);
        ShipInput in = asks(0);
        in.first = true;
        double t = 0;
        for (; t < 30 && p.world.ships.size() == 2 && p.them().shield > 0; t += kStep) p.step(in);
        return t;
    };
    const double even = until_down({2, 2, 2}, {2, 2, 2}), strong = until_down({1, 4, 1}, {2, 2, 2}), weak = until_down({3, 0, 3}, {2, 2, 2}), tough = until_down({2, 2, 2}, {1, 1, 4}), bare = until_down({2, 2, 2}, {3, 3, 0});
    std::printf("a shield holds against a laser: %.2f s; %.2f and %.2f with 4 and 0 for the laser, %.2f and %.2f with 4 and 0 for the shield\n", even, strong, weak, tough, bare);
    CHECK(strong < 0.85 * even && weak > 1.25 * even && tough > 1.25 * even && bare < 0.85 * even, "who gives more has more");

    const auto hot = [](Powers ours) {
        Pair p(ours);
        p.them().place = {5000, 0, 0};
        ShipInput in = asks(0);
        in.first = true;
        double t = 0;
        for (; t < 60 && !p.us().overheated; t += kStep) p.step(in);
        return t;
    };
    CHECK(hot({1, 4, 1}) > 1.5 * hot({2, 2, 2}) && hot({3, 0, 3}) < 0.6 * hot({2, 2, 2}), "a laser with power stays cool: %.1f, %.1f, %.1f s", hot({3, 0, 3}), hot({2, 2, 2}), hot({1, 4, 1}));

    const auto whole_again = [](Powers ours) {
        Pair p(ours);
        p.them().place = {5000, 0, 0}, p.us().shield = 0.2f, p.us().unhurt = 0;
        double t = 0;
        for (; t < 200 && p.us().shield < 1; t += kStep) p.step({});
        return t;
    };
    std::printf("a shield is whole again after %.1f s; %.1f with 4, %.1f with 0\n", whole_again({2, 2, 2}), whole_again({1, 1, 4}), whole_again({3, 3, 0}));
    CHECK(whole_again({1, 1, 4}) < 0.6 * whole_again({2, 2, 2}) && whole_again({3, 3, 0}) > 2 * whole_again({2, 2, 2}), "and comes back sooner");
}

}   // namespace

int main()
{
    shifts(), keys(), even_is_as_it_was(), engines(), weapons_and_shields();
    return all_checked("power");
}
