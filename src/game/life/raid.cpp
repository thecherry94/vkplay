#include "game/life/raid.h"

#include "game/journey.h"

#include <algorithm>

using glm::dvec3;

namespace {

constexpr float kSkillBy[] = {0.25f, 0.45f, 0.65f};     // of raiders who have come for a freighter: they look at that

void comes_in(Journey& j, ShipKind kind, uint8_t side, float skill, const dvec3& at, const dvec3& to, uint32_t beside, std::vector<uint32_t>* list, std::vector<Event>& events)
{
    const dvec3 ahead = glm::normalize(to - at);
    Ship& ship = world_add(j.fight.world, j.fight.tuning, kind, side, at, glm::quatLookAt(ahead, std::abs(ahead.y) < 0.99 ? dvec3(0, 1, 0) : dvec3(1, 0, 0)));
    ship.speed = ahead * 120.0, ship.throttle = 1, ship.comes = kFallsOutFor;
    const uint32_t id = ship.id;
    fight_joins(j.fight, id, skill, beside);
    if (list) list->push_back(id);
    Event e;
    e.what = Event::What::Arrival, e.ship = id, e.from = e.at = at, e.normal = ahead, e.strength = j.fight.tuning.ships[static_cast<size_t>(kind)].length;
    events.push_back(e);
}

void goes_out(const Ship& s, std::vector<Event>& events)
{
    Event e;
    e.what = Event::What::Arrival, e.ship = s.id, e.from = e.at = s.place, e.normal = nose_of(s), e.strength = 18;
    events.push_back(e);
}

// Somebody who carries something, whose call one hears and who has some way to go yet. The large ones: the small ones are on the highway, where nobody catches them.
void is_chosen(Journey& j)
{
    Raid& r = j.raid;
    const Life& life = *j.traffic.life;
    const dvec3 me = world_find(j.fight.world, j.fight.player)->place - j.system.places[j.traffic.place].place;
    std::vector<uint32_t> worth;
    for (const Craft& c : life.craft) {
        if (c.order != Craft::Order::Carries || c.course.fast_to > 0 || life.now < c.leaves + 4 || c.arrives < life.now + 60 || c.trade == Trade::Miner || c.trade == Trade::Hauler) continue;
        if (const double away = glm::distance(craft_at(life, c, life.now).at, me); away > 400 && away < 7000) worth.push_back(c.id);
    }
    if (worth.empty()) return void(r.next = 4);
    r = {.state = Raid::State::On, .craft = worth[chance_next(j.chance) % worth.size()]};
    r.name = craft_find(life, r.craft)->name, r.owner = craft_find(life, r.craft)->owner;
}

void begins(Journey& j, std::vector<Event>& events)
{
    Raid& r = j.raid;
    r.ship = j.traffic.near.at(r.craft), j.fight.prey = r.ship;
    const Ship prey = *world_find(j.fight.world, r.ship);
    // From one side, together, and not out of a rock.
    dvec3 from = glm::normalize(chance_ball(j.chance) * dvec3(1, 0.4, 1) + dvec3(1e-6, 0, 0));
    for (int i = 0; i < 20 && ray_to_rock(j.fight.grid, prey.place + from * 1300.0, -from, 1000, 30) < 990; ++i) from = glm::normalize(chance_ball(j.chance) * dvec3(1, 0.4, 1) + dvec3(1e-6, 0, 0));
    j.ambush.rank = rank_by(danger_of_way(j), chance_share(j.chance));
    const float skill = kSkillBy[static_cast<size_t>(j.ambush.rank)];
    j.fight.purse = kPurseBy[static_cast<size_t>(j.ambush.rank)];
    const dvec3 side = glm::normalize(glm::cross(from, dvec3(0, 1, 0)));
    const std::vector<ShipKind> gang = gang_of(j.ambush.rank, 5, j.purse.met, j.chance);
    for (size_t i = 0; i < gang.size(); ++i) {
        comes_in(j, gang[i], kTheirs, skill, prey.place + from * (1200.0 + 60 * static_cast<double>(i)) + side * (70.0 * (static_cast<double>(i) - 1)), prey.place, 0, nullptr, events);
        j.fight.world.ships.back().made = kMadeBy[static_cast<size_t>(j.ambush.rank)];
    }
    j.said = AmbushSays::RaidCalls;
}

void ends(Journey& j)
{
    j.raid.state = Raid::State::None, j.raid.next = chance_in(j.chance, 240, 420), j.raid.craft = j.raid.ship = 0, j.raid.leaves = 14, j.fight.prey = 0;
}

}   // namespace

// book-begin: raid
void raid_step(Journey& j, std::vector<Event>& events)
{
    Raid& r = j.raid;
    World& w = j.fight.world;
    const Ship* me = world_find(w, j.fight.player);
    if (!me || !j.traffic.life || j.here != j.traffic.place) return;
    if (r.state == Raid::State::None) {
        // Those who came to help go home, when nobody is left to be shot at.
        if (!r.patrol.empty() && (r.leaves -= kStep) <= 0) {
            for (const uint32_t id : r.patrol)
                if (const Ship* s = world_find(w, id)) goes_out(*s, events);
            std::erase_if(w.ships, [&](const Ship& s) { return std::ranges::find(r.patrol, s.id) != r.patrol.end(); });
            std::erase_if(j.fight.pilots, [&](const Pilot& p) { return !world_find(w, p.ship); });
            r.patrol.clear();
            return;
        }
        if (j.caught <= 0 || j.ambush.state != Ambush::State::None || fight_enemies(j.fight) > 0 || !r.patrol.empty() || j.drive.state == Drive::State::On || j.carried.tube >= 0) return;
        if ((r.next -= kStep) <= 0) is_chosen(j);
        return;
    }
    if (r.ship == 0) {                          // from now on he is a real ship, however far away (traffic_step)
        if (j.traffic.near.contains(r.craft)) begins(j, events);
        else if (!craft_find(*j.traffic.life, r.craft)) ends(j);
        return;
    }
    r.since += kStep;
    if (r.state == Raid::State::On && !world_find(w, r.ship)) r.state = Raid::State::Lost, j.fight.prey = 0, j.said = AmbushSays::RaidLost;
    if (fight_enemies(j.fight) == 0) {
        if (r.state == Raid::State::On) j.said = AmbushSays::RaidSaved;
        return ends(j);
    }
    // They have what they came for, and nobody is on their heels: they are gone.
    if (r.state == Raid::State::Lost) {
        r.leaves += kStep;
        double nearest = 1e300;
        for (const Ship& s : w.ships) if (s.side == kTheirs) nearest = std::min(nearest, glm::distance(s.place, me->place));
        if (r.leaves > 25 && nearest > 2500) {
            for (const Ship& s : w.ships) if (s.side == kTheirs) goes_out(s, events);
            std::erase_if(w.ships, [](const Ship& s) { return s.side == kTheirs; });
            std::erase_if(j.fight.pilots, [&](const Pilot& p) { return !world_find(w, p.ship); });
            return ends(j);
        }
    }
    if (!r.patrol_came && r.since > kPatrolTakes) {
        r.patrol_came = true;
        const Ship* prey = world_find(w, r.ship);
        const dvec3 to = prey ? prey->place : me->place;
        const auto watch = std::ranges::find(j.traffic.life->posts, Post::Kind::Watch, &Post::kind);
        const dvec3 home = watch == j.traffic.life->posts.end() ? me->place : j.system.places[j.traffic.place].place + watch->at, from = to + glm::normalize(home - to + dvec3(1, 0, 0)) * std::min(1500.0, 0.5 * glm::distance(home, to) + 200);
        for (int i = 0; i < 2; ++i) comes_in(j, ShipKind::Fighter, kOurs, j.fight.tuning.pilot.friend_skill, from + dvec3(0, 90 * i, 60 * i), to, 0, &r.patrol, events);
        j.said = AmbushSays::RaidPatrol;
    }
}
// book-end: raid

void patrol_comes(Journey& j, const dvec3& at, const dvec3& to, std::vector<Event>& events)
{
    for (int i = 0; i < 2; ++i) comes_in(j, ShipKind::Fighter, kOurs, j.fight.tuning.pilot.friend_skill, at + dvec3(0, 90 * i, 60 * i), to, 0, &j.raid.patrol, events);
}
uint32_t raider_comes(Journey& j, const dvec3& at, const dvec3& to, float skill, std::vector<Event>& events)
{
    return comes_in(j, ShipKind::Light, kTheirs, skill, at, to, 0, nullptr, events), j.fight.world.ships.back().id;
}
uint32_t watch_comes(Journey& j, const dvec3& at, const dvec3& to, float skill, std::vector<Event>& events)
{
    return comes_in(j, ShipKind::Fighter, kTheirs, skill, at, to, 0, nullptr, events), j.fight.world.ships.back().id;
}

void raid_left(Journey& j)
{
    if (j.raid.state == Raid::State::On && j.traffic.life && chance_share(j.chance) < 0.5) craft_lost(*j.traffic.life, j.raid.craft);
    std::erase_if(j.fight.world.ships, [&](const Ship& s) { return s.id != j.fight.player && s.id != j.wingman && s.rides != j.fight.player && !on_rails(s.kind); });
    std::erase_if(j.fight.pilots, [&](const Pilot& p) { return !world_find(j.fight.world, p.ship); });
    if (j.raid.state != Raid::State::None) ends(j);
    j.raid.patrol.clear();
}
