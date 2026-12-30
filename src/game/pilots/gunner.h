// Whoever sits at a turret, if there is anybody. It turns slowly, needs a moment until it has understood whom it sees, and fires in bursts: between two of them one can do something about it.
#pragma once

#include "game/pilots/pilot.h"

constexpr double kGunnerSees = 750;         // metres
constexpr double kMountedSees = 1500;       // on a large ship
constexpr double kGunnerNotices = 1.1;      // seconds that he has to see somebody before he fires
constexpr double kBurst = 0.9, kBetweenBursts = 1.9;        // seconds

// As pilot_fly, for a ship that stands where it is. pilot.until: when this burst ends, or this rest; pilot.rested: since when he sees his target.
// What the captain has told them.
struct GunnerOrders {
    uint32_t mark = 0;                  // him before all others, for everybody who sees him
    bool all = false;                   // fire without a pause
    bool rest = false;                  // the weapons are put away: look ahead, and do nothing
};
constexpr float kOwnGunners = 0.55f;    // the skill of those on the player's ship
constexpr float kAllGunsFor = 7;        // seconds, until the ship is too hot for that
ShipInput gunner_aims(Pilot& pilot, const World& world, const RockGrid& rocks, const Tuning& tuning, const GunnerOrders& orders = {});
