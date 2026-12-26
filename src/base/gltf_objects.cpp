// The tree of objects. Every node of it stands somewhere, seen from the one above, and those with a mesh place it. What can move
// stays a node of ours as well; of all others only their place in the world is left.
#include "base/gltf_loader.h"

#include "base/model_places.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace {

struct Visit {
    const cgltf_node* node = nullptr;
    glm::mat4 parent = glm::mat4(1.0f);     // its place, so no node has to look upwards
    uint32_t moving = kNoNode;              // its number among the moving nodes
};

// What the scene lists, the last one first. Without a scene, whatever hangs on nothing.
std::vector<Visit> roots(const cgltf_data& data)
{
    std::vector<Visit> all;
    if (const cgltf_scene* s = data.scene ? data.scene : data.scenes_count ? &data.scenes[0] : nullptr) {
        for (size_t i = s->nodes_count; i-- > 0;) all.push_back({s->nodes[i]});
    } else {
        for (size_t i = data.nodes_count; i-- > 0;) {
            if (!data.nodes[i].parent) all.push_back({&data.nodes[i]});
        }
    }
    return all;
}

// A node with a mesh, once or in many places.
std::string place_mesh(GltfReading& in, const GltfMeshes& meshes, const cgltf_node& node, const glm::mat4& world, uint32_t moving)
{
    ModelData& out = in.out;
    for (int i = 0; i < 16; ++i) {
        if (!(std::abs(world[i / 4][i % 4]) <= kMaxNumber)) return "an object has an impossible position or size";
    }
    std::vector<glm::mat4> worlds = {world};
    if (node.has_mesh_gpu_instancing) {
        const std::string wrong = moving != kNoNode || node.skin ? "places its mesh many times and moves" : model_places(node, kMaxInstances, worlds);
        if (!wrong.empty()) return std::format("the object '{}' {}", printable(node.name), wrong);
        for (glm::mat4& place : worlds) place = world * place;
    }
    const size_t in_file = cgltf_mesh_index(in.data.get(), node.mesh);
    const uint32_t skin = node.skin ? static_cast<uint32_t>(cgltf_skin_index(in.data.get(), node.skin)) : kNoSkin;
    // What is bent by the wind also counts as leaning in it, if only a little.
    const float least = out.meshes[in_file].windy != Windy::No ? 1e-3f : 0.0f;
    const float sways = moving == kNoNode && skin == kNoSkin ? std::clamp(gltf_extra(node.extras.data, "\"sways\"", 0.0f), least, kMostSway) : 0.0f;
    for (const uint32_t mesh : meshes.numbers[in_file]) {
        if (mesh == kNoMesh || out.meshes[mesh].primitive_count == 0) continue;
        const uint32_t first = out.meshes[mesh].first_primitive, count = out.meshes[mesh].primitive_count;
        if (out.instances.size() + worlds.size() * count > kMaxInstances) return std::format("more than {} objects", kMaxInstances);
        for (const glm::mat4& there : worlds) {
            out.nodes.push_back({.mesh = mesh, .first_instance = static_cast<uint32_t>(out.instances.size()), .world = there, .moving = moving, .skin = skin, .sways = sways, .name = printable(node.name)});
            for (uint32_t i = 0; i < count; ++i) out.instances.push_back({first + i, there});
        }
    }
    return {};
}

}   // namespace

std::string gltf_objects(GltfReading& in, const GltfMeshes& meshes, GltfNodes& nodes)
{
    const cgltf_data& data = *in.data;
    AnimationData& a = in.out.animation;
    nodes.moving_of.assign(data.nodes_count, kNoNode);
    std::vector<Visit> stack = roots(data);
    // An object that the scene lists twice is there twice, with all that hangs on it. A small file can multiply that.
    size_t visits = 0;
    while (!stack.empty()) {
        if (++visits > data.nodes_count + kMaxInstances) return std::format("its scene lists the same objects again and again, more than {} times", kMaxInstances);
        auto [node, parent, moving] = stack.back();
        stack.pop_back();
        glm::mat4 local;
        cgltf_node_transform_local(node, &local[0][0]);
        const glm::mat4 world = parent * local;
        const size_t number = cgltf_node_index(&data, node);
        if (const uint32_t pose = nodes.pose_of[number]; pose != kNoNode || moving != kNoNode || nodes.is_joint[number]) {
            if (a.nodes.size() == kMaxInstances) return std::format("more than {} moving objects", kMaxInstances);
            // Its place is that of the node above, if that one moves, times what is fixed, times what its keys say.
            // With keys these take the place of `local`.
            const glm::mat4 above = moving == kNoNode ? parent : glm::mat4(1.0f);
            a.nodes.push_back({moving, pose, pose == kNoNode ? above * local : above});
            a.names.push_back(printable(node->name));
            moving = nodes.moving_of[number] = static_cast<uint32_t>(a.nodes.size() - 1);
        }
        if (node->mesh) {
            if (std::string problem = place_mesh(in, meshes, *node, world, moving); !problem.empty()) return problem;
        }
        for (size_t i = node->children_count; i-- > 0;) stack.push_back({node->children[i], world, moving});
    }
    return in.out.instances.empty() ? "there is nothing to show in it" : "";
}
