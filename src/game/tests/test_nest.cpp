// The raiders' nest: somebody comes close, they fly out of their caves without touching a wall, wave after wave, and in the end there is something to take. Then whole fights, by pilots alone.
#include "check.h"
#include "game/journey.h"
#include "game/pilots/gunner.h"
#include "game/sim/ways.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace {

Tuning g_tuning;
System g_system;

constexpr size_t kNestPlace = 3;

Journey before_it(uint64_t seed, bool pilot, const glm::dvec3& own)
{
    Journey j = journey_begin(seed, g_system, g_tuning, pilot, kNestPlace);
    journey_at(j, kNestPlace, place_things(g_system, kNestPlace, seed));
    const Station& s = *j.fight.grid.station;
    Ship& me = *world_find(j.fight.world, j.fight.player);
    const glm::dvec3 off = s.place + s.stands * own - me.place;
    for (Ship& ship : j.fight.world.ships) ship.place += off;
    return j;
}
const Den& den() { return *g_system.places[kNestPlace].den; }

// Whoever wins has to be somebody who cannot lose: all of them vanish as soon as they have been seen to be out.
void waves()
{
    for (uint64_t seed = 1; seed <= 12; ++seed) {
        Journey j = before_it(seed, false, {0, 300, 3000});
        CHECK(j.last_station == 0, "nobody begins again at the raiders'");
        Ship& me = *world_find(j.fight.world, j.fight.player);
        me.hull = 0.3f, me.missiles = 0;
        std::vector<Event> events;
        int seen = 0, more = 0, out = 0, touched = 0, sent = 0;
        for (int step = 0; step < 120 * 160 && j.nest.state != Nest::State::Empty; ++step) {
            events.clear();
            (void)journey_step(j, {}, false, events);
            if (step == 0) {
                for (const Nest::Wave& w : j.nest.sends) sent += w.light + w.heavy;
                CHECK(nest_left(j.nest) == sent && sent >= 4 && sent <= 9, "%d raiders", sent);
                world_find(j.fight.world, j.nest.dish)->hull = 0;              // nobody comes to help: that is another test
            }
            seen += j.said == AmbushSays::NestSees, more += j.said == AmbushSays::NestMore;
            for (Ship& s : j.fight.world.ships) if (s.id != j.nest.dish) s.shield = 1, s.hull = s.side == kOurs ? 0.3f : 1.0f;
            for (const Event& e : events) touched += e.what == Event::What::HitRock && e.strength > 0;
            if (fight_enemies(j.fight) == 0 || j.nest.since < 1) continue;
            const auto out_of_it = [&](const Ship& s) { return s.side != kTheirs || !flies(s.kind) || station_distance(*j.fight.grid.station, s.place) > 60; };
            if (std::ranges::all_of(j.fight.world.ships, out_of_it)) {
                out += fight_enemies(j.fight), std::erase_if(j.fight.world.ships, [](const Ship& s) { return s.side == kTheirs && flies(s.kind); });
                std::erase_if(j.fight.pilots, [&](const Pilot& p) { return !world_find(j.fight.world, p.ship); });
            }
        }
        CHECK(seen == 1 && more == static_cast<int>(j.nest.sends.size()) - 1 && out == sent && touched <= 1, "seed %d: seen %d, more %d, out %d of %d, touched %d", static_cast<int>(seed), seen, more, out, sent, touched);
        Ship& ship = *world_find(j.fight.world, j.fight.player);
        CHECK(ship.hull < 0.31f && ship.missiles == 0, "nobody is mended there");
        if (seed > 1) continue;
        const Station s = *j.fight.grid.station;
        ship.place = s.place + s.stands * den().stores, ship.speed = {};
        (void)journey_step(j, {}, false, events);
        CHECK(j.said == AmbushSays::Salvaged && world_find(j.fight.world, j.fight.player)->hull == 1 && world_find(j.fight.world, j.fight.player)->missiles > 0, "their stores");
        (void)journey_step(j, {}, false, events);
        CHECK(j.said == AmbushSays::Nothing && j.nest.state == Nest::State::Done, "once");
        journey_at(j, {}, {});
        (void)journey_step(j, {}, false, events);
        CHECK(j.nest == Nest{}, "whoever comes back finds others there");
    }
}

// What stands in such a file comes from outside: a damaged one is refused with a sentence, and nothing changes.
void read()
{
    const std::string good = "mouth 1 2 3 0 0 1\ncore 1 2 3 # here\n\nturret 1 2 3 0 2 0\ndish 0 0 9 0 1 0\npark 1 2 3 0.5 heavy\nstores 4 5 6\n";
    Den d;
    CHECK(den_read(good, d).empty() && d.mouths.size() == 1 && d.parks[0].heavy && d.turrets[0].out == glm::dvec3(0, 1, 0) && d.stores.z == 6, "a good one");
    for (const char* bad : {"core 1 2", "core 1 2 nan", "core 1 2 1e9", "mouth 1 2 3 0 0 0", "park 1 2 3 0 large", "palace 1 2 3", "core 1 2 3 4", "goes 1 2 3 4 5"}) {
        Den same = d;
        CHECK(!den_read(good + bad, same).empty() && same.cores.size() == 1, "'%s'", bad);
    }
    CHECK(!den_read("mouth 1 2 3 0 0 1", d).empty() && !den_read("", d).empty(), "without a reactor or a dish it is no nest");
    std::string many = good;
    for (int i = 0; i < 80; ++i) many += "lamp 1 2 3\n";
    CHECK(!den_read(many, d).empty(), "too many lamps");
}

// No two visits are alike.
void thrown()
{
    uint64_t chance = 99;
    std::set<uint32_t> cores, dishes, turrets, mouths;
    std::set<int> raiders;
    int same = 0;
    Nest last;
    for (int i = 0; i < 300; ++i) {
        const Nest n = nest_thrown(den(), chance);
        cores.insert(n.reactor), dishes.insert(n.dish), turrets.insert(n.turrets.begin(), n.turrets.end()), raiders.insert(nest_left(n));
        for (const Nest::Wave& w : n.sends) {
            mouths.insert(w.mouth);
            CHECK(w.light + w.heavy > 0 && w.skill > 0.4f && w.skill < 0.95f, "a wave of %d and %d", w.light, w.heavy);
        }
        CHECK(n.turrets.size() >= 5 && n.turrets.size() <= 8 && std::set<uint32_t>(n.turrets.begin(), n.turrets.end()).size() == n.turrets.size(), "turrets, each once");
        same += n == last, last = n;
    }
    CHECK(same == 0 && cores.size() == den().cores.size() && dishes.size() == den().dishes.size() && turrets.size() == den().turrets.size() && mouths.size() == den().mouths.size() && raiders.size() >= 4, "everything happens, nothing twice in a row");
}

// Reactor and dish: what goes when they go.
void switched_off()
{
    Journey j = before_it(5, false, {0, 300, 3000});
    std::vector<Event> events;
    const auto goes_on = [&](double seconds, AmbushSays waits) {
        for (double t = 0; t < seconds; t += kStep) {
            events.clear();
            for (Ship& s : j.fight.world.ships) if (s.side == kOurs) s.hull = 1, s.shield = 1;
            (void)journey_step(j, {}, false, events);
            if (j.said == waits) return true;
        }
        return false;
    };
    CHECK(goes_on(130, AmbushSays::NestCalls) && goes_on(30, AmbushSays::NestHelp), "they call, and somebody comes");
    const int with_help = fight_enemies(j.fight);
    CHECK(with_help >= j.nest.helpers.light + j.nest.helpers.heavy && std::ranges::count(events, Event::What::Arrival, &Event::what) == j.nest.helpers.light + j.nest.helpers.heavy, "%d of them", with_help);
    Journey k = before_it(5, false, {0, 300, 3000});
    j = k;
    CHECK(goes_on(2, AmbushSays::NestSees), "seen");
    world_find(j.fight.world, j.nest.dish)->hull = 0;
    CHECK(goes_on(1, AmbushSays::NestCut) && !goes_on(140, AmbushSays::NestHelp), "nobody can be called without a dish");
    const auto manned = [&] { return std::ranges::count_if(j.fight.pilots, [&](const Pilot& p) { return std::ranges::find(j.nest.turrets, p.ship) != j.nest.turrets.end(); }); };
    CHECK(manned() == static_cast<int>(j.nest.turrets.size()), "turrets are manned");
    world_find(j.fight.world, j.nest.reactor)->hull = 0;
    CHECK(goes_on(1, AmbushSays::NestDark) && manned() == 0 && j.nest.dark_for > 0, "no reactor, no turrets");
    CHECK(std::ranges::all_of(j.fight.world.ships, [](const Ship& s) { return s.kind != ShipKind::Turret || s.shield == 0; }), "and no shields");
}

// A turret hurts somebody who stands still, much less somebody who flies, and nobody behind a wall.
void turrets()
{
    double lost[3] = {};
    for (int how = 0; how < 3; ++how)
        for (uint64_t seed = 1; seed <= 8; ++seed) {
            World world;
            world.chance = seed;
            RockGrid grid(how == 2 ? std::vector<Rock>{{.place = {0, 0, -200}, .size = 60}} : std::vector<Rock>{});
            const uint32_t me = world_add(world, g_tuning, ShipKind::Fighter, kOurs, {0, 0, -400}).id, turret = world_add(world, g_tuning, ShipKind::Turret, kTheirs, {}).id;
            Pilot gunner{.ship = turret, .skill = 0.5f, .chance = seed * 77};
            std::vector<Event> events;
            for (int step = 0; step < 120 * 20; ++step) {
                Ship& ship = *world_find(world, me);
                const double t = step * kStep;
                if (how == 1) ship.place = glm::dvec3(300 * std::sin(0.4 * t), 40 * std::sin(0.9 * t), -400), ship.speed = {120 * std::cos(0.4 * t), 36 * std::cos(0.9 * t), 0};
                ship.shield = 1, ship.hull = 1;
                events.clear();
                const Command c = {turret, gunner_aims(gunner, world, grid, g_tuning)};
                world_step(world, grid, g_tuning, {&c, 1}, events);
                for (const Event& e : events) lost[how] += e.what == Event::What::HitShield ? static_cast<double>(e.strength) / 8 / 20 : 0;
            }
            CHECK(glm::length(world_find(world, turret)->place) == 0, "it stands");
        }
    std::printf("a turret takes %.1f %% of a shield in a second from somebody who stands still, %.1f from somebody who flies, %.1f from somebody behind a rock\n", 100 * lost[0], 100 * lost[1], 100 * lost[2]);
    CHECK(lost[0] > 0.015 && lost[0] < 0.08 && lost[1] > 0.0005 && lost[1] < 0.6 * lost[0] && lost[2] == 0, "a nuisance, no more");
}

// Philipp, 2026-12-29: "it robs you of immersion if you can just fly inside INTO THEIR hideout and be safe". Somebody waits in a cave, and nobody hurts them for good: how long until raiders are there and shoot?
void inside()
{
    constexpr glm::dvec3 kHides[] = {{90, 30, 130}, {-540, 60, -215}, {-190, 40, 480}, {375, -462, 160}, {281, 488, -212}};
    double worst = 0, sum = 0;
    int never = 0, fires = 0, tried = 0, hard = 0;
    double flown = 0;
    for (const glm::dvec3& hide : kHides)
        for (uint64_t seed = 1; seed <= 4; ++seed) {
            Journey j = before_it(seed, false, hide);
            CHECK(way_inside(*j.fight.grid.station, world_find(j.fight.world, j.fight.player)->place), "that is inside");
            std::vector<Event> events;
            double first = 1e9, fire_time = 0;
            for (int step = 0; step < 120 * 60; ++step) {
                events.clear();
                (void)journey_step(j, {}, false, events);
                for (Ship& s : j.fight.world.ships) if (s.side == kOurs) s.shield = 1, s.hull = 1;
                bool now = false;
                for (const Event& e : events) {
                    const Ship* who = world_find(j.fight.world, e.ship);
                    if (!who || who->side != kTheirs || !flies(who->kind)) continue;
                    now |= e.what == Event::What::Laser || e.what == Event::What::GunShot, hard += e.what == Event::What::HitRock && e.strength > 0.02f;
                }
                if (now) first = std::min(first, step * kStep), fire_time += kStep;
                flown += fight_enemies(j.fight) * kStep / 60;
            }
            ++tried, never += first > 60, sum += std::min(first, 60.0), worst = std::max(worst, std::min(first, 60.0)), fires += fire_time > 2;
        }
    std::printf("somebody who hides in a cave: the first shot after %.0f s on average, %.0f at the latest, never in %d of %d; under fire for more than 2 s in %d; %.2f hard hits at rock in each minute of a raider\n", sum / tried, worst, never, tried, fires, hard / flown);
    CHECK(never <= 1 && fires >= tried * 3 / 4 && sum / tried < 35 && hard / flown < 1.5, "nobody is safe in there");
}

void fights()
{
    constexpr int kFights = 40;
    int won = 0, runs = 0, walls = 0, dark = 0, cut = 0, help = 0;
    double seconds = 0;
    for (uint64_t seed = 1; seed <= kFights; ++seed) {
        Journey j = before_it(seed, true, {200, 250, 2600});
        std::vector<Event> events;
        bool over = false;
        for (int step = 0; step < 120 * 420 && !over; ++step, seconds += kStep) {
            events.clear();
            (void)journey_step(j, {}, false, events);
            for (const Event& e : events) walls += e.what == Event::What::HitRock && e.strength > 0.02f;
            dark += j.said == AmbushSays::NestDark, cut += j.said == AmbushSays::NestCut, help += j.said == AmbushSays::NestHelp;
            const bool alive = world_find(j.fight.world, j.fight.player) != nullptr;
            over = !alive || j.nest.state == Nest::State::Empty, won += over && alive;
        }
        runs += !over;
    }
    std::printf("the nest: %d of %d fights are won, %d go on after seven minutes, %.0f s on average; %d reactors and %d dishes were shot, help came %d times; %.1f hard hits at rock in a fight\n", won, kFights, runs, seconds / kFights, dark, cut, help, static_cast<double>(walls) / kFights);
    CHECK(won > 0.3 * kFights && won < 0.8 * kFights && runs < 0.25 * kFights, "too hard, too easy, or endless");
}

}   // namespace

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    read();
    thrown();
    waves();
    switched_off();
    turrets();
    inside();
    fights();
    return all_checked("nest");
}
