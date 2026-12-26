// Bodies that differ from the one a movement was recorded for: children, and people with thick shoes.
#pragma once

#include "../person.h"

#include <vector>

// What a grown-up does, done by a child: the same angles at every joint, on shorter bones and in shorter steps. Both have the same joints, in the same order.
JointPlaces on_child(const Person& adult, const Person& child, const JointPlaces& pose, uint32_t mistake = 0);

// The movements were laid on the ground for one pair of shoes. Thicker ones sink into it when the foot rolls over its toes. So their soles are bent up a little, as a shoemaker does it (he calls it
// toe spring): no point of a sole gets deeper than `deepest` metres in any of these poses. Returns by how much at most.
float bend_soles(const Person& person, PersonPart& part, const std::vector<JointPlaces>& steps, float deepest, uint32_t mistake = 0);

// Deliberate mistakes.
constexpr uint32_t kBreakGrownUpBones = 903;   // a child gets the bones of a grown-up
constexpr uint32_t kBreakFlatSoles = 904;      // soles stay as they are
