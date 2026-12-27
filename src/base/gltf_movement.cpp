// Movement: the keys of a file, and afterwards which of the objects they really move, and how far. A model can be shown without its
// movement, so nothing here refuses a file: what is damaged is left out with a warning.
#include "base/gltf_loader.h"

#include <algorithm>
#include <cfloat>
#include <format>

namespace {

constexpr size_t kMaxKeys = 1u << 22;              // of all animations together

// Moments and values on their way into the model. Channels often share their times, and copies of an object their
// values: what a file names many times is read, checked and corrected once.
struct Keys {
    struct Known {
        uint32_t first = 0, count = 0;
        const char* problem = nullptr;
    };
    AnimationData& a;
    std::map<const cgltf_accessor*, Known> known_times;
    std::map<std::tuple<const cgltf_accessor*, bool, bool>, Known> known_values;       // for rotations; for cubic splines

    Known times(const cgltf_accessor* from);
    Known values(const cgltf_accessor* from, bool rotation, bool cubic);
};

Keys::Known Keys::times(const cgltf_accessor* from)
{
    const auto [known, is_new] = known_times.try_emplace(from);
    Known& k = known->second;
    if (!is_new) return k;
    k = {static_cast<uint32_t>(a.times.size()), static_cast<uint32_t>(std::min(from->count, kMaxKeys)), nullptr};
    std::vector<float> numbers;
    if (from->count == 0) k.problem = "it has no keys";
    else if (from->count > kMaxKeys - a.times.size()) k.problem = "there are too many keys";
    else if (!gltf_numbers(from, cgltf_type_scalar, numbers, "").empty()) k.problem = "its times cannot be read";
    else if (!std::ranges::is_sorted(numbers)) k.problem = "its keys are not in the order of time";
    else a.times.insert(a.times.end(), numbers.begin(), numbers.end());
    return k;
}

Keys::Known Keys::values(const cgltf_accessor* from, bool rotation, bool cubic)
{
    const auto [known, is_new] = known_values.try_emplace({from, rotation, cubic});
    Known& k = known->second;
    if (!is_new) return k;
    k = {static_cast<uint32_t>(a.values.size()), static_cast<uint32_t>(std::min(from->count, 3 * kMaxKeys)), nullptr};
    std::vector<float> numbers;
    if (from->count > 3 * kMaxKeys - a.values.size()) k.problem = "there are too many keys";
    else if (!gltf_numbers(from, rotation ? cgltf_type_vec4 : cgltf_type_vec3, numbers, "").empty()) k.problem = "its keys cannot be read";
    if (k.problem) return k;
    for (size_t n = 0; n < from->count; ++n) {
        const float* v = &numbers[n * (rotation ? 4 : 3)];
        glm::vec4 value(v[0], v[1], v[2], rotation ? v[3] : 0.0f);
        // glTF asks for quaternions of length 1; rounded numbers miss that
        // a little. Between the values of a cubic spline lie slopes.
        if (rotation && (!cubic || n % 3 == 1)) {
            if (!(glm::length(value) > 1e-3f)) {
                a.values.resize(k.first);
                k.problem = "it has a rotation with no direction";
                return k;
            }
            value = glm::normalize(value);
        }
        a.values.push_back(value);
    }
    return k;
}

// Those channels of an animation that move something in a way we know.
std::vector<const cgltf_animation_channel*> usable_channels(const cgltf_animation& source, LoadWarnings& warnings)
{
    std::vector<const cgltf_animation_channel*> channels;
    for (size_t i = 0; i < source.channels_count; ++i) {
        const cgltf_animation_channel& c = source.channels[i];
        if (c.target_path == cgltf_animation_path_type_weights) {
            warnings.add("an animation of a mesh's shape (morph targets) is ignored", source.name);
        } else if (!c.target_node || c.target_path == cgltf_animation_path_type_invalid) {
            warnings.add("an animation of something other than place, rotation and size is ignored", source.name);
        } else if (c.target_node->has_matrix) {   // which glTF does not allow
            warnings.add("an animation of an object that is placed by a matrix is ignored", source.name);
        } else {
            channels.push_back(&c);
        }
    }
    return channels;
}

// Reads the keys of a channel and appends it to a clip. pose: of the node that it moves, new if no key has moved that before. Returns
// what is wrong with the keys, or nothing.
std::string add_channel(Keys& keys, const cgltf_animation_channel& c, uint32_t& pose, AnimationClip& clip)
{
    const bool rotation = c.target_path == cgltf_animation_path_type_rotation;
    const bool cubic = c.sampler->interpolation == cgltf_interpolation_type_cubic_spline;
    const Keys::Known times = keys.times(c.sampler->input);
    if (times.problem) return times.problem;
    const Keys::Known values = keys.values(c.sampler->output, rotation, cubic);
    if (values.problem) return values.problem;
    if (uint64_t{times.count} * (cubic ? 3 : 1) > values.count) return "it has fewer values than keys";
    if (pose == kNoNode) {
        const cgltf_node& n = *c.target_node;
        pose = static_cast<uint32_t>(keys.a.rest.size());
        keys.a.rest.push_back({{n.translation[0], n.translation[1], n.translation[2]},
                               glm::quat(n.rotation[3], n.rotation[0], n.rotation[1], n.rotation[2]),
                               {n.scale[0], n.scale[1], n.scale[2]}});
    }
    clip.channels.push_back({
        .pose = pose,
        .target = rotation                                                 ? KeyTarget::Rotation
                  : c.target_path == cgltf_animation_path_type_translation ? KeyTarget::Translation
                                                                           : KeyTarget::Scale,
        .step = cubic                                                       ? KeyStep::Cubic
                : c.sampler->interpolation == cgltf_interpolation_type_step ? KeyStep::Step
                                                                            : KeyStep::Linear,
        .first_key = times.first,
        .key_count = times.count,
        .first_value = values.first,
    });
    clip.length = std::max(clip.length, keys.a.times[times.first + times.count - 1]);
    return {};
}

}   // namespace

void gltf_animations(GltfReading& in, uint32_t wanted, GltfNodes& nodes)
{
    const cgltf_data& data = *in.data;
    nodes.pose_of.assign(data.nodes_count, kNoNode);
    const auto pose_of = [&](const cgltf_animation_channel* c) -> uint32_t& { return nodes.pose_of[cgltf_node_index(&data, c->target_node)]; };
    if (wanted < kEveryAnimation && wanted >= data.animations_count) {
        in.warnings.add(std::format("there is no animation {}, the file has {}; it is shown as without a choice", wanted, data.animations_count), nullptr);
        wanted = kAllAnimations;
    }
    Keys keys = {.a = in.out.animation};
    for (size_t i = 0; i < data.animations_count; ++i) {
        if (wanted < kEveryAnimation && i != wanted) continue;
        const cgltf_animation& source = data.animations[i];
        const std::vector<const cgltf_animation_channel*> channels = usable_channels(source, in.warnings);
        // Of a cast one is chosen later, so there they may get in each other's way.
        if (wanted != kEveryAnimation && std::ranges::any_of(channels, [&](const auto* c) { return pose_of(c) != kNoNode; })) {
            in.warnings.add("only the first of several animations of an object is played", source.name);
            continue;
        }
        AnimationClip clip = {.name = printable(source.name)};
        for (const cgltf_animation_channel* c : channels) {
            const std::string problem = add_channel(keys, *c, pose_of(c), clip);
            if (!problem.empty()) in.warnings.add(std::format("a damaged part of an animation is left out: {}", problem), source.name);
        }
        if (!clip.channels.empty()) in.out.animation.clips.push_back(std::move(clip));
    }
}

// Forgets the movement of nodes that show nothing, carry nothing that does,
// and are no joints of a skin that moves.
void gltf_keep_what_shows(ModelData& data)
{
    AnimationData& a = data.animation;
    // An object moves if a key moves it, or something it hangs on. Being a
    // joint is not enough: those are all among the moving nodes, so that their
    // places are known, also when no key ever touches them.
    std::vector<bool> keyed(a.nodes.size());
    for (size_t i = 0; i < a.nodes.size(); ++i) keyed[i] = a.nodes[i].pose != kNoNode || (a.nodes[i].parent != kNoNode && keyed[a.nodes[i].parent]);
    for (NodeData& node : data.nodes) {
        if (node.skin == kNoSkin && node.moving != kNoNode && !keyed[node.moving]) node.moving = kNoNode;
    }
    for (LampData& lamp : data.lamps) {
        if (lamp.moving != kNoNode && !keyed[lamp.moving]) lamp.moving = kNoNode;
    }
    std::vector<bool> shows(a.nodes.size()), moves(a.rest.size());
    for (const NodeData& node : data.nodes) {
        if (node.moving != kNoNode) shows[node.moving] = true;
    }
    for (const LampData& lamp : data.lamps) {
        if (lamp.moving != kNoNode) shows[lamp.moving] = true;
    }
    for (const SkinData& skin : data.skins) {
        for (const uint32_t joint : skin.joints) shows[joint] = true;
    }
    for (size_t i = a.nodes.size(); i-- > 0;) {       // children before parents
        if (!shows[i]) continue;
        if (a.nodes[i].parent != kNoNode) shows[a.nodes[i].parent] = true;
        if (a.nodes[i].pose != kNoNode) moves[a.nodes[i].pose] = true;
    }
    std::vector<uint32_t> number(a.nodes.size(), kNoNode);
    std::vector<MovingNode> kept;
    std::vector<std::string> names;
    for (size_t i = 0; i < a.nodes.size(); ++i) {
        if (!shows[i]) continue;
        number[i] = static_cast<uint32_t>(kept.size());
        kept.push_back(a.nodes[i]);
        names.push_back(std::move(a.names[i]));
        if (kept.back().parent != kNoNode) kept.back().parent = number[kept.back().parent];
    }
    a.nodes = std::move(kept);
    a.names = std::move(names);
    for (NodeData& node : data.nodes) {
        if (node.moving != kNoNode) node.moving = number[node.moving];
    }
    for (LampData& lamp : data.lamps) {
        if (lamp.moving != kNoNode) lamp.moving = number[lamp.moving];
    }
    for (SkinData& skin : data.skins) {
        for (uint32_t& joint : skin.joints) joint = number[joint];
    }
    for (AnimationClip& clip : a.clips) std::erase_if(clip.channels, [&](const AnimationChannel& c) { return !moves[c.pose]; });
    std::erase_if(a.clips, [](const AnimationClip& clip) { return clip.channels.empty(); });
    if (a.clips.empty()) {
        a = {};
        for (NodeData& node : data.nodes) node.moving = kNoNode;      // of what is no longer there
    }
}

// book-begin: travellers
// Most of what moves stays where it is: lanterns sway, leaves tremble, and their
// shadows hardly change. A thing travels if its middle is ever more than half a
// metre from where it was. Whatever has a skin is taken for somebody who walks.
constexpr float kTravels = 0.5f;           // metres
constexpr uint32_t kLooks = 240;           // at so many moments
void gltf_find_travellers(ModelData& data)
{
    float length = 0;
    for (const AnimationClip& clip : data.animation.clips) length = std::max(length, clip.length);
    struct Reach {
        glm::vec3 middle, min, max;
    };
    std::vector<Reach> reach(data.nodes.size());
    for (size_t i = 0; i < data.nodes.size(); ++i) {
        const uint32_t first = data.meshes[data.nodes[i].mesh].first_primitive, count = data.meshes[data.nodes[i].mesh].primitive_count;
        glm::vec3 min(FLT_MAX), max(-FLT_MAX);
        for (uint32_t p = first; p < first + count; ++p) {
            min = glm::min(min, data.primitives[p].min);
            max = glm::max(max, data.primitives[p].max);
        }
        reach[i] = {(min + max) * 0.5f, glm::vec3(FLT_MAX), glm::vec3(-FLT_MAX)};
    }
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    for (uint32_t look = 0; look < kLooks; ++look) {
        animation_worlds(data.animation, length * look / kLooks, poses, worlds);
        for (size_t i = 0; i < data.nodes.size(); ++i) {
            if (data.nodes[i].moving == kNoNode) continue;
            const glm::vec3 at = worlds[data.nodes[i].moving] * glm::vec4(reach[i].middle, 1.0f);
            reach[i].min = glm::min(reach[i].min, at);
            reach[i].max = glm::max(reach[i].max, at);
        }
    }
    for (size_t i = 0; i < data.nodes.size(); ++i) {
        NodeData& node = data.nodes[i];
        node.travels = node.moving != kNoNode && (node.skin != kNoSkin || glm::distance(reach[i].min, reach[i].max) > kTravels);
    }
}
// book-end: travellers
