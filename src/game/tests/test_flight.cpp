// A ship alone in empty space: does it fly as the table says?
#include "game/sim/flight.h"
#include "game/sim/touch.h"
#include "game/sim/tuning.h"
#include "game/tests/check.h"
#include "game/tests/numbers.h"

#include <cmath>
#include <limits>

namespace {

const Tuning g_tuning = committed_tuning();
const RockGrid g_nothing;

int steps(double seconds) { return static_cast<int>(std::lround(seconds / kStep)); }

struct Flight {
    World world;
    explicit Flight(ShipKind kind = ShipKind::Fighter, glm::dvec3 place = {}) { world_add(world, g_tuning, kind, 0, place); }
    Ship& ship() { return world.ships[0]; }
    void fly(double seconds, const ShipInput& input)
    {
        std::vector<Event> events;
        const Command command = {ship().id, input};
        for (int i = 0; i < steps(seconds); ++i) world_step(world, g_nothing, g_tuning, {&command, 1}, events);
    }
};

ShipInput ahead() { ShipInput in; in.thrust.z = 1; return in; }
ShipInput left(float how = 1) { ShipInput in; in.turn.y = how; return in; }

double degrees_between(glm::dvec3 a, glm::dvec3 b)
{
    return glm::degrees(std::atan2(glm::length(glm::cross(a, b)), glm::dot(a, b)));
}

void speeds()
{
    struct Case { ShipKind kind; bool boost; double speed, after; };
    for (const Case c : {Case{ShipKind::Fighter, false, 180, 1.5}, {ShipKind::Fighter, true, 400, 1.5}, {ShipKind::Heavy, false, 120, 3},
                         {ShipKind::Heavy, true, 220, 3}, {ShipKind::Light, false, 160, 1.5}}) {
        Flight f(c.kind);
        ShipInput in = ahead();
        in.boost = c.boost;
        f.fly(c.after * 0.8, in);
        CHECK(glm::length(f.ship().speed) < c.speed * 0.9, "%.1f m/s too early", glm::length(f.ship().speed));
        f.fly(c.after * 0.2, in);
        const double reached = glm::length(f.ship().speed);
        CHECK(std::abs(reached - c.speed) < c.speed * 0.01, "%.1f m/s instead of %.0f", reached, c.speed);
        f.fly(5, in);
        CHECK(glm::length(f.ship().speed) < c.speed * 1.0001, "%.3f m/s is faster than allowed", glm::length(f.ship().speed));
        CHECK(degrees_between(f.ship().speed, {0, 0, -1}) < 0.01, "it flies somewhere else");
        // Without a hand on the controls it keeps the speed that the table allows without boost.
        f.fly(3, {});
        const double kept = c.kind == ShipKind::Heavy ? 120 : c.kind == ShipKind::Light ? 160 : 180;
        CHECK(std::abs(glm::length(f.ship().speed) - kept) < 1, "%.1f m/s kept", glm::length(f.ship().speed));
    }
}

void turns()
{
    for (const auto& [kind, rate] : {std::pair{ShipKind::Fighter, 90.0}, {ShipKind::Heavy, 45.0}}) {
        for (const glm::vec3 turn : {glm::vec3(1, 0, 0), glm::vec3(-1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, -1, 0)}) {
            Flight f(kind);
            ShipInput in;
            in.turn = turn;
            f.fly(0.3, in);
            const glm::dvec3 before = nose_of(f.ship());
            f.fly(1, in);
            const double angle = degrees_between(before, nose_of(f.ship()));
            CHECK(std::abs(angle - rate) < rate * 0.05, "%.1f degrees in a second instead of %.0f", angle, rate);
        }
    }
    // Which way is which: nose up, nose left, and a roll to the left lowers the left wing.
    Flight up, port, roll;
    ShipInput in;
    in.turn = {1, 0, 0}, up.fly(0.5, in);
    in.turn = {0, 1, 0}, port.fly(0.5, in);
    in.turn = {0, 0, 1}, roll.fly(0.3, in);
    CHECK(nose_of(up.ship()).y > 0.3, "the nose goes up");
    CHECK(nose_of(port.ship()).x < -0.3, "the nose goes left");
    CHECK((roll.ship().facing * glm::dvec3(-1, 0, 0)).y < -0.3, "the left wing goes down");
    // Up and left at once is not faster than one of them.
    Flight both;
    in.turn = {1, 1, 0}, both.fly(3, in);
    CHECK(glm::length(both.ship().spin) < glm::radians(90.5f), "%.1f degrees a second", glm::degrees(glm::length(both.ship().spin)));
}

void assist()
{
    // A quarter turn at full speed. The whole thing takes 2 s, the turn itself 1.
    Flight f;
    f.fly(3, ahead());
    f.fly(1, left());
    f.fly(1, {});
    CHECK(degrees_between(f.ship().speed, nose_of(f.ship())) < 2, "%.2f degrees beside the nose", degrees_between(f.ship().speed, nose_of(f.ship())));
    CHECK(degrees_between(nose_of(f.ship()), {0, 0, -1}) > 80, "it has turned");

    // Without the assist nothing bends its way.
    Flight d;
    d.fly(3, ahead());
    const glm::dvec3 before = d.ship().speed;
    ShipInput in = left();
    in.assist_off = true;
    d.fly(2, in);
    in.turn = {};
    d.fly(1, in);
    CHECK(glm::length(d.ship().speed - before) <= 1e-9 * glm::length(before), "it has lost its way by %g m/s", glm::length(d.ship().speed - before));
    CHECK(degrees_between(nose_of(d.ship()), before) > 170, "it looks back: %.1f degrees", degrees_between(nose_of(d.ship()), before));
    // Released, the engines take back all of it, but not at once.
    d.fly(1, {});
    CHECK(degrees_between(d.ship().speed, nose_of(d.ship())) > 2 || glm::length(d.ship().speed) < 170, "sooner than after a second");
    d.fly(1, {});
    CHECK(degrees_between(d.ship().speed, nose_of(d.ship())) < 2 && glm::length(d.ship().speed) > 175, "%.1f degrees, %.1f m/s after 2 s",
        degrees_between(d.ship().speed, nose_of(d.ship())), glm::length(d.ship().speed));

    // Thrust never makes a drifting ship faster than it may be, and never slows down one that already is.
    Flight t;
    in = ahead();
    in.assist_off = true;
    t.fly(10, in);
    CHECK(std::abs(glm::length(t.ship().speed) - 180) < 0.1, "%.2f m/s by thrust alone", glm::length(t.ship().speed));
    t.ship().speed = {0, 0, -400};
    t.fly(1, in);
    CHECK(std::abs(glm::length(t.ship().speed) - 400) < 1e-6, "%.6f m/s, it had 400", glm::length(t.ship().speed));
}

void rests()
{
    Flight f(ShipKind::Fighter, {1000.25, -3, 7});
    f.fly(1, {});
    const Ship before = f.ship();
    f.fly(600, {});
    CHECK(f.ship().place == before.place && f.ship().facing == before.facing && f.ship().speed == before.speed, "nobody has touched it");
    CHECK(std::abs(glm::length(f.ship().facing) - 1) < 1e-12, "|facing| = 1 + %g", glm::length(f.ship().facing) - 1);
    ShipInput in;
    in.turn = {0.3f, -0.7f, 0.2f};
    f.fly(600, in);
    CHECK(std::abs(glm::length(f.ship().facing) - 1) < 1e-12, "|facing| = 1 + %g after ten minutes of turning", glm::length(f.ship().facing) - 1);
}

// The planet's side of the sun: neighbouring numbers are 0.12 mm apart there, and a minute has 7200 steps.
void anywhere()
{
    const glm::dvec3 there = {1e12, 0, 0};
    Flight a, b(ShipKind::Fighter, there);
    double worst = 0;
    for (int second = 0; second < 60; ++second) {
        ShipInput in;
        in.thrust = {second % 7 == 3 ? 0.6f : 0.0f, second % 5 == 1 ? -0.5f : 0.0f, 1};
        in.turn = {0.31f * static_cast<float>(second % 3 - 1), 0.17f, second % 4 == 0 ? 0.5f : 0.0f};
        in.boost = second % 11 == 0;
        in.assist_off = second % 13 == 5;
        a.fly(1, in), b.fly(1, in);
        worst = std::max(worst, glm::length((b.ship().place - there) - a.ship().place));
    }
    CHECK(glm::length(a.ship().place) > 1000, "it has gone %.0f m", glm::length(a.ship().place));
    CHECK(worst < 1e-3, "%.3f mm apart", worst * 1e3);
    std::printf("around 10^12 m and around 0: at most %.4f mm apart in a minute\n", worst * 1e3);
}

void nonsense()
{
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    ShipInput wild, tame;
    wild.turn = {nan, 5, -inf}, tame.turn = {0, 1, -1};
    wild.thrust = {-7, nan, inf}, tame.thrust = {-1, 0, 1};
    wild.aim = {nan, 1, 2};
    Flight a, b;
    a.fly(2, wild), b.fly(2, tame);
    CHECK(a.ship() == b.ship(), "nonsense counts as the nearest sense");

    const auto off_the_nose = [](glm::vec3 aim) {
        ShipInput in;
        in.aim = aim;
        const glm::dvec3 cleaned = input_cleaned(in).aim;
        CHECK(std::abs(glm::length(cleaned) - 1) < 1e-6, "length %f", glm::length(cleaned));
        return degrees_between(cleaned, {0, 0, -1});
    };
    CHECK(off_the_nose({0, 0, 0}) < 1e-3, "no direction is ahead");
    CHECK(off_the_nose({nan, 1, 2}) < 1e-3, "no number is ahead");
    CHECK(off_the_nose({inf, 0, -1}) < 1e-3, "neither is an endless one");
    CHECK(std::abs(off_the_nose({0.1f, 0, -1}) - 5.71) < 0.01, "a direction in the cone stays: %f", off_the_nose({0.1f, 0, -1}));
    CHECK(std::abs(off_the_nose({5, 0, -1}) - kAimCone) < 0.01, "one beside it comes to its edge: %f", off_the_nose({5, 0, -1}));
    CHECK(std::abs(off_the_nose({0, 1e-3f, 1}) - kAimCone) < 0.01, "one to the back as well: %f", off_the_nose({0, 1e-3f, 1}));
}

void twice()
{
    Flight a, b;
    for (Flight* f : {&a, &b})
        for (int i = 0; i < 200; ++i) {
            ShipInput in = left(static_cast<float>(i % 7) / 7);
            in.thrust = {0.1f * static_cast<float>(i % 3), 0, 1};
            in.assist_off = i % 11 == 0;
            f->fly(0.1, in);
        }
    CHECK(a.world == b.world, "the same commands, another world");
    CHECK(a.world.step == 2400, "%llu steps", static_cast<unsigned long long>(a.world.step));
    // Commands for somebody who is not there are nobody's business.
    std::vector<Event> events;
    const Command command = {77, ahead()};
    world_step(a.world, g_nothing, g_tuning, {&command, 1}, events);
    world_step(b.world, g_nothing, g_tuning, {}, events);
    CHECK(a.world == b.world, "a command for a ship that is gone");
}

}   // namespace

int main()
{
    speeds();
    turns();
    assist();
    rests();
    anywhere();
    nonsense();
    twice();
    return all_checked("flight");
}
