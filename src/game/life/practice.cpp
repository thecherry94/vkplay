#include "game/life/practice.h"

#include "game/journey.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

const PracticeFoes& practice_foes(int which)
{
    using enum ShipKind;
    static const std::vector<PracticeFoes> kFoes = {
        {"Two Skuas", "Beginners in old ships", Rank::Novices, 1, {Light, Light}},
        {"Three Skuas", "What waits for you on the way to the mine", Rank::Novices, 2, {Light, Light, Light}},
        {"Lancer", "It dives at you from far away, once, and hits hard. A Skua keeps you busy meanwhile", Rank::Novices, 2, {Lancer, Light}},
        {"Six Gnats", "Tiny and quick, and never alone", Rank::Novices, 2, {Gnat, Gnat, Gnat, Gnat, Gnat, Gnat}},
        {"Bulwark", "Thick armour in front, none behind: get behind it. A Skua covers it", Rank::Veterans, 4, {Bulwark, Light}},
        {"Their best", "A Lancer, a Marabou and two Skuas, flown by the best they have", Rank::Aces, 5, {Lancer, Heavy, Light, Light}},
        {"The first night", "years ago, beside the Meridian: ten minutes, in a Harrier", Rank::Novices, 0, {}},
        {"Harrier", "Two Skuas and a Lancer, flown by experienced pilots", Rank::Veterans, 3, {Light, Light, Lancer}, ShipKind::Harrier},
        {"Gyrfalcon", "A Marabou and a Skua, flown by experienced pilots", Rank::Veterans, 3, {Heavy, Light}, ShipKind::Gyrfalcon},
        {"Shrike", "A Bulwark and two Skuas, flown by experienced pilots", Rank::Veterans, 4, {Bulwark, Light, Light}, ShipKind::Shrike},
        {"Buzzard", "A Marabou and four Gnats, all at once", Rank::Veterans, 3, {Heavy, Gnat, Gnat, Gnat, Gnat}, ShipKind::Buzzard},
        {"Gnat", "A Skua and two of its own kind, flown by beginners", Rank::Novices, 2, {Light, Gnat, Gnat}, GnatOwn},
        {"Eight Skuas", "What comes for a corvette. You fly your Petrel", Rank::Veterans, 3, {Light, Light, Light, Light, Light, Light, Light, Light}, Petrel},
        {"Caracara", "One corvette against another. You fly your Petrel", Rank::Veterans, 4, {Caracara}, Petrel},
    };
    return kFoes[static_cast<size_t>(std::clamp(which, 0, static_cast<int>(kFoes.size()) - 1))];
}
int practice_many(const Purse& purse) { return purse.corvette ? 14 : 12; }

bool practises(const Journey& j) { return j.practice.on; }

namespace {

bool free_there(const RockGrid& grid, const glm::dvec3& at, double room)
{
    if (grid.station && station_distance(*grid.station, at) < room + 1500) return false;
    if (std::ranges::any_of(grid.others, [&](const Station& s) { return station_distance(s, at) < room + 1500; })) return false;
    return std::ranges::none_of(grid.rocks, [&](const Rock& r) { return glm::distance(r.place, at) < static_cast<double>(r.size) + room; });
}

void ends(Journey& j, std::string says, bool good)
{
    Practice& p = j.practice;
    p.on = false, aside_back(j);
    Workshop& w = j.workshop;
    w.state = Workshop::State::There, w.since = 0, w.out = {}, w.exchanges = 0, w.practice = -1;
    w.bay = static_cast<int>(Bay::Practice), w.inside = true, w.offer = p.which;
    w.says = std::move(says), w.good = good, w.said = w.says.empty() ? 0 : 9;
}

}   // namespace

// book-begin: practice
void practice_begins(Journey& j, int which)
{
    Practice& p = j.practice;
    const uint64_t rounds = p.rounds + 1;
    if (which == kTheNight) {                               // that is no practice, and a world of its own
        Workshop& w = j.workshop;                           // as he finds the hall when he comes back
        w.state = Workshop::State::There, w.since = 0, w.out = {}, w.exchanges = 0, w.practice = -1, w.bay = static_cast<int>(Bay::Practice), w.inside = true, w.offer = which;
        p.rounds = rounds;
        return night_begins(j, rounds * 7919 + 5);
    }
    p = {.on = true, .which = which, .rounds = rounds};
    aside_put(j);                       // the same rocks, the same station far behind them
    Fight& fight = j.fight;
    fight.world.chance ^= rounds * 0x9e3779b97f4a7c15u;
    const PracticeFoes& foes = practice_foes(which);
    const auto rank = static_cast<size_t>(foes.rank);
    fight.purse = kPurseBy[rank];
    // Another ship than the one that stands there: his own if he has it, else as it leaves the yard.
    if (foes.in != ShipKind::Fighter && foes.in != flown_kind(j.purse)) {
        fight_boards(fight, foes.in);
        Purse his = j.purse;
        his.flies = capital(foes.in);
        const auto own = static_cast<size_t>(std::ranges::find(kOwn, foes.in, &OwnShip::kind) - std::begin(kOwn));
        if (own < kOwnShips && !owns(his, own)) his.parked[own] = {.his = true, .arms = arms_built(foes.in)};
        if (own < kOwnShips) fighter_takes(his, own);
        Ship& other = *world_find(fight.world, fight.player);
        other.arms = arms_of(his), other.missiles = missiles_full(fight.tuning, other, his.racks), other.burst_more = burst_more(his);
    }

    uint64_t& chance = fight.world.chance;
    const glm::dvec3 middle = j.here ? j.system.places[*j.here].place : world_find(fight.world, fight.player)->place;
    glm::dvec3 at = middle, way = {0, 0, -1};
    for (int tries = 0; tries < 400; ++tries) {
        const double turned = chance_in(chance, 0, 6.2831853), far = chance_in(chance, 6500, 9000);
        at = middle + glm::dvec3(far * std::cos(turned), chance_in(chance, -500, 700), far * std::sin(turned));
        way = glm::normalize(glm::dvec3(middle.x - at.x, 0, middle.z - at.z)), way = glm::normalize(way + 0.45 * glm::dvec3(-way.z, 0.1, way.x));      // the station stands beside whoever comes
        if (free_there(fight.grid, at, 300)) break;
    }
    Ship& me = *world_find(fight.world, fight.player);
    me.place = at, me.facing = glm::quatLookAt(way, glm::dvec3(0, 1, 0)), me.speed = way * (capital(foes.in) ? 40.0 : 120.0), me.throttle = 0.5f, me.hull = me.shield = me.armed = 1;
    riders_stow(fight.world, fight.player);
    for (const ShipKind kind : foes.ships) {
        glm::dvec3 there = at;
        for (int tries = 0; tries < 200; ++tries) {
            there = at + way * kPracticeFrom + chance_ball(chance) * 600.0;
            if (free_there(fight.grid, there, 40) && std::ranges::all_of(fight.world.ships, [&](const Ship& s) { return glm::distance(s.place, there) > 70; })) break;
        }
        const glm::dvec3 to = glm::normalize(at - there);
        if (capital(kind)) { (void)fight_capital(fight, kind, kTheirs, there, glm::quatLookAt(to, glm::dvec3(0, 1, 0)), kFliesBy[rank]); continue; }
        Ship& ship = world_add(fight.world, fight.tuning, kind, kTheirs, there, glm::quatLookAt(to, glm::dvec3(0, 1, 0)));
        ship.speed = to * 100.0, ship.throttle = 1, ship.made = kMadeBy[rank];
        fight_joins(fight, ship.id, kFliesBy[rank], 0);
    }
}

void practice_step(Journey& j, const ShipInput& player, std::vector<Event>& events)
{
    Practice& p = j.practice;
    p.since += kStep;
    const bool enough = std::exchange(j.hand, {}).hails;
    fight_step(j.fight, input_cleaned(player), events);
    j.fight.state = Fight::State::Runs;                     // nobody is lost here
    const Ship* me = world_find(j.fight.world, j.fight.player);
    const bool dead = !me || me->hull <= 0;
    if (p.over > 0) p.over += kStep;
    else if (dead || fight_enemies(j.fight) == 0) p.over = kStep, p.won = !dead, p.took = p.since, p.hull = dead ? 0 : me->hull;
    if (p.over >= kPracticeEnds || (enough && p.over > 0)) ends(j, p.won ? std::format("Won in {:.0f} s, with {:.0f} % of your hull.", p.took, 100 * p.hull) : std::format("Lost after {:.0f} s.", p.took), p.won);
    else if (enough) ends(j, {}, true);
}
// book-end: practice

std::string practice_says(const Journey& j)
{
    if (!practises(j)) return {};
    if (j.practice.over > 0) return j.practice.won ? "practice won" : "practice lost";
    return std::format("practice   {} left   H: enough", fight_enemies(j.fight));
}
