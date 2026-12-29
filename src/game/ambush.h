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
                                  NestSees, NestMore, NestEmpty, NestDark, NestCalls, NestHelp, NestCut,          // nest.h
                                  CorvetteThere, CorvetteHelp, CorvetteOspreys, CorvetteGone };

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
    glm::dvec3 torn_at = {}, torn_way = {0, 0, -1};         // where one was torn out, and which way one flew
    struct Shaken { uint32_t ship; glm::dvec3 spin; };      // whoever has torn somebody out: the jolt goes through them too, but they keep hold of their ships
    std::vector<Shaken> shaken;
    double shaken_for = 0;              // seconds since they came
};
constexpr double kPullsBy[] = {1.15, 1.45, 1.65};      // by rank: Pull::strong, give or take a twelfth
constexpr float kFliesBy[] = {0.60f, 0.72f, 0.92f};     // and how good their pilots are
constexpr double kHuntFor = 4.5;        // seconds from the warning to the pull
// Torn out of fast flight, a ship keeps a rest of that speed: it is flung away from those who have done it, and has a few seconds before they are there.
constexpr double kFlungLeast = 2600, kFlungMost = 3600, kFlungAside = 32;       // m/s, degrees beside the way
constexpr double kDriveOut = 9;         // seconds before the drive can be loaded again: or he would be gone before they are there
constexpr double kNotBefore = 8;       // seconds of fast flight
