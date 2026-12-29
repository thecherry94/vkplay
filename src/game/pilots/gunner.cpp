#include "game/pilots/gunner.h"

#include "game/sim/touch.h"
#include "game/sim/tuning.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <cmath>

// book-begin: gunner
ShipInput gunner_aims(Pilot& p, const World& world, const RockGrid& rocks, const Tuning& tuning)
{
    ShipInput in;
    const Ship* me = world_find(world, p.ship);
    if (!me) return in;
    const double now = static_cast<double>(world.step) * kStep, clumsy = 1 - static_cast<double>(p.skill);
    if (now >= p.way_until) {                               // he looks around eight times a second
        p.way_until = now + 0.125;
        const Ship* seen = nullptr;
        const Ship* on = world_find(world, me->rides);
        const glm::dvec3 out = on ? on->facing * glm::dvec3(me->out) : glm::dvec3(0);
        double least = on ? kMountedSees : kGunnerSees;
        for (const Ship& s : world.ships) {
            if (s.side == me->side || !flies(s.kind)) continue;
            const glm::dvec3 off = s.place - me->place;
            const double away = glm::length(off);
            if (away >= least || away < 1) continue;
            if (on && glm::dot(off, out) < kLowest * away) continue;            // behind the ship that he sits on
            // From a little way before the wall it stands on, or it would only ever see that.
            const double from = std::min(6.0, 0.5 * away);
            if (ray_to_rock(rocks, me->place + off / away * from, off / away, static_cast<float>(away - from)) >= static_cast<float>(away - from)) seen = &s, least = away;
        }
        if (!seen) p.whom = 0;
        else if (seen->id != p.whom) p.whom = seen->id, p.rested = now, p.seen_speed = {}, p.until = now + kGunnerNotices, p.has_shot = false;
    }
    const Ship* target = world_find(world, p.whom);
    if (!target) return in;
    if (now >= p.wobble_until) {
        const glm::dvec3 any = chance_ball(p.chance);
        p.wobble_to = {any.x, any.y}, p.wobble_until = now + chance_in(p.chance, 0.4, 0.9);
    }
    p.wobble += (p.wobble_to - p.wobble) * (kStep / 0.3);
    p.seen_speed += (target->speed - p.seen_speed) * (1 - std::exp(-kStep / (0.10 + 0.35 * clumsy)));      // whoever turns is not where he aims

    Ship believed = *target;
    believed.speed = p.seen_speed;
    const glm::dvec3 to = lead_place(*me, believed, static_cast<double>(tuning.gun.speed)) - me->place;
    const double away = std::max(glm::length(to), 1.0);
    const glm::dvec3 own = glm::inverse(me->facing) * (to / away);
    const double aside = std::hypot(own.x, own.y), angle = std::atan2(aside, -own.z), hard = std::min(1.0, angle * 4);
    if (aside > 1e-6) in.turn = {hard * own.y / aside, -hard * own.x / aside, 0};
    else in.turn = {0, own.z > 0 ? 1 : 0, 0};
    const double misses = 0.05 * clumsy;
    in.aim = glm::normalize(glm::vec3(own) + glm::vec3(p.wobble.x * misses, p.wobble.y * misses, 0));
    // has_shot: a burst is on.
    if (now >= p.until) p.has_shot = !p.has_shot, p.until = now + (p.has_shot ? kBurst : kBetweenBursts * chance_in(p.chance, 0.8, 1.3));
    in.gun = p.has_shot && angle < glm::radians(12.0);
    return in;
}
// book-end: gunner
