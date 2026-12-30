// The hall of the workshop as one sees it: where its lamps hang, and an eye that goes from place to place on the ship.
#pragma once

#include "game/life/workshop.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

constexpr float kShopStands = 3.4f;         // metres from the hall's floor to the middle of the ship that stands in it (tools/space/workshop.py)

// It looks from `from` to `to`, both in the ship's own frame, round its long axis: so it never comes through the ship on its way from one side to the other.
struct WorkshopEye {
    float turned = 0, away = 14, high = 3;  // radians from ahead towards the right, and metres
    glm::vec3 to = {};
    float fov = 45;
    double clock = 0;
    bool fresh = true;                      // begins where it wants to be
};
struct WorkshopLook {
    glm::vec3 from, to;
    float fov;
};
WorkshopLook workshop_look(int bay);        // what it wants; any other number: all of the ship
void workshop_eye_step(WorkshopEye& eye, const Workshop& workshop, float dt);
WorkshopLook workshop_eye(const WorkshopEye& eye);
