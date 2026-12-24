// What a body feels of a scene, on the CPU: answers to the rays of base/world_ray.h as world_rays.slang gives them.
#pragma once

#include "ray_scene.h"

#include "base/world_ray.h"

struct FeltScene {
    ModelData model;                // without its soft things and without water; must not be moved or copied once built
    RayScene stays, moves;
};
// `seconds` after the start. Takes the model.
void felt_scene_build(ModelData&& model, double seconds, FeltScene& out);
WorldHit felt_answer(const FeltScene& scene, const WorldRay& ray);
