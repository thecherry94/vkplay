// How a ship answers to its controls.
//
// With the assist it flies where its nose points, as an aeroplane does: engines bend its way after every turn.
// Without it nothing slows it down, and the nose is free to look anywhere.
#pragma once

#include "game/sim/world.h"

struct ShipNumbers;

// What a hand can say: every number the nearest one that is allowed, and 0 for what is no number at all.
ShipInput input_cleaned(const ShipInput& input);

// Spin, facing, speed and place after one step, as if there were nothing in the way. `input` is a cleaned one.
// Only the nose, for what stands where it is.
void nose_step(Ship& ship, const ShipInput& input, const ShipNumbers& numbers);
void flight_step(Ship& ship, const ShipInput& input, const ShipNumbers& numbers);

// Moves a place by a way much shorter than itself, and remembers in `rest` what was rounded away.
void go_on(glm::dvec3& place, glm::dvec3& rest, const glm::dvec3& way);
