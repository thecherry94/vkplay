// A loaded model as a set of world-space triangles that rays can be shot at,
// on the CPU. For previews and for checking scenes; not for speed records.
#pragma once

#include "base/model_data.h"

#include <cstdint>
#include <vector>

struct RayTriangle {
    glm::vec3 a, e1, e2;        // a corner and the two edges leaving it
    uint32_t instance = 0;      // in ModelData::instances
    uint32_t first_index = 0;   // of its three, in ModelData::indices
    bool mirrored = false;      // by its instance's transform
};

struct RayHit {
    float t = 0;
    float u = 0, v = 0;         // weights of the second and third corner
    uint32_t triangle = 0;      // in RayScene::triangles
    bool front = true;          // seen from the counter-clockwise side
    bool found = false;
};

struct RayScene {
    struct Node {
        glm::vec3 min, max;
        uint32_t first = 0, count = 0;   // count 0: the children are nodes `first` and `first` + 1
    };
    const ModelData* model = nullptr;    // must stay alive
    std::vector<RayTriangle> triangles;
    std::vector<Node> nodes;
};

// Puts everything that moves or bends where it is `seconds` after the start.
void pose_model(ModelData& model, double seconds);

// Of all instances, or of those from `first` up to `end`.
RayScene ray_scene_build(const ModelData& model, uint32_t first = 0, uint32_t end = UINT32_MAX);

// The nearest hit between t_min and t_max. Holes of masked materials are
// open. `skip_backs`: one-sided triangles cannot be seen from behind.
RayHit ray_nearest(const RayScene& scene, glm::vec3 origin, glm::vec3 direction, float t_min, float t_max,
                   bool skip_backs = false);
bool ray_is_blocked(const RayScene& scene, glm::vec3 origin, glm::vec3 direction, float t_min, float t_max);

// Every hit between t_min and t_max, in no order.
void ray_all(const RayScene& scene, glm::vec3 origin, glm::vec3 direction, float t_min, float t_max,
             std::vector<RayHit>& out);

// Texture value 0..1 between texels at the finest level, stored values (no
// decoding of colours).
glm::vec4 sample_texture(const TextureData& texture, float u, float v);
