// The fast drive: trips take as long as the design says, a curve around a moon is quicker, nobody ends in a planet.
#include "check.h"
#include "game/sim/drive.h"
#include "game/sim/flight.h"
#include "game/sim/tuning.h"

#include <cmath>
#include <vector>

namespace {

Tuning g_tuning;

struct Trip {
    double seconds = 0, top = 0, lowest = 1e300, sharpest = 0;
    DriveSays end = DriveSays::Nothing;
    Ship ship;
    int charged = 0;
};
// Turns the nose towards a direction, as a hand with a mouse would.
ShipInput towards(const Ship& ship, const glm::dvec3& way)
{
    const glm::dvec3 to = glm::inverse(ship.facing) * glm::normalize(way);
    ShipInput in;
    in.turn = {static_cast<float>(std::clamp(to.y * 6, -1.0, 1.0)), static_cast<float>(std::clamp(-to.x * 6, -1.0, 1.0)), 0};
    if (to.z > 0) in.turn.y = to.x > 0 ? -1.0f : 1.0f;
    return in;
}
// From its place to the goal; `past`: over these points first.
Trip travel(const System& s, Ship ship, size_t goal, std::vector<glm::dvec3> past = {}, double most = 400)
{
    Trip t;
    Drive drive = {.goal = goal};
    CHECK(drive_pressed(drive, ship, s) == DriveSays::Loads, "it loads");
    while (t.seconds < most) {
        if (!past.empty() && glm::dot(past.front() - ship.place, nose_of(ship)) < 0 && drive.state == Drive::State::On && drive.on_for > 5) past.erase(past.begin());
        const glm::dvec3 to = past.empty() ? s.places[goal].place : past.front();
        bool flies = false;
        const ShipInput in = input_cleaned(towards(ship, to - ship.place));
        const DriveSays says = drive_step(drive, ship, in, s, g_tuning, flies);
        if (!flies) flight_step(ship, in, g_tuning.ships[0]);
        t.charged += says == DriveSays::Charged;
        if (drive.state == Drive::State::On || flies) t.seconds += kStep;
        t.top = std::max(t.top, drive.speed), t.lowest = std::min(t.lowest, nearest_ground(s, ship.place).above);
        if (says == DriveSays::Arrives || says == DriveSays::Ground) {
            t.end = says;
            break;
        }
    }
    t.ship = ship;
    return t;
}
Ship beside(const System& s, size_t place, const glm::dvec3& to)
{
    World world;
    return world_add(world, g_tuning, ShipKind::Fighter, 0, s.places[place].place + 4000.0 * glm::normalize(to - s.places[place].place), glm::quatLookAt(glm::normalize(to - s.places[place].place), glm::dvec3(0.1, 1, 0)));
}

void times()
{
    // Two places far from everything, as in the design's table.
    constexpr struct { double km, seconds; } kTable[] = {{60000, 54}, {384000, 65}, {150e6, 101}, {780e6, 111}};
    for (const auto& [km, seconds] : kTable) {
        System s;
        s.bodies.push_back({.ground = Body::Ground::Sun, .name = "S", .place = {0, 1e14, 0}, .radius = 7e8});
        s.places = {{.name = "a", .file = "a"}, {.name = "b", .file = "b", .place = glm::normalize(glm::dvec3(1, 2, 3)) * km * 1000.0}};
        const Trip t = travel(s, beside(s, 0, s.places[1].place), 1);
        std::printf("%.0f km: %.0f s, at most %.0f km/s; estimated %.0f s\n", km, t.seconds, t.top / 1000, drive_time(km * 1000));
        CHECK(t.end == DriveSays::Arrives && std::abs(t.seconds / seconds - 1) < 0.1, "%.0f km take %.1f s", km, t.seconds);
        CHECK(std::abs(drive_time(km * 1000) / t.seconds - 1) < 0.2, "the estimate");
        CHECK(glm::distance(t.ship.place, s.places[1].place) < kLetsGo && glm::length(t.ship.speed) <= kComesOutWith + 1, "it comes out slowly, and there");
    }
}

void ours()
{
    System s;
    CHECK(system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", s).empty(), "the file");
    const Trip there = travel(s, beside(s, 0, s.places[1].place), 1), back = travel(s, beside(s, 1, s.places[0].place), 0);
    std::printf("Kestrel to the mine %.0f s, back %.0f s\n", there.seconds, back.seconds);
    CHECK(there.end == DriveSays::Arrives && back.end == DriveSays::Arrives && there.seconds < 75 && back.seconds < 75, "there and back");
    const Trip again = travel(s, beside(s, 0, s.places[1].place), 1);
    CHECK(again.ship == there.ship && again.seconds == there.seconds, "the same trip twice");
}

// A moon half way and a little beside the straight line: whoever swings past it closely is quicker.
void curve()
{
    System s;
    s.bodies = {{.ground = Body::Ground::Sun, .name = "S", .place = {0, 1e14, 0}, .radius = 7e8}, {.name = "M", .place = {3e7, 3.0e6, 0}, .radius = 1.7e6}};
    s.places = {{.name = "a", .file = "a"}, {.name = "b", .file = "b", .place = {6e8, 0, 0}}};
    const Trip straight = travel(s, beside(s, 0, s.places[1].place), 1);
    double best = 1e9;
    for (const double above : {0.25, 0.29, 0.32}) {
        const Trip t = travel(s, beside(s, 0, {3e7, 1.3e6 - above * 1.7e6, 0}), 1, {{3e7, 3.0e6 - (1 + above) * 1.7e6, 0}});
        if (t.end == DriveSays::Arrives && t.charged > 0) best = std::min(best, t.seconds);
    }
    std::printf("straight %.1f s, around the moon %.1f s\n", straight.seconds, best);
    CHECK(straight.end == DriveSays::Arrives && best < straight.seconds - 2, "the curve is the quick one");
}

// Hands that do anything at all.
void by_chance()
{
    System s;
    (void)system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", s);
    uint64_t chance = 11;
    double lowest = 1e300;
    int ends[10] = {};
    for (int i = 0; i < 1000; ++i) {
        World world;
        const Body& body = s.bodies[1 + chance_next(chance) % (s.bodies.size() - 1)];
        const glm::dvec3 from = body.place + glm::normalize(chance_ball(chance)) * (body.radius + 3e5 + 4e7 * chance_share(chance));
        Ship ship = world_add(world, g_tuning, ShipKind::Fighter, 0, from);
        // Half of them aim at a ground.
        if (i % 2) ship.facing = glm::quatLookAt(glm::normalize(body.place + chance_ball(chance) * body.radius - from), glm::dvec3(0.1, 1, 0));
        Drive drive;
        if (i % 3 == 0) drive.goal = chance_next(chance) % s.places.size();
        (void)drive_pressed(drive, ship, s);
        ShipInput in;
        for (int step = 0; step < 90 * 120; ++step) {
            if (step % 60 == 0) in.turn = glm::vec3(chance_ball(chance)) * (i % 2 ? 0.1f : 1.0f);
            bool flies = false;
            const DriveSays says = drive_step(drive, ship, in, s, g_tuning, flies);
            if (!flies) flight_step(ship, in, g_tuning.ships[0]), keeps_off_the_ground(ship, s);
            lowest = std::min(lowest, nearest_ground(s, ship.place).above);
            if (says == DriveSays::Ground || says == DriveSays::Arrives) ++ends[static_cast<int>(says)];
        }
        CHECK(std::isfinite(glm::length(ship.place)) && std::isfinite(glm::length(ship.speed)), "trip %d", i);
    }
    std::printf("1000 trips by chance: %d ended above a ground, %d at a place; the lowest was %.0f km up\n", ends[static_cast<int>(DriveSays::Ground)], ends[static_cast<int>(DriveSays::Arrives)], lowest / 1000);
    CHECK(lowest > 40e3 && ends[static_cast<int>(DriveSays::Ground)] > 100, "nobody ends in a body");
}

void keys()
{
    System s;
    (void)system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", s);
    World world;
    Ship ship = world_add(world, g_tuning, ShipKind::Fighter, 0, s.places[0].place + glm::dvec3(0, kNoDriveWithin - 100, 0));
    Drive drive;
    bool flies = false;
    CHECK(drive_pressed(drive, ship, s) == DriveSays::TooClose && drive.state == Drive::State::Off, "not beside a station");
    ship.place += glm::dvec3(0, 20000, 0);
    CHECK(drive_pressed(drive, ship, s) == DriveSays::Loads && drive_pressed(drive, ship, s) == DriveSays::Stops, "on, and off again");
    (void)drive_pressed(drive, ship, s);
    for (int i = 0; i < 240; ++i) (void)drive_step(drive, ship, {}, s, g_tuning, flies);
    drive_hit(drive);
    CHECK(std::abs(drive.loaded - 1) < 0.02 && !flies, "a hit costs a second");
    int steps = 0;
    while (drive_step(drive, ship, {}, s, g_tuning, flies) != DriveSays::Goes && ++steps < 1000) {}
    CHECK(std::abs(steps * kStep - 2) < 0.05, "and then it goes");
    for (int i = 0; i < 1200; ++i) (void)drive_step(drive, ship, {}, s, g_tuning, flies);
    CHECK(flies && drive.speed > 1e4, "far out after ten seconds");
    CHECK(drive_pressed(drive, ship, s) == DriveSays::LetsGo && glm::length(ship.speed) < kComesOutWith + 1 && drive.state == Drive::State::Off, "let go in the middle of nowhere");
    CHECK(drive_pressed(drive, ship, s) == DriveSays::Loads, "and on again from there");
}

}   // namespace

// What stands at the goal is still being brought: the drive waits at some distance, for as long as it takes, and goes on when it is there.
void waits()
{
    System s;
    CHECK(system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", s).empty(), "the system");
    for (const double late : {0.0, 10.0, 60.0}) {
        Ship ship = beside(s, 0, s.places[1].place);
        Drive drive = {.goal = 1, .awaited = 1};
        CHECK(drive_pressed(drive, ship, s) == DriveSays::Loads, "it loads");
        double least = 1e300, waited = 0;
        DriveSays end = DriveSays::Nothing;
        for (int step = 0; step < 120 * 300 && end != DriveSays::Arrives; ++step) {
            const glm::dvec3 off = s.places[1].place - ship.place;
            const ShipInput in = input_cleaned(towards(ship, off));
            bool flies = false;
            end = drive_step(drive, ship, in, s, g_tuning, flies);
            if (!flies) flight_step(ship, in, g_tuning.ships[0]);
            if (!drive.awaited) continue;
            least = std::min(least, glm::length(off));
            if (glm::length(off) < 1.2 * kWaitsAt && (waited += kStep) > late) drive.awaited.reset();
        }
        std::printf("a place that is %.0f s late: no closer than %.1f km before it is there\n", late, least / 1000);
        CHECK(end == DriveSays::Arrives && least > 0.35 * kWaitsAt, "it waits, and arrives");
    }
}

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    times();
    ours();
    curve();
    by_chance();
    keys();
    waits();
    return all_checked("drive");
}
