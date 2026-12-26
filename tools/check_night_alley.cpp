// Checks the scene "the umbrella mender's lane" (tools/night_alley) without a GPU:
//   check_night_alley <night_alley.gltf> <poses.txt> [--catch what]; reads flight.txt beside the poses
//   check_night_alley <night_alley_moving.gltf> moves [--catch what]
//   check_night_alley <night_alley_walker.gltf> walks [--catch what]
//   what: leak, inside_out, coplanar, texture, lamp, water, crowd, lids
//         and for "moves": lamp_wanders, lamp_grows, jump, hurry, collision, meeting
//         and for "walks": knees, slide, detour, early, ghost
// As check_showcase: it loads without a warning, is closed below the roofs,
// nothing is inside out, no two surfaces lie in the same place, the cameras
// have room. Besides: few lamps, umbrellas that touch their rope and nothing
// else, and ground that is either water or damp stone, because the renderer
// treats the first like a mirror.
// --catch damages the loaded scene first and succeeds only if that is noticed.
#include "scene_checks.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>
#include <set>
#include <string>

using glm::vec2, glm::vec3;

namespace {

// The streets as the generator describes them (night_alley/alley.h).
constexpr float kHalf = 2.2f, kNearEnd = 6.0f, kMouth = -16.0f, kFarWall = -21.5f, kCross = 11.0f;
constexpr float kLowestRoof = 7.0f;

// Light comes in from above the streets only.
bool to_the_sky(vec3 o, vec3 d)
{
    if (d.y <= 0) return false;
    const vec3 p = o + d * std::max((kLowestRoof - o.y) / d.y, 0.0f);
    const bool lane = std::abs(p.x) < kHalf + 0.2f && p.z < kNearEnd + 0.05f && p.z > kFarWall;
    const bool cross = std::abs(p.x) < kCross + 0.05f && p.z < kMouth + 0.05f && p.z > kFarWall - 0.12f;
    return lane || cross;
}

void check_closed(const RayScene& scene)
{
    // In the lane, across the street, and in both shops.
    const vec3 places[] = {{0.1f, 1.15f, 4.9f}, {-1.2f, 2.6f, 5.4f}, {0.6f, 2.0f, 2.4f}, {-0.4f, 1.2f, -1.0f}, {0.2f, 3.9f, -3.1f}, {0.0f, 1.5f, -6.0f}, {-0.6f, 4.1f, -8.5f},
                           {0.4f, 1.3f, -10.5f}, {-0.8f, 3.4f, -14.0f}, {0.0f, 1.6f, -18.5f}, {-7.5f, 2.2f, -18.6f}, {8.0f, 3.0f, -18.4f}, {-3.1f, 1.6f, -2.4f}, {3.4f, 1.9f, -8.6f}};
    RayCount count;
    Rng rng(3);
    for (const vec3& o : places) {
        for (int i = 0; i < 25000; ++i) check_ray(scene, to_the_sky, o, random_direction(rng), count);
    }
    // Where houses, ground and shops meet.
    std::vector<std::pair<vec3, vec3>> seams;
    for (float side : {-1.0f, 1.0f}) {
        seams.push_back({{side * kHalf, 0, kMouth}, {side * kHalf, 0, kNearEnd}});
        seams.push_back({{side * kHalf, 0, kNearEnd}, {side * kHalf, kLowestRoof, kNearEnd}});
        seams.push_back({{side * kHalf, 0, kMouth}, {side * kHalf, kLowestRoof, kMouth}});
        seams.push_back({{side * kCross, 0, kFarWall}, {side * kCross, kLowestRoof, kFarWall}});
        seams.push_back({{side * kCross, 0, kMouth}, {side * kCross, kLowestRoof, kMouth}});
    }
    seams.push_back({{-kCross, 0, kFarWall}, {kCross, 0, kFarWall}});
    for (float z : {-0.8f, -6.3f, -11.3f}) seams.push_back({{-kHalf, 0, z}, {-kHalf, kLowestRoof, z}});
    for (float z : {-3.9f, -9.6f}) seams.push_back({{kHalf, 0, z}, {kHalf, kLowestRoof, z}});
    for (const auto& [a, b] : seams) {
        for (size_t k = 0; k < 12; ++k) {
            for (int i = 0; i < 400; ++i) {
                const vec3 jitter(rng.in(-0.05f, 0.05f), rng.in(-0.05f, 0.05f), rng.in(-0.05f, 0.05f));
                const vec3 to = glm::mix(a, b, rng.unit()) + jitter - places[k];
                if (glm::length(to) > 0.2f) check_ray(scene, to_the_sky, places[k], glm::normalize(to), count);
            }
        }
    }
    log_info("{} rays from inside: {} leaks, {} backs", count.rays, count.leaks, count.backs);
}

// The picture that covers the whole lane: the largest.
TextureData* ground_roughness(ModelData& m)
{
    TextureData* found = nullptr;
    for (const MaterialData& material : m.materials) {
        if (material.tex_metal_rough < 0) continue;
        TextureData& t = m.textures[static_cast<size_t>(material.tex_metal_rough)];
        if (!found || t.rgba.size() > found->rgba.size()) found = &t;
    }
    return found;
}

// book-begin: check-water
void check_water(ModelData& m)
{
    const TextureData* t = ground_roughness(m);
    if (!t || t->height < 2048) {
        problem("the ground's picture is missing");
        return;
    }
    size_t water = 0, between = 0;
    const size_t count = t->rgba.size() / 4;
    for (size_t i = 0; i < count; ++i) {
        const float roughness = static_cast<float>(t->rgba[i * 4 + 1]) / 255.0f;
        water += roughness < 0.10f;
        between += roughness >= 0.10f && roughness < 0.28f;
    }
    const float share = static_cast<float>(water) / static_cast<float>(count), unclear = static_cast<float>(between) / static_cast<float>(count);
    log_info("{:.1f} % of the ground is water, {:.1f} % neither water nor damp stone", 100 * share, 100 * unclear);
    if (share < 0.10f || share > 0.50f) problem("{:.1f} % of the ground is water", 100 * share);
    if (unclear > 0.05f) problem("{:.1f} % of the ground is neither water nor damp stone", 100 * unclear);
}
// book-end: check-water

// The umbrellas over the lane are all that has its origin there.
bool is_umbrella(const NodeData& n)
{
    const vec3 at = n.world[3];
    return at.y > 4 && std::abs(at.x) < 1.65f && at.z < -5 && at.z > -15;
}

// The poses that move lamps, in the order of the file.
std::vector<uint32_t> lamp_poses(const ModelData& m)
{
    std::vector<uint32_t> poses;
    for (const NodeData& node : m.nodes) {
        bool lamp = false;
        for (uint32_t i = 0; i < m.meshes[node.mesh].primitive_count; ++i) lamp |= m.materials[m.primitives[m.meshes[node.mesh].first_primitive + i].material].emissive != vec3(0);
        uint32_t moving = lamp ? node.moving : kNoNode;
        while (moving != kNoNode && m.animation.nodes[moving].pose == kNoNode) moving = m.animation.nodes[moving].parent;
        if (moving != kNoNode) poses.push_back(m.animation.nodes[moving].pose);
    }
    return poses;
}

// Another animation for the first of them: `by` more in x after 12 seconds, and back after 24.
bool move_a_lamp(ModelData& m, KeyTarget target, float by)
{
    AnimationData& data = m.animation;
    const std::vector<uint32_t> poses = lamp_poses(m);
    if (poses.empty()) return false;
    const NodePose& rest = data.rest[poses[0]];
    data.clips.push_back({"mistake", 24, {{poses[0], target, KeyStep::Linear, static_cast<uint32_t>(data.times.size()), 3, static_cast<uint32_t>(data.values.size())}}});
    data.times.insert(data.times.end(), {0.0f, 12.0f, 24.0f});
    for (const float more : {0.0f, by, 0.0f}) data.values.push_back(glm::vec4((target == KeyTarget::Scale ? rest.scale : rest.translation) + vec3(more, 0, 0), 0));
    return true;
}

// Changes where the hips of the figure are, at every key.
bool move_the_walk(ModelData& m, const std::function<vec3(vec3)>& change)
{
    if (m.skins.empty()) return false;
    AnimationData& data = m.animation;
    const uint32_t hips = data.nodes[m.skins[0].joints[0]].pose;
    for (const AnimationClip& clip : data.clips) {
        for (const AnimationChannel& c : clip.channels) {
            if (c.pose != hips || c.target != KeyTarget::Translation) continue;
            for (uint32_t i = 0; i < c.key_count; ++i) {
                glm::vec4& value = data.values[c.first_value + 3 * i + 1];
                value = glm::vec4(change(vec3(value)), value.w);
            }
            return true;
        }
    }
    return false;
}

// Umbrellas and the cloths in a doorway; and what is worn by somebody, or is not cloth.
constexpr std::initializer_list<const char*> kThin = {"canopy ", "cloth signs"}, kThick = {"raincoat", "trousers", "suit", "boots", "cloth red", "cloth mustard", "cloth teal", "cloth cream", "cloth plum"};

// Damage for --catch.
bool damage(ModelData& m, const std::string& what)
{
    if (what == "leak") {   // the longest house is gone
        const auto size = [&](const Instance& i) { const Primitive& p = m.primitives[i.primitive]; return p.max.y - p.min.y > 6.5f ? p.max.x - p.min.x : 0.0f; };
        take_away(m, *std::max_element(m.instances.begin(), m.instances.end(), [&](const Instance& a, const Instance& b) { return size(a) < size(b); }));
    } else if (what == "inside_out") {
        Primitive& p = m.primitives[m.instances[0].primitive];
        for (uint32_t i = p.first_index; i < p.first_index + p.index_count; i += 3) std::swap(m.indices[i + 1], m.indices[i + 2]);
    } else if (what == "coplanar") {
        m.instances.push_back(m.instances[0]);
    } else if (what == "texture") {
        m.textures[0].width -= 1;
    } else if (what == "lamp") {
        for (MaterialData& material : m.materials) material.emissive *= 3.0f;
    } else if (what == "water") {
        TextureData* t = ground_roughness(m);
        if (!t) return false;
        for (size_t i = 0; i < t->rgba.size(); i += 4) t->rgba[i + 1] = static_cast<uint8_t>(std::clamp(t->rgba[i + 1] + 30, 0, 255));
    } else if (what == "crowd") {   // one umbrella hangs 30 cm closer to the next
        const auto one = std::find_if(m.nodes.begin(), m.nodes.end(), [](const NodeData& n) { return is_umbrella(n) && std::abs(n.world[3].z + 7.9f) < 0.01f; });
        if (one == m.nodes.end()) return false;
        one->world[3].x += 0.30f;
        for (uint32_t i = 0; i < m.meshes[one->mesh].primitive_count; ++i) m.instances[one->first_instance + i].world = one->world;
    } else if (what == "blank") {     // signs that one can read by night only
        signs_go_blank(m);
    } else if (what == "lids") {      // umbrellas as they were at first: no light comes through
        cloth_lets_through(m, {"canopy"}, 0);
    } else if (what == "ghost") {     // one sees the lamps through whoever walks there
        cloth_lets_through(m, {"raincoat"}, 0.35f);
    } else if (what == "slide") {     // 5 % faster than the feet
        return move_the_walk(m, [](vec3 p) { return vec3(p.x, p.y, p.z * 1.05f); });
    } else if (what == "detour") {    // through the red umbrella
        return move_the_walk(m, [](vec3 p) { return p + vec3(0.9f, 0, 0); });
    } else if (what == "early") {     // begins before the camera instead of behind it
        return move_the_walk(m, [](vec3 p) { return p - vec3(0, 0, 3); });
    } else if (what == "knees") {     // the coat gives no way
        if (m.skins.empty() || m.skins[0].joints.size() < 9) return false;
        const std::vector<uint32_t>& joints = m.skins[0].joints;
        std::set<uint32_t> coat;      // the last ones: they hang from the hips, with at most one between
        for (size_t i = joints.size(); i-- > 1;) {
            const uint32_t above = m.animation.nodes[joints[i]].parent;
            if (above != joints[0] && (above == kNoNode || m.animation.nodes[above].parent != joints[0])) break;
            coat.insert(m.animation.nodes[joints[i]].pose);
        }
        for (AnimationClip& clip : m.animation.clips) std::erase_if(clip.channels, [&](const AnimationChannel& c) { return coat.contains(c.pose); });
    } else if (m.moving_instances == 0) {
        return false;
    } else if (what == "lamp_wanders") {   // half a metre to the side and back
        return move_a_lamp(m, KeyTarget::Translation, 0.5f);
    } else if (what == "lamp_grows") {     // to 1.2 times its width and back
        return move_a_lamp(m, KeyTarget::Scale, 0.2f);
    } else if (what == "jump") {   // the last key is missing
        for (AnimationClip& clip : m.animation.clips) {
            for (AnimationChannel& c : clip.channels) --c.key_count;
        }
    } else if (what == "hurry") {
        for (float& time : m.animation.times) time /= 8;
        for (AnimationClip& clip : m.animation.clips) {
            clip.length /= 8;
            for (const AnimationChannel& c : clip.channels) {
                for (uint32_t i = 0; c.step == KeyStep::Cubic && i < 3 * c.key_count; ++i) m.animation.values[c.first_value + i] *= i % 3 == 1 ? 1.0f : 8.0f;
            }
        }
    } else if (what == "collision") {   // everything that moves stands half a metre further down
        for (NodePose& pose : m.animation.rest) pose.translation.y -= 0.5f;
    } else if (what == "meeting") {   // one lantern hangs 20 cm beside the next
        const std::vector<uint32_t> lamps = lamp_poses(m);
        if (lamps.size() < 2) return false;
        m.animation.rest[lamps[0]].translation = m.animation.rest[lamps[1]].translation + vec3(0, 0, 0.2f);
    } else {
        return false;
    }
    return true;
}

int verdict(const std::string& catch_what)
{
    if (!catch_what.empty()) {
        log_info("{}: {}", catch_what, problems() ? "noticed" : "NOT NOTICED");
        return problems() ? 0 : 1;
    }
    log_info("{} problems", problems());
    return problems() ? 1 : 0;
}

}   // namespace

int main(int argc, char** argv)
{
    const std::string catch_what = argc == 5 && std::string(argv[3]) == "--catch" ? argv[4] : "";
    if (argc != 3 && catch_what.empty()) {
        log_error("usage: check_night_alley <night_alley.gltf> <poses.txt> [--catch leak|inside_out|coplanar|texture|lamp|water|crowd|lids|blank]\n"
                  "       check_night_alley <night_alley_moving.gltf> moves [--catch lamp_wanders|lamp_grows|jump|hurry|collision|meeting]\n"
                  "       check_night_alley <night_alley_walker.gltf> walks [--catch knees|slide|detour|early|ghost]");
        return 2;
    }
    const std::string mode = argv[2];   // the same scene; only what is new about it
    const bool moves = mode == "moves", walks = mode == "walks";
    const std::filesystem::path log_file = std::string(moves ? "alley_moves" : walks ? "alley_walks" : "alley_check") + (catch_what.empty() ? "" : "_" + catch_what) + ".log";
    ModelData model;
    if (!load_quietly(argv[1], log_file, model)) return 1;
    if (!catch_what.empty() && !damage(model, catch_what)) return 2;

    if (moves) {
        check_moves(model, {0.5f, 25.0f, 0.3f, 7 + 5});   // lanterns, strings of bulbs
        return verdict(catch_what);
    }
    if (walks) {
        const std::filesystem::path beside = std::filesystem::path(argv[1]).parent_path();
        check_cloth(model, kThin, kThick);
        check_walk(model, read_poses(beside / "poses.txt"), read_flight(beside / "flight.txt"), {std::string(argv[1]).ends_with("_person.gltf") ? size_t{45'000} : size_t{15'000}, {"back"}});
        return verdict(catch_what);
    }
    const RayScene scene = ray_scene_build(model);
    const SceneLimits limits = {{-kCross, 0.1f, kFarWall}, {kCross, kLowestRoof, kNearEnd}, 1'500'000, 32.0f, 12'000};
    check_size(scene, limits);
    check_materials(model, limits.glow);
    check_signs(model);
    check_cloth(model, kThin, kThick);
    check_water(model);
    check_closed(scene);
    check_overlaps(scene);
    check_hanging(scene, is_umbrella, 17);
    check_poses(scene, argv[2], limits);
    check_flight(scene, std::filesystem::path(argv[2]).parent_path() / "flight.txt", limits);
    return verdict(catch_what);
}
