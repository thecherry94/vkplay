// How ships end. Philipp, 2026-12-30: "The ship shuts down first with quick small sub-explosions and stays intact for a while or breaks in two or three before exploding completely in debris", "It shuts down tumbles about without
// control and BOOM", and of the great beam: "actually laser-cut the ships in half they kill with it". To everybody else the ship is gone the moment its hull is: what follows is only a wreck, and nobody waits for it.
#pragma once

#include "game/sim/touch.h"

struct Tuning;

enum class Ends : uint8_t { AtOnce, Tumbles, Breaks };
// Puts what is left of a ship into the world, and says what bursts. The ship itself is taken away by whoever calls.
void ship_ends(World& world, const Ship& ship, const Tuning& tuning, std::vector<Event>& events);
void ship_ends(World& world, const Ship& ship, Ends how, const Tuning& tuning, std::vector<Event>& events);
// A large one that a great beam has cut (Ship::cut): two halves with glowing edges that drift apart, and burst some seconds later.
void ship_cut(World& world, const Ship& ship, std::vector<Event>& events);
// Once in a step.
void wrecks_step(World& world, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events);
glm::dvec3 wreck_at(const Wreck& wreck);                 // the middle of this piece, wherever it hangs
int wreck_hull(ShipKind kind, uint8_t side);             // which hull its pieces come from: 0 fighter, 1 skua, 2 marabou, 3 shrike, 4 gyrfalcon, 5 buzzard, 6 harrier, 7 lancer, 8 bulwark, 9 gnat
