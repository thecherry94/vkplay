// The first night: a young pilot of the Watch beside the Meridian, until a ship comes that nobody knows. A world of its own (aside.h) with a list of beats. Between them it is an ordinary fight; each ends by something that happens, or
// by a clock, so nobody can get stuck in it, whatever he does or leaves.
#pragma once

#include "game/fight.h"
#include "game/sim/great.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

struct Journey;

struct Night {
    // Patrol: beside her. Strays: two raiders. FallsOut: it is there, and does not answer. FirstBeam: it cuts the Osprey in two. Giants: they fight, raiders come. Shields, Mouth: what he can do. Boats: her people get out,
    // or she is lost with them. WayHome: he is hunted, crippled and left for dead; nobody blows him up any more. Black: what became of all of them.
    enum class Beat : uint8_t { Patrol, Strays, FallsOut, FirstBeam, Giants, Shields, Mouth, Boats, WayHome, Black, kCount };
    bool on = false;
    Beat beat = Beat::Patrol;
    double since = 0, all = 0;          // seconds in this beat, and in the night
    glm::dvec3 middle = {};             // where the Meridian lay at first
    uint32_t meridian = 0, stranger = 0, osprey = 0, mouth = 0;
    std::array<uint32_t, 2> shielders = {}, wing = {};
    GreatBeam beam;
    struct { glm::dvec3 place = {}, speed = {}, spin = {}; glm::dquat facing = {1, 0, 0, 0}; } heavy;       // how the black one moves; the fight's own rules for flying are not for something like that
    glm::vec3 turns = {}, pushes = {};  // what the thrusters of the black one do, in its own frame, each -1 to 1: how it is turned, and which way it is pushed
    int waves = 0;                      // of raiders that have come
    double next_wave = 0;               // seconds
    bool lost = false;                  // he has been shot down before the end
    bool saved = false;                 // her people got out
    uint8_t wound = 0;                  // what he has broken of the black one: 1 and 2 the generators of its shield, 4 the mouth
    double adrift = 0;                  // seconds since his engines have stopped for good
    bool ends = false;                  // it is black, and over
};
constexpr int kNightBeats = static_cast<int>(Night::Beat::kCount);
constexpr int kMostSmall = 12;          // raiders and friends that are there at once
constexpr double kNightLongest = 15 * 60;

// The world is put aside for it. from: with which beat it begins, for looking at one.
void night_begins(Journey& journey, uint64_t seed, Night::Beat from = Night::Beat::Patrol);
void night_step(Journey& journey, const ShipInput& player, std::vector<Event>& events);     // in place of the journey's own
void night_leaves(Journey& journey);    // back to the world as it is
// What one reads when it is dark, line by line.
std::vector<std::string> night_epilogue(const Night& night);
int night_kept(const Night& night);       // for Purse::night
struct Saved;
// Months later: what a new pilot has after it. A post that nobody has registered, a worn ship, and a debt to those who have picked him up.
Saved career_begins(const Night& night);
constexpr double kFirstDebt = 1500;
constexpr bool has_night(const Night& night) { return night.on; }
// What he is to break now, for a mark: none, one or two ships.
std::vector<uint32_t> night_goals(const Night& night, const World& world);
