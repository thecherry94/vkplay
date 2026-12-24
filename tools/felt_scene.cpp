#include "felt_scene.h"

void felt_scene_build(ModelData&& model, double seconds, FeltScene& out)
{
    out.model = std::move(model);
    ModelData& m = out.model;
    pose_model(m, seconds);
    const size_t still = m.instances.size() - m.moving_instances;
    std::vector<Instance> felt;
    uint32_t first_moving = 0;
    for (size_t i = 0; i < m.instances.size(); ++i) {
        const MaterialData& material = m.materials[m.primitives[m.instances[i].primitive].material];
        if (material.soft || material.clear > 0) continue;
        felt.push_back(m.instances[i]);
        first_moving += i < still;
    }
    m.instances = std::move(felt);
    out.stays = ray_scene_build(m, 0, first_moving);
    out.moves = ray_scene_build(m, first_moving);
}

WorldHit felt_answer(const FeltScene& scene, const WorldRay& ray)
{
    WorldHit hit;
    if (ray.length <= 0) return hit;
    if (const RayHit still = ray_nearest(scene.stays, ray.from, ray.direction, 0, ray.length); still.found) {
        const RayTriangle& t = scene.stays.triangles[still.triangle];
        const glm::vec3 across = glm::normalize(glm::cross(t.e1, t.e2));
        hit.t = still.t, hit.instance = t.instance;
        hit.normal = glm::dot(across, ray.direction) > 0 ? -across : across;
    }
    if (const RayHit moving = ray_nearest(scene.moves, ray.from, ray.direction, 0, hit.t >= 0 ? hit.t : ray.length); moving.found) hit.moving_t = moving.t;
    return hit;
}
