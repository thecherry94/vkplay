#include "game/journey.h"

#include <algorithm>
#include <cmath>

namespace {

// Out of the mouth that is closest to whoever they want, but not before his nose. If he is in there already, they come in after him.
void wave_flies_out(Journey& j, const Place& nest, const NestWave& wave, std::vector<Event>& events)
{
    Fight& f = j.fight;
    const Station s = station_at(nest.place, nest.looks);
    const glm::dvec3 me = world_find(f.world, f.player)->place;
    const bool inside = glm::distance(me, nest.place) < 420;
    const NestMouth* from = nullptr;
    double least = 1e300;
    for (const NestMouth& m : kNestMouths)
        if (const double away = glm::distance(s.place + s.stands * m.at, me); away > 330 && away < least) least = away, from = &m;
    if (!from) from = &kNestMouths[0];
    const glm::dvec3 out = glm::normalize(s.stands * from->out), way = inside ? -out : out, side = glm::normalize(glm::cross(out, glm::dvec3(0.1, 1, 0.2)));
    for (int i = 0; i < wave.light + wave.heavy; ++i) {
        const bool heavy = i >= wave.light;
        const glm::dvec3 at = s.place + s.stands * from->at + out * (45.0 * (wave.heavy + wave.light - 1 - i) - 30) + side * (i % 2 ? 14.0 : -14.0);
        Ship& ship = world_add(f.world, f.tuning, heavy ? ShipKind::Heavy : ShipKind::Light, kTheirs, at, glm::quatLookAt(way, std::abs(way.y) < 0.99 ? glm::dvec3(0, 1, 0) : glm::dvec3(1, 0, 0)));
        ship.speed = way * 130.0, ship.throttle = 1;
        fight_joins(f, ship.id, wave.skill, 0);
    }
    (void)events;
}

}   // namespace

// book-begin: nest
AmbushSays nest_step(Journey& j, std::vector<Event>& events)
{
    Nest& n = j.nest;
    Ship* me = world_find(j.fight.world, j.fight.player);
    const Place* nest = j.here && j.system.places[*j.here].raiders ? &j.system.places[*j.here] : nullptr;
    if (!nest || !me) return n = {}, AmbushSays::Nothing;             // whoever comes back finds others there
    n.since += kStep;
    const auto goes_on = [&](Nest::State state) { n.state = state, n.since = 0; };
    switch (n.state) {
    case Nest::State::Quiet:
        if (j.caught <= 0 || glm::distance(me->place, nest->place) > kNestSees) return AmbushSays::Nothing;
        goes_on(Nest::State::Alarm), n.come_in = 5;
        return AmbushSays::NestSees;
    case Nest::State::Alarm:
        if (n.come_in > 0) {
            if ((n.come_in -= kStep) <= 0) wave_flies_out(j, *nest, kNestSends[static_cast<size_t>(n.wave++)], events);
            return AmbushSays::Nothing;
        }
        if (std::ranges::any_of(j.fight.world.ships, [](const Ship& s) { return s.side == kTheirs; })) return AmbushSays::Nothing;
        if (n.wave < kNestWaves) return n.come_in = 8, AmbushSays::NestMore;
        goes_on(Nest::State::Empty);
        return AmbushSays::NestEmpty;
    case Nest::State::Empty: {
        const Station s = station_at(nest->place, nest->looks);
        if (glm::distance(me->place, s.place + s.stands * kNestStores) > kNestTakes) return AmbushSays::Nothing;
        const ShipNumbers& full = j.fight.tuning.ships[static_cast<size_t>(me->kind)];
        me->missiles = static_cast<uint32_t>(full.missiles), me->flares = static_cast<uint32_t>(full.flares), me->hull = 1;
        goes_on(Nest::State::Done);
        return AmbushSays::Salvaged;
    }
    case Nest::State::Done: break;
    }
    return AmbushSays::Nothing;
}
// book-end: nest
