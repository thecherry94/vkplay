// A place that belongs to raiders. Whoever comes close is seen (not if Journey::caught is 0: peace for whoever only wants to look); then they come out of its caves, wave after wave, and
// whoever is left at the end may take what they have stolen. Where all of it is says its Den (sim/den.h).
//
// No two visits are alike: how many there are and how well they fly, which caves they come from, which of the turrets are manned, where their reactor hangs and where the dish stands by which they
// call for help are thrown anew each time. What does not change is what one can do about it: without the reactor no turret fires, and without the dish nobody comes.
//
// It belongs to a Journey (journey.h), whose step calls this.
#pragma once

#include "game/sim/den.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

struct Nest {
    enum class State : uint8_t { Quiet, Alarm, Empty, Done } state = State::Quiet;
    double since = 0;                   // seconds in this state
    double come_in = 0;                 // seconds until the next wave is out
    int wave = 0;                       // so many have come out

    struct Wave {
        int light = 0, heavy = 0;
        float skill = 0;                // of its pilots
        uint32_t mouth = 0;             // by which one, if nobody stands before it
        bool operator==(const Wave&) const = default;
    };
    // Thrown when somebody arrives.
    bool there = false;                 // it has been
    std::vector<Wave> sends;
    std::vector<uint32_t> turrets;      // ships, by number; some may be gone
    uint32_t reactor = 0, dish = 0;     // the same
    double calls_after = 0;             // seconds of alarm until they call for help
    double answers_after = 0;           // and from there until somebody comes
    Wave helpers;                       // who that is

    double dark_for = 0;                // seconds since the reactor went; 0: it runs
    enum class Call : uint8_t { No, Sent, Came, Cut } call = Call::No;       // Cut: the dish is gone, and nobody will come any more
    bool operator==(const Nest&) const = default;
};
constexpr double kNestSees = 5200;      // metres from its middle
constexpr double kNestTakes = 120;      // metres from the stores: close enough to take something

struct Journey;
int nest_left(const Nest& nest);        // raiders who are still inside
// What a visit is like, without anybody there yet.
Nest nest_thrown(const Den& den, uint64_t& chance);
