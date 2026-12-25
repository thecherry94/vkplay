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
    uint32_t triangle = 0;      // in RayScene::triangles, or in `kept` if `placed` is not 0
    uint32_t placed = 0;        // which of RayScene::places it belongs to, counted from 1; ray_triangle() knows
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
    // book-begin: tree-of-trees
    // What stands in many places, if wanted: its triangles once, as they are in the file, with a tree of their own
    // for each part, and above them a tree of places. A ray that gets to a place is turned into the part's own space.
    struct KeptPlace {
        glm::mat4 to_part;               // from the world
        uint32_t instance = 0, root = 0; // the first node of the part's tree
    };
    std::vector<RayTriangle> kept;       // `instance` means nothing here
    std::vector<Node> kept_nodes, place_nodes;
    std::vector<KeptPlace> places;
    // book-end: tree-of-trees
};

// Puts everything that moves or bends where it is `seconds` after the start.
void pose_model(ModelData& model, double seconds);

// Of all instances, or of those from `first` up to `end`. keep: what stands in several places is stored
// once; without it a large meadow would need more memory than there is.
RayScene ray_scene_build(const ModelData& model, uint32_t first = 0, uint32_t end = UINT32_MAX, bool keep = false);
uint64_t placed_triangles(const ModelData& model);
constexpr uint64_t kMostPlaced = 20'000'000;      // from here on a program should ask for `keep`

// The triangle that was hit, in the world.
RayTriangle ray_triangle(const RayScene& scene, const RayHit& hit);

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
