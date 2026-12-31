// A burst: all that the generator has stored goes through the engines at once. The ship is thrown ahead at some thousand metres a second, for a second and a half. A few of them are stored, and come back
// one after the other. With a hand on the keys for the sides, up, down or back it is a kick that way instead: shorter, and the nose is free to follow whoever one fights with.
#pragma once

#include "game/sim/touch.h"

// Seconds: until it is as fast as it gets, how long it stays so, and until the engines have caught it again.
constexpr double kBurstRises = 0.35, kBurstHolds = 0.25, kBurstFalls = 1.15, kBurstLasts = kBurstRises + kBurstHolds + kBurstFalls;
double burst_share(double since);                   // of its highest speed, since it began
// How far that takes it, in seconds at its highest speed.
constexpr double kBurstWay = kBurstRises / 2 + kBurstHolds + kBurstFalls / 2;

// Before something solid it brakes: from so many metres on no burst is left, and before that it is so many times slower a second.
constexpr double kBurstStops = 260, kBurstBrakes = 3.4, kBurstNeeds = 700;

enum class BurstSays : uint8_t { Goes, Empty, Blocked, NoPower, Steady };
// A kick aside gets as fast as this at most, whatever the nozzles are, and brakes later: with 700 metres it is out of a line of fire, and still in the fight.
constexpr double kKickMost = 900, kKickQuicker = 1.4, kKickStops = 70, kKickNeeds = 200;

// What would happen if somebody asked for one now. free: metres to whatever is ahead.
BurstSays burst_asked(const Ship& ship, const ShipNumbers& n, double free, double needs = kBurstNeeds);
double burst_free(const Ship& ship, const glm::dvec3& way, const World& world, const RockGrid& rocks, const Tuning& tuning, double most);
double burst_reach(const Ship& ship, const ShipNumbers& n);         // metres that one takes it, if nothing is in the way
void burst_charges(Ship& ship, const Tuning& tuning, float power, double seconds);
void burst_ends(Ship& ship);                                        // something else moves the ship from now on
// Begins one, goes on with it, and says in Ship::kick how fast the engines throw the ship now. n: of the ship as it is, with what is broken.
void burst_step(Ship& ship, const ShipInput& input, const ShipNumbers& n, const World& world, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events);
