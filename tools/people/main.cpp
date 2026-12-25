// Writes a cast for the streets (base/people.h): <out>/people.gltf with people from the Microsoft Rocketbox library, their
// recorded movements and a few umbrellas of ours.
//   make_people <rocketbox> <out>
// <rocketbox>: what scripts/fetch-people.cmake has fetched, under the MIT licence. <out> must not be committed.
//
// All men of the library stand on one skeleton, all women on another, and every movement was recorded for one of the two. So
// a movement is stored once, for everybody it fits. Joints that the renderer looks for get names of ours:
// "foot_left", "hand_right", "arm_left".
#include "../night_alley/alley.h"
#include "../paint.h"
#include "../person.h"
#include "hair.h"
#include "soles.h"

#include "base/platform.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <string>

using alley::file;
using glm::mat3, glm::mat4, glm::quat, glm::vec2, glm::vec3;
namespace fs = std::filesystem;

namespace {

struct Body {
    const char* name;                  // as people.txt calls it
    const char* folder;                // in the library
    bool woman, cap = false;           // a woollen cap, painted on the head
};
constexpr Body kBodies[] = {
    {"man_hood", "Male_Adult_18", false},     {"man_curls", "Male_Adult_04", false},   {"man_jacket", "Male_Adult_07", false},   {"man_vest", "Male_Adult_05", false},
    {"man_suit", "Business_Male_02", false},  {"man_beard", "Delivery_Male_01", false, true}, {"man_denim", "Male_Adult_12", false},   {"woman_leather", "Female_Adult_04", true},
    {"woman_coat", "Female_Adult_09", true},  {"woman_knit", "Female_Adult_14", true}, {"woman_boots", "Female_Adult_07", true}, {"woman_glasses", "Business_Female_02", true},
    {"woman_skirt", "Business_Female_03", true}, {"woman_cook", "Chef_Female_01", true},
};
// For men and women alike; the library puts m_ or f_ before.
constexpr const char* kMovements[] = {
    // What goes together: each ends in the pose the next begins with.
    "walk_neutral", "walk_start", "walk_stop", "turn_left_60_to_walk", "turn_left_120_to_walk", "turn_left_180_to_walk", "turn_right_60_to_walk", "turn_right_120_to_walk", "turn_right_180_to_walk",
    "turn_left_60", "turn_left_90", "turn_left_120", "turn_left_180", "turn_right_60", "turn_right_90", "turn_right_120", "turn_right_180",
    // Other ways to walk, without end.
    "walk_neutral_01", "walk_neutral_02", "walk_cool_01", "walk_fast_02", "walk_slow_01", "walk_stroll_01", "walk_stroll_02", "run_slow_01",
    // Standing. All begin and end in the same pose.
    "idle_neutral_01", "idle_neutral_02", "idle_neutral_05", "idle_neutral_09", "idle_breathe_02", "idle_look_around_01", "idle_look_around_02", "idle_look_around_03", "idle_touch_face_01", "idle_touch_hair_01", "idle_waiting_02",
    "cell_phone_textmessage", "cell_phone_talk_02", "gestic_talk_neutral_01", "gestic_talk_relaxed_01", "gestic_listen_neutral_01", "gestic_listen_neutral_02", "gestic_listen_accept_01", "gestic_thoughtful_01", "work_mid", "work_table",
    // Sitting, always in the same pose.
    "sit_chair_idle_neutral_01",
    // For their left arm alone.
    "umbrella_idle_01", "umbrella_idle_02",
};

std::string our_name(const std::string& joint, bool woman)
{
    if (joint == "Bip01") return woman ? "woman" : "man";
    const std::string name = joint.substr(std::min(joint.find(' ') + 1, joint.size()));
    for (const auto& [theirs, ours] : {std::pair{"L Foot", "foot_left"}, {"R Foot", "foot_right"}, {"L Hand", "hand_left"}, {"R Hand", "hand_right"}, {"L Clavicle", "arm_left"}, {"R Clavicle", "arm_right"}}) if (name == theirs) return ours;
    return name;
}

// ---- Wet through ------------------------------------------------------------------------------------

// How wet cloth is after half an hour in the rain, 0 to 1: shoulders and all that faces up, from there down the chest and further down the back, the
// thighs that walk into the rain, and what splashes up to the shins.
float drenched(const Spot& s)
{
    const float blotches = 0.6f * noise3(s.at * 9.0f, 41) + 0.4f * noise3(s.at * 27.0f, 42), runs = noise3(vec3(s.at.x * 26, s.at.y * 2.2f, s.at.z * 26), 43);
    const float up = ramp(0.05f, 0.5f, s.facing.y), high = ramp(1.12f, 1.42f, s.at.y + (s.facing.z > 0 ? 0.05f : 0.0f));
    const float thighs = 0.85f * ramp(0.42f, 0.55f, s.at.y) * ramp(0.95f, 0.72f, s.at.y) * ramp(0.1f, -0.6f, s.facing.z), shins = 0.9f * ramp(0.34f, 0.10f, s.at.y);
    return ramp(0.16f, 0.54f, std::max({0.55f * up + 0.75f * high, thighs, shins, 0.30f}) + 0.22f * blotches + 0.12f * runs);
}

bool ends_with(const std::string& text, const std::string& end) { return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0; }

// ---- Pictures ----------------------------------------------------------------------------------------

// Half as wide and high: nobody in the streets comes closer than a face as high as a hand. Colours are averaged as light.
PersonPicture halved(const PersonPicture& p, bool color)
{
    PersonPicture out{p.width / 2, p.height / 2, std::vector<uint8_t>(static_cast<size_t>(p.width / 2) * (p.height / 2) * 4)};
    std::array<float, 256> light{};
    for (size_t i = 0; i < 256; ++i) light[i] = color ? to_linear(static_cast<float>(i) / 255) : static_cast<float>(i) / 255;
    for (uint32_t y = 0; y < out.height; ++y) {
        for (uint32_t x = 0; x < out.width; ++x) {
            for (uint32_t c = 0; c < 4; ++c) {
                float sum = 0;
                for (const auto& [dx, dy] : {std::pair{0u, 0u}, {1u, 0u}, {0u, 1u}, {1u, 1u}}) {
                    const uint8_t v = p.rgba[(static_cast<size_t>(2 * y + dy) * p.width + 2 * x + dx) * 4 + c];
                    sum += c == 3 ? static_cast<float>(v) / 255 : light[v];
                }
                out.rgba[(static_cast<size_t>(y) * out.width + x) * 4 + c] = byte(color && c < 3 ? to_srgb(sum / 4) : sum / 4);
            }
        }
    }
    return out;
}

// The library's file for a part: usually <part>_<kind>.tga.
fs::path picture_file(const fs::path& folder, std::string part, const std::string& kind)
{
    for (const std::string& name : {part + "_" + kind + ".tga", part + "_opacity_" + kind + ".tga"}) if (fs::exists(folder / name)) return folder / name;
    // f110_A_head: f110_head_color_a.tga
    if (const size_t letter = part.find("_A_"); letter != std::string::npos) part.erase(letter, 2);
    return folder / (part + "_" + kind + "_a.tga");
}

// Colour, relief and roughness of a head or a body. What shines more is smoother; eyes are wet.
// `wet`: the same once more, soaked. `hair`: where the picture shows some, which is dull; for each pixel, as in hair.h.
bool skin_pictures(const Person& person, const PersonPart& part, const fs::path& folder, const std::string& name, vec2 rough_smooth, bool wet, std::vector<float>* hair = nullptr, bool cap = false)
{
    auto color = read_tga(picture_file(folder, part.material, "color")), relief = read_tga(picture_file(folder, part.material, "normal")), shine = read_tga(picture_file(folder, part.material, "specular"));
    if (!color || !relief || !shine) return false;
    *color = halved(*color, true), *relief = halved(*relief, false), *shine = halved(*shine, false);
    vec2 low(1e9f), high(-1e9f);       // where the eyeballs are in the picture
    for (size_t v = 0; v < part.mesh.vertices.size(); ++v) {
        const std::string& on = person.joints[static_cast<size_t>(part.holds[v].joints[0])].name;
        if (part.holds[v].weights[0] > 0.9f && (ends_with(on, "REye") || ends_with(on, "LEye"))) low = glm::min(low, part.mesh.vertices[v].uv), high = glm::max(high, part.mesh.vertices[v].uv);
    }
    if (hair) {
        const auto place = [&](const char* eye) { return vec3(person.joints[static_cast<size_t>(person.joint(eye))].bind[3]); };
        const std::vector<Spot> spots = spots_of(part.mesh, color->width, color->height);
        const vec3 eyes = 0.5f * (place("Bip01 LEye") + place("Bip01 REye"));
        *hair = hair_in(*color, spots, eyes, name.starts_with("woman"));
        // Wool is as streaky as hair, but it is cloth, and mirrors as clothes do.
        for (size_t i = 0; cap && i < spots.size(); ++i) if (spots[i].at.y > eyes.y) (*hair)[i] = 0;
    }
    std::vector<uint8_t> orm(shine->rgba.size(), 255);
    for (uint32_t y = 0; y < shine->height; ++y) {
        for (uint32_t x = 0; x < shine->width; ++x) {
            const size_t i = (static_cast<size_t>(y) * shine->width + x) * 4;
            const float s = saturate(static_cast<float>(std::max({shine->rgba[i], shine->rgba[i + 1], shine->rgba[i + 2]})) / 255 * 1.6f);
            const vec2 uv((static_cast<float>(x) + 0.5f) / static_cast<float>(shine->width), (static_cast<float>(y) + 0.5f) / static_cast<float>(shine->height));
            const bool eye = uv.x > low.x && uv.y > low.y && uv.x < high.x && uv.y < high.y;
            if (eye && hair) (*hair)[i / 4] = 0;
            const float dull = hair ? (*hair)[i / 4] : 0.0f;
            orm[i + 1] = byte(eye ? 0.06f : glm::mix(glm::mix(rough_smooth.x, rough_smooth.y, s), 1.0f, dull)), orm[i + 2] = 0;
        }
    }
    save((name + "_base.jpg").c_str(), static_cast<int>(color->width), static_cast<int>(color->height), color->rgba, 94);
    save((name + "_normal.jpg").c_str(), static_cast<int>(relief->width), static_cast<int>(relief->height), relief->rgba, 94);
    save((name + "_orm.jpg").c_str(), static_cast<int>(shine->width), static_cast<int>(shine->height), orm, 90);
    if (!wet) return paint_ok();
    const std::vector<Spot> spots = spots_of(part.mesh, color->width, color->height);
    std::vector<uint8_t> soaked = color->rgba;
    for (size_t i = 0; i < spots.size(); ++i) {
        if (spots[i].at.y < 0) continue;
        const float w = drenched(spots[i]);
        // Light that comes back out of wet cloth meets the water from below, and part of it is sent down again (shaders/wet.slang). And
        // threads full of water let more of it through: a quarter is lost.
        constexpr float kSentBack = 0.4719f;
        for (size_t c = 0; c < 3; ++c) {
            const float dry = to_linear(static_cast<float>(soaked[4 * i + c]) / 255);
            soaked[4 * i + c] = byte(to_srgb(glm::mix(dry, 0.75f * (1 - kSentBack) * dry / (1 - kSentBack * dry), w)));
        }
        orm[4 * i + 1] = byte(glm::mix(static_cast<float>(orm[4 * i + 1]) / 255, 0.30f, 0.85f * w));
    }
    save((name + "_wet_base.jpg").c_str(), static_cast<int>(color->width), static_cast<int>(color->height), soaked, 94);
    save((name + "_wet_orm.jpg").c_str(), static_cast<int>(shine->width), static_cast<int>(shine->height), orm, 90);
    return paint_ok();
}

// ---- Bodies --------------------------------------------------------------------------------------------

struct Skeleton {
    std::optional<Person> person;      // the first one that stands on it
    std::vector<int> nodes;
    int skin = -1;
    std::array<Sole, 2> soles;
    JointPlaces passing;               // the pose in which walk_neutral begins, and others end or begin; as recorded
    std::optional<Shifts> walking;     // and what its soles need
};

// Those triangles of a part for which `other` says so go to the second one. It is asked with the number of a triangle's first index.
void split(const PersonPart& part, const std::function<bool(size_t)>& other, BentPart& first, BentPart& second)
{
    std::map<uint32_t, uint32_t> number[2];
    for (size_t i = 0; i < part.mesh.indices.size(); i += 3) {
        const bool goes = other(i);
        BentPart& to = goes ? second : first;
        for (size_t k = i; k < i + 3; ++k) {
            const uint32_t v = part.mesh.indices[k];
            const auto [known, is_new] = number[goes].try_emplace(v, static_cast<uint32_t>(to.mesh.vertices.size()));
            if (is_new) to.mesh.vertices.push_back(part.mesh.vertices[v]), to.holds.push_back(part.holds[v]);
            to.mesh.indices.push_back(known->second);
        }
    }
}

// Hands are skin, whatever the clothes are dyed.
bool is_hand(const Person& person, const PersonPart& body, size_t i)
{
    const std::string& on = person.joints[static_cast<size_t>(body.holds[body.mesh.indices[i]].joints[0])].name;
    return on.find("Hand") != std::string::npos || on.find("Finger") != std::string::npos;
}
// Whether there is hair in the middle of a triangle. `hair`: a square picture.
bool is_hair(const std::vector<float>& hair, const PersonPart& head, size_t i)
{
    const auto uv = [&](size_t k) { return head.mesh.vertices[head.mesh.indices[i + k]].uv; };
    const int side = static_cast<int>(std::lround(std::sqrt(static_cast<double>(hair.size()))));
    const glm::ivec2 at = glm::clamp(glm::ivec2((uv(0) + uv(1) + uv(2)) / 3.0f * static_cast<float>(side)), 0, side - 1);
    return hair[static_cast<size_t>(at.y * side + at.x)] > 0.5f;
}

std::vector<std::string> kept;         // names of materials must outlive the table
const char* keep(const std::string& name) { return kept.emplace_back(name).c_str(); }

bool add_body(const Body& b, const fs::path& from, std::map<bool, Skeleton>& skeletons)
{
    const fs::path folder = from / b.folder;
    const std::optional<Person> person = read_person(folder / (std::string(b.folder) + ".fbx"));
    if (!person) return false;
    Skeleton& s = skeletons[b.woman];
    if (!s.person) {
        s.person = person;
        std::vector<Joint> joints;
        for (const PersonJoint& j : person->joints) {
            s.nodes.push_back(file.pivot(our_name(j.name, b.woman), j.bind, j.above < 0 ? -1 : s.nodes[static_cast<size_t>(j.above)]));
            joints.push_back({s.nodes.back(), j.bind});
        }
        s.skin = file.skin(joints);
        s.soles = soles_of(*person);
    }
    // The same skeleton to the millimetre, or the movements would not fit.
    if (person->joints.size() != s.person->joints.size()) { std::printf("%s has %zu joints\n", b.folder, person->joints.size()); return false; }
    for (size_t j = 0; j < person->joints.size(); ++j) {
        const PersonJoint &a = person->joints[j], &c = s.person->joints[j];
        float apart = 0;
        for (int k = 0; k < 4; ++k) apart = std::max(apart, glm::distance(a.bind[k], c.bind[k]));
        if (a.name != c.name || a.above != c.above || apart > 0.002f) { std::printf("%s stands on another skeleton: '%s' is %.0f mm off\n", b.folder, a.name.c_str(), static_cast<double>(1000 * apart)); return false; }
    }
    std::vector<BentPart> parts;
    size_t triangles = 0;
    for (const PersonPart& part : person->parts) {
        triangles += part.mesh.indices.size() / 3;
        const bool head = ends_with(part.material, "_head"), body = ends_with(part.material, "_body");
        const std::string name = std::string(b.name) + (head ? "_head" : body ? "_body" : ends_with(part.material, "_glasses") ? "_glasses" : "_hair");
        if (head || body) {
            std::vector<float> hair;
            if (!skin_pictures(*person, part, folder, name, head ? vec2(0.62f, 0.34f) : vec2(0.90f, 0.50f), body, head ? &hair : nullptr, b.cap)) return false;
            const char *base = keep(name + "_base.jpg"), *normal = keep(name + "_normal.jpg"), *orm = keep(name + "_orm.jpg");
            const char* skin = keep(std::string(b.name) + (head ? " head" : " hands"));
            file.material({.name = skin, .base = base, .normal = normal, .orm = orm, .sheltered = true});
            if (head) {
                // A mirror of 4 % makes a bald head of dark hair in the sun: it is brighter than the hair itself.
                const char* painted = keep(std::string(b.name) + " painted hair");
                file.material({.name = painted, .base = base, .normal = normal, .orm = orm, .sheltered = true, .bare = true});
                BentPart face{skin, {}, {}}, scalp{painted, {}, {}};
                split(part, [&](size_t i) { return is_hair(hair, part, i); }, face, scalp);
                parts.push_back(std::move(face));
                if (!scalp.mesh.indices.empty()) parts.push_back(std::move(scalp));
                continue;
            }
            const char* clothes = keep(std::string(b.name) + " clothes");
            file.porosity[clothes] = 0.7f;
            file.material({.name = clothes, .base = base, .normal = normal, .orm = orm});
            const char* soaked = keep(std::string(b.name) + " clothes wet");
            file.porosity[soaked] = 0.7f;
            file.material({.name = soaked, .base = keep(name + "_wet_base.jpg"), .normal = normal, .orm = keep(name + "_wet_orm.jpg")});
            BentPart cloth{clothes, {}, {}}, hands{skin, {}, {}};
            split(part, [&](size_t i) { return is_hand(*person, part, i); }, cloth, hands);
            parts.push_back(std::move(cloth));
            if (!hands.mesh.indices.empty()) parts.push_back(std::move(hands));
        } else {
            // Strands of hair, lashes and glasses: pictures with holes, seen from both sides.
            auto color = read_tga(picture_file(folder, part.material, "color"));
            if (!color) return false;
            *color = halved(*color, true);
            save((name + "_base.png").c_str(), static_cast<int>(color->width), static_cast<int>(color->height), color->rgba);
            const bool glasses = ends_with(name, "_glasses");
            const char* material = keep(std::string(b.name) + (glasses ? " glasses" : " hair"));
            file.material({.name = material, .roughness = glasses ? 0.45f : 1.0f, .base = keep(name + "_base.png"), .both_sides = true, .holes = true, .sheltered = true, .bare = !glasses});
            parts.push_back({material, part.mesh, part.holds});
        }
    }
    file.bent_node(b.name, file.bent_mesh(b.name, parts), s.skin);
    std::printf("%s: %zu triangles\n", b.name, triangles);
    return paint_ok();
}

// ---- Movements --------------------------------------------------------------------------------------------

// Where somebody stands, and which way they look.
mat4 on_ground(const Person& person, const JointPlaces& p)
{
    const vec3 ahead = mat3(p[0]) * glm::transpose(mat3(person.joints[0].bind)) * vec3(0, 0, -1);
    return glm::translate(mat4(1), vec3(p[0][3].x, 0, p[0][3].z)) * turn_y(glm::degrees(std::atan2(-ahead.x, -ahead.z)));
}

// The last six poses bend towards one that another movement begins with, so that it goes on without a jerk: in the recordings a few
// millimetres are missing. Of a leg that is nearly straight, those are centimetres at the knee. `backwards`: the first six.
void meet(const Person& person, std::vector<JointPlaces>& poses, const JointPlaces& other, bool backwards)
{
    constexpr int kOver = 6;
    const auto of = [&](int back) -> JointPlaces& { return poses[backwards ? static_cast<size_t>(back) : poses.size() - 1 - static_cast<size_t>(back)]; };
    const mat4 there = on_ground(person, of(0)) * glm::inverse(on_ground(person, other));
    const auto seen = [&](const JointPlaces& p, size_t j, const mat4& moved) { const int above = person.joints[j].above; return above < 0 ? moved * p[j] : glm::inverse(p[static_cast<size_t>(above)]) * p[j]; };
    std::vector<quat> turns;
    std::vector<vec3> shifts;
    for (size_t j = 0; j < person.joints.size(); ++j) {
        const mat4 to = seen(other, j, there), from = seen(of(0), j, mat4(1));
        quat by = glm::quat_cast(mat3(to)) * glm::inverse(glm::quat_cast(mat3(from)));
        turns.push_back(by.w < 0 ? -by : by), shifts.push_back(vec3(to[3]) - vec3(from[3]));
    }
    for (int back = 0; back < kOver; ++back) {
        const float share = ramp(kOver, 0, static_cast<float>(back));
        const JointPlaces was = of(back);
        JointPlaces& now = of(back);
        for (size_t j = 0; j < now.size(); ++j) {
            const mat4 local = seen(was, j, mat4(1));
            mat4 at = glm::mat4_cast(glm::normalize(glm::slerp(glm::identity<quat>(), turns[j], share) * glm::quat_cast(mat3(local))));
            at[3] = local[3] + glm::vec4(shifts[j] * share, 0);
            now[j] = person.joints[j].above < 0 ? at : now[static_cast<size_t>(person.joints[j].above)] * at;
        }
    }
}

// ---- An umbrella beside the head ----------------------------------------------------------------------------

// The recorded women hold an umbrella so close that its stick goes through the head as soon as they look to that side. So the forearm swings out by
// 12 degrees, around the upper arm, and the wrist bends by 14. Then the stick stands more upright than before, 13 degrees from the vertical instead of 23,
// passes the head 4.7 centimetres away at least, and the cloth is over the head and not behind it. Found by trying all directions with everybody in the
// town; check_people looks after it. The men's sticks stood well.
void hold_beside(const Person& person, std::vector<JointPlaces>& poses)
{
    const auto joint = [&](const char* name) { return static_cast<size_t>(person.joint(name)); };
    const size_t upper = joint("Bip01 L UpperArm"), forearm = joint("Bip01 L Forearm"), hand = joint("Bip01 L Hand");
    const Poser poser(person);
    const quat bent = glm::quat_cast(mat3(turn(-10, {1, 0, 0}) * turn(-10, {0, 1, 0})));       // in the hand's own axes
    for (JointPlaces& pose : poses) {
        const vec3 along = glm::normalize(vec3(pose[forearm][3]) - vec3(pose[upper][3]));
        poser.turn(pose, forearm, glm::angleAxis(glm::radians(-12.0f), along));
        const quat now = glm::normalize(glm::quat_cast(mat3(pose[hand])));
        poser.turn(pose, hand, now * bent * glm::inverse(now));
    }
}

bool add_movement(const std::string& name, bool woman, const fs::path& from, Skeleton& s)
{
    const Person& person = *s.person;
    const std::optional<Recording> r = read_recording(from / "movements" / ((woman ? "f_" : "m_") + name + ".fbx"), person, 0.08f);
    if (!r) return false;
    std::vector<float> times;
    for (size_t k = 0; k < r->poses.size(); ++k) times.push_back(static_cast<float>(k) / r->rate);
    // What comes to its beginning again must do so exactly, or it would drift with every stride.
    std::vector<JointPlaces> poses = r->poses;
    const vec3 way = vec3(poses.back()[0][3]) - vec3(poses[0][0][3]);
    const bool strides = (name.starts_with("walk_") || name.starts_with("run_")) && !ends_with(name, "_start") && !ends_with(name, "_stop");
    if (strides) {
        const mat4 back = glm::translate(mat4(1), vec3(0, way.y, way.z));
        for (size_t j = 0; j < poses[0].size(); ++j) poses.back()[j] = back * poses[0][j];
    }
    if (woman && name.starts_with("umbrella_")) hold_beside(person, poses);
    const Shifts still{};
    const bool from_walk = name == "walk_stop", to_walk = name == "walk_start" || ends_with(name, "_to_walk");
    if (name == "walk_neutral") s.passing = poses[0];
    if (from_walk || to_walk) meet(person, poses, s.passing, from_walk);
    // Whoever has turned in the meantime needs it turned as well.
    Shifts passing{};
    if (from_walk || to_walk) for (size_t side = 0; side < 2; ++side) passing[side] = mat3(on_ground(person, from_walk ? poses.front() : poses.back()) * glm::inverse(on_ground(person, s.passing))) * (*s.walking)[side];
    const Shifts* const first = from_walk ? &passing : &still;
    const Shifts* const last = to_walk ? &passing : &still;
    const Shifts got = hold_soles(person, s.soles, poses, r->rate, strides, first, last);
    if (name == "walk_neutral") s.walking = got;
    std::vector<Turning> turnings;
    std::vector<Shifting> shifts;
    for (size_t j = 0; j < person.joints.size(); ++j) {
        const int above = person.joints[j].above;
        const auto seen = [&](const JointPlaces& p) { return above < 0 ? p[j] : glm::inverse(p[static_cast<size_t>(above)]) * p[j]; };
        JointPlaces made;
        for (const PersonJoint& joint : person.joints) made.push_back(joint.bind);
        const mat4 rest = seen(made);
        Turning t{s.nodes[j], {}, {}};
        Shifting m{s.nodes[j], {}, {}};
        float turned = 0, shifted = 0;
        for (const JointPlaces& pose : poses) {
            const mat4 at = seen(pose);
            quat q = glm::normalize(glm::quat_cast(glm::mat3(at)));
            if (!t.values.empty() && glm::dot(q, t.values.back()) < 0) q = -q;
            t.values.push_back(q), m.values.push_back(vec3(at[3]));
            turned = std::max(turned, 1 - std::abs(glm::dot(q, t.values[0]))), shifted = std::max(shifted, glm::distance(m.values.back(), m.values[0]));
        }
        // One key for what never moves, none for what is as it was made.
        if (turned < 1e-6f) t.values.resize(1);
        if (shifted < 5e-4f) m.values.resize(1);
        if (t.values.size() > 1 || 1 - std::abs(glm::dot(t.values[0], glm::normalize(glm::quat_cast(glm::mat3(rest))))) > 1e-6f) turnings.push_back(std::move(t));
        if (m.values.size() > 1 || glm::distance(m.values[0], vec3(rest[3])) > 5e-4f) shifts.push_back(std::move(m));
    }
    file.animation(name, times, turnings, shifts);
    return true;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 3) {
        std::printf("usage: make_people <rocketbox> <out>\n");
        return 2;
    }
    const fs::path from = argv[1], out = argv[2];
    std::error_code error;
    fs::create_directories(out / "textures", error);
    paint_into(out / "textures");
    kept.reserve(1000);
    file.moves_from_the_start = true;
    file.porosity["umbrella"] = 0;     // so that every material says how porous it is
    std::map<bool, Skeleton> skeletons;
    for (const Body& b : kBodies) if (!add_body(b, from, skeletons)) return 1;
    size_t movements = 0;
    for (const bool woman : {false, true}) for (const char* name : kMovements) {
        if (!add_movement(name, woman, from, skeletons[woman])) return 1;
        ++movements;
    }

    // ---- Umbrellas, in the coordinates of the left hand that holds them.
    file.material({.name = "steel", .color = vec3(0.45f), .roughness = 0.35f, .metallic = 1});
    file.material({.name = "wood light", .color = {0.18f, 0.09f, 0.04f}, .roughness = 0.5f});
    struct Cloth {
        const char* name;
        vec3 color;
    };
    for (const Cloth& c : {Cloth{"umbrella_black", {0.012f, 0.012f, 0.014f}}, {"umbrella_navy", {0.012f, 0.022f, 0.075f}}, {"umbrella_red", {0.42f, 0.022f, 0.018f}}, {"umbrella_mustard", {0.48f, 0.23f, 0.025f}}, {"umbrella_teal", {0.02f, 0.16f, 0.15f}}, {"umbrella_grey", {0.32f, 0.33f, 0.35f}}}) {
        file.material(thin({.name = c.name, .color = c.color, .roughness = 0.38f, .both_sides = true}, 0.35f));
        // The bone of a left hand: x along the fingers, y out of the palm, z away from the thumb. The stick goes through the fist.
        // The library's hands hold it before the chest, so the stick is longer than of those in the lane: the ribs stay above the eyes.
        constexpr float kLonger = 0.21f;
        const mat4 grip = glm::translate(mat4(1), vec3(0.088f, 0.029f, 0)) * turn(-90, {1, 0, 0}) * at(0, 0.735f + kLonger, 0);
        file.node(c.name, alley::umbrella_mesh(c.name, c.name, kLonger), grip);
    }
    if (!file.write(out, "people", "make_people") || !paint_ok()) return 1;
    std::printf("%zu bodies, %zu movements, %zu triangles stored, %d materials\n", std::size(kBodies), movements, file.triangles_stored, file.material_count);
    return 0;
}
