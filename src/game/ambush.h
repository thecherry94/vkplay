// Caught on the way: raiders in fast flight, the pull, and the fight one falls into. It belongs to a Journey (journey.h), whose step calls this.
#pragma once

#include "game/fight.h"
#include "game/sim/drive.h"
#include "game/sim/pull.h"
#include "game/sim/system.h"

#include <vector>

// What a journey has to say besides its drive, for eyes and ears.
enum class AmbushSays : uint8_t { Nothing, Hunted, Pulls, GotAway, TornOut, DroppedOut, Clear, Wreck, Call, Trap, Salvaged, Thanks, TooLate,         // signs.h
                                  LaneTakes, LaneEnds, LaneLeft, LaneBroken, TubeTakes, TubeLeft, RaidCalls, RaidPatrol, RaidSaved, RaidLost,                         // sim/lane.h
                                  NestSees, NestMore, NestEmpty, NestDark, NestCalls, NestHelp, NestCut };      // nest.h

struct Ambush {
    enum class State : uint8_t { None, Hunted, Pulls, Fight } state = State::None;
    double since = 0;                   // seconds in this state
    double caught_at = 1e9;             // seconds after the drive has gone; never, on most trips
    bool last_time = false;             // nobody is caught twice in a row
    int raiders = 0;                    // how many
    enum class Rank : uint8_t { Novices, Veterans, Aces } rank = Rank::Novices;     // how hard they pull, and how well they fly afterwards
    double come_in = 0;                 // seconds until they are there, in a Fight
    Pull pull;
    Tumble tumble;
    double behind = 0;                  // metres, while they hunt
};
constexpr double kPullsBy[] = {1.15, 1.45, 1.65};      // by rank: Pull::strong, give or take a twelfth
constexpr float kFliesBy[] = {0.60f, 0.72f, 0.92f};     // and how good their pilots are
constexpr double kHuntFor = 4.5;        // seconds from the warning to the pull
constexpr double kNotBefore = 8;       // seconds of fast flight
