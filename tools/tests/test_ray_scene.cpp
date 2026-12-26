// Unit test for the tree of trees in ray_scene.h: a scene in which repeated things are kept once must
// answer every ray as the one in which each of them has its own triangles.
//   test_ray_scene <model.gltf>
#include "base/log.h"
#include "../mesh_builder.h"
#include "../ray_scene.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

// How many of `rays` random rays meet something else in the second scene, or meet it elsewhere.
int differences(const RayScene& a, const RayScene& b, glm::vec3 low, glm::vec3 high, int rays, int& hits)
{
    Rng rng(5);
    int different = 0;
    hits = 0;
    std::vector<RayHit> all_a, all_b;
    for (int i = 0; i < rays; ++i) {
        const glm::vec3 from(rng.in(low.x, high.x), rng.in(low.y, high.y), rng.in(low.z, high.z)), way = glm::vec3(rng.in(-1, 1), rng.in(-1, 1), rng.in(-1, 1)) * 1.7f + 1e-3f;
        const bool backs = i % 2 == 0;
        const RayHit x = ray_nearest(a, from, way, 0, 1e9f, backs), y = ray_nearest(b, from, way, 0, 1e9f, backs);
        hits += x.found;
        bool alike = x.found == y.found;
        if (x.found && y.found) {
            // Where two things touch, either may be found.
            const RayTriangle s = ray_triangle(a, x), t = ray_triangle(b, y);
            alike = std::abs(x.t - y.t) <= 2e-5f * std::max(x.t * glm::length(way), 10.0f) && (s.instance != t.instance || s.first_index != t.first_index || (x.front == y.front && glm::distance(s.a, t.a) < 1e-3f));
        }
        const float until = rng.in(0, 40);
        alike = alike && ray_is_blocked(a, from, way, 0, until) == ray_is_blocked(b, from, way, 0, until);
        ray_all(a, from, way, 0, until, all_a), ray_all(b, from, way, 0, until, all_b);
        alike = alike && all_a.size() == all_b.size();
        different += !alike;
    }
    return different;
}

}   // namespace

int main(int argc, char** argv)
{
    ModelData model;
    if (argc != 2 || !model_load(argv[1], model)) return 2;
    glm::vec3 low(1e30f), high(-1e30f);
    for (const Instance& i : model.instances) low = glm::min(low, glm::vec3(i.world[3]) - 2.0f), high = glm::max(high, glm::vec3(i.world[3]) + 2.0f);
    const RayScene flat = ray_scene_build(model);
    RayScene kept = ray_scene_build(model, 0, UINT32_MAX, true);
    int hits = 0;
    const int different = differences(flat, kept, low, high, 20000, hits);
    std::printf("%zu triangles, kept as %zu and %zu with %zu places; %d of 20000 rays hit, %d differ\n", flat.triangles.size(), kept.triangles.size(), kept.kept.size(), kept.places.size(), hits, different);
    if (kept.places.empty() || hits < 5000 || flat.triangles.size() != placed_triangles(model)) return 1;
    // On edges rounding may decide otherwise.
    if (different > 10) return 1;
    // And the comparison must notice when one place in five is wrong by a hand's breadth. (One in ten was enough until the lane got its crates: the more small things
    // there are, the fewer rays meet the wrong ones.)
    for (size_t i = 0; i < kept.places.size(); i += 5) kept.places[i].to_part[3].y += 0.1f;
    const int wrong = differences(flat, kept, low, high, 20000, hits);
    std::printf("with wrong places %d differ\n", wrong);
    return wrong > 40 ? 0 : 1;
}
