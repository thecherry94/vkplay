// Where a ship's power goes: engines, weapons, shield. Six units in all, two for each as long as nobody says anything else, and never more than four in one place. Whoever wants more somewhere takes it
// from the other two. Every ship has it, whatever its size.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

struct Ship;
struct ShipNumbers;

enum class Power : uint8_t { Engines, Weapons, Shield, kCount };
using Powers = std::array<float, static_cast<size_t>(Power::kCount)>;
constexpr float kPowerAll = 6, kPowerMost = 4, kPowerEven = 2;

// One unit more there, taken evenly from the others. False: it has all it can take.
bool power_shift(Powers& powers, Power to);
bool power_sound(const Powers& powers);             // six in all, nowhere too much: for what comes out of a file

// What a unit more or less does. Even: 1. least: with none; most: with four.
struct PowerDoes {
    Power where;
    float least, most;
};
namespace power {
constexpr PowerDoes kSpeed = {Power::Engines, 0.82f, 1.18f}, kTurning = {Power::Engines, 0.90f, 1.10f}, kBurst = {Power::Engines, 0.70f, 1.30f}, kCharges = {Power::Engines, 0.25f, 2.0f}, kLoads = {Power::Engines, 0.70f, 1.45f};
constexpr PowerDoes kHurts = {Power::Weapons, 0.75f, 1.30f}, kCools = {Power::Weapons, 0.50f, 1.70f}, kFills = {Power::Weapons, 0.50f, 1.70f}, kLocks = {Power::Weapons, 0.60f, 1.60f};
constexpr PowerDoes kTough = {Power::Shield, 0.75f, 1.35f}, kBack = {Power::Shield, 0.25f, 2.2f}, kSooner = {Power::Shield, 0.70f, 1.6f};
}
float power_does(const Ship& ship, PowerDoes what);
void powered(ShipNumbers& numbers, const Ship& ship);       // its speed, its weapons, its shield; and how light or heavy it is fitted (Ship::fitted)
