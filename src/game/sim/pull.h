// Raiders have got hold of a ship in fast flight, and it struggles. Ahead a way out drifts about; whoever keeps the nose in it pulls free, bit by bit, and whoever does not is torn out.
// It is a fight, not a wait: the ship is dragged off that way all the time, and jerks come when nobody expects them.
#pragma once

#include "game/sim/world.h"

struct Pull {
    double strong = 1;                  // how hard and how wildly they pull
    double since = 0;                   // seconds
    double balance = 0.5;               // 1: free, 0: torn out
    double held = 0;                    // 0 to 1: how well the nose is in the way out just now
    double jerk = 0;                    // 1 when one has just come, fading: for eyes and ears
    glm::dvec3 to = {0, 0, -1};         // the way out, in the world, of length 1
    glm::dvec3 about = {0, 0, -1};      // it stays around that direction
    glm::dvec3 drifts = {}, wants = {}; // rad/s: how it moves, and how it soon will
    glm::dvec3 kick = {};               // rad/s, in the ship's frame: what is left of the last jerk
    double turns_in = 0, jerks_in = 1.2;    // seconds
    uint64_t chance = 1;
    bool operator==(const Pull&) const = default;
};
constexpr double kHoldsWithin = 9, kHoldsNot = 18;      // degrees from the way out: all of the strength, and none

enum class PullEnds : uint8_t { NotYet, Free, Torn };

Pull pull_begin(const Ship& ship, uint64_t chance, double strong);
// One step, after the ship has been steered. Turns its nose, and nothing else of it.
PullEnds pull_step(Pull& pull, Ship& ship);

// Torn out: the ship spins, and its controls come back bit by bit.
struct Tumble {
    glm::dvec3 spin = {};               // rad/s, in its own frame
    double since = 1e9;                 // seconds
    bool operator==(const Tumble&) const = default;
};
constexpr double kFlungFades = 1.5;                      // seconds, for the speed with which it was thrown out
constexpr double kDeadFor = 1.3, kBackAfter = 3.4;       // seconds: until then nothing answers, and until then not all of it
Tumble tumble_begin(uint64_t& chance);
// Which share of the controls answers. 1: it is over.
double tumble_answers(const Tumble& tumble);
// What of the hand's wishes gets through; and the ship turns.
ShipInput tumble_step(Tumble& tumble, Ship& ship, const ShipInput& input);
