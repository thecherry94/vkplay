// Recorded feet slide a little, and sink a little: what recorded them saw markers on a shoe, not its sole.
#pragma once

#include "../person.h"

#include <array>

// What a foot stands on: points of its sole, in the pose the person was made in.
struct Sole {
    size_t thigh, shin, foot, toes;    // joints
    std::vector<std::pair<glm::vec3, Hold>> points;
};
std::array<Sole, 2> soles_of(const Person& person);

// How far a pose moves each foot; two movements that share a pose must agree about it.
using Shifts = std::array<glm::vec3, 2>;

// Holds whatever part of a sole is lowest where it is while the foot stands, and exactly on the ground; the knees follow. In the air the foot
// goes from the one correction to the next. `strides`: goes on for ever. `first`, `last`: what the first and the last pose need, if that is known already.
// Returns what the first pose got.
Shifts hold_soles(const Person& person, const std::array<Sole, 2>& soles, std::vector<JointPlaces>& poses, float rate, bool strides, const Shifts* first, const Shifts* last);
