#include "game/aside.h"

#include "game/journey.h"

#include <algorithm>
#include <utility>

bool is_aside(const Journey& j) { return j.aside != nullptr; }
const Fight& true_fight(const Journey& j) { return j.aside ? j.aside->fight : j.fight; }
const Docking& true_docking(const Journey& j) { return j.aside ? j.aside->docking : j.docking; }

void aside_put(Journey& j)
{
    j.aside = std::make_shared<Aside>(j.fight, j.docking, j.workshop, j.desk, j.drive, j.here);
    j.docking = {}, j.workshop = {}, j.desk = {}, j.workshop_hand = {}, j.desk_hand = {}, j.hand = {}, j.drive = {};
    Fight& fight = j.fight;
    std::erase_if(fight.world.ships, [&](const Ship& s) { return s.id != fight.player; });
    fight.pilots.clear(), fight.world.shots.clear(), fight.world.missiles.clear(), fight.world.flares.clear(), fight.world.wrecks.clear();
    fight.peace = true, fight.prey = fight.mark = 0, fight.air = kAir, fight.weapons_in = false;
    if (Ship* me = world_find(fight.world, fight.player)) me->speed = {}, me->spin = {}, me->armed = 1;
}

void aside_back(Journey& j)
{
    const std::shared_ptr<const Aside> kept = std::exchange(j.aside, nullptr);
    if (!kept) return;
    const Tuning tuning = j.fight.tuning;       // read again meanwhile, perhaps
    j.fight = kept->fight, j.fight.tuning = tuning;
    j.docking = kept->docking, j.workshop = kept->workshop, j.desk = kept->desk, j.drive = kept->drive, j.here = kept->here;
}
