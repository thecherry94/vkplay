// From keys and mouse to what a hand on a ship's controls says (ShipInput), and the camera behind the ship. Pure arithmetic.
#pragma once

#include "base/controls.h"
#include "game/sim/touch.h"
#include "game/sim/tuning.h"
#include "game/sim/world.h"

// What the pointer asks for: nothing within 3 % of the picture's height around the middle, everything from 60 % on, gently at first. x: nose up, y: nose left.
glm::vec2 turn_from_pointer(glm::vec2 pointer);
// `to`: a direction seen from the ship, of any length. The closest one within kAimCone of its nose, of length 1.
glm::vec3 within_cone(glm::vec3 to, float degrees);
// aim: where the weapons shall shoot, seen from the ship.
ShipInput input_from(const Controls& controls, glm::vec3 aim);

// Looking around without turning the ship: the head in first person, the camera around the ship in third. Let go of, it swings back to the front.
struct LookAround {
    glm::dvec2 turned = {};         // radians to the left and up
    bool held = false;
};
void look_step(LookAround& look, const Controls& controls, bool first_person, float dt);

struct ChaseCamera;
// Where the weapons shoot when the pointer lies there in the picture, seen from the ship. Whoever points close to an enemy means him: a hand on a mouse is late and trembles, and a hull 500 metres away
// is as wide as half a degree. gun: then he is not aimed at where he is but where the shot meets him, also if the pointer lies on the mark for that.
struct Aimed {
    glm::vec3 aim = {0, 0, -1};
    uint32_t at = 0;                // whom it has been drawn to; 0: nobody
};
Aimed aim_from_pointer(const World& world, const Ship& me, const ChaseCamera& camera, glm::vec2 pointer, uint32_t target, bool gun, const Tuning& tuning, int part = -1);      // part: of the target, the one he wants to hit

// It follows the ship a little late, so that one feels turns.
struct ChaseCamera {
    double behind = 34, above = 8.5;    // metres, from the middle of the ship: more for a large one (camera_for)
    glm::dvec3 eyes = {0, 1.13, -3.92}; // in first person, in the ship's frame: kEyes, or before the bridge of a large one
    double out = 1;                     // which share of its distance it has: less before a wall
    glm::dquat facing = {1, 0, 0, 0};
    glm::dvec3 place = {};
    float fov_y = 60;               // degrees; wider with boost
    float shakes = 0;               // 0 to 1, after a hit
    float loose = 0;                // 0 to 1: it does not keep up with a ship that spins, and one sees that ship turn over
    float wider = 0;                // degrees on top of fov_y's own, fading: a jolt
    double clock = 0;
    glm::dvec3 leans = {};          // in first person: how far the head is from where it rests, in the ship's frame. It is heavy, so it stays behind when the ship moves
    glm::dvec3 felt = {};           // m/s^2 that the pilot feels, in the ship's frame; said by whoever steps it
};
void camera_for(ChaseCamera& camera, ShipKind kind);
// The lance of a Lancer has to load before he can shoot: whoever holds a trigger loads it first, for as long as a raider does (pilots/pilot.h). Other ships: nothing changes.
void loads_first(const Ship& me, ShipInput& input);
void chase_begin(ChaseCamera& camera, const glm::dvec3& ship, const glm::dquat& facing, bool first_person);
void chase_step(ChaseCamera& camera, const glm::dvec3& ship, const glm::dquat& facing, bool boosts, bool first_person, float dt, const RockGrid* walls = nullptr);
// The same camera with that look. The weapons go on aiming as if nobody had looked around, so they are given the camera itself.
ChaseCamera looked_around(const ChaseCamera& camera, const LookAround& look, const glm::dvec3& ship, bool first_person, const RockGrid* walls = nullptr);
// Where the pilot's eyes are, in the ship's frame (tools/space/cockpit.py is built around them).
constexpr glm::dvec3 kEyes = {0, 1.13, -3.92};
