// What goes on at the mine Pellworm: barges that fetch ore out of its pit, gas that burns off, the drill, lamps that blink. Whatever stands still of it is in assets/models/space/mine.gltf,
// written by tools/space/mine.py, whose numbers are repeated here; test_space asks whether they still meet the thing. In the mine's own space: its pit is open towards +Z.
#pragma once

#include <glm/glm.hpp>

#include <array>

constexpr int kHaulers = 5;
constexpr float kPitFloor = 120.5f;                             // metres along Z: there the drill works
constexpr std::array<glm::vec3, 6> kGasBurns = {{{396, -77, 314}, {396, -47, 314}, {396, -15, 326}, {396, 15, 326}, {396, 47, 338}, {396, 77, 338}}};
constexpr std::array<glm::vec3, 8> kMineBlinks = {{{225, 69, 540}, {52, 229, 540}, {-172, 160, 540}, {-225, -69, 540}, {-52, -229, 540}, {172, -160, 540}, {0, 0, 647}, {0, 759, 292}}};

// One of the barges, which flies towards its own -Z. part: 0 to 1, of all of its way: in from far away, through the crown into the pit, there it turns round, and out again.
glm::mat4 hauler_at(int which, float part);
