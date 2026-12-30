// How ships fall out of fast flight, for the eyes only: to the rules they are there at once. Philipp, 2026-12-30: "The popping in of enemies from hyperspace must look cooler and better. At the moment
// they just like teleport in with a bright flashing light." Pure arithmetic; what it looks like is in arrivals_shown.cpp.
#pragma once

#include <glm/glm.hpp>

// A small one: first a point of light where it will come, then it shoots in from far behind, drawn out like a line, and brakes so hard that it stands.
struct ArrivalLook {
    bool there = false;             // is anything of the ship to be seen yet
    float back = 0;                 // metres that it is still behind its place, along its own axis
    float longer = 1;               // times its length
    float omen = 0, light = 0;      // 0 to 1: how bright the point is that says where; and the ship's own wake
    bool over = false;
};
constexpr float kOmen = 0.40f, kBrakes = 0.55f, kWakeLasts = 1.5f;      // seconds; the second for a fighter, longer for longer ships
constexpr float kNextOne = 0.17f;                                       // seconds between two that come together
float arrival_brakes(float length);
ArrivalLook arrival_look(float since, float length);

// The black giant: space is torn, for seconds, and then it pushes out of the tear, bow first.
constexpr float kTears = 3.6f, kPushes = 3.0f, kDrifts = 7.0f;          // seconds: the storm winds itself up, the ship comes, and what is left of it drifts apart
struct TearLook {
    float omen = 0;                 // 0 to 1: how far the storm has wound itself up
    float out = 0;                  // the share of its length that has come out; 0: nothing yet
    float open = 0;                 // how wide its middle has opened
    float wide = 0, dense = 0, light = 0;       // metres, its radius; how much gas there is, and how bright its middle is, each 0 to 1
    bool over = false;
};
TearLook tear_look(float since);
// What takes the giant's own frame to how much of it is out: all that is there lies before its stern, where the tear is.
glm::mat4 tear_squeezes(float out, float stern);
