#include "game/journey.h"

#include "game/sim/flight.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kRepairsWithin = 1500, kRepairs = 0.12;        // metres from a place; the share of a hull that comes back in a second there
constexpr double kMendsUnderWay = 0.02, kMendsUpTo = 0.6;       // and in fast flight
const glm::dvec3 kBeside = {-26, 5, 22};                        // where the wingman flies, seen from the player's ship

void mend(Ship& ship, double share, double most) { ship.hull = std::max(ship.hull, static_cast<float>(std::min(most, static_cast<double>(ship.hull) + share * kStep))); }

}   // namespace

RockGrid place_things(const System& system, size_t place, uint64_t seed)
{
    const Place& p = system.places[place];
    if (p.file == "kestrel") {
        const glm::dvec3 middle = p.place - kStation;
        std::vector<Rock> rocks = rocks_scatter(seed);
        for (Rock& rock : rocks) rock.place += middle;
        RockGrid grid(std::move(rocks));
        grid.station = station_at(p.place, kStationLooks);
        return grid;
    }
    if (p.file == "rubble") {
        // A few rocks in the middle of nowhere, none on the way of whoever is thrown out there.
        std::vector<Rock> rocks;
        uint64_t chance = seed * 77 + static_cast<uint64_t>(std::abs(p.place.x)) + 5;
        for (int tries = 0; rocks.size() < 130 && tries < 4000; ++tries) {
            Rock rock;
            rock.size = static_cast<float>(3 / (1 - 0.95 * chance_share(chance)));
            const glm::dvec3 off = chance_ball(chance) * 2600.0 + p.looks * 900.0;
            rock.place = p.place + off, rock.shape = static_cast<uint32_t>(chance_next(chance) >> 32);
            const double along = glm::dot(off, p.looks), beside = glm::length(off - along * p.looks), size = static_cast<double>(rock.size);
            if (glm::length(off) < 320 + size || (along > 0 && beside < 170 + size)) continue;
            const glm::dvec3 any = chance_ball(chance);
            rock.turned = glm::normalize(glm::quat(static_cast<float>(chance_share(chance)) + 0.01f, glm::vec3(any)));
            if (std::ranges::any_of(rocks, [&](const Rock& o) { return glm::distance(o.place, rock.place) < static_cast<double>(o.size + rock.size) + kRockGap; })) continue;
            rocks.push_back(rock);
        }
        return RockGrid(std::move(rocks));
    }
    // Rubble that somebody has dug out: a flat swarm around the place, with room in its middle.
    std::vector<Rock> rocks;
    uint64_t chance = seed * 31 + place;
    for (int tries = 0; rocks.size() < 900 && tries < 20000; ++tries) {
        Rock rock;
        rock.size = static_cast<float>(3 / (1 - 0.96 * chance_share(chance)));
        rock.place = p.place + chance_ball(chance) * glm::dvec3(6000, 900, 6000);
        rock.shape = static_cast<uint32_t>(chance_next(chance) >> 32);
        if (glm::distance(rock.place, p.place) < 1150 + static_cast<double>(rock.size)) continue;
        const glm::dvec3 any = chance_ball(chance);
        rock.turned = glm::normalize(glm::quat(static_cast<float>(chance_share(chance)) + 0.01f, glm::vec3(any)));
        if (std::ranges::any_of(rocks, [&](const Rock& o) { return glm::distance(o.place, rock.place) < static_cast<double>(o.size + rock.size) + kRockGap; })) continue;
        rocks.push_back(rock);
    }
    RockGrid grid(std::move(rocks));
    if (p.shape) grid.station = station_at(p.place, p.looks, p.shape);
    return grid;
}

Journey journey_begin(uint64_t seed, const System& system, const Tuning& tuning, bool player_is_a_pilot, size_t at)
{
    Journey j;
    j.system = system;
    j.fixed = system.places.size(), j.last_station = at, j.chance = seed * 0x9E3779B97F4A7C15ull + 11;
    const Place& p = system.places[at];
    // Outside, a little above, and looking at it.
    const glm::dvec3 out = p.shape ? p.looks : glm::normalize(kStationLooks), from = p.place + out * 3200.0 + glm::dvec3(0, 350, 0);
    j.fight = fight_in_peace(seed, tuning, player_is_a_pilot, from, glm::quatLookAt(glm::normalize(p.place - from), glm::dvec3(0, 1, 0)));
    const Ship& me = *world_find(j.fight.world, j.fight.player);
    const glm::dvec3 beside = me.place + me.facing * kBeside;
    const glm::dquat facing = me.facing;
    j.wingman = world_add(j.fight.world, tuning, ShipKind::Fighter, kOurs, beside, facing).id;
    fight_joins(j.fight, j.wingman, tuning.pilot.friend_skill, j.fight.player);
    return j;
}

void journey_at(Journey& j, std::optional<size_t> place, RockGrid things)
{
    if (j.here && *j.here >= j.fixed && place != j.here) j.system.places[*j.here].gone = true;      // nobody comes back to that
    j.here = place;
    if (place && j.system.places[*place].held) j.last_station = *place;
    j.fight.grid = std::move(things);
}

std::optional<size_t> journey_wants(const Journey& j)
{
    const Ship* me = world_find(j.fight.world, j.fight.player);
    if (!me) return j.here;
    std::optional<size_t> nearest;
    double least = kPlaceShows;
    for (size_t i = 0; i < j.system.places.size(); ++i)
        if (const double away = glm::distance(j.system.places[i].place, me->place); !j.system.places[i].gone && away < least) least = away, nearest = i;
    return nearest;
}

size_t next_goal(const Journey& j, bool again)
{
    const Ship* me = world_find(j.fight.world, j.fight.player);
    const size_t now = j.drive.goal.value_or(0);
    if (!me) return now;
    std::vector<std::pair<double, size_t>> all;         // how far beside the nose, and which
    for (size_t i = 0; i < j.system.places.size(); ++i) {
        if (i >= j.fixed && std::ranges::none_of(j.signs, [&](const Sign& s) { return s.place == i && s.state == Sign::State::Far; })) continue;
        const glm::dvec3 off = j.system.places[i].place - me->place;
        if (glm::length(off) > kLetsGo) all.push_back({-glm::dot(nose_of(*me), glm::normalize(off)), i});
    }
    if (all.empty()) return now;
    std::ranges::sort(all);
    if (!again && all[0].second != now) return all[0].second;
    const auto at = std::ranges::find(all, now, &std::pair<double, size_t>::second);
    return at == all.end() || at + 1 == all.end() ? all[0].second : (at + 1)->second;
}

// book-begin: journey-step
DriveSays journey_step(Journey& j, const ShipInput& player, bool pressed, std::vector<Event>& events)
{
    World& world = j.fight.world;
    Ship* me = world_find(world, j.fight.player);
    j.said = AmbushSays::Nothing;
    if (!me) return fight_step(j.fight, player, events), DriveSays::Nothing;
    DriveSays says = pressed ? drive_pressed(j.drive, *me, j.system) : DriveSays::Nothing;
    const ShipInput input = input_cleaned(player);
    bool flies = false;
    if (j.drive.state != Drive::State::Off)
        if (const DriveSays now = drive_step(j.drive, *me, input, j.system, j.fight.tuning, flies); now != DriveSays::Nothing) says = now;
    if (says == DriveSays::Goes) {
        for (size_t i = j.fixed; i < j.system.places.size(); ++i) {
            // Rubble is forgotten, and so is a signal that has been seen to or that lies farther away than where one goes.
            Place& p = j.system.places[i];
            const auto sign = std::ranges::find(j.signs, i, &Sign::place);
            const bool waits = sign != j.signs.end() && sign->state == Sign::State::Far && glm::distance(p.place, me->place) < 1.1 * glm::distance(j.system.places[j.main_goal].place, me->place);
            p.gone |= j.here != i && j.drive.goal != i && !waits;
        }
        ambush_new_trip(j), signs_new_trip(j);
    }
    if (j.drive.goal && *j.drive.goal < j.fixed) j.main_goal = *j.drive.goal;
    else if (says == DriveSays::Arrives) j.drive.goal = j.main_goal;
    if (const Ambush::State s = j.ambush.state; j.drive.state != Drive::State::On && (s == Ambush::State::Hunted || s == Ambush::State::Pulls)) {
        // Let go on purpose, or arrived: then they come all the same, but nothing has been torn.
        if (says == DriveSays::Arrives) j.ambush.state = Ambush::State::None;
        else ambush_falls_out(j, false, events), j.said = AmbushSays::DroppedOut;
    }

    if (flies) {
        // Nothing else happens so fast. The wingman hangs on; shots stay behind.
        me->boosts = false, me->heat = 0;
        mend(*me, kMendsUnderWay, kMendsUpTo);
        if (Ship* wing = world_find(world, j.wingman)) {
            const glm::dvec3 beside = me->place + me->facing * kBeside;
            // It closes up within a second or two, and then sways a little.
            wing->place = glm::distance(wing->place, beside) > 3000 ? beside : glm::mix(wing->place + me->speed * kStep, beside, 0.02);
            wing->facing = glm::normalize(glm::slerp(wing->facing, me->facing, 0.04)), wing->speed = me->speed, wing->rest = {}, wing->throttle = 1;
            mend(*wing, kMendsUnderWay, kMendsUpTo);
        }
        if (j.said == AmbushSays::Nothing) j.said = ambush_in_flight(j, events);
        world.shots.clear(), world.missiles.clear(), world.flares.clear(), world.wrecks.clear();
        ++world.step;
        return says;
    }

    const size_t so_far = events.size();
    fight_step(j.fight, tumble_step(j.ambush.tumble, *me, input), events);
    if (j.said == AmbushSays::Nothing) j.said = ambush_in_fight(j, events);
    if (j.said == AmbushSays::Nothing) j.said = signs_step(j, events);
    for (size_t i = so_far; i < events.size(); ++i)
        if (events[i].ship == j.fight.player && (events[i].what == Event::What::HitShield || events[i].what == Event::What::HitHull)) drive_hit(j.drive);
    me = world_find(world, j.fight.player);
    for (Ship& ship : world.ships) {
        keeps_off_the_ground(ship, j.system);
        const bool beside = std::ranges::any_of(j.system.places, [&](const Place& p) { return p.held && glm::distance(p.place, ship.place) < kRepairsWithin; });
        if (ship.side != kOurs || !beside || ship.unhurt < 5) continue;
        const ShipNumbers& n = j.fight.tuning.ships[static_cast<size_t>(ship.kind)];
        mend(ship, kRepairs, 1);
        ship.missiles = static_cast<uint32_t>(n.missiles), ship.flares = static_cast<uint32_t>(n.flares);
    }
    if (!world_find(world, j.wingman)) j.wingman = 0;
    return says;
}
// book-end: journey-step
