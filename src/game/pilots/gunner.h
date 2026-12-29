// Whoever sits at a turret, if there is anybody. It turns slowly, needs a moment until it has understood whom it sees, and fires in bursts: between two of them one can do something about it.
#pragma once

#include "game/pilots/pilot.h"

constexpr double kGunnerSees = 750;         // metres
constexpr double kMountedSees = 1500;       // on a large ship
constexpr double kGunnerNotices = 1.1;      // seconds that he has to see somebody before he fires
constexpr double kBurst = 0.9, kBetweenBursts = 1.9;        // seconds

// As pilot_fly, for a ship that stands where it is. pilot.until: when this burst ends, or this rest; pilot.rested: since when he sees his target.
ShipInput gunner_aims(Pilot& pilot, const World& world, const RockGrid& rocks, const Tuning& tuning);
