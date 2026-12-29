// Signs beside the way: from far off all of them are the same weak signal. A wreck in which there is something left, somebody who needs help, or raiders who make believe that.
// Each is a Place behind the fixed ones of the system; it belongs to a Journey, whose step calls this.
#pragma once

#include <cstddef>
#include <cstdint>

struct Sign {
    enum class Kind : uint8_t { Wreck, Call, Trap, Corvette } kind = Kind::Wreck;
    size_t place = 0;                   // which one of System::places
    enum class State : uint8_t { Far, There, Done } state = State::Far;
    double since = 0;                   // seconds in this state
    uint32_t in_need = 0;               // the ship that has called; or the corvette
    bool operator==(const Sign&) const = default;
};
constexpr double kSignKnown = 1e6;      // metres: from here on one hears what it is, or what it says it is
constexpr double kSignBegins = 6000;    // so close, and something happens
constexpr double kCorvetteFar = 4.2e7;  // metres from Kestrel: there waits the one on whom a price has been set (Job::Kind::Corvette). Whoever flees from it finds it somewhere else
constexpr double kHelpTakes = 45;       // seconds of fight until two of the Watch are there
constexpr double kOspreyTakes = 95;     // until their own corvette is, for somebody whom they like so much:
constexpr double kOspreyLikes = 20;     // standing with the Watch
constexpr double kSalvages = 170;       // metres from the wreck
