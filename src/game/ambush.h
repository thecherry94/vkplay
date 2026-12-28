// Caught on the way: raiders in fast flight, the pull, and the fight one falls into. It belongs to a Journey (journey.h), whose step calls this.
#pragma once

#include "game/fight.h"
#include "game/sim/drive.h"
#include "game/sim/pull.h"
#include "game/sim/system.h"

#include <vector>

// What a journey has to say besides its drive, for eyes and ears.
enum class AmbushSays : uint8_t { Nothing, Hunted, Pulls, GotAway, TornOut, DroppedOut, Clear };

struct Ambush {
    enum class State : uint8_t { None, Hunted, Pulls, Fight } state = State::None;
    double since = 0;                   // seconds in this state
    double caught_at = 1e9;             // seconds after the drive has gone; never, on most trips
    bool last_time = false;             // nobody is caught twice in a row
    int raiders = 0;                    // how many
    double come_in = 0;                 // seconds until they are there, in a Fight
    Pull pull;
    Tumble tumble;
    double behind = 0;                  // metres, while they hunt
};
constexpr double kHuntFor = 5.5;        // seconds from the warning to the pull
constexpr double kNotBefore = 14;       // seconds of fast flight
