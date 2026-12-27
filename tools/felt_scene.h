// What a body feels of a scene, on the CPU: answers to the rays of base/world_ray.h as world_rays.slang gives them.
#pragma once

#include "ray_scene.h"

#include "base/world_ray.h"

struct FeltScene {
    ModelData model;                // without its soft things and without water; must not be moved or copied once built
    RayScene stays, moves;
    struct Moving {
        Instance instance;
        uint32_t node = kNoNode;    // that moves it, or for a bent one a joint of its skin
        uint32_t bent = UINT32_MAX; // number in ModelData::skinned
    };
    std::vector<Moving> moving;     // all that can move
    uint32_t first_moving = 0;      // in model.instances
};
// Everything where it is `seconds` after the start. Takes the model.
void felt_scene_build(ModelData&& model, double seconds, FeltScene& out);
// Later: what can move and is now at most `radius` metres away from a place, seen from above. Nothing else moves any more.
// goings: what is different for people from what the clock says (base/going_round.h), or nullptr.
void felt_scene_move(FeltScene& scene, double seconds, glm::vec3 around, float radius, const std::vector<Going>* goings = nullptr);
WorldHit felt_answer(const FeltScene& scene, const WorldRay& ray);
