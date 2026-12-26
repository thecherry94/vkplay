// Writes a cast for the streets (base/people.h): <out>/people.gltf with people from the Microsoft Rocketbox library, their
// recorded movements and a few umbrellas of ours.
//   make_people <rocketbox> <out> [folds=all|<body>] [break=N]
// <rocketbox>: what scripts/fetch-people.cmake has fetched, under the MIT licence. <out> must not be committed.
// folds: writes nothing, only asks whether the folds of everybody's clothes, or of one, are right in all movements (folds.h). break: a deliberate mistake of these.
//
// All men of the library stand on one skeleton, all women on another, and every movement was recorded for one of the two. So
// a movement is stored once, for everybody it fits. Joints that the renderer looks for get names of ours:
// "foot_left", "hand_right", "arm_left".
#include "../night_alley/alley.h"
#include "../paint.h"
#include "../person.h"
#include "bodies.h"
#include "folds.h"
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
    bool bare_legs = false;
    const char* child = nullptr;       // a skeleton of their own, by this name; moves like a woman or a man, in smaller steps
    const char* kind() const { return child ? child : woman ? "woman" : "man"; }
};
constexpr Body kBodies[] = {
    {"man_hood", "Male_Adult_18", false},     {"man_curls", "Male_Adult_04", false},   {"man_jacket", "Male_Adult_07", false},   {"man_vest", "Male_Adult_05", false},
    {"man_suit", "Business_Male_02", false},  {"man_beard", "Delivery_Male_01", false, true}, {"man_denim", "Male_Adult_12", false},   {"woman_leather", "Female_Adult_04", true},
    {"woman_coat", "Female_Adult_09", true},  {"woman_knit", "Female_Adult_14", true}, {"woman_boots", "Female_Adult_07", true}, {"woman_glasses", "Business_Female_02", true},
    {"woman_skirt", "Business_Female_03", true, false, true}, {"woman_cook", "Chef_Female_01", true},
    {"man_old", "Male_Adult_03", false},      {"man_anorak", "Male_Adult_17", false},  {"man_jumper", "Male_Adult_02", false},   {"man_track", "Male_Adult_10", false},
    {"man_black", "Business_Male_01", false}, {"man_bald", "Business_Male_04", false}, {"man_cap", "Wood_Male_01", false, true},  {"man_works", "Construction_Male_05", false},
    {"woman_pink", "Female_Adult_05", true},  {"woman_jumper", "Female_Adult_02", true, false, true}, {"woman_shorts", "Female_Adult_12", true, false, true},
    {"woman_blouse", "Female_Adult_15", true, false, true}, {"woman_black", "Business_Female_01", true}, {"woman_scarf", "Female_Adult_06", true},
    {"girl", "Female_Child_01", true, false, false, "girl"}, {"boy", "Male_Child_01", false, false, false, "boy"},
};
constexpr const char* kOfChildren[] = {
    "walk_neutral", "walk_start", "walk_stop", "turn_left_60_to_walk", "turn_left_120_to_walk", "turn_left_180_to_walk", "turn_right_60_to_walk", "turn_right_120_to_walk", "turn_right_180_to_walk",
    "turn_left_60", "turn_left_90", "turn_left_120", "turn_left_180", "turn_right_60", "turn_right_90", "turn_right_120", "turn_right_180",
    "idle_neutral_01", "idle_neutral_02", "idle_neutral_05", "idle_look_around_01", "idle_look_around_02", "gestic_listen_neutral_01", "gestic_talk_neutral_01",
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
    // More to say, more to hold, more ways to sit.
    "gestic_talk_neutral_02", "gestic_talk_neutral_03", "gestic_talk_excited_01", "gestic_laugh_low", "gestic_listen_relaxed_01",
    "sit_chair_idle_neutral_02", "sit_chair_idle_relaxed_01", "sit_table_idle_neutral_01", "sit_table_idle_relaxed_01",
    "newspaper_hand_idle", "drink_idle", "drink_drinking", "take_picture", "crouch_idle", "walk_neutral_03",
};

uint32_t g_break = 0;                  // a deliberate mistake, see folds.h

std::string our_name(const std::string& joint, const char* kind)
{
    if (joint == "Bip01") return kind;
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

struct SkinPictures {
    PersonPicture color, relief, shine;
};
std::optional<SkinPictures> read_pictures(const fs::path& folder, const std::string& part)
{
    auto color = read_tga(picture_file(folder, part, "color")), relief = read_tga(picture_file(folder, part, "normal")), shine = read_tga(picture_file(folder, part, "specular"));
    if (!color || !relief || !shine) return std::nullopt;
    if (relief->width != relief->height || color->width != relief->width || color->height != relief->height) { std::printf("%s: its pictures are not square and of one size\n", part.c_str()); return std::nullopt; }
    return SkinPictures{halved(*color, true), halved(*relief, false), halved(*shine, false)};
}

// Pieces of a relief that are upside down are put right, if they shall be. Returns how many still are. Only those of so many pixels are asked.
size_t check_relief(const std::string& name, const MeshData& mesh, PersonPicture& relief, size_t pixels, bool repair)
{
    const Pattern pattern = pattern_of(mesh, relief.width);
    std::vector<size_t> size(pattern.pieces, 0);
    for (const uint16_t piece : pattern.of_pixel) if (piece) ++size[piece - 1u];
    const auto look = [&] {
        std::vector<float> up = upright(pattern, relief.rgba);
        for (size_t p = 0; p < up.size(); ++p) if (size[p] < pixels) up[p] = 0;
        return up;
    };
    const auto wrong = [](const std::vector<float>& up) { return static_cast<size_t>(std::count_if(up.begin(), up.end(), [](float u) { return u < kUpsideDown; })); };
    const std::vector<float> up = look();
    if (wrong(up) == 0) return 0;
    if (repair && g_break != kBreakUpsideDown) put_upright(pattern, up, relief.rgba);
    const size_t left = wrong(look());
    std::printf("%s: %zu of %u pieces of its relief are upside down, %s\n", name.c_str(), wrong(up), pattern.pieces, left == 0 ? "put right" : "WARNING: and stay so");
    return left;
}

// Colour, relief and roughness of a head or a body. What shines more is smoother; eyes are wet.
// `wet`: the same once more, soaked. `hair`: where the picture shows some, which is dull; for each pixel, as in hair.h.
bool skin_pictures(const Person& person, const PersonPart& part, const SkinPictures& pictures, const std::string& name, vec2 rough_smooth, bool wet, std::vector<float>* hair = nullptr, bool cap = false)
{
    const PersonPicture *color = &pictures.color, *relief = &pictures.relief, *shine = &pictures.shine;
    vec2 low(1e9f), high(-1e9f);       // where the eyeballs are in the picture
    for (size_t v = 0; v < part.mesh.vertices.size(); ++v) {
        const std::string& on = person.joints[static_cast<size_t>(part.holds[v].joints[0])].name;
        if (part.holds[v].weights[0] > 0.9f && (ends_with(on, "REye") || ends_with(on, "LEye"))) low = glm::min(low, part.mesh.vertices[v].uv), high = glm::max(high, part.mesh.vertices[v].uv);
    }
    if (hair) {
        const auto place = [&](const char* eye) { return vec3(person.joints[static_cast<size_t>(person.joint(eye))].bind[3]); };
        const std::vector<Spot> spots = spots_of(part.mesh, color->width, color->height);
        const vec3 eyes = 0.5f * (place("Bip01 LEye") + place("Bip01 REye"));
        *hair = hair_in(*color, spots, eyes, !name.starts_with("man"));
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
    const auto save_orm_half = [&](const std::string& file_name, const std::vector<uint8_t>& full) {
        const PersonPicture half = halved({shine->width, shine->height, full}, false);
        save(file_name.c_str(), static_cast<int>(half.width), static_cast<int>(half.height), half.rgba, 92);
    };
    save_orm_half(name + "_orm.jpg", orm);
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
    save_orm_half(name + "_wet_orm.jpg", orm);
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
    std::vector<std::pair<std::string, JointPlaces>> poses;      // all there are, with the name of their movement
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

// The person of a body, on the skeleton that all share.
std::optional<Person> stand(const Body& b, const fs::path& from, std::map<std::string, Skeleton>& skeletons)
{
    std::optional<Person> person = read_person(from / b.folder / (std::string(b.folder) + ".fbx"));
    if (!person) return std::nullopt;
    for (PersonJoint& j : person->joints) if (j.name.starts_with("Bip02")) j.name.replace(0, 5, "Bip01");      // the children's
    Skeleton& s = skeletons[b.kind()];
    if (!s.person) {
        s.person = person;
        std::vector<Joint> joints;
        for (const PersonJoint& j : person->joints) {
            s.nodes.push_back(file.pivot(our_name(j.name, b.kind()), j.bind, j.above < 0 ? -1 : s.nodes[static_cast<size_t>(j.above)]));
            joints.push_back({s.nodes.back(), j.bind});
        }
        s.skin = file.skin(joints);
        s.soles = soles_of(*person);
    }
    // The same skeleton to the millimetre, or the movements would not fit.
    if (person->joints.size() != s.person->joints.size()) { std::printf("%s has %zu joints\n", b.folder, person->joints.size()); return std::nullopt; }
    for (size_t j = 0; j < person->joints.size(); ++j) {
        const PersonJoint &a = person->joints[j], &c = s.person->joints[j];
        float apart = 0;
        for (int k = 0; k < 4; ++k) apart = std::max(apart, glm::distance(a.bind[k], c.bind[k]));
        if (a.name != c.name || a.above != c.above || apart > 0.002f) { std::printf("%s stands on another skeleton: '%s' is %.0f mm off\n", b.folder, a.name.c_str(), static_cast<double>(1000 * apart)); return std::nullopt; }
    }
    return person;
}

// Whether a piece of the clothes is cloth: shoes keep their shape, and bare legs have no folds. Whose legs are bare stands in the list: a beige coat has the colour of skin, too.
std::vector<char> cloth_pieces(const Body& b, const Person& person, const BentPart& clothes, const Pattern& pattern, const BentPart& hands, const PersonPicture& color)
{
    // The share of red and of green in the light of a pixel, and all of it; the middle one of a piece.
    const auto usual = [&](const Pattern& p, uint32_t piece) {
        std::array<std::vector<float>, 3> all;
        for (size_t i = 0; i < p.of_pixel.size(); ++i) {
            if (!p.of_pixel[i] || (piece != ~0u && p.of_pixel[i] != piece + 1)) continue;
            vec3 c;
            for (int k = 0; k < 3; ++k) c[k] = to_linear(static_cast<float>(color.rgba[4 * i + static_cast<size_t>(k)]) / 255);
            const float sum = c.x + c.y + c.z + 1e-4f;
            all[0].push_back(c.x / sum), all[1].push_back(c.y / sum), all[2].push_back(sum);
        }
        vec3 out(0);
        for (size_t k = 0; k < 3; ++k) if (!all[k].empty()) std::nth_element(all[k].begin(), all[k].begin() + static_cast<ptrdiff_t>(all[k].size() / 2), all[k].end()), out[static_cast<int>(k)] = all[k][all[k].size() / 2];
        return out;
    };
    const vec3 skin = usual(pattern_of(hands.mesh, pattern.side), ~0u);
    std::vector<vec2> on_foot(pattern.pieces, vec2(0));
    for (size_t i = 0; i < clothes.holds.size(); ++i) {
        const std::string& on = person.joints[static_cast<size_t>(clothes.holds[i].joints[0])].name;
        on_foot[pattern.of_corner[i]] += vec2(on.find("Foot") != std::string::npos || on.find("Toe") != std::string::npos, 1);
    }
    std::vector<char> out;
    for (uint32_t p = 0; p < pattern.pieces; ++p) {
        const vec3 c = usual(pattern, p);
        const bool bare = b.bare_legs && glm::distance(vec2(c), vec2(skin)) < 0.085f && c.x > 0.95f * skin.x && c.z > 0.25f * skin.z;
        out.push_back(!bare && on_foot[p].x < 0.5f * on_foot[p].y);
    }
    return out;
}

// Some of all poses, evenly.
std::vector<Bends> some(const Skeleton& s, size_t count)
{
    std::vector<Bends> out;
    for (size_t k = 0; k < count; ++k) out.push_back(bends_of(*s.person, s.poses[k * s.poses.size() / count].second));
    return out;
}

// book-begin: fold-clothes
// Gives cloth its folds. False: something worn below comes through what is worn above it.
bool fold_clothes(const Body& b, const Person& person, const Skeleton& s, BentPart& clothes, const std::vector<const BentPart*>& others, const SkinPictures& pictures)
{
    constexpr size_t kToFit = 400, kToCheck = 1500;
    constexpr float kMost = 0.003f;    // metres
    const Pattern pattern = pattern_of(clothes.mesh, pictures.relief.width);
    std::vector<float> height = heights(pattern, pictures.relief.rgba);
    const std::vector<char> folds = cloth_pieces(b, person, clothes, pattern, *others.at(0), pictures.color);
    // Hems and collars are rounded in the relief, but the library has given them a shape already: hardly more than a centimetre is left of anything.
    constexpr float kHighest = 0.014f;
    for (size_t i = 0; i < height.size(); ++i) height[i] = pattern.of_pixel[i] && folds[pattern.of_pixel[i] - 1u] ? kHighest * std::tanh(height[i] / kHighest) : 0;
    const size_t before = clothes.mesh.indices.size() / 3;
    Worn fitted = cut(clothes, pattern, folds, height, others, {.mistake = g_break}), worn;
    const std::vector<Layered> layers = layers_of(fitted, g_break);
    if (g_break != kBreakThrough) keep_apart(fitted, layers, some(s, kToFit));
    const std::vector<Bends> to_check = some(s, kToCheck);
    // Under a raised arm things lie on each other that did not in any pose the folds were made to fit. There they go.
    Through through;
    for (int round = 0; round < 8; ++round) {
        worn = fitted;
        const std::vector<Through> all = comes_through(worn, shape(worn), layers, to_check);
        through = all[0];
        if (through.metres < 0.5f * kMost || g_break == kBreakThrough) break;
        for (const Through& t : all) if (t.metres > 0.5f * kMost) flatten(fitted, t);
    }
    const auto [in, out] = std::minmax_element(worn.height.begin(), worn.height.end());
    const vec2 most(*in, *out);
    std::printf("%s: clothes of %zu triangles, %zu with folds from %.1f to %.1f mm; the most that comes through is %.1f mm", b.name, before, worn.triangles, static_cast<double>(1000 * most.x), static_cast<double>(1000 * most.y), static_cast<double>(1000 * through.metres));
    if (through.metres > 0.0005f) std::printf(", %.2f m up, in %s", static_cast<double>(worn.part.mesh.vertices[through.corner].position.y), s.poses[through.pose * s.poses.size() / kToCheck].first.c_str());
    std::printf("%s\n", through.metres > kMost ? " WARNING" : "");
    clothes = cloth_of(worn);
    return through.metres <= kMost;
}
// book-end: fold-clothes

// `only_folds`: writes nothing.
bool add_body(const Body& b, Person& person, const fs::path& from, const Skeleton& s, bool only_folds)
{
    const fs::path folder = from / b.folder;
    bool right = true;
    std::vector<JointPlaces> steps;
    for (const auto& [name, pose] : s.poses) if (name.starts_with("walk_")) steps.push_back(pose);
    for (PersonPart& part : person.parts) {
        if (!ends_with(part.material, "_body")) continue;
        if (const float up = bend_soles(person, part, steps, 0.008f); up > 0.001f) std::printf("%s: its soles are bent up by at most %.0f mm\n", b.name, static_cast<double>(1000 * up));
    }
    std::vector<BentPart> parts;
    size_t triangles = 0, in_library = 0;
    for (const PersonPart& part : person.parts) {
        in_library += part.mesh.indices.size() / 3;
        const bool head = ends_with(part.material, "_head"), body = ends_with(part.material, "_body");
        const std::string name = std::string(b.name) + (head ? "_head" : body ? "_body" : ends_with(part.material, "_glasses") ? "_glasses" : "_hair");
        if (head || body) {
            std::vector<float> hair;
            std::optional<SkinPictures> pictures = read_pictures(folder, part.material);
            if (!pictures) return false;
            // Teeth and gums are upside down in the whole library, and nobody sees them. Of a head the face counts, which is a third of the picture.
            if (head) right &= check_relief(name, part.mesh, pictures->relief, pictures->relief.rgba.size() / 4 / 20, false) == 0;
            BentPart cloth, hands;
            if (body) split(part, [&](size_t i) { return is_hand(person, part, i); }, cloth, hands);
            if (body) right &= check_relief(name, cloth.mesh, pictures->relief, 0, true) == 0;
            if (only_folds && head) continue;
            if (!only_folds && !skin_pictures(person, part, *pictures, name, head ? vec2(0.62f, 0.34f) : vec2(0.90f, 0.50f), body, head ? &hair : nullptr, b.cap)) return false;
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
            cloth.material = clothes, hands.material = skin;
            const auto head_part = std::find_if(person.parts.begin(), person.parts.end(), [](const PersonPart& p) { return ends_with(p.material, "_head"); });
            std::vector<const BentPart*> others{&hands};
            BentPart neck;
            if (head_part != person.parts.end()) neck = {skin, head_part->mesh, head_part->holds}, others.push_back(&neck);
            right &= fold_clothes(b, person, s, cloth, others, *pictures);
            // Whatever hangs on the legs is dyed on its own: trousers, a skirt, shoes.
            const char *trousers = keep(std::string(b.name) + " trousers"), *wet_trousers = keep(std::string(b.name) + " trousers wet");
            file.porosity[trousers] = 0.7f, file.porosity[wet_trousers] = 0.7f;
            file.material({.name = trousers, .base = base, .normal = normal, .orm = orm});
            file.material({.name = wet_trousers, .base = keep(name + "_wet_base.jpg"), .normal = normal, .orm = keep(name + "_wet_orm.jpg")});
            const Pattern pieces = pattern_of(cloth.mesh, 64);
            std::vector<vec2> on_legs(pieces.pieces, vec2(0));
            std::vector<float> top(pieces.pieces, 0);
            for (size_t v = 0; v < cloth.holds.size(); ++v) {
                const std::string& on = person.joints[static_cast<size_t>(cloth.holds[v].joints[0])].name;
                on_legs[pieces.of_corner[v]] += vec2(on.find("Thigh") != std::string::npos || on.find("Calf") != std::string::npos || on.find("Foot") != std::string::npos || on.find("Toe") != std::string::npos, 1);
                top[pieces.of_corner[v]] = std::max(top[pieces.of_corner[v]], cloth.mesh.vertices[v].position.y);
            }
            const float waist = person.joints[static_cast<size_t>(person.joint("Bip01 Pelvis"))].bind[3].y * 1.22f;
            const PersonPart whole{{}, cloth.mesh, cloth.holds};
            BentPart above{clothes, {}, {}}, below{trousers, {}, {}};
            split(whole, [&](size_t i) { const uint32_t piece = pieces.of_corner[whole.mesh.indices[i]]; return on_legs[piece].x > 0.5f * on_legs[piece].y && top[piece] < waist; }, above, below);
            std::printf("%s: %zu triangles above, %zu below\n", b.name, above.mesh.indices.size() / 3, below.mesh.indices.size() / 3);
            if (!above.mesh.indices.empty()) parts.push_back(std::move(above));
            if (!below.mesh.indices.empty()) parts.push_back(std::move(below));
            if (!hands.mesh.indices.empty()) parts.push_back(std::move(hands));
        } else if (!only_folds && ends_with(part.material, "_helmet")) {
            auto color = read_tga(picture_file(folder, part.material, "color"));
            if (!color) return false;
            *color = halved(*color, true);
            save((name + "_helmet.jpg").c_str(), static_cast<int>(color->width), static_cast<int>(color->height), color->rgba, 90);
            const char* material = keep(std::string(b.name) + " helmet");
            file.material({.name = material, .roughness = 0.4f, .base = keep(name + "_helmet.jpg"), .both_sides = true});
            parts.push_back({material, part.mesh, part.holds});
        } else if (!only_folds) {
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
    if (only_folds) return right;
    triangles = 0;
    for (const BentPart& part : parts) triangles += part.mesh.indices.size() / 3;
    file.bent_node(b.name, file.bent_mesh(b.name, parts), s.skin);
    std::printf("%s: %zu triangles, %zu in the library\n", b.name, triangles, in_library);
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

void store(const std::string& name, const std::vector<float>& times, const std::vector<JointPlaces>& poses, const Skeleton& s)
{
    const Person& person = *s.person;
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
}

bool add_movement(const std::string& name, bool woman, const fs::path& from, Skeleton& s, const Person& recorded)
{
    const Person& person = *s.person;
    std::optional<Recording> r = read_recording(from / "movements" / ((woman ? "f_" : "m_") + name + ".fbx"), recorded, 0.08f);
    if (!r) return false;
    if (&recorded != &person) for (JointPlaces& pose : r->poses) pose = on_child(recorded, person, pose);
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
    for (const JointPlaces& pose : poses) s.poses.push_back({name, pose});
    store(name, times, poses, s);
    return true;
}

// An arm that carries a bag: it hangs, as in the recording of somebody who only stands there, a few degrees away from the body, or the bag would be in the thigh. While they walk it swings
// less than the other one.
void add_carrying(Skeleton& s)
{
    constexpr float kAway = 9, kSwings = 2.5f, kSeconds = 2.4f;      // degrees; degrees; one way and back
    constexpr int kKeys = 24;
    const Person& person = *s.person;
    const auto stands = std::ranges::find(s.poses, std::string("idle_neutral_02"), [](const auto& p) { return p.first; });
    const auto upper = static_cast<size_t>(person.joint("Bip01 L UpperArm"));
    const Poser poser(person);
    std::vector<float> times;
    std::vector<JointPlaces> poses;
    for (int k = 0; k <= kKeys; ++k) {
        const float share = static_cast<float>(k) / kKeys;
        JointPlaces pose = stands->second;
        poser.turn(pose, upper, glm::angleAxis(glm::radians(-kAway), vec3(0, 0, 1)) * glm::angleAxis(glm::radians(kSwings * std::sin(6.2831853f * share)), vec3(1, 0, 0)));
        times.push_back(kSeconds * share), poses.push_back(std::move(pose));
    }
    store("carries_left", times, poses, s);
}

}   // namespace

int main(int argc, char** argv)
{
    std::string folds_of;              // empty: make them all
    for (int i = 3; i < argc; ++i) {
        const std::string word = argv[i];
        if (word.starts_with("folds=")) folds_of = word.substr(6);
        else if (word.starts_with("break=")) g_break = static_cast<uint32_t>(std::atoi(word.c_str() + 6));
        else argc = 0;
    }
    if (argc < 3) {
        std::printf("usage: make_people <rocketbox> <out> [folds=all|<body>] [break=N]\n");
        return 2;
    }
    const fs::path from = argv[1], out = argv[2];
    const bool only_folds = !folds_of.empty();
    std::error_code error;
    if (!only_folds) fs::create_directories(out / "textures", error);
    if (!only_folds) paint_into(out / "textures");
    kept.reserve(1000);
    file.moves_from_the_start = true;
    file.porosity["umbrella"] = 0;     // so that every material says how porous it is
    std::map<std::string, Skeleton> skeletons;
    std::vector<Person> persons;
    for (const Body& b : kBodies) {
        std::optional<Person> person = stand(b, from, skeletons);
        if (!person) return 1;
        persons.push_back(std::move(*person));
    }
    size_t movements = 0;
    for (const bool woman : {false, true}) for (const char* name : kMovements) {
        Skeleton& s = skeletons[woman ? "woman" : "man"];
        if (!add_movement(name, woman, from, s, *s.person)) return 1;
        ++movements;
    }
    for (const char* kind : {"man", "woman"}) add_carrying(skeletons[kind]), ++movements;
    for (const Body& b : kBodies) if (b.child) for (const char* name : kOfChildren) {
        if (!add_movement(name, b.woman, from, skeletons[b.child], *skeletons[b.woman ? "woman" : "man"].person)) return 1;
        ++movements;
    }

    // The clothes come after the movements: folds must fit all of them.
    size_t wrong = 0, bodies = 0;
    for (size_t i = 0; i < persons.size(); ++i) {
        if (only_folds && folds_of != "all" && folds_of != kBodies[i].name) continue;
        wrong += !add_body(kBodies[i], persons[i], from, skeletons[kBodies[i].kind()], only_folds), ++bodies;
    }
    if (only_folds) {
        std::printf("%s the folds of %zu of %zu bodies, in %zu movements of %zu poses\n", wrong || !bodies ? "FAIL" : "  ok", bodies - wrong, bodies, movements, skeletons["man"].poses.size() + skeletons["woman"].poses.size());
        return wrong || !bodies;
    }
    if (wrong) return 1;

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
    // ---- Bags, in the same coordinates: they hang from the fingers of an arm that hangs.
    struct Bag {
        const char* name;
        vec3 color, size;              // along the fingers, across the palm, from front to back
        float handle, roughness;
    };
    for (const Bag& b : {Bag{"bag_canvas", {0.55f, 0.47f, 0.34f}, {0.36f, 0.09f, 0.34f}, 0.24f, 0.9f}, {"bag_black", {0.02f, 0.02f, 0.022f}, {0.26f, 0.10f, 0.36f}, 0.12f, 0.45f}, {"bag_paper", {0.42f, 0.25f, 0.12f}, {0.34f, 0.13f, 0.27f}, 0.10f, 0.8f}, {"bag_blue", {0.05f, 0.13f, 0.36f}, {0.30f, 0.14f, 0.30f}, 0.14f, 0.5f}}) {
        file.material({.name = b.name, .color = b.color, .roughness = b.roughness, .both_sides = true});
        std::vector<Part> parts;
        MeshData whole = moved(rounded_box(b.size, 0.02f, {}, {4, 2, 4}), at(0.085f + b.handle + 0.5f * b.size.x, 0.012f, 0));
        for (const float side : {-1.0f, 1.0f}) {
            const float y = 0.012f + side * 0.35f * b.size.y, z = 0.28f * b.size.z, x = 0.085f + b.handle;
            append(whole, tube({{x + 0.05f, y, -z}, {x, y, -z}, {0.3f * x + 0.05f, 0.4f * y + 0.007f, -0.55f * z}, {0.082f, 0.012f, -0.25f * z}, {0.080f, 0.012f, 0.25f * z}, {0.3f * x + 0.05f, 0.4f * y + 0.007f, 0.55f * z}, {x, y, z}, {x + 0.05f, y, z}}, [](float) { return 0.006f; }, 6, false));
        }
        parts.push_back({b.name, whole});
        file.node(b.name, file.mesh(b.name, parts), mat4(1));
    }
    if (!file.write(out, "people", "make_people") || !paint_ok()) return 1;
    std::printf("%zu bodies, %zu movements, %zu triangles stored, %d materials\n", std::size(kBodies), movements, file.triangles_stored, file.material_count);
    return 0;
}
