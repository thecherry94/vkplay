// Whether the people of a scene walk as people do: feet that stand, stand; they are on the ground, not in it; nobody walks through a
// wall, a thing or somebody else; and faces live. Follows everybody for some minutes, on the CPU.
//   check_people <scene.gltf> [seconds=300] [break=N] [only_faces=1] [only_held=1]
#include "held_things.h"
#include "ray_scene.h"

#include "base/animation.h"
#include "base/glances.h"
#include "base/log.h"
#include "base/people.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <map>
#include <memory>
#include <span>
#include <string>

using glm::vec3;

namespace {

constexpr double kEvery = 1.0 / 60;

struct Sole {                          // what of a body is under a foot
    std::vector<std::pair<vec3, SkinWeights>> corners;
};

int g_wrong = 0;
void expect(bool right, const std::string& what)
{
    std::printf("%s %s\n", right ? "  ok" : "FAIL", what.c_str());
    g_wrong += !right;
}

// book-begin: living-faces
// The lids of one eye, by the edges that meet when it closes: corners of the skin close to the middle of the pupil.
struct Lids {
    std::vector<std::pair<ModelVertex, SkinWeights>> upper, lower;
    // Millimetres between the two edges; less than 0 where they overlap.
    float open(std::span<const JointMatrix> joints, vec3 up) const
    {
        float above = 1e9f, below = -1e9f;
        for (const auto& [rest, w] : upper) above = std::min(above, glm::dot(up, skin_vertex(rest, w, joints, 1).position));
        for (const auto& [rest, w] : lower) below = std::max(below, glm::dot(up, skin_vertex(rest, w, joints, 1).position));
        return 1000 * (above - below);
    }
};
Lids find_lids(const ModelData& model, uint32_t skin_number, const Face::Eye& eye)
{
    const SkinData& skin = model.skins[skin_number];
    vec3 pupil(0);
    for (size_t j = 0; j < skin.joints.size(); ++j) if (skin.joints[j] == eye.ball) pupil = glm::inverse(skin.inverse_bind[j])[3];
    std::vector<std::pair<ModelVertex, SkinWeights>> on[2];
    for (const SkinnedPart& part : model.skinned) {
        const Primitive& p = model.primitives[part.primitive];
        if (part.skin != skin_number || !model.materials[p.material].name.ends_with(" head")) continue;     // lashes are hair, and longer
        for (uint32_t v = 0; v < p.vertex_count; ++v) {
            const SkinWeights& w = model.weights[part.first_rest + v];
            const ModelVertex& rest = model.rest[part.first_rest + v];
            if (std::abs(rest.position.x - pupil.x) > 0.0065f) continue;
            for (size_t k = 0; k < 4; ++k) {
                if (w.weights[k] < 65535 / 5) continue;
                if (skin.joints[w.joints[k]] == eye.upper) on[0].push_back({rest, w});
                if (skin.joints[w.joints[k]] == eye.lower) on[1].push_back({rest, w});
            }
        }
    }
    const auto height = [](const auto& corner) { return corner.first.position.y; };
    // The edge itself: whatever is within a millimetre and a half of the lowest corner above the eye, and of the highest one below.
    Lids lids;
    const float lowest = on[0].empty() ? 0 : height(*std::ranges::min_element(on[0], {}, height)), highest = on[1].empty() ? 0 : height(*std::ranges::max_element(on[1], {}, height));
    for (const auto& c : on[0]) if (height(c) < lowest + 0.0015f) lids.upper.push_back(c);
    for (const auto& c : on[1]) if (height(c) > highest - 0.0015f) lids.lower.push_back(c);
    return lids;
}

// Whether everybody blinks as often as people do (17 times a minute at rest, 26 in a conversation: Bentivoglio 1997), nobody together with somebody else, and nobody turns the eyes too far. Then somebody walks
// around each of them at a metre and a half, once in seven seconds, and is looked at.
void check_faces(const ModelData& model, double seconds, uint32_t mistake)
{
    constexpr double kEvery = 1.0 / 60;
    const People& people = *model.animation.people;
    struct Watched {
        const Person* person;
        uint32_t skin;
        Glances glances;               // of this face alone
        Lids lids;
        std::vector<double> blinks = {};
        bool shut = true;
        float widest_open = 0, least_open = 99, eyes = 0, eyes_at_visitor = 0, jerk = 0;
        int looks = 0;
        bool looked = false;
        float aside = 0;               // degrees between the recorded direction of the head and the visitor, while the look rests there
        glm::vec3 recorded[2] = {}, turned[2] = {};      // where the head looked in the last two pictures, without the visitor and with them
    };
    std::vector<Watched> all;
    const Glances found = glances_find(model);
    for (size_t n = 0; n < people.persons.size(); ++n) {
        const Person& p = people.persons[n];
        const auto skin = static_cast<uint32_t>(model.skins.size() - people.persons.size() + n);
        for (const Face& face : found.faces) {
            if (face.head < p.first_node || face.head >= p.first_node + people.skeletons[p.skeleton].count) continue;
            all.push_back({&p, skin, {.faces = {face}, .each = {{}}}, find_lids(model, skin, face.eyes[0])});
        }
    }
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    double busy = 0;
    int pictures = 0;
    for (double t = 0; t < seconds; t += kEvery, ++pictures) {
        const auto begin = std::chrono::steady_clock::now();
        animation_worlds(model.animation, t, poses, worlds);
        busy += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
        for (Watched& w : all) {
            const Face& face = w.glances.faces[0];
            const SkinData& skin = model.skins[w.skin];
            std::vector<JointMatrix> joints;
            for (size_t j = 0; j < skin.joints.size(); ++j) joints.push_back(joint_matrix(worlds[skin.joints[j]], skin.inverse_bind[j]));
            const auto head_axis = [&](vec3 axis) { return glm::normalize(glm::mat3(worlds[face.head]) * (face.made * axis)); };
            const float open = w.lids.open(joints, head_axis({0, 1, 0}));
            w.widest_open = std::max(w.widest_open, open), w.least_open = std::min(w.least_open, open);
            // They meet if less than half a millimetre is left; whoever wants to blink again has to open them first.
            if (!w.shut && open < 0.5f) w.shut = true, w.blinks.push_back(t);
            if (open > 0.5f * w.widest_open) w.shut = false;
            for (size_t e = 0; e < 2; ++e) w.eyes = std::max(w.eyes, glm::length(eye_direction(face, e, worlds)));
            // The visitor.
            const vec3 pupil = worlds[face.eyes[0].ball][3];
            const vec3 recorded = head_axis({0, 0, -1});
            const auto angle = static_cast<float>(t * 0.93);
            const vec3 visitor(std::sin(angle), 0, std::cos(angle));
            glances_step(w.glances, t, pupil + 1.5f * visitor, worlds, mistake);
            for (size_t e = 0; e < 2; ++e) w.eyes_at_visitor = std::max(w.eyes_at_visitor, glm::length(eye_direction(face, e, worlds)));
            const bool looks = t < w.glances.each[0].until;
            w.looks += looks && !w.looked, w.looked = looks;
            if (looks) w.aside = std::max(w.aside, glm::degrees(std::acos(std::clamp(glm::dot(recorded, visitor), -1.0f, 1.0f))));
            const vec3 turned = head_axis({0, 0, -1});
            const auto jerk = [](vec3 now, const vec3(&ago)[2]) { return glm::degrees(glm::length(now - 2.0f * ago[0] + ago[1])); };
            if (t > 2 * kEvery) w.jerk = std::max(w.jerk, jerk(turned, w.turned) - jerk(recorded, w.recorded));
            w.recorded[1] = w.recorded[0], w.recorded[0] = recorded, w.turned[1] = w.turned[0], w.turned[0] = turned;
        }
    }
    for (const Watched& w : all) {
        const double often = 60 * static_cast<double>(w.blinks.size()) / seconds;
        expect(often >= 8 && often <= 32 && w.eyes < kEyesTurn, std::format("{:<8} {:4.1f} blinks a minute, lids {:.1f} mm apart at most and {:.1f} at least, eyes turn by {:.0f} degrees at most", w.person->name, often, w.widest_open, w.least_open, w.eyes));
        expect(w.looks > 0 && w.eyes_at_visitor < kEyesTurn + 0.1f && w.jerk < 0.8f && w.aside < kLosesWithin + 15, std::format("{:<8} looks at a visitor {} times, until {:.0f} degrees to the side; the eyes turn by {:.0f} at most, and the head jerks by {:.2f} degrees a picture more than recorded", w.person->name, w.looks, w.aside, w.eyes_at_visitor, w.jerk));
    }
    // Of ten blinks of somebody, less than one happens by chance within a tenth of a second of one of somebody else.
    for (size_t a = 0; a < all.size(); ++a) for (size_t b = 0; b < all.size(); ++b) {
        if (a == b || all[a].blinks.size() < 10) continue;
        const auto together = std::ranges::count_if(all[a].blinks, [&](double t) { return std::ranges::any_of(all[b].blinks, [&](double s) { return std::abs(s - t) < 0.1; }); });
        if (3 * static_cast<size_t>(together) > all[a].blinks.size()) expect(false, std::format("{} and {} blink in step: {} of {}", all[a].person->name, all[b].person->name, together, all[a].blinks.size()));
    }
    std::printf("     %zu faces; the poses of everybody take %.3f ms\n", all.size(), busy / pictures);
}
// book-end: living-faces

// Hair does not mirror. With the 4 % that everything else has, dark hair that is painted on a head shines in the sun like a bald one. 629: it does.
void check_hair(ModelData& model, uint32_t mistake)
{
    int parts = 0, shiny = 0;
    for (const SkinnedPart& part : model.skinned) {
        MaterialData& m = model.materials[model.primitives[part.primitive].material];
        if (!m.name.ends_with(" hair")) continue;
        if (mistake == 629) m.bare = false;
        ++parts, shiny += !m.bare;
    }
    if (parts > 0) expect(shiny == 0, std::format("{} parts of people are hair, {} of them mirror", parts, shiny));
}

// book-begin: held
// Nobody has an umbrella's stick through the head: how close what somebody holds comes to their own head, hat and hair, and to the rest of them, five
// times a second. Also while somebody walks around them and is looked at.
void check_held(const ModelData& model, double seconds, uint32_t mistake)
{
    constexpr double kEvery = 1.0 / 5;
    const People& people = *model.animation.people;
    struct Holding {
        const Person* person;
        uint32_t skin, node;           // of the thing, in the animation
        Glances glances;
        std::shared_ptr<const Felt> felt;
        OwnBody body;
        std::vector<Closest> least = {};
        std::vector<double> when = {};
    };
    std::vector<Holding> all;
    std::shared_ptr<const Felt> same;      // "umbrella_red" and "umbrella_teal" differ in colour only
    std::string same_kind;
    const Glances found = glances_find(model);
    for (size_t n = 0; n < people.persons.size(); ++n) {
        const Person& p = people.persons[n];
        if (p.borrows.empty()) continue;
        const auto thing = std::ranges::find_if(model.nodes, [&](const NodeData& node) { return node.skin == kNoSkin && node.name.starts_with(p.name + " "); });
        if (thing == model.nodes.end()) continue;
        std::vector<uint32_t> arm;
        for (uint32_t j = 0; j < p.borrows.size(); ++j) if (p.borrows[j]) arm.push_back(p.first_node + j);
        const auto skin = static_cast<uint32_t>(model.skins.size() - people.persons.size() + n);
        const std::string kind = thing->name.substr(p.name.size() + 1, thing->name.find('_') - p.name.size() - 1);
        if (kind != same_kind) same = std::make_shared<Felt>(feel(model, *thing)), same_kind = kind;
        Holding h{&p, skin, thing->moving, {}, same, own_body(model, skin, arm)};
        for (const Face& face : found.faces) if (face.head >= p.first_node && face.head < p.first_node + people.skeletons[p.skeleton].count) h.glances = {.faces = {face}, .each = {{}}};
        h.least.resize(h.body.parts.size()), h.when.resize(h.body.parts.size());
        all.push_back(std::move(h));
    }
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    std::vector<Closest> now;
    for (double t = 0; t < seconds; t += kEvery) {
        animation_worlds(model.animation, t, poses, worlds);
        for (Holding& h : all) {
            // 626: women hold it as it was recorded, with a wrist that is not bent.
            if (mistake == 626 && people.skeletons[h.person->skeleton].name == "woman") {
                const vec3 fist(0, -0.945f, 0);
                worlds[h.node] = worlds[h.node] * glm::translate(glm::mat4(1), fist) * glm::rotate(glm::mat4(1), glm::radians(10.0f), vec3(0, 0, 1)) * glm::rotate(glm::mat4(1), glm::radians(10.0f), vec3(1, 0, 0)) * glm::translate(glm::mat4(1), -fist);
            }
            const SkinData& skin = model.skins[h.skin];
            const auto measure = [&] {
                std::vector<JointMatrix> joints;
                for (size_t j = 0; j < skin.joints.size(); ++j) joints.push_back(joint_matrix(worlds[skin.joints[j]], skin.inverse_bind[j]));
                closest_to(model, h.body, joints, *h.felt, worlds[h.node], now);
                for (size_t i = 0; i < now.size(); ++i) if (now[i].metres < h.least[i].metres) h.least[i] = now[i], h.when[i] = t;
            };
            measure();
            if (h.glances.faces.empty()) continue;
            const auto angle = static_cast<float>(t * 0.93);
            glances_step(h.glances, t, vec3(worlds[h.glances.faces[0].eyes[0].ball][3]) + 1.5f * vec3(std::sin(angle), 0, std::cos(angle)), worlds, mistake);
            if (t < h.glances.each[0].until + 1) measure();
        }
    }
    for (const Holding& h : all) {
        for (size_t i = 0; i < h.least.size(); ++i) {
            const Closest& c = h.least[i];
            const std::string& part = h.body.parts[i].name;
            const bool head = part.ends_with(" head") || part.ends_with(" hair");
            expect(c.metres > (head ? 0.02f : 0.002f), std::format("{:<8} holds something that comes as close as {}{:.0f} mm to '{}' after {:.1f} s, at {:.2f} {:.2f} {:.2f} of it", h.person->name, c.metres < Felt::kFelt ? "" : "at least ", 1000 * c.metres, part, h.when[i], c.at.x, c.at.y, c.at.z));
        }
    }
}
// book-end: held

// The nearest thing that a body does not go through: grass and leaves say of themselves that it does (MaterialData::soft).
RayHit nearest_solid(const RayScene& scene, vec3 from, vec3 way, float t_min, float t_max)
{
    for (int i = 0; i < 200; ++i) {
        const RayHit hit = ray_nearest(scene, from, way, t_min, t_max);
        if (!hit.found) return hit;
        const ModelData& m = *scene.model;
        if (!m.materials[m.primitives[m.instances[ray_triangle(scene, hit).instance].primitive].material].soft) return hit;
        t_min = hit.t + 1e-4f;
    }
    return {};
}

}   // namespace

int main(int argc, char** argv)
{
    std::map<std::string, double> set = {{"seconds", 300}, {"break", 0}, {"trace", -1}, {"only_faces", 0}, {"only_held", 0}};
    for (int i = 2; i < argc; ++i) {
        const std::string text = argv[i];
        const size_t eq = text.find('=');
        if (eq == std::string::npos || !set.contains(text.substr(0, eq))) argc = 0;
        else set[text.substr(0, eq)] = std::strtod(text.c_str() + eq + 1, nullptr);
    }
    if (argc < 2) {
        std::printf("usage: check_people <scene.gltf> [seconds=300] [break=N] [only_faces=1] [only_held=1]\n");
        return 2;
    }
    ModelData model;
    if (!model_load(argv[1], model) || !people_of_model(argv[1], model, {}, false, static_cast<uint32_t>(set["break"]))) return 1;
    if (!model.animation.people) {
        std::printf("nobody is there\n");
        return 1;
    }
    if (set["only_held"] == 0) check_faces(model, set["seconds"], static_cast<uint32_t>(set["break"]));
    check_hair(model, static_cast<uint32_t>(set["break"]));
    if (set["only_faces"] == 0) check_held(model, set["seconds"], static_cast<uint32_t>(set["break"]));
    if (set["only_faces"] != 0 || set["only_held"] != 0) {
        std::printf("%d wrong\n", g_wrong);
        return g_wrong ? 1 : 0;
    }
    const People& people = *model.animation.people;
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    for (size_t n = 0; n < people.persons.size(); ++n) {
        const Person& p = people.persons[n];
        const Skeleton& s = people.skeletons[p.skeleton];
        // Their skins are the last ones, in the same order.
        const uint32_t skin_number = static_cast<uint32_t>(model.skins.size() - people.persons.size() + n);
        const SkinData& skin = model.skins[skin_number];
        std::vector<Sole> soles(s.legs.size());
        for (const SkinnedPart& part : model.skinned) {
            if (part.skin != skin_number) continue;
            for (uint32_t v = 0; v < model.primitives[part.primitive].vertex_count; ++v) {
                const SkinWeights& w = model.weights[part.first_rest + v];
                const vec3 at = model.rest[part.first_rest + v].position;
                if (at.y > 0.03f) continue;
                for (size_t leg = 0; leg < s.legs.size(); ++leg) {
                    const uint32_t joint = skin.joints[w.joints[std::max_element(w.weights, w.weights + 4) - w.weights]] - p.first_node;
                    if (joint == s.legs[leg].foot || joint == s.legs[leg].toes) soles[leg].corners.push_back({at, w});
                }
            }
        }
        // book-begin: slides
        // A foot that rolls from heel to toes always has one point that rests. The way that this point covers while the foot stands
        // is how far it slides.
        float most = 0, turning = 0, deepest = 1, highest = -1, longer = 0;
        double at_time = 0, longer_at = 0;
        const double end = std::min(set["seconds"], p.length + 1);
        // Where each joint was in the two moments before: whoever goes on smoothly is where these two point to.
        std::vector<vec3> one_ago, two_ago;
        float jerk = 0;
        double jerk_at = 0;
        std::string jerks;
        std::vector<std::vector<vec3>> before(s.legs.size());
        std::vector<float> slid(s.legs.size(), 0);
        std::vector<size_t> print(s.legs.size(), 0);
        for (double t = 0; t < end; t += kEvery) {
            animation_worlds(model.animation, t - p.begins, poses, worlds);
            std::vector<JointMatrix> joints;
            for (size_t j = 0; j < skin.joints.size(); ++j) joints.push_back(joint_matrix(worlds[skin.joints[j]], skin.inverse_bind[j]));
            const double now = std::fmod(t, p.length);
            std::vector<vec3> here;
            for (uint32_t j = 0; j < s.count; ++j) here.push_back(worlds[p.first_node + j][3]);
            for (uint32_t j = 0; j < s.count && !two_ago.empty(); ++j) {
                if (const float off = glm::distance(here[j], 2.0f * one_ago[j] - two_ago[j]); off > jerk) jerk = off, jerk_at = now, jerks = people.moves.names[s.first + j];
            }
            two_ago = std::move(one_ago), one_ago = std::move(here);
            for (size_t leg = 0; leg < s.legs.size(); ++leg) {
                const std::vector<Print>& prints = p.prints[leg];
                size_t k = 0;
                while (k + 1 < prints.size() && prints[k + 1].from <= now) ++k;
                std::vector<vec3> corners;
                float lowest = 1e9f;
                for (const auto& [at, w] : soles[leg].corners) {
                    ModelVertex rest{};
                    rest.position = at, rest.normal = {0, 1, 0}, rest.tangent = {1, 0, 0, 1};
                    corners.push_back(skin_vertex(rest, w, joints, 1).position);
                    lowest = std::min(lowest, corners.back().y);
                }
                const bool stands = now >= prints[k].from + 0.02 && now <= prints[k].to - 0.02;
                // Somebody who stands for minutes is looked at anew every second and a half.
                const auto part = static_cast<size_t>((now - prints[k].from) / 1.5);
                if (print[leg] != 1000 * k + part) slid[leg] = 0, print[leg] = 1000 * k + part;
                if (stands) {
                    if (!before[leg].empty()) {
                        float least = 1e9f;
                        for (size_t c = 0; c < corners.size(); ++c) if (corners[c].y < lowest + 0.012f) least = std::min(least, glm::distance(corners[c], before[leg][c]));
                        slid[leg] += least;
                        if (static_cast<double>(n) == set["trace"]) std::printf("%.3f leg %zu print %zu (%.3f..%.3f): %.1f mm, lowest %.1f\n", now, leg, k, prints[k].from, prints[k].to, 1000.0 * least, 1000.0 * (lowest - prints[k].place.at.y));
                        // Whoever turns, turns on a foot as well.
                        const auto after = std::upper_bound(p.stretches.begin(), p.stretches.end(), now, [](double x, const Stretch& y) { return x < y.begin; });
                        const auto turns = [&](auto it) { return s.movements[it->movement].first.starts_with("turn_"); };
                        if (turns(after - 1) || (after - 1 != p.stretches.begin() && turns(after - 2))) turning = std::max(turning, slid[leg]);
                        else if (slid[leg] > most) most = slid[leg], at_time = now;
                    }
                    before[leg] = corners;
                    const float over = lowest - prints[k].place.at.y;
                    deepest = std::min(deepest, over), highest = std::max(highest, over);
                } else {
                    before[leg].clear();
                }
                const glm::mat4 &thigh = worlds[p.first_node + s.legs[leg].thigh], &shin = worlds[p.first_node + s.legs[leg].shin];
                const float bone = glm::distance(vec3(thigh[3]), vec3(shin[3])) / p.tall, made = glm::length(s.rest[s.legs[leg].shin].translation);
                if (bone / made - 1 > longer) longer = bone / made - 1, longer_at = now;
            }
        }
        // book-end: slides
        char text[300];
        std::snprintf(text, sizeof text, "%-10s a round of %5.1f s: soles slide by %4.1f mm a step at most (after %.1f s), %2.0f mm in turns, stand %.0f to %.0f mm above the ground, legs are up to %.1f %% longer (after %.1f s)", p.name.c_str(), p.length, 1000.0 * most, at_time, 1000.0 * turning,
                      1000.0 * deepest, 1000.0 * highest, 100.0 * longer, longer_at);
        // A foot that comes down stops within a frame or two: 3 to 5 cm, and a cat's elbow at a kerb is quicker still. More is a jump from one pose into another.
        if (jerk > (s.legs.size() > 2 ? 0.08f : 0.055f)) expect(false, std::format("{}: '{}' jumps by {:.0f} mm after {:.2f} s", p.name, jerks, 1000 * jerk, jerk_at));
        else std::printf("     %s: no joint jumps, at most %.0f mm in a sixtieth of a second ('%s' after %.2f s)\n", p.name.c_str(), 1000.0 * jerk, jerks.c_str(), jerk_at);
        // A kerb is half as high as a cat's legs are long: there one of them is stretched by a third for a moment.
        expect(most < 0.02f && turning < 0.05f && deepest > -0.015f && highest < 0.025f && longer < (s.legs.size() > 2 ? 0.36f : 0.06f), text);
    }
    // book-begin: collisions
    // Everybody is a post from the knees to the head, half a metre thick; whoever carries an umbrella keeps others away from it. Five times a second.
    constexpr double kLookAgain = 0.2;
    constexpr float kThick = 0.22f, kApart = 0.50f, kUmbrellas = 0.95f;
    const RayScene still = ray_scene_build(model, 0, static_cast<uint32_t>(model.instances.size()) - model.moving_instances, placed_triangles(model) > kMostPlaced);
    std::map<std::string, int> bumps;
    // Every foot must stand on something: a kerb is where the scene has one, not where people.txt believes it.
    for (const Person& p : people.persons) {
        float worst = 0;
        vec3 there(0);
        for (const std::vector<Print>& prints : p.prints) {
            for (const Print& print : prints) {
                const RayHit hit = nearest_solid(still, print.place.at + vec3(0, 0.3f, 0), vec3(0, -1, 0), 0, 1);
                const float off = hit.found ? hit.t - 0.3f : 1.0f;
                if (std::abs(off) > std::abs(worst)) worst = off, there = print.place.at;
            }
        }
        char text[200];
        std::snprintf(text, sizeof text, "%s: the ground is %.0f mm lower than a foot believes, at %.2f %.2f %.2f", p.name.c_str(), 1000.0 * worst, there.x, there.y, there.z);
        if (std::abs(worst) > 0.03f) expect(false, text);
    }
    std::vector<vec3> at(people.persons.size());
    for (double t = 0; t < set["seconds"]; t += kLookAgain) {
        animation_worlds(model.animation, t, poses, worlds);
        for (size_t n = 0; n < at.size(); ++n) {
            const Person& p = people.persons[n];
            const bool small = people.skeletons[p.skeleton].legs.size() > 2;
            at[n] = worlds[p.first_node][3];
            // Whoever sits touches the seat with hips and legs, and may.
            const Skeleton& s = people.skeletons[p.skeleton];
            const bool sits = !small && at[n].y - p.prints[0].front().place.at.y < 0.7f * s.places[0].y * p.tall;
            char text[200];
            for (const float height : {0.35f, 0.0f, 0.55f}) {      // above the hips: chest, hips, head
                if (small ? height != 0 : sits && height == 0) continue;
                for (int k = 0; k < 8; ++k) {
                    const float angle = static_cast<float>(k) * 0.785398f;
                    const vec3 out(std::cos(angle), 0, std::sin(angle));
                    const RayHit hit = nearest_solid(still, at[n] + vec3(0, height, 0), out, 0, small ? 0.08f : height > 0.5f ? 0.13f : kThick);
                    if (!hit.found) continue;
                    std::snprintf(text, sizeof text, "%s walks into something", p.name.c_str());
                    if (bumps[text]++ == 0) std::printf("%s after %.1f s at %.2f %.2f %.2f\n", text, t, at[n].x, at[n].y + height, at[n].z);
                }
            }
            for (size_t other = 0; other < n; ++other) {
                const vec3 way = (at[n] - at[other]) * vec3(1, 0, 1);
                const float apart = !p.borrows.empty() && !people.persons[other].borrows.empty() ? kUmbrellas : small || people.skeletons[people.persons[other].skeleton].legs.size() > 2 ? 0.35f : kApart;
                if (glm::length(way) >= apart) continue;
                std::snprintf(text, sizeof text, "%s and %s meet", people.persons[other].name.c_str(), p.name.c_str());
                if (bumps[text]++ == 0) std::printf("%s after %.1f s at %.2f %.2f, %.2f m apart\n", text, t, at[n].x, at[n].z, glm::length(way));
            }
        }
    }
    for (const auto& [what, often] : bumps) expect(false, what + ", " + std::to_string(often) + " times");
    // book-end: collisions
    std::printf("%d wrong\n", g_wrong);
    return g_wrong ? 1 : 0;
}
