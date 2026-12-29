// The highway around a large station: a closed ring that passes all the smaller ones, and a second one beside it for the other way. Whoever flies into it is carried along, faster than any engine of
// his could, and leaves it wherever he wants, through its side. Small and middle-sized ships only. Philipp, 2026-12-29: "Something like highways to connect the smaller stations around a planet".
//
// All places are counted from the large station.
#pragma once

#include "game/sim/flight.h"
#include "game/sim/system.h"
#include "game/sim/world.h"

#include <array>
#include <span>
#include <vector>

struct Tube {
    std::vector<glm::dvec3> at;         // every kTubePiece metres, all the way round; the last one lies before the first
    double piece = 0;                   // metres between two of them, truly
    double length() const { return piece * static_cast<double>(at.size()); }
};
struct Highway {
    std::array<Tube, 2> tubes;          // one for each way
    bool there() const { return !tubes[0].at.empty(); }
};
constexpr double kTubePiece = 100;
constexpr double kTubeRadius = 90;      // metres
constexpr double kTubesApart = 420;
constexpr double kTubeFree = 300;       // metres around it: no rock lies there
constexpr double kTubeSpeed = 1400;     // m/s, of all who earn their money there
constexpr double kTubeFast = 6000;      // of the player, who flies above them; and so much of it is left beside a station, for whoever wants to get off
constexpr double kTubeSlows = 1800;
constexpr float kTubeLongest = 50;      // metres: longer ships do not fit

// Something that it passes, and how many metres it keeps away from that.
struct Passed {
    glm::dvec3 at = {};
    double keeps_away = 0;
};
// Empty where there are fewer than three.
Highway highway_past(std::span<const Passed> posts);

// A closed way past some places as well, for whoever goes his rounds: so many metres beside each of them on the outer side (negative: the inner one), and above it.
Tube round_about(const glm::dvec3& middle, double radius, double tilt);         // the same as a circle; tilt: how much it climbs, as a share of the radius
Tube round_past(std::span<const Passed> posts, double beside, double high);

// So many metres along it; goes round and round.
glm::dvec3 tube_at(const Tube& tube, double metres);
glm::dvec3 tube_ahead(const Tube& tube, double metres);         // of length 1
struct TubeNear {
    double along = 0, away = 0;         // metres
};
TubeNear tube_near(const Tube& tube, const glm::dvec3& at);
// Its right and its top at that place, for whoever flies in it.
void tube_sides(const Tube& tube, double metres, glm::dvec3& right, glm::dvec3& up);

// Somebody who is carried along.
struct Carried {
    int tube = -1;                      // -1: nobody is
    double along = 0, speed = 0;        // metres, m/s
    glm::dvec2 aside = {}, sways = {};  // metres from the middle, right and up; and m/s
    double since = 0;                   // seconds
    double not_again = 0;               // seconds until it takes him once more, after he has left it
};
// Has that step taken him in? around: the place of the large station.
bool tube_enters(Carried& c, const Highway& highway, const glm::dvec3& around, const Ship& ship);
// One step; moves and turns the ship. False: it is over, he has flown out through its side, or has braked.
bool tube_step(Carried& c, const Highway& highway, const glm::dvec3& around, Ship& ship, const ShipInput& input, double to_station = 1e300);      // metres to the nearest one
constexpr double kTubeLeaves = 420;     // m/s that he keeps
