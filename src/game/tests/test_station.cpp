// The station: a shape one can fly through, land in and crash into.
#include "check.h"
#include "game/fight.h"
#include "game/sim/station.h"
#include "game/sim/system.h"

#include <cmath>
#include <vector>

namespace {

Tuning g_tuning;
const Station kPlain = station_at({}, {0, 0, 1});              // its own space is the world

double deepest(const Station& s, const Ship& ship)
{
    double deep = -1e300;
    for (const Ball& b : ship_balls(ship, g_tuning)) deep = std::max(deep, b.radius - station_distance(s, b.place));
    return deep;
}

struct Flown {
    Ship ship;
    double deep = -1e300, slowest = 1e300;
    int hits = 0;
};
// A ship on its own way for so many seconds. `turns`: the station does.
Flown fly(const glm::dvec3& from, const glm::dvec3& speed, double seconds, bool turns)
{
    RockGrid grid;
    grid.station = kPlain;
    World world;
    const uint32_t id = world_add(world, g_tuning, ShipKind::Fighter, 0, from, glm::length(speed) > 0 ? glm::quatLookAt(glm::normalize(speed), glm::dvec3(0.1, 1, 0)) : glm::dquat(1, 0, 0, 0)).id;
    Ship* ship = world_find(world, id);
    ship->speed = speed;
    ship->throttle = static_cast<float>(glm::length(speed)) / g_tuning.ships[0].speed;
    Flown f;
    std::vector<Event> events;
    for (int i = 0; i < static_cast<int>(seconds / kStep); ++i) {
        if (turns) grid.station->turned = station_turned(world.step);
        events.clear();
        const Command command = {id, {}};
        world_step(world, grid, g_tuning, {&command, 1}, events);
        ship = world_find(world, id);
        for (const Event& e : events) f.hits += e.what == Event::What::HitRock;
        if (!ship) break;
        f.ship = *ship;
        f.deep = std::max(f.deep, deepest(*grid.station, *ship));
        f.slowest = std::min(f.slowest, glm::length(ship->speed));
    }
    return f;
}

void shape()
{
    const auto far_from = [](double x, double y, double z) { return station_distance(kPlain, {x, y, z}); };
    CHECK(far_from(0, 0, 0) < -45, "the hub is hollow: %f", far_from(0, 0, 0));
    CHECK(far_from(0, 0, 200) > 60, "no hall: %f", far_from(0, 0, 200));
    CHECK(std::abs(far_from(0, 0, 140) - 4) < 0.1, "the floor of the hall is %f away", far_from(0, 0, 140));
    CHECK(far_from(200, 100, 60) > 10, "one cannot fly between ring and hub: %f", far_from(200, 100, 60));
    CHECK(far_from(573 * std::cos(0.2), 573 * std::sin(0.2), 0) < -10, "the ring is hollow");
    CHECK(far_from(5000, 0, 0) > 4000, "far away: %f", far_from(5000, 0, 0));

    // It never says more than there is: between two places it cannot change by more than they are apart. And wherever a ray stops one touches it, and nowhere before.
    uint64_t chance = 7;
    double worst = 0;
    int touched = 0;
    for (int i = 0; i < 200000; ++i) {
        const glm::dvec3 a = chance_ball(chance) * 750.0, b = a + chance_ball(chance) * 6.0;
        const double from = station_distance(kPlain, a), to = station_distance(kPlain, b);
        if (from > 0 && to <= 0) worst = std::max(worst, from - glm::length(b - a));
    }
    CHECK(worst < 1e-6, "a surface %f m closer than it says", worst);
    for (int i = 0; i < 3000; ++i) {
        const glm::dvec3 from = chance_ball(chance) * 1500.0, to = glm::normalize(chance_ball(chance) * 500.0 - from);
        if (station_distance(kPlain, from) < 3) continue;
        const double t = ray_to_station(kPlain, from, to, 3000, 2.5);
        if (t >= 3000) continue;
        ++touched;
        const double left = station_distance(kPlain, from + to * t) - 2.5;
        CHECK(std::abs(left) < 0.05, "a ray stops %f m before it", left);
        for (double s = 0; s < t; s += 7) CHECK(station_distance(kPlain, from + to * s) > 2.4, "a ray has gone through something at %f of %f", s, t);
    }
    CHECK(touched > 500, "only %d rays have met it", touched);

    double length = 0;
    for (const uint64_t step : {0ull, 1ull, 1443ull, 2886ull, 4000ull, 5771ull}) length = std::max(length, std::abs(glm::length(station_turned(step)) - 1));
    CHECK(length < 1e-12, "cosine and sine of nothing");
    CHECK(glm::length(station_turned(1443) - glm::dvec2(0, 1)) < 1e-12 && station_turned(0) == station_turned(kStationSteps), "a quarter and a whole turn");
}

void ships()
{
    // Into the wall of the hub, into the floor of the hall, along the ring.
    for (const auto& [from, speed] : {std::pair{glm::dvec3(60, 200, 0), glm::dvec3(0, -90, 0)}, {glm::dvec3(10, 5, 420), glm::dvec3(0, 0, -150)}, {glm::dvec3(700, 0, 10), glm::dvec3(-160, 5, 0)}, {glm::dvec3(330, 60, 60), glm::dvec3(-10, -60, -60)}}) {
        const Flown f = fly(from, speed, 6, false);
        CHECK(f.hits > 0 && f.ship.hull < 1 && f.slowest < 0.8 * glm::length(speed), "from %.0f %.0f %.0f it has hit nothing", from.x, from.y, from.z);
        CHECK(f.deep < 1e-6, "%f m inside the station", f.deep);
    }
    // Between ring and hub, and into the hall and no farther than its middle.
    const Flown through = fly({215, 140, 300}, {0, 0, -120}, 5, false), in = fly({0, 0, 420}, {0, 0, -100}, 2.2, false);
    CHECK(through.hits == 0 && through.ship.place.z < -200, "one cannot fly through the ring");
    CHECK(in.hits == 0 && in.ship.place.z < 220, "one cannot fly into the hall");
    // A spoke comes round and takes along whoever waits in its way.
    const Flown swept = fly({450, 90, 0}, {}, 6, true);
    CHECK(swept.hits > 0 && swept.deep < 1e-6 && glm::length(swept.ship.place - glm::dvec3(450, 90, 0)) > 20, "a spoke has gone through somebody: %f m inside", swept.deep);
}

void shots_and_waves()
{
    RockGrid grid({{.place = {0, 2000, 0}, .size = 50}});
    grid.station = kPlain;
    uint32_t which = 0;
    const float free = ray_to_rock(grid, {500, 0, 90}, {-1, 0, 0}, 1000, 0, &which);
    CHECK(free > 380 && free < 400 && which == kTheStation, "a shot at the hub flies %f m", static_cast<double>(free));
    CHECK(glm::dot(normal_of(grid, which, {500 - static_cast<double>(free), 0, 90}), glm::dvec3(1, 0, 0)) > 0.9, "and leaves it in the wrong direction");
    CHECK(ray_to_rock(grid, {0, 1000, 0}, {0, 1, 0}, 2000, 0, &which) == 950 && which == 0, "a rock behind the station");

    // In a fight it stands where the scene shows it, and turns.
    Fight fight = fight_begin(3, g_tuning, true);
    CHECK(fight.grid.station && glm::length(fight.grid.station->place - kStation) < 1e-9, "a fight without a station");
    std::vector<Event> events;
    for (int i = 0; i < 240; ++i) fight_step(fight, {}, events);
    CHECK(fight.grid.station && glm::length(fight.grid.station->turned - station_turned(239)) < 1e-12, "it does not turn");
}

// The mine: measured from its file, not written down. Its rock is solid, one gets into its pit, and nothing about it moves.
void mine()
{
    System system;
    const std::string wrong = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", system);
    CHECK(wrong.empty() && system.places[1].shape && !system.places[0].shape, "the mine has a shape, and Kestrel its own numbers: %s", wrong.c_str());
    if (!system.places[1].shape) return;
    Station s = station_at({1e9, 0, 0}, {0, 0, 1}, system.places[1].shape);
    station_turns(s, 1443);
    CHECK(s.turned == glm::dvec2(1, 0) && station_speed(s, {1e9 + 500, 0, 0}) == glm::dvec3(0), "it rests");
    const auto far_from = [&](double x, double y, double z) { return station_distance(s, {1e9 + x, y, z}); };
    CHECK(far_from(0, 0, 0) < -50 && far_from(0, 0, -300) < -40, "the rock is solid: %f", far_from(0, 0, 0));
    CHECK(far_from(60, -60, 330) > 15, "there is no room in the pit: %f", far_from(60, -60, 330));
    CHECK(far_from(3000, 0, 0) > 2000 && far_from(3000, 0, 0) < 3000, "far away: %f", far_from(3000, 0, 0));
    int touched = 0;
    uint64_t chance = 5;
    for (int i = 0; i < 3000; ++i) {
        const glm::dvec3 from = s.place + chance_ball(chance) * 1500.0, to = glm::normalize(s.place + chance_ball(chance) * 500.0 - from);
        if (station_distance(s, from) < 3) continue;
        const double t = ray_to_station(s, from, to, 3000, 2.5);
        if (t >= 3000) continue;
        ++touched;
        const double left = station_distance(s, from + to * t) - 2.5;
        CHECK(std::abs(left) < 0.3, "a ray stops %f m before it", left);
        for (double way = 0; way < t; way += 7) CHECK(station_distance(s, from + to * way) > 2, "a ray has gone through something at %f of %f", way, t);
    }
    CHECK(touched > 1000, "only %d rays have met it", touched);
    for (const glm::dvec3 from : {glm::dvec3(40, -900, 60), glm::dvec3(60, -60, 900), glm::dvec3(-900, 100, -80)}) {
        const glm::dvec3 speed = glm::normalize(glm::dvec3(60, -60, 0) - from) * 180.0;
        RockGrid grid;
        grid.station = s;
        World world;
        const uint32_t id = world_add(world, g_tuning, ShipKind::Fighter, 0, s.place + from, glm::quatLookAt(glm::normalize(speed), glm::dvec3(0.1, 1, 0))).id;
        world_find(world, id)->speed = speed, world_find(world, id)->throttle = 1;
        std::vector<Event> events;
        int hits = 0;
        double deep = -1e300;
        for (int i = 0; i < 120 * 8 && world_find(world, id); ++i) {
            events.clear();
            const Command command = {id, {}};
            world_step(world, grid, g_tuning, {&command, 1}, events);
            for (const Event& e : events) hits += e.what == Event::What::HitRock;
            if (const Ship* ship = world_find(world, id)) deep = std::max(deep, deepest(s, *ship));
        }
        CHECK(hits > 0 && deep < 0.05, "from %.0f %.0f %.0f: %d hits, %f m inside the mine", from.x, from.y, from.z, hits, deep);
    }
}

// Whole fights in the middle of it, where no fight begins: nobody may end up in a wall, and pilots have to see it.
void fights()
{
    int hits = 0, lost = 0, ended = 0;
    double seconds = 0, flown = 0, close = 0, closest = 1e300;       // flown, close: seconds of all ships, and of those within 100 m of a wall
    for (uint64_t seed = 1; seed <= 12; ++seed) {
        Fight fight = fight_begin(seed, g_tuning, true);
        fight.grid = RockGrid();
        fight.grid.station = station_at({0, 0, 1e5}, kStationLooks);
        int wave = 0;
        std::vector<Event> events;
        for (int i = 0; i < 120 * 150 && fight.state == Fight::State::Runs; ++i, seconds += kStep) {
            events.clear();
            fight_step(fight, {}, events);
            if (fight.wave != wave) {                             // it stands between both sides now, and they have to meet in it
                wave = fight.wave;
                glm::dvec3 middle[2] = {}, count = {};
                for (const Ship& s : fight.world.ships) middle[s.side] += s.place, count[s.side] += 1;
                fight.grid.station->place = (middle[0] / std::max(count[0], 1.0) + middle[1] / std::max(count[1], 1.0)) * 0.5;
                for (const Ship& s : fight.world.ships)
                    if (station_distance(*fight.grid.station, s.place) < 50) fight.grid.station->place.x += 1e5;      // somebody is there already: without it
            }
            for (const Event& e : events) hits += e.what == Event::What::HitRock && e.strength > 0 && station_distance(*fight.grid.station, e.at) < 1;
            for (const Ship& s : fight.world.ships) {
                const double deep = deepest(*fight.grid.station, s);
                const double room = station_distance(*fight.grid.station, s.place);
                flown += kStep, close += room < 100 ? kStep : 0, closest = std::min(closest, room);
                CHECK(deep < 1e-6, "seed %d, after %.2f s: somebody is %f m inside the station", static_cast<int>(seed), i * kStep, deep);
                if (deep > 1e-6) return;
            }
            for (const Event& e : events)
                if (e.what == Event::What::ShipGone && e.other == 0) ++lost;
        }
        ended += fight.state != Fight::State::Runs;
    }
    std::printf("12 fights in the station, %.0f s: %d hard hits at its walls, %d ships lost to nobody's shots, %d fights over; ships are within 100 m of a wall for %.0f of %.0f s, the closest %.1f m\n", seconds, hits, lost, ended, close, flown, closest);
    CHECK(close > 100, "nobody has come close to it: this says nothing");
    CHECK(hits < 0.05 * seconds, "pilots do not see the station: %d hits", hits);
}

}   // namespace

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    shape();
    ships();
    shots_and_waves();
    mine();
    fights();
    return all_checked("station");
}
