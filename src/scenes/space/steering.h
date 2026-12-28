// From keys and mouse to what a hand on a ship's controls says (ShipInput), and the camera behind the ship. Pure arithmetic.
#pragma once

#include "base/controls.h"
#include "game/sim/world.h"

// What the pointer asks for: nothing within 3 % of the picture's height around the middle, everything from 60 % on, gently at first. x: nose up, y: nose left.
glm::vec2 turn_from_pointer(glm::vec2 pointer);
// `to`: a direction seen from the ship, of any length. The closest one within kAimCone of its nose, of length 1.
glm::vec3 within_cone(glm::vec3 to, float degrees);
// aim: where the weapons shall shoot, seen from the ship.
ShipInput input_from(const Controls& controls, glm::vec3 aim);

// It follows the ship a little late, so that one feels turns.
struct ChaseCamera {
    glm::dquat facing = {1, 0, 0, 0};
    glm::dvec3 place = {};
    float fov_y = 60;               // degrees; wider with boost
    float shakes = 0;               // 0 to 1, after a hit
    double clock = 0;
};
void chase_begin(ChaseCamera& camera, const glm::dvec3& ship, const glm::dquat& facing, bool first_person);
void chase_step(ChaseCamera& camera, const glm::dvec3& ship, const glm::dquat& facing, bool boosts, bool first_person, float dt);
