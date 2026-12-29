// The fast drive: from place to place at real distances, by hand, in a minute or two.
//
// How fast follows from what is near. Each second one covers a share of the way to the nearest ground or place, and no more than that share of the way to one's goal. So beside a moon one can still
// steer, far out one is many times faster than light, and nobody has to brake.
#pragma once

#include "game/sim/system.h"
#include "game/sim/world.h"

#include <optional>

struct Tuning;

struct Drive {
    enum class State : uint8_t { Off, Loads, On } state = State::Off;
    double loaded = 0;                  // seconds it has been loading
    bool cruise = false;                // no faster than kCruiseMost: to get about around a planet. Without it, it is the whole drive
    double charged = 0;                 // seconds for which it is still charged: whoever passes close to a body earns them. Then nothing that lies behind holds the ship back any more, and it takes the larger share
    double speed = 0;                   // m/s, while it is on
    double on_for = 0;                  // seconds
    std::optional<size_t> goal;         // a place of the system
    std::optional<size_t> awaited;      // one that is not there yet: it comes no closer than kWaitsAt
    struct Nearby {                     // something close by that the nose points at, and that is no place: a small station, somebody who calls for help
        glm::dvec3 at = {};
        double lets_go = 1500;          // metres from it
        bool operator==(const Nearby&) const = default;
    };
    double out_for = 0;                 // seconds before it can be loaded: raiders have torn the ship out of its flight
    double limit = 1e300;               // m/s that are allowed here, and
    bool weak = false;                  // no fuel: it still goes, but slowly. Both to be said anew in each step
    std::optional<Nearby> nearby;       // to be said anew in each step: the drive brakes for it, holds its course and lets go there
    bool operator==(const Drive&) const = default;
};
constexpr double kCruiseMost = 12e3;                    // m/s: across everything that stands around Kestrel in some seconds
constexpr double kWeakCruise = 2e3, kWeakShare = 0.5;   // the same without fuel, and which share of its speed is left to the whole drive
constexpr double kHoldsFor = 0.45;                      // seconds that one holds the key for the whole drive
constexpr double kDriveLoads = 3;                       // seconds
constexpr double kShare = 1.0 / 3, kShareCharged = 0.45, kShareCruise = 0.6;     // of the way, each second
constexpr double kChargedFor = 20;                      // seconds
constexpr double kPassesClose = 1.0 / 3;                // of its radius above a ground: closer, and the drive is charged
constexpr double kFliesAt = 4, kHoldsCourse = 8;        // degrees beside the nose: closer, and the drive minds a signal; closer, and it turns to the goal by itself while nobody steers
constexpr double kLetsGo = 4000;                        // metres from a place
constexpr double kStaysAbove = 200e3;                   // metres above a ground: there it lets go as well
constexpr double kWaitsAt = 40e3;                       // metres from a place that is not there yet
constexpr double kComesOutWith = 400;                   // m/s
constexpr double kNoDriveWithin = 1300;                 // metres of a place: too close to load it. Its first seconds are slow, so nothing more is needed than to be clear of what stands there

enum class DriveSays : uint8_t { Nothing, Loads, Stops, TooClose, Goes, Arrives, LetsGo, Ground, Charged, Whole, Out };        // what has just happened, for eyes and ears

// Somebody has pressed the key: it begins to load, or stops loading, or lets go.
DriveSays drive_pressed(Drive& drive, Ship& ship, const System& system);
// A hit throws the loading back by a second.
void drive_hit(Drive& drive);
// One step of a ship. While the drive is off or loads, the ship flies as always and is somebody else's business; `true` in `flies`: this has moved it. `input` is a cleaned one.
DriveSays drive_step(Drive& drive, Ship& ship, const ShipInput& input, const System& system, const Tuning& tuning, bool& flies);

// The signal at which that ship flies, if there is one.
std::optional<size_t> flies_at(const Ship& ship, const System& system);
// Seconds until one is there if one flies straight to it; no more than an estimate.
double drive_time(double metres, bool charged = false);
// Nobody lands: whoever is lower than 50 km is led away, gently and always.
void keeps_off_the_ground(Ship& ship, const System& system);
