#include "game/pilots/captain.h"

#include "game/sim/ability.h"
#include "game/sim/touch.h"
#include "game/sim/tuning.h"

#include <algorithm>
#include <cmath>

// book-begin: captain
ShipInput captain_steers(Pilot& p, const World& world, const RockGrid& rocks, const Tuning& tuning)
{
    using glm::dvec3;
    ShipInput in;
    const Ship* me = world_find(world, p.ship);
    if (!me) return in;
    const ShipNumbers& n = tuning.ships[static_cast<size_t>(me->kind)];
    const double now = static_cast<double>(world.step) * kStep;
    const dvec3 nose = nose_of(*me);
    if (now >= p.way_until) {                               // twice a second is enough
        p.way_until = now + 0.5;
        const Ship* seen = nullptr;
        double least = kCaptainSees;
        for (const Ship& s : world.ships) {
            if (s.side == me->side || !flies(s.kind) || hidden(s)) continue;
            // Another large ship counts as much closer: that is what his guns are for.
            if (const double away = glm::distance(s.place, me->place) * (capital(s.kind) ? 0.4 : 1.0); away < least) least = away, seen = &s;
        }
        const uint32_t before = p.whom;
        p.whom = seen ? seen->id : 0;
        dvec3 wanted = nose;
        if (seen) {
            const dvec3 off = seen->place - me->place;
            const double away = std::max(glm::length(off), 1.0);
            const dvec3 to = off / away, right = me->facing * dvec3(1, 0, 0);
            if (p.whom != before) p.round = glm::dot(to, right) < 0;                   // the side on which he is already
            // Along him, with him at the chosen side; and in between somewhat towards him or away from him.
            dvec3 along = glm::cross(to, dvec3(0, 1, 0));
            along = glm::length(along) > 0.05 ? glm::normalize(along) : nose;
            if (glm::dot(glm::cross(along, dvec3(0, 1, 0)), to) * (p.round ? -1 : 1) < 0) along = -along;
            wanted = glm::normalize(along + to * std::clamp((away - kCaptainKeeps) / kCaptainKeeps, -1.0, 2.5));
        }
        // Whatever stands in the way in the next twenty seconds: over it, or below, or round it.
        const float ahead = std::max(500.0f, n.speed * 20), wide = ship_reach(*me, tuning) + 30;
        const auto free = [&](const dvec3& d) { return ray_to_rock(rocks, me->place, d, ahead, wide); };
        if (free(wanted) < ahead) {
            dvec3 best = wanted;
            float most = free(wanted);
            const dvec3 up = me->facing * dvec3(0, 1, 0), right = me->facing * dvec3(1, 0, 0);
            for (const double lean : {0.5, 1.1, 2.5})
                for (const dvec3& aside : {up, -up, right, -right})
                    if (const dvec3 d = glm::normalize(wanted + aside * lean); free(d) > most) most = free(d), best = d;
            wanted = best;
        }
        p.way = wanted;
    }
    const dvec3 d = glm::inverse(me->facing) * p.way;
    const double aside = std::hypot(d.x, d.y), angle = std::atan2(aside, -d.z), hard = std::min(1.0, angle * 1.5);
    if (aside > 1e-6) in.turn = {hard * d.y / aside, -hard * d.x / aside, 0};
    else if (d.z > 0) in.turn = {0, 1, 0};
    // Upright, as far as there is an up: a ship of that size does not fly on its side.
    const dvec3 up = glm::inverse(me->facing) * dvec3(0, 1, 0);
    if (std::hypot(up.x, up.y) > 0.2) in.turn.z = static_cast<float>(std::clamp(std::atan2(-up.x, up.y) * 1.2, -0.6, 0.6));
    in.thrust.z = std::clamp((static_cast<float>(p.whom ? 1.0 : 0.6) - me->throttle) * 5, -1.0f, 1.0f);
    in.armed = true;
    return in;
}
// book-end: captain
