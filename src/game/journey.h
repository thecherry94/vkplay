// Under way in a star system: the player and a wingman, the drive that takes them from place to place, and what stands around them where they are. Fights happen on the way; none is needed.
// All places are counted from the middle of the sun, in metres.
#pragma once

#include "game/ambush.h"
#include "game/aside.h"
#include "game/fight.h"
#include "game/life/contact.h"
#include "game/life/desk.h"
#include "game/life/workshop.h"
#include "game/life/docking.h"
#include "game/life/practice.h"
#include "game/life/raid.h"
#include "game/life/traffic.h"
#include "game/nest.h"
#include "game/save.h"
#include "game/signs.h"
#include "game/sim/drive.h"
#include "game/sim/lane.h"
#include "game/sim/system.h"
#include "game/story/night.h"

#include <optional>

struct Journey {
    System system;
    Fight fight;                        // the world as it is around the player, in peace or not
    Drive drive;
    uint32_t wingman = 0;               // 0: lost, or none
    std::optional<size_t> here;         // the place whose things stand in fight.grid
    size_t last_station = 0;            // where one begins again
    Ambush ambush;
    Ride ride;                          // in a lane
    std::optional<Track> node;          // whoever has fallen out of one: what is left of it, from the nearest ring on, into which he can fly again
    Nest nest;                          // of raiders, where one is
    Carried carried;                    // by the highway around the large station
    Raid raid;                          // on one of them
    Purse purse;                        // his money, his hold, his promises
    std::optional<Saved> waits;         // from another evening, until the stations are there that it speaks of
    Desk desk;                          // of the station where he lies
    Workshop workshop;                  // and the hall below it, where work is done on his ship
    WorkshopHand workshop_hand;         // as the next
    std::shared_ptr<const Aside> aside; // the world as it really is, while he is shown another one
    Night night;                        // long ago (story/night.h)
    Practice practice;                  // a fight for nothing, out of that hall
    DeskHand desk_hand;                 // set by whoever holds the controls
    Docking docking;                    // at a station there
    Contact contact;                    // what everybody there thinks of the player, and what they talk about
    ContactHand hand;                   // set by whoever holds the controls
    Traffic traffic;                    // of everybody else, around the large station
    bool broken_last = false;           // the last lane was broken: the next one is not
    double caught = 0.33;               // on how many trips; 1: on each
    size_t fixed = 0;                   // so many of system.places are in its file. Behind them come those that are there for a while: signs, and where one has fallen out of fast flight. Their numbers stay, and
                                        // whoever is done with one says `gone`
    std::vector<Sign> signs;            // of this trip
    int only_signs = 0;                 // for looking at them: 1 wrecks, 2 calls, 3 traps; 0: as it comes
    std::optional<size_t> leaves;       // in fast flight, but still around this place, where everything goes on without him. Behind kPlaceShows the trip begins, and it is all left behind
    bool holds_drive = false;           // its key is down, said by whoever holds the controls
    double held_drive = 0;              // seconds
    bool taps_drive = false;            // he has pressed it while it flies: whether he wants out or the whole drive is known when he lets go of the key
    size_t main_goal = 0;               // the last fixed one: after a sign one goes on to that
    uint64_t chance = 1;
    AmbushSays said = AmbushSays::Nothing;     // in the last step
};
constexpr double kLimitSpeed = 450, kLimitBegins = 800, kLimitEnds = 3800;       // m/s beside a station, and metres from its hull: up to there, and from there on none
constexpr double kLeftBehind = 3e5;     // metres: whoever uses the whole drive has left a place when he is so far from it, and it no longer goes on without him
constexpr double kPlaceShows = 1.5e6;   // metres: from here on what stands at a place is there, and beyond it is gone. A station of 1300 metres is a pixel wide then

// Rocks and the station of a place, as they stand in space. It takes some milliseconds: for another thread.
RockGrid place_things(const System& system, size_t place, uint64_t seed);

// One begins beside the first place, or beside `at`.
Journey journey_begin(uint64_t seed, const System& system, const Tuning& tuning, bool player_is_a_pilot, size_t at = 0);
// The things of a place are there from now on, or nobody's.
void journey_at(Journey& journey, std::optional<size_t> place, RockGrid things);
// Which place's things should be there now, or soon. While they are not there yet, one flies through empty space.
std::optional<size_t> journey_wants(const Journey& journey);

// One step. pressed: the key of the drive has gone down, in this step; `holds_drive`: it is down. A tap is for a cruise, which keeps everything around him alive, and ends it again; whoever holds it gets the
// whole drive, without a break. Returns what the drive has to say.
// Parts of it, in ambush.cpp.
void ambush_new_trip(Journey& journey);
void ambush_falls_out(Journey& journey, bool torn, std::vector<Event>& events);
AmbushSays ambush_in_flight(Journey& journey, std::vector<Event>& events);
AmbushSays ambush_in_fight(Journey& journey, std::vector<Event>& events);
void ambush_shakes(Journey& journey);        // before each step of a fight: whoever was flung, and whoever did it
void signs_new_trip(Journey& journey);          // signs.cpp
void patrol_joins(Journey& journey);            // two of ours, where a lane has been broken
AmbushSays signs_step(Journey& journey, std::vector<Event>& events);
AmbushSays nest_step(Journey& journey, std::vector<Event>& events);            // nest.cpp
// The goal somebody means who presses the key: the place or signal closest to his nose; if that is his goal already, the one after it. again: he has just pressed it, and wants the next one.
size_t next_goal(const Journey& journey, bool again);
// Something else moves the ship, or will in a moment: its weapons go in and stay there.
bool weapons_held(const Journey& journey);
// m/s that a drive may do there; 1e300: as much as it can.
double speed_limit(const Journey& journey, const Ship& ship);
// Close to where people live nobody may burst either, unless somebody shoots at him.
bool burst_forbidden(const Journey& journey);
DriveSays journey_step(Journey& journey, const ShipInput& player, bool pressed, std::vector<Event>& events);
