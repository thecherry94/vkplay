// The craft around a station as ships among which one flies: those near the player are real ones, that can be hit, touched and lost (World::ships); of all others only their place is known.
#pragma once

#include "game/life/life.h"
#include "game/sim/world.h"

#include <map>
#include <optional>
#include <vector>

struct Journey;

struct Traffic {
    std::optional<Life> life;           // since somebody came for the first time; it goes on wherever the player is
    size_t place = 0;                   // around which it lives
    std::map<uint32_t, uint32_t> near;  // craft -> ship, by their numbers
    uint32_t moored = 0;                // the ship at the quay: the player's corvette while he is not in it, or the one that is for sale. Nobody can break it
};
constexpr double kRealWithin = 3200;    // metres from the player
constexpr ShipKind ship_kind(Trade t) { return static_cast<ShipKind>(static_cast<int>(ShipKind::Shuttle) + static_cast<int>(t)); }

// Once in a step, before the fight. Ships that are gone since the last one were craft: what they carried is lost.
void traffic_step(Journey& journey);
// Nobody is near any more: the player is in fast flight, or somewhere else.
void traffic_rests(Journey& journey);
// Which craft that ship is; nullptr: none.
const Craft* craft_of(const Traffic& traffic, uint32_t ship);
