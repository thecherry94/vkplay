// A fast lane between two places: rings that take a ship along, in the same time however far it is. Each way has a track of its own, side by side.
#pragma once

#include "game/sim/system.h"
#include "game/sim/world.h"

#include <optional>

// One track of one lane.
struct Track {
    size_t lane = 0;
    bool back = false;
    size_t from = 0, to = 0;            // places
    glm::dvec3 begin = {}, end = {};    // the middles of its first and its last ring
    glm::dvec3 ahead = {0, 0, -1};      // of length 1
    double length = 0;
};
constexpr double kLaneTakes = 25;       // seconds
constexpr double kRingRadius = 75;      // metres: through that one flies in
constexpr double kGateAway = 4500;      // metres from its place, towards the other one
constexpr double kTracksApart = 420;    // metres
constexpr double kLaneFree = 260;       // metres around a track: no rock lies there
constexpr double kLaneEntry = 320;      // m/s at both ends

struct Ride;
Track track_of(const System& system, size_t lane, bool back);
// How far one is after so many seconds, and how fast. Slow at both ends, and faster than light has any right to be told in between.
double lane_way(const Track& track, double seconds);
double lane_speed(const Track& track, double seconds);
double lane_time(const Track& track, double way);       // after how many seconds one is there
// Rings stand where a ship passes them one second after the other: close together at both ends, and thousands of kilometres apart in between.
constexpr double kRingEvery = 1;        // seconds
constexpr int kRings = 26;              // the last one is the end
double ring_place(const Track& track, int ring);        // metres from the first one
// At such speeds nobody would see one: it is a dot, and in the next picture it is behind. So whoever is under way sees each ring at most as far away as it would be at 2400 m/s. Close to both ends
// he sees it where it is, as somebody does who watches from outside, and the one becomes the other bit by bit. Metres ahead of him, negative behind him.
constexpr double kRingsPass = 2400;
double ring_seen(const Ride& ride, double since, int ring);
// The same for whoever flies so many seconds ahead of him.
double seen_ahead(const Ride& ride, double since, double seconds);
// The track into whose first ring that step has taken a ship, if any.
std::optional<Track> lane_entered(const System& system, const glm::dvec3& before, const glm::dvec3& now);

// Between its ends a lane has rings as well, so many metres apart. What is left of it from the one nearest to somebody on.
constexpr double kNodeEach = 6000;
std::optional<Track> lane_from_node(const Track& whole, const glm::dvec3& at);        // none: he is close to its end
// Has that step taken a ship through the first ring of a track?
bool track_entered(const Track& track, const glm::dvec3& before, const glm::dvec3& now);

// Somebody in a lane.
struct Ride {
    std::optional<Track> track;         // none: nobody is
    double since = 0;
    double breaks_at = 1e9;             // seconds: raiders wait there
    glm::dvec2 aside = {}, sways = {};  // metres from the middle, right and up: as much freedom as there is; and m/s
    double lead = 0, extra = 0;         // metres past the first ring, and m/s more than kLaneEntry, with which it came in: both fade, so that nothing jumps
    uint64_t which = 0;                 // another number for each ride: who flies along follows from it
};
// Somebody who has just flown through the first ring, as he is.
Ride ride_begin(const Track& track, const Ship& ship);
// How far along his track somebody is.
double ride_along(const Ride& ride, double since);
// One step; moves and turns the ship. False: it is over, at the other end.
bool ride_step(Ride& ride, Ship& ship, const ShipInput& input);
