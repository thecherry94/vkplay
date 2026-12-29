// The cockpit in first person: where its parts are, what lights it, and where the glass of its screens is. The model is tools/space/cockpit.py; a place here and the same place there belong together.
// All of it is in the ship's own frame, metres.
#pragma once

#include "base/free_lamps.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <vector>

// What the pilot does and what happens to him, as far as one sees it in here.
struct CockpitState {
    glm::vec3 turn = {};            // ShipInput::turn: nose up, nose left, roll
    float throttle = 0;             // 0 to 1
    float alarm = 0;                // 0 to 1: how badly things stand; from a half on a red lamp turns
    float power = 1;                // 0: nothing on board works, and it is dark
    double clock = 0;
};

// A flat piece of glass: its middle, the way to its right and upper edges.
struct Glass {
    glm::vec3 middle = {}, right = {}, up = {};         // of half its width, of half its height
    glm::vec3 at(glm::vec2 p) const { return middle + p.x * right + p.y * up; }        // p from -1 to 1
};
enum class Screen : uint8_t { Middle, Left, Right, SideLeft, SideRight, kCount };
Glass screen_glass(Screen screen);

struct StickAndThrottle {
    glm::mat4 stick, throttle;
};
StickAndThrottle hands(const CockpitState& state);
// The screens and the few lamps in here, in the ship's frame.
std::vector<FreeLamp> cockpit_lamps(const CockpitState& state);
