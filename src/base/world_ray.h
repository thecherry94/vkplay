// A question of the program to the scene: a ray, and what it meets. Plain numbers, so that whoever asks
// needs to know nothing of who answers: the graphics card (world_rays.h), or a formula in a test.
#pragma once

#include <glm/glm.hpp>

#include <cstdint>

// Both must match world_rays.slang.
struct WorldRay {
    glm::vec3 from = {};
    float length = 0;               // metres; 0: no question
    glm::vec3 direction = {};       // of length 1
    float unused = 0;
};
// What stays where it is and what can move are two answers: somebody who stands before a wall does not hide it.
struct WorldHit {
    glm::vec3 normal = {};          // of the surface that stays, on the side the ray came from
    float t = -1;                   // metres along the ray to that surface; below 0: there is none
    uint32_t instance = 0;          // which part of which object it is, in ModelData::instances
    float moving_t = -1;            // to the nearest thing that can move, if that is nearer; below 0: there is none
    uint32_t moving_instance = 0;
    uint32_t looked_at = 0;         // so many triangles the card has asked about: in deep grass a ray goes through many soft ones
};
static_assert(sizeof(WorldRay) == 32 && sizeof(WorldHit) == 32);
