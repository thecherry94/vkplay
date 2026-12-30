// What a ship is made of, for whoever wants to take it apart: engines, a generator, weapons, each a ball at its place in the hull. A list for each kind of ship, out of a file, as long as somebody makes
// it: nine for a fighter, dozens for a capital ship. Nothing here knows how large a ship is.
//
// How whole each of them is stands in the ship (Ship::parts, 1 to 0). Down to one half nobody notices; below that it works worse and worse, and at 0 it is out.
#pragma once

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

struct Event;
struct Ship;
struct ShipNumbers;

// Weapon: one that is good for everything its ship fires, as raiders have them.
enum class PartKind : uint8_t { Engine, Generator, Shields, Laser, Gun, Weapon, Air, Sensors, kCount };
constexpr const char* kPartNames[] = {"engine", "generator", "shield generator", "laser", "gun", "weapon", "life support", "sensors"};      // for people
constexpr const char* kPartWords[] = {"engine", "generator", "shields", "laser", "gun", "weapon", "air", "sensors"};                       // in the file

struct PartNumbers {
    PartKind kind = PartKind::Engine;
    glm::vec3 place = {};                // in the ship's own frame
    float radius = 1, points = 1;        // metres; what it takes
    bool operator==(const PartNumbers&) const = default;
};
using ShipParts = std::vector<PartNumbers>;
constexpr size_t kMostShipParts = 64, kPartShips = 30;

// Lines of `ship part x y z radius points`. Says what is wrong, or nothing; then `out` is whole.
std::string parts_read(std::string_view text, std::array<ShipParts, kPartShips>& out);

// 0 to 1: how well all parts of a kind together do their work. A ship without any does it anyway.
float works(const Ship& ship, const ShipParts& parts, PartKind kind);
// How well a single one does.
constexpr float part_works(float whole) { return whole >= 0.5f ? 1.0f : whole * 2; }

constexpr float kLeastEngine = 0.2f;                 // with all engines out: nobody is a stone
constexpr double kPierces = 9.5;                     // metres that a shot flies on: 2.5 until it is at the hull, 7 inside of it
constexpr float kMendsAfter = 40, kMendedTo = 0.35f; // seconds until somebody on board has brought back a part that is out, and how whole it is then
constexpr double kAir = 120;                         // seconds of air without life support

// What its kind can do, as far as its parts still do it, and with the power that each of them gets (power.h).
ShipNumbers weakened(const ShipNumbers& numbers, const Ship& ship, const ShipParts& parts);
// So many points have come through its hull. own: where, in its own frame; way: which way they fly there, of length 1; blast: metres around, 0: it is a shot.
void parts_hit(Ship& ship, const ShipParts& parts, uint32_t by, float points, const glm::dvec3& own, const glm::dvec3& way, double blast, std::vector<Event>& events);
// Whoever is on board works on what is out, one part after the other.
void parts_step(Ship& ship, const ShipParts& parts, std::vector<Event>& events);
// By so much, up to that. Up to 1: somebody does it from outside, also what is out, and they are as good as new.
void parts_mend(Ship& ship, float share, float most);
glm::dvec3 part_place(const Ship& ship, const PartNumbers& part);
