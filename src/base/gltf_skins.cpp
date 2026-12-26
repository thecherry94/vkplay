// Meshes that hang on joints. skin.* has the arithmetic; here it is applied once, to the moment at which a scene begins.
#include "base/gltf_loader.h"

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <format>
#include <span>

namespace {

// Each object with a skin has vertices of its own, so a small file that
// places one mesh many times would grow without these. And every part is a
// piece of work for the GPU in every frame.
constexpr size_t kMaxBentVertices = 1u << 21;
constexpr size_t kMaxBentParts = 4096;
constexpr size_t kMaxJoints = 1u << 16;            // of one skin: a vertex names them with 16 bits

// A skin of the file, once an object has asked for it.
struct Skin {
    SkinData data;
    std::vector<JointMatrix> now;        // where its joints put things when the scene begins
    float side = 1.0f;                   // -1: they mirror
    uint32_t number = kNoSkin;           // in ModelData::skins; kNoSkin: its joints never move
};

struct Skins {
    GltfReading& in;
    const std::vector<SkinWeights>& weights;      // of the file's vertices
    const std::vector<uint32_t>& moving_of;       // the number of a joint among the moving nodes
    std::vector<glm::mat4> worlds;                // where these are when the scene begins,
    std::vector<bool> moves;                      // and whether they are ever elsewhere
    size_t bent_vertices = 0, bent_parts = 0;     // so far

    std::string read(const cgltf_skin& source, Skin& skin);
    std::string bend(const Skin& skin, uint32_t& primitive, bool copy);
};

std::string Skins::read(const cgltf_skin& source, Skin& skin)
{
    // Only as many as there are joints are read, however many the file
    // claims to have: skins can share them.
    std::vector<float> matrices;
    if (const cgltf_accessor* all = source.inverse_bind_matrices) {
        cgltf_accessor needed = *all;
        if (needed.is_sparse && needed.count > source.joints_count) return "a skin has more matrices than joints";
        needed.count = std::min(needed.count, source.joints_count);
        if (std::string problem = gltf_numbers(&needed, cgltf_type_mat4, matrices, "a skin's inverse bind matrix"); !problem.empty()) return problem;
    }
    if (source.joints_count == 0 || source.joints_count > kMaxJoints || (!matrices.empty() && matrices.size() < source.joints_count * 16)) {
        return std::format("a skin with {} joints", source.joints_count);
    }
    bool any_moves = false;
    for (size_t i = 0; i < source.joints_count; ++i) {
        const uint32_t joint = moving_of[cgltf_node_index(in.data.get(), source.joints[i])];
        if (joint == kNoNode) return "a skin hangs on a node that is not in the scene";
        skin.data.joints.push_back(joint);
        skin.data.inverse_bind.push_back(matrices.empty() ? glm::mat4(1.0f) : glm::make_mat4(&matrices[i * 16]));
        skin.now.push_back(joint_matrix(worlds[joint], skin.data.inverse_bind.back()));
        any_moves = any_moves || moves[joint];
        if (!joint_usable(skin.now.back())) return "a joint has an impossible position or size";
    }
    skin.side = skin_side(skin.now);
    if (any_moves) {
        skin.number = static_cast<uint32_t>(in.out.skins.size());
        in.out.skins.push_back(skin.data);
    }
    return {};
}

// Puts the vertices of a primitive where the joints want them. copy: somebody else needs it as it is, so `primitive` becomes a new one.
std::string Skins::bend(const Skin& skin, uint32_t& primitive, bool copy)
{
    ModelData& out = in.out;
    Primitive p = out.primitives[primitive];
    bent_vertices += std::max<size_t>(p.vertex_count, p.index_count / 3);
    if (++bent_parts > kMaxBentParts || bent_vertices > kMaxBentVertices) {
        return std::format("more than {} vertices or {} parts of meshes hang on skins", kMaxBentVertices, kMaxBentParts);
    }
    const std::span<const SkinWeights> hangs = std::span(weights).subspan(p.first_vertex, p.vertex_count);
    for (const SkinWeights& w : hangs) {
        for (const uint16_t joint : w.joints) {
            if (joint >= skin.data.joints.size()) return std::format("a vertex hangs on joint {} of {}", joint, skin.data.joints.size());
        }
    }
    const auto first = out.vertices.begin() + p.first_vertex;
    const std::vector<ModelVertex> rest(first, first + p.vertex_count);
    if (copy) {
        if (out.vertices.size() + p.vertex_count > kMaxVertices || out.indices.size() + p.index_count > kMaxVertices * 3) return std::format("more than {} vertices", kMaxVertices);
        p.first_vertex = static_cast<uint32_t>(out.vertices.size());
        out.vertices.insert(out.vertices.end(), rest.begin(), rest.end());
    }
    p.rise *= skin_scale(skin.now);
    if (skin.side < 0.0f) {
        // Turned inside out by its joints: the corners the other way
        // round, and front is front again for everybody.
        std::vector<uint32_t> corners(out.indices.begin() + p.first_index, out.indices.begin() + p.first_index + p.index_count);
        for (size_t c = 0; c + 2 < corners.size(); c += 3) std::swap(corners[c + 1], corners[c + 2]);
        p.first_index = static_cast<uint32_t>(out.indices.size());
        out.indices.insert(out.indices.end(), corners.begin(), corners.end());
    }
    for (uint32_t v = 0; v < p.vertex_count; ++v) {
        const ModelVertex there = skin_vertex(rest[v], hangs[v], skin.now, skin.side);
        out.vertices[p.first_vertex + v] = there;
        p.min = v == 0 ? there.position : glm::min(p.min, there.position);
        p.max = v == 0 ? there.position : glm::max(p.max, there.position);
    }
    if (copy) {
        primitive = static_cast<uint32_t>(out.primitives.size());
        out.primitives.emplace_back();
    }
    out.primitives[primitive] = p;
    if (skin.number != kNoSkin) {
        out.skinned.push_back({primitive, skin.number, static_cast<uint32_t>(out.rest.size()), skin.side});
        out.rest.insert(out.rest.end(), rest.begin(), rest.end());
        out.weights.insert(out.weights.end(), hangs.begin(), hangs.end());
    }
    return {};
}

}   // namespace

std::string gltf_joints(const cgltf_data& data, GltfNodes& nodes)
{
    nodes.is_joint.assign(data.nodes_count, false);
    std::vector<bool> known(data.skins_count);       // many nodes may share a skin, and a skin may have many joints
    for (size_t i = 0; i < data.nodes_count; ++i) {
        const cgltf_skin* skin = data.nodes[i].skin;
        if (!skin || !data.nodes[i].mesh || known[cgltf_skin_index(&data, skin)]) continue;
        known[cgltf_skin_index(&data, skin)] = true;
        if (skin->joints_count > kMaxJoints) return std::format("a skin with {} joints", skin->joints_count);
        for (size_t k = 0; k < skin->joints_count; ++k) nodes.is_joint[cgltf_node_index(&data, skin->joints[k])] = true;
    }
    return {};
}

// book-begin: load-skins
// Every placed mesh with a skin becomes a mesh of its own, whose vertices are
// in the world: where the joints put them at the start. If joints move, the
// undeformed vertices are kept as well.
std::string gltf_skins(GltfReading& in, const GltfMeshes& meshes, const GltfNodes& nodes)
{
    ModelData& out = in.out;
    if (std::ranges::none_of(out.nodes, [](const NodeData& n) { return n.skin != kNoSkin; })) return {};
    AnimationData& a = out.animation;
    Skins skins = {.in = in, .weights = meshes.weights, .moving_of = nodes.moving_of};
    std::vector<NodePose> poses;
    animation_worlds(a, 0.0, poses, skins.worlds);
    for (const MovingNode& n : a.nodes) skins.moves.push_back(n.pose != kNoNode || (n.parent != kNoNode && skins.moves[n.parent]));

    std::vector<uint32_t> placed(out.meshes.size());   // how often
    for (const NodeData& node : out.nodes) ++placed[node.mesh];
    std::vector<std::unique_ptr<Skin>> known(in.data->skins_count);
    uint32_t in_world = kNoNode;                        // a moving node that never leaves the origin
    for (NodeData& node : out.nodes) {
        if (node.skin == kNoSkin) continue;
        std::unique_ptr<Skin>& skin = known[node.skin];
        if (!skin) {
            skin = std::make_unique<Skin>();
            if (std::string problem = skins.read(in.data->skins[node.skin], *skin); !problem.empty()) return problem;
        }
        const MeshRange from = out.meshes[node.mesh];
        const bool copy = placed[node.mesh] > 1 || skin->side < 0.0f;
        MeshRange to = from;
        if (copy) to.first_primitive = static_cast<uint32_t>(out.primitives.size());
        for (uint32_t i = 0; i < from.primitive_count; ++i) {
            uint32_t primitive = from.first_primitive + i;
            if (std::string problem = skins.bend(*skin, primitive, copy); !problem.empty()) return problem;
        }
        if (copy) {
            node.mesh = static_cast<uint32_t>(out.meshes.size());
            out.meshes.push_back(to);
        }
        node.world = glm::mat4(1.0f);
        node.skin = skin->number;
        node.moving = kNoNode;
        if (skin->number == kNoSkin) continue;
        if (in_world == kNoNode) {
            in_world = static_cast<uint32_t>(a.nodes.size());
            a.nodes.push_back({});
            a.names.emplace_back();
        }
        node.moving = in_world;
    }
    return {};
}
// book-end: load-skins
