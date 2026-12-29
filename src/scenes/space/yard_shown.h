// What goes on at the shipyard Morrow: tugs that bring pieces of the hull into the half-done cruiser, robots that weld, lamps that blink. Whatever stands still of it is in
// assets/models/space/shipyard.gltf, written by tools/space/shipyard.py, whose numbers are repeated here; test_space asks whether they still meet the thing. In the yard's own space: the open end
// of the cruiser is towards +Z, the open side of the dock towards +X.
#pragma once

#include <glm/glm.hpp>

#include <array>

constexpr int kTugs = 6;
constexpr float kTugRound = 150;                // seconds for a whole round
// Where the hands of the robots are: `shipyard.py --hands` prints them.
constexpr std::array<glm::vec3, 13> kYardHands = {{{-20, 64.5f, 40}, {34, 64.5f, 90}, {-44, 64.5f, 170}, {12, 64.5f, 250}, {48, 64.5f, 330}, {26, -64.5f, 70}, {-30, -64.5f, 140}, {40, -64.5f, 220}, {-12, -64.5f, 300}, {50, -64.5f, 0},
                                                   {-97, 20, 80}, {-97, -18, 180}, {-97, 14, 280}}};
constexpr std::array<glm::vec3, 3> kYardBlinks = {{{168, 222, -480}, {168, -222, -480}, {0, 153, -56}}};       // the first two again at each of the seven arches, 160 metres apart

// A tug, which flies towards its own -Z: out from behind the stores, round the end of the dock, in through the open stern to the door in the wall, there it turns, and back again empty.
// part: 0 to 1, of the whole round, which is closed. carries: 1 while it has a panel in its hands, and less while it takes it or gives it away.
struct Tug {
    glm::mat4 at;
    float carries = 0;
    float work = 0;                             // of its engines, 0 to 1
};
Tug tug_at(float part);
