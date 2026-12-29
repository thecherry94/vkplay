// The raiders' nest: somebody comes close, they fly out of their caves without touching a wall, wave after wave, and in the end there is something to take. Then whole fights, by pilots alone.
#include "check.h"
#include "game/journey.h"

#include <algorithm>
#include <cmath>

namespace {

Tuning g_tuning;
System g_system;

constexpr size_t kNestPlace = 3;

Journey before_it(uint64_t seed, bool pilot, const glm::dvec3& own)
{
    Journey j = journey_begin(seed, g_system, g_tuning, pilot, kNestPlace);
    journey_at(j, kNestPlace, place_things(g_system, kNestPlace, seed));
    const Station s = station_at(g_system.places[kNestPlace].place, g_system.places[kNestPlace].looks);
    Ship& me = *world_find(j.fight.world, j.fight.player);
    const glm::dvec3 off = s.place + s.stands * own - me.place;
    for (Ship& ship : j.fight.world.ships) ship.place += off;
    return j;
}

int theirs(const Journey& j) { return static_cast<int>(std::ranges::count(j.fight.world.ships, kTheirs, &Ship::side)); }

// Whoever wins has to be somebody who cannot lose: all of them vanish as soon as they have been seen to be out.
void waves()
{
    Journey j = before_it(3, false, {0, 300, 3000});
    CHECK(j.last_station == 0, "nobody begins again at the raiders'");
    Ship& me = *world_find(j.fight.world, j.fight.player);
    me.hull = 0.3f, me.missiles = 0;
    std::vector<Event> events;
    int seen = 0, more = 0, out = 0, touched = 0;
    double closest = 1e9;
    for (int step = 0; step < 120 * 120 && j.nest.state != Nest::State::Empty; ++step) {
        events.clear();
        (void)journey_step(j, {}, false, events);
        seen += j.said == AmbushSays::NestSees, more += j.said == AmbushSays::NestMore;
        for (Ship& s : j.fight.world.ships) s.shield = 1, s.hull = s.side == kOurs ? 0.3f : 1.0f;
        for (const Event& e : events) touched += e.what == Event::What::HitRock && e.strength > 0;
        if (theirs(j) == 0 || j.nest.since < 1) continue;
        bool all_out = true;
        for (const Ship& s : j.fight.world.ships)
            if (s.side == kTheirs) closest = std::min(closest, station_distance(*j.fight.grid.station, s.place)), all_out &= station_distance(*j.fight.grid.station, s.place) > 150;
        if (all_out) out += theirs(j), std::erase_if(j.fight.world.ships, [](const Ship& s) { return s.side == kTheirs; }), std::erase_if(j.fight.pilots, [&](const Pilot& p) { return !world_find(j.fight.world, p.ship); });
    }
    std::printf("%d raiders came out, %.1f m from a wall at the closest, %d touched something\n", out, closest, touched);
    CHECK(seen == 1 && more == kNestWaves - 1 && out == 8 && j.nest.wave == kNestWaves && touched == 0, "seen %d, more %d, out %d, wave %d, touched %d", seen, more, out, j.nest.wave, touched);
    Ship& ship = *world_find(j.fight.world, j.fight.player);
    CHECK(ship.hull < 0.31f && ship.missiles == 0, "nobody is mended there");
    const Station s = station_at(g_system.places[kNestPlace].place, g_system.places[kNestPlace].looks);
    ship.place = s.place + s.stands * (kNestStores + glm::dvec3(-40, 50, 60)), ship.speed = {};
    (void)journey_step(j, {}, false, events);
    CHECK(j.said == AmbushSays::Salvaged && world_find(j.fight.world, j.fight.player)->hull == 1 && world_find(j.fight.world, j.fight.player)->missiles > 0, "their stores");
    (void)journey_step(j, {}, false, events);
    CHECK(j.said == AmbushSays::Nothing && j.nest.state == Nest::State::Done, "once");
    journey_at(j, {}, {});
    (void)journey_step(j, {}, false, events);
    CHECK(j.nest == Nest{}, "whoever comes back finds others there");
}

void fights()
{
    constexpr int kFights = 40;
    int won = 0, runs = 0, waves = 0, walls = 0;
    double seconds = 0;
    for (uint64_t seed = 1; seed <= kFights; ++seed) {
        Journey j = before_it(seed, true, {200, 250, 2600});
        std::vector<Event> events;
        bool over = false;
        int wave = 0;
        for (int step = 0; step < 120 * 420 && !over; ++step, seconds += kStep) {
            events.clear();
            (void)journey_step(j, {}, false, events);
            for (const Event& e : events) walls += e.what == Event::What::HitRock && e.strength > 0.02f;
            wave = std::max(wave, j.nest.wave);
            const bool alive = world_find(j.fight.world, j.fight.player) != nullptr;
            over = !alive || j.nest.state == Nest::State::Empty, won += over && alive;
        }
        runs += !over, waves += wave;
    }
    std::printf("the nest: %d of %d fights are won, %d go on after seven minutes, %.0f s on average, %.1f waves, %.1f hard hits at rock in a fight\n", won, kFights, runs, seconds / kFights, static_cast<double>(waves) / kFights, static_cast<double>(walls) / kFights);
    CHECK(won > 0.35 * kFights && won < 0.8 * kFights && runs < 0.15 * kFights, "too hard, too easy, or endless");
}

}   // namespace

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    waves();
    fights();
    return all_checked("nest");
}
