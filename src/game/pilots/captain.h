// Whoever steers a large ship. It is slow, so he thinks ahead: he keeps whom he fights a kilometre away and shows him his side, where most of his turrets can see him.
#pragma once

#include "game/pilots/pilot.h"

constexpr double kCaptainSees = 6000, kCaptainKeeps = 900;      // metres

// As pilot_fly. pilot.whom: whom he fights; pilot.way: where he goes; pilot.round: he shows his left side.
ShipInput captain_steers(Pilot& pilot, const World& world, const RockGrid& rocks, const Tuning& tuning);
