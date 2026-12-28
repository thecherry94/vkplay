#include "game/journey.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kWayLeft = 2.5e7;      // metres to the goal: with less one is there before anything is decided
constexpr double kAboveGround = 3e6;    // metres: nobody is thrown at a world
constexpr double kTornShield = 0.45, kTornHull = 0.06;      // shares that it costs

// They come out of fast flight behind whoever has fallen out of it, spread out.
void raiders_come(Journey& j, std::vector<Event>& events)
{
    Fight& fight = j.fight;
    const Ship* me = world_find(fight.world, fight.player);
    if (!me) return;
    const glm::dvec3 from = me->place, way = glm::length(me->speed) > 1 ? glm::normalize(me->speed) : nose_of(*me);
    for (int i = 0; i < j.ambush.raiders; ++i) {
        glm::dvec3 at = from;
        for (int tries = 0; tries < 200; ++tries) {
            at = from + glm::normalize(chance_ball(j.chance) * 0.8 - way) * chance_in(j.chance, 1100, 1500);
            const bool apart = std::ranges::all_of(fight.world.ships, [&](const Ship& s) { return glm::distance(s.place, at) > 60; });
            if (apart && std::ranges::none_of(fight.grid.rocks, [&](const Rock& r) { return glm::distance(r.place, at) < static_cast<double>(r.size) + 40; })) break;
        }
        const glm::dvec3 to = glm::normalize(from - at);
        Ship& ship = world_add(fight.world, fight.tuning, ShipKind::Light, kTheirs, at, glm::quatLookAt(to, std::abs(to.y) < 0.99 ? glm::dvec3(0, 1, 0) : glm::dvec3(1, 0, 0)));
        ship.speed = to * static_cast<double>(fight.tuning.ships[static_cast<size_t>(ShipKind::Light)].boost), ship.throttle = 1;
        events.push_back({.what = Event::What::Arrival, .ship = ship.id, .from = at, .at = at, .normal = glm::vec3(to), .strength = 18});
        fight_joins(fight, ship.id, kFliesBy[static_cast<size_t>(j.ambush.rank)], 0);
    }
}

}   // namespace

void patrol_joins(Journey& j)
{
    const Ship me = *world_find(j.fight.world, j.fight.player);
    for (const double side : {-1.0, 1.0}) {
        const glm::dvec3 at = me.place + me.facing * glm::dvec3(260 * side, 60, 180);
        Ship& ship = world_add(j.fight.world, j.fight.tuning, ShipKind::Fighter, kOurs, at, me.facing);
        ship.speed = 0.7 * me.speed, ship.throttle = 1;
        fight_joins(j.fight, ship.id, j.fight.tuning.pilot.friend_skill, j.fight.player);
    }
}

void ambush_new_trip(Journey& j)
{
    Ambush& a = j.ambush;
    // Whoever flees leaves them behind, and whoever else is there.
    std::erase_if(j.fight.world.ships, [&](const Ship& s) { return s.id != j.fight.player && s.id != j.wingman; });
    std::erase_if(j.fight.pilots, [&](const Pilot& p) { return !world_find(j.fight.world, p.ship); });
    const bool caught = j.caught >= 1 || (!a.last_time && chance_share(j.chance) < j.caught);
    const double many = chance_share(j.chance);
    a = {};
    a.last_time = caught;
    const double rank = chance_share(j.chance);
    a.rank = rank < 0.40 ? Ambush::Rank::Novices : rank < 0.80 ? Ambush::Rank::Veterans : Ambush::Rank::Aces;
    a.raiders = a.rank == Ambush::Rank::Aces ? 3 : many < 0.5 ? 3 : 4;
    if (caught) a.caught_at = chance_in(j.chance, kNotBefore, kNotBefore + 4);
}

void ambush_falls_out(Journey& j, bool torn, std::vector<Event>& events)
{
    Ambush& a = j.ambush;
    Ship& me = *world_find(j.fight.world, j.fight.player);
    const glm::dvec3 way = nose_of(me);
    a.state = Ambush::State::Fight, a.since = 0, a.come_in = torn ? 2.6 : 1.6;
    if (torn) {
        a.tumble = tumble_begin(j.chance);
        me.speed = way * kComesOutWith, me.rest = {}, me.throttle = 0;
        me.shield = std::max(0.0f, me.shield - static_cast<float>(kTornShield)), me.hull = std::max(std::min(me.hull, 0.25f), me.hull - static_cast<float>(kTornHull));
        me.unhurt = 0;
        events.push_back({.what = Event::What::HitHull, .ship = me.id, .from = {}, .at = me.place, .normal = glm::vec3(-way), .strength = static_cast<float>(kTornHull)});
    }
    if (Ship* wing = world_find(j.fight.world, j.wingman)) wing->speed = way * kComesOutWith * 0.8, wing->place = me.place + me.facing * glm::dvec3(-140, 30, 60), wing->rest = {};
    // Something lies about there: rubble that one can hide behind, but not on the way on which one is thrown.
    j.system.places.push_back({.name = "", .file = "rubble", .place = me.place, .looks = way, .held = false});
}

// book-begin: ambush
AmbushSays ambush_in_flight(Journey& j, std::vector<Event>& events)
{
    Ambush& a = j.ambush;
    Ship& me = *world_find(j.fight.world, j.fight.player);
    a.since += kStep;
    if (a.state == Ambush::State::None) {
        const double left = j.drive.goal ? glm::distance(me.place, j.system.places[*j.drive.goal].place) : 1e300;
        if (j.drive.on_for < a.caught_at || left < kWayLeft || nearest_ground(j.system, me.place).above < kAboveGround) return AmbushSays::Nothing;
        a.state = Ambush::State::Hunted, a.since = 0, a.caught_at = 1e9;
        return AmbushSays::Hunted;
    }
    if (a.state == Ambush::State::Hunted) {
        a.behind = 9000 * std::pow(1 - std::min(a.since / kHuntFor, 1.0), 1.5) + 350;
        if (a.since < kHuntFor) return AmbushSays::Nothing;
        a.state = Ambush::State::Pulls, a.since = 0;
        a.pull = pull_begin(me, chance_next(j.chance), kPullsBy[static_cast<size_t>(a.rank)] * chance_in(j.chance, 0.92, 1.08));
        return AmbushSays::Pulls;
    }
    if (a.state != Ambush::State::Pulls) return AmbushSays::Nothing;
    // They hold it back: in balance it keeps its speed, and whoever loses gets slower and slower.
    j.drive.speed = std::max(kComesOutWith, j.drive.speed * std::exp(-2.4 * (1 - a.pull.balance) * kStep));
    switch (pull_step(a.pull, me)) {
    case PullEnds::NotYet: return AmbushSays::Nothing;
    case PullEnds::Free:
        a.state = Ambush::State::None, j.drive.charged = 12;            // whatever held it lets it go like a sling
        return AmbushSays::GotAway;
    case PullEnds::Torn: break;
    }
    const std::optional<size_t> goal = j.drive.goal;
    j.drive = {}, j.drive.goal = goal;
    return ambush_falls_out(j, true, events), AmbushSays::TornOut;
}
// book-end: ambush

AmbushSays ambush_in_fight(Journey& j, std::vector<Event>& events)
{
    Ambush& a = j.ambush;
    if (a.state != Ambush::State::Fight) return AmbushSays::Nothing;
    a.since += kStep;
    if (a.come_in > 0) {
        if ((a.come_in -= kStep) > 0) return AmbushSays::Nothing;
        raiders_come(j, events);
        return std::ranges::any_of(j.signs, [](const Sign& s) { return s.kind == Sign::Kind::Trap && s.state == Sign::State::There; }) ? AmbushSays::Trap : AmbushSays::Nothing;
    }
    if (std::ranges::any_of(j.fight.world.ships, [](const Ship& s) { return s.side == kTheirs; })) return AmbushSays::Nothing;
    if (std::ranges::any_of(j.signs, [](const Sign& s) { return s.kind == Sign::Kind::Call && s.state == Sign::State::There; })) return AmbushSays::Nothing;     // he has something to say himself
    a.state = Ambush::State::None;
    return AmbushSays::Clear;
}
