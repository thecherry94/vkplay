#include "game/journey.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kWorthIt = 2.5e7;      // metres to the goal: a shorter way has no signs
constexpr double kAbove = 3e6;          // metres above any ground

void raider_at(Journey& j, const glm::dvec3& at, const glm::dvec3& looks_at)
{
    Fight& f = j.fight;
    const glm::dvec3 to = glm::normalize(looks_at - at);
    Ship& ship = world_add(f.world, f.tuning, ShipKind::Light, kTheirs, at, glm::quatLookAt(to, std::abs(to.y) < 0.99 ? glm::dvec3(0, 1, 0) : glm::dvec3(1, 0, 0)));
    ship.speed = to * 120.0, ship.throttle = 1;
    fight_joins(f, ship.id, kFliesBy[static_cast<size_t>(j.ambush.rank)], 0);
}

}   // namespace

// Two beside the way to the goal, one in its first half and one in its second.
void signs_new_trip(Journey& j)
{
    // Those that one has not been to stay where they are, also for somebody who has been torn out on his way to one. Only when none is left there are new ones.
    std::erase_if(j.signs, [&](const Sign& s) { return s.state != Sign::State::Far || j.system.places[s.place].gone; });
    if (!j.signs.empty()) return;
    const Ship* me = world_find(j.fight.world, j.fight.player);
    if (!me || !j.drive.goal || *j.drive.goal >= j.fixed) return;
    const glm::dvec3 way = j.system.places[*j.drive.goal].place - me->place;
    const double length = glm::length(way);
    if (length < kWorthIt) return;
    for (int i = 0; i < 2; ++i)
        for (int tries = 0; tries < 60; ++tries) {
            const glm::dvec3 any = glm::cross(way / length, chance_ball(j.chance));
            if (glm::length(any) < 0.05) continue;
            const glm::dvec3 at = me->place + way * chance_in(j.chance, i ? 0.55 : 0.28, i ? 0.75 : 0.45) + glm::normalize(any) * length * chance_in(j.chance, 0.05, 0.11);
            if (nearest_ground(j.system, at).above < kAbove) continue;
            const double what = chance_share(j.chance);
            const Sign::Kind kind = j.only_signs > 0 ? static_cast<Sign::Kind>(std::min(j.only_signs, 3) - 1) : what < 0.35 ? Sign::Kind::Wreck : what < 0.72 ? Sign::Kind::Call : Sign::Kind::Trap;
            j.signs.push_back({.kind = kind, .place = j.system.places.size()});
            j.system.places.push_back({.name = "signal", .file = "rubble", .place = at, .looks = glm::normalize(at - me->place), .held = false, .signal = true});
            break;
        }
}

// book-begin: signs
AmbushSays signs_step(Journey& j, std::vector<Event>& events)
{
    World& world = j.fight.world;
    const uint32_t player = j.fight.player;
    for (Sign& s : j.signs) {
        const Ship* me = world_find(world, player);
        if (!me) return AmbushSays::Nothing;
        const glm::dvec3 at = j.system.places[s.place].place, from = me->place;
        const double away = glm::distance(at, from);
        s.since += kStep;
        if (s.state == Sign::State::Far) {
            if (away > kSignBegins || j.ambush.state != Ambush::State::None) continue;
            s.state = Sign::State::There, s.since = 0;
            if (s.kind == Sign::Kind::Wreck) return AmbushSays::Wreck;
            if (s.kind == Sign::Kind::Trap) {               // nothing is there but a voice from a buoy
                j.ambush.state = Ambush::State::Fight, j.ambush.since = 0, j.ambush.come_in = 4.5;
                return AmbushSays::Call;
            }
            // Somebody who has held out for a while, and those who do not let him go.
            const uint32_t id = world_add(world, j.fight.tuning, ShipKind::Fighter, kOurs, at, glm::quatLookAt(glm::normalize(from - at), glm::dvec3(0, 1, 0))).id;
            Ship& needs = *world_find(world, id);
            needs.hull = 0.55f, needs.shield = 0.3f, needs.speed = nose_of(needs) * 120.0, needs.throttle = 1, s.in_need = id;
            fight_joins(j.fight, id, j.fight.tuning.pilot.friend_skill, player);
            for (int i = 0; i < 3; ++i) raider_at(j, at + glm::normalize(chance_ball(j.chance) + 0.4 * glm::normalize(at - from)) * chance_in(j.chance, 450, 700), at);
            j.ambush.state = Ambush::State::Fight, j.ambush.since = 0, j.ambush.come_in = 0;
            return AmbushSays::Call;
        }
        if (s.state == Sign::State::Done) continue;
        if (s.kind == Sign::Kind::Wreck && away < kSalvages) {
            Ship& mine = *world_find(world, player);
            const ShipNumbers& n = j.fight.tuning.ships[static_cast<size_t>(mine.kind)];
            mine.missiles = static_cast<uint32_t>(n.missiles), mine.flares = static_cast<uint32_t>(n.flares), mine.hull = std::min(1.0f, mine.hull + 0.4f);
            s.state = Sign::State::Done;
            return AmbushSays::Salvaged;
        }
        if (s.kind != Sign::Kind::Call) continue;
        if (!world_find(world, s.in_need)) return s.state = Sign::State::Done, AmbushSays::TooLate;
        if (std::ranges::any_of(world.ships, [](const Ship& o) { return o.side == kTheirs; })) continue;
        s.state = Sign::State::Done, j.ambush.state = Ambush::State::None;
        if (!j.wingman) j.wingman = s.in_need;              // he has nobody any more, and neither have we
        return AmbushSays::Thanks;
    }
    (void)events;
    return AmbushSays::Nothing;
}
// book-end: signs
