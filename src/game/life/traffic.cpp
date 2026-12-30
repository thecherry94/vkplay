#include "game/life/traffic.h"

#include "game/journey.h"

#include <algorithm>

// book-begin: traffic
void traffic_step(Journey& j)
{
    Traffic& t = j.traffic;
    World& w = j.fight.world;
    if (!t.life) return;
    const double now = static_cast<double>(w.step) * kStep;
    // Lost in the last step: the space around the station hears of it.
    std::erase_if(t.near, [&](const auto& n) {
        if (world_find(w, n.second)) return false;
        return craft_lost(*t.life, n.first), true;
    });
    life_until(*t.life, now);
    const Ship* me = world_find(w, j.fight.player);
    const bool there = j.here == t.place && me;
    if (!there) return traffic_rests(j);
    const bool passes = j.carried.tube >= 0 || j.drive.state == Drive::State::On;       // too fast to meet anybody; but whoever is being attacked is there until that is over
    const glm::dvec3 middle = j.system.places[t.place].place, own = me->place - middle;
    std::vector<uint32_t> gone;
    for (const Craft& c : t.life->craft) {
        const auto near = t.near.find(c.id);
        // Whoever is under way for longer than his way to here is not asked where he is.
        const Flown f = craft_at(*t.life, c, now);
        const double away = glm::distance(f.at, own);
        const bool hidden = f.carried || (f.docked && t.life->posts[c.leaves < c.arrives && c.order != Craft::Order::Waits ? c.from : c.to].kind == Post::Kind::Gate);
        if (hidden || (passes && c.id != j.raid.craft) || away > (c.id == j.raid.craft ? kPlaceShows : near == t.near.end() ? kRealWithin : 1.15 * kRealWithin)) {
            if (near != t.near.end()) gone.push_back(near->second), t.near.erase(near);
            continue;
        }
        if (near == t.near.end()) t.near[c.id] = world_add(w, j.fight.tuning, ship_kind(c.trade), kNobodys, middle + f.at, f.facing).id;
        Ship& s = *world_find(w, t.near[c.id]);
        s.place = middle + f.at, s.speed = f.speed, s.rest = {}, s.facing = f.facing, s.throttle = std::max(f.work, 0.0f);
    }
    // At the quay lies a corvette, unless he is out in it.
    if (const SmallStation* quay = quay_of(j.system, t.place)) {
        const bool lies = !j.purse.flies && !passes && glm::distance(quay->place, me->place) < 3000;
        Ship* it = world_find(w, t.moored);
        if (lies && !it) t.moored = world_add(w, j.fight.tuning, ShipKind::Frigate, kNobodys, quay->place).id, it = &w.ships.back();
        if (lies) {
            const Station s = station_at(quay->place, quay->looks);
            it->place = quay->place, it->facing = glm::quatLookAt(s.stands[0], s.stands[1]), it->speed = {}, it->rest = {}, it->spin = {}, it->hull = 1, it->throttle = 0;
        } else if (it) gone.push_back(t.moored), t.moored = 0;
    }
    if (!gone.empty()) std::erase_if(w.ships, [&](const Ship& s) { return std::ranges::find(gone, s.id) != gone.end(); });
}
// book-end: traffic

void traffic_rests(Journey& j)
{
    std::erase_if(j.fight.world.ships, [](const Ship& s) { return on_rails(s.kind); });
    j.traffic.near.clear();
}

const Craft* craft_of(const Traffic& t, uint32_t ship)
{
    const auto found = std::ranges::find_if(t.near, [&](const auto& n) { return n.second == ship; });
    return t.life && found != t.near.end() ? craft_find(*t.life, found->first) : nullptr;
}
