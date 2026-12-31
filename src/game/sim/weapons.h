// Weapons, shields and hulls: who hits whom, and what that costs.
//
// A laser hits at once and is good against shields. Shots of the gun fly, carry the speed of their ship and are good against hulls. A
// missile needs some seconds of aim, follows its target, and turns badly: whoever turns hard at the right moment, or throws a flare, is
// rid of it. Nothing hurts one's own side, and nothing goes through rocks.
#pragma once

#include "game/sim/touch.h"
#include "game/sim/tuning.h"

// Everything that flies goes on by a step, then all triggers. Ships have moved already; `before` says from where.
void weapons_step(World& world, std::span<const Before> before, std::span<const ShipInput> inputs, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events);

// Its weapons come out or go in, by a step. weapons_step does so for everybody; whoever moves a ship by other means does it himself.
void mounts_step(Ship& ship, bool out, const Tuning& tuning, std::vector<Event>& events);

// A wave of splinters around this ship goes on, from so many metres to so many: enemies' missiles within it end, and whoever it passes is hurt, but for those who have nothing to do with the fight.
void splinters_fly(World& world, const Ship& ship, double from, double to, const Tuning& tuning, std::vector<Event>& events);

// Takes away the ships that have no hull left, and with them every mention of them. Pieces of them fly on.
void lost_step(World& world, const Tuning& tuning, std::vector<Event>& events);

// What the weapons in its hatches can do. A weapon differs from another by how one flies with it, not by being more of the same.
const LaserNumbers& laser_numbers(const Tuning& tuning, Gun gun);
const GunNumbers& shell_numbers(const Tuning& tuning, Gun gun);
// Those of the first gun of its kind that a ship has; of the ordinary one, if it has none.
const GunNumbers& shells_of(const Tuning& tuning, const Ship& ship);
const LaserNumbers& light_of(const Tuning& tuning, const Ship& ship);
// How much more one of this size and mount gives than a small one that follows the pointer.
float gun_strength(const Tuning& tuning, const GunFit& fit);
constexpr float kSparedAt = 0.15f;      // the hull that is left to whoever is spared
constexpr float kStoreAgain = 0.15f;    // of the store: from there on a beam that has emptied it shines again
const MissileNumbers& missile_of(const Tuning& tuning, const Ship& ship);
// Salvos of missiles that it leaves a station with; racks: that the yard has built in.
uint32_t missiles_full(const Tuning& tuning, const Ship& ship, int racks);
inline double gun_reach(const GunNumbers& n) { return static_cast<double>(n.speed) * static_cast<double>(n.left); }

// Where `from` has to aim so that a shot of this speed meets `to`, if both go on as they do. Without such a place: where `to` is.
// How much a fixed gun of this ship is drawn to somebody almost before the nose: 1 all the way, 0 not at all. way: there from its muzzle, of length 1.
float fixed_snap(const World& world, const Ship& ship, size_t gun, const Tuning& tuning, glm::dvec3* way = nullptr);
glm::dvec3 lead_place(const Ship& from, const Ship& to, double shot_speed);

// The enemy that is nearest to where the ship aims, among those within kAimCone of its nose. 0: nobody.
uint32_t aimed_at(const World& world, const Ship& ship);

// The aim of a ship as a direction in the world, and the other way round: what to put into ShipInput::aim to aim at a place.
glm::dvec3 aim_of(const Ship& ship);
glm::vec3 aim_at(const Ship& ship, const glm::dvec3& place);
