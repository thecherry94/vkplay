#include "felt_scene.h"

#include "base/people.h"

#include <algorithm>
#include <map>

void felt_scene_build(ModelData&& model, double seconds, FeltScene& out)
{
    out.model = std::move(model);
    ModelData& m = out.model;
    pose_model(m, seconds);
    // Which node or skin moves which instance.
    std::vector<FeltScene::Moving> by(m.instances.size());
    for (const NodeData& node : m.nodes) {
        for (uint32_t i = 0; node.moving != kNoNode && i < m.meshes[node.mesh].primitive_count; ++i) by[node.first_instance + i].node = node.moving;
    }
    std::map<uint32_t, uint32_t> bent_by;
    for (uint32_t i = 0; i < m.skinned.size(); ++i) bent_by[m.skinned[i].primitive] = i;
    const size_t still = m.instances.size() - m.moving_instances;
    std::vector<Instance> felt;
    for (size_t i = 0; i < m.instances.size(); ++i) {
        const MaterialData& material = m.materials[m.primitives[m.instances[i].primitive].material];
        if (material.soft || material.clear > 0) continue;
        if (i < still) {
            felt.push_back(m.instances[i]);
            continue;
        }
        by[i].instance = m.instances[i];
        if (const auto bent = bent_by.find(m.instances[i].primitive); bent != bent_by.end()) {
            by[i].bent = bent->second;
            by[i].node = m.skins[m.skinned[bent->second].skin].joints[0];
        }
        out.moving.push_back(by[i]);
    }
    out.first_moving = static_cast<uint32_t>(felt.size());
    for (const FeltScene::Moving& thing : out.moving) felt.push_back(thing.instance);
    m.instances = std::move(felt);
    out.stays = ray_scene_build(m, 0, out.first_moving, placed_triangles(m) > kMostPlaced);
    out.moves = ray_scene_build(m, out.first_moving);
}

void felt_scene_move(FeltScene& scene, double seconds, glm::vec3 around, float radius, const std::vector<Going>* goings)
{
    ModelData& m = scene.model;
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    animation_worlds(m.animation, seconds, poses, worlds, goings);
    uint32_t end = scene.first_moving;
    for (const FeltScene::Moving& thing : scene.moving) {
        const glm::vec3 at = worlds[thing.node][3];
        if (glm::distance(glm::vec2(at.x, at.z), glm::vec2(around.x, around.z)) > radius) continue;
        Instance& now = m.instances[end++] = thing.instance;
        if (thing.bent == UINT32_MAX) {
            now.world = worlds[thing.node];
            continue;
        }
        const SkinnedPart& part = m.skinned[thing.bent];
        const SkinData& skin = m.skins[part.skin];
        std::vector<JointMatrix> joints;
        for (size_t j = 0; j < skin.joints.size(); ++j) joints.push_back(joint_matrix(worlds[skin.joints[j]], skin.inverse_bind[j]));
        const Primitive& p = m.primitives[part.primitive];
        for (uint32_t v = 0; v < p.vertex_count; ++v) m.vertices[p.first_vertex + v] = skin_vertex(m.rest[part.first_rest + v], m.weights[part.first_rest + v], joints, part.side);
    }
    scene.moves = ray_scene_build(m, scene.first_moving, end);
}

WorldHit felt_answer(const FeltScene& scene, const WorldRay& ray)
{
    WorldHit hit;
    if (ray.length <= 0) return hit;
    if (const RayHit still = ray_nearest(scene.stays, ray.from, ray.direction, 0, ray.length); still.found) {
        const RayTriangle t = ray_triangle(scene.stays, still);
        const glm::vec3 across = glm::normalize(glm::cross(t.e1, t.e2));
        hit.t = still.t, hit.instance = t.instance;
        hit.normal = glm::dot(across, ray.direction) > 0 ? -across : across;
    }
    if (const RayHit moving = ray_nearest(scene.moves, ray.from, ray.direction, 0, hit.t >= 0 ? hit.t : ray.length); moving.found) hit.moving_t = moving.t;
    return hit;
}
