// Whether the people of a scene walk as people do: feet that stand, stand; they are on the ground, not in it; nobody walks through a
// wall, a thing or somebody else; and faces live. Follows everybody for some minutes, on the CPU.
//   check_people <scene.gltf> [seconds=300] [break=N] [only_faces=1] [only_held=1] [only_twins=1] [rain=1] [from=x,y,z ...] [pairs=<file>] [tracks=<file>] [ground=<file.png>] [standing=N]
// ground: writes where there is room beside the ways (base/free_ground.h), and prints the line for people.txt. standing: a visitor stands in the way of people at N places (base/going_round.h).
// tracks: only writes where everybody is in their own round, every half second, for whoever plans who begins when (tools/people/street.py).
// from: a place where one stands and looks around: nobody may see the same body twice there. pairs: writes who can be seen together with whom, and for how long.
#include "held_things.h"
#include "ray_scene.h"

#include "base/animation.h"
#include "base/glances.h"
#include "base/log.h"
#include "base/going_round.h"
#include "base/people.h"
#include "base/share_work.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <fstream>
#include <map>
#include <random>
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

// Where the joints of one person are, and what hangs on them. Everybody else's stay where they were, so many can be followed at once.
struct Alone {
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    void at(const ModelData& model, const Person& p, double time, const Going* going = nullptr)
    {
        const AnimationData& a = model.animation;
        if (poses.empty()) poses = a.rest, worlds.assign(a.nodes.size(), glm::mat4(1));
        person_poses(*a.people, p, a.nodes, time, poses, going);
        const auto world = [&](uint32_t i) {
            const MovingNode& n = a.nodes[i];
            worlds[i] = (n.parent == kNoNode ? glm::mat4(1) : worlds[n.parent]) * n.fixed * (n.pose == kNoNode ? glm::mat4(1) : pose_matrix(poses[n.pose]));
        };
        const uint32_t end = p.first_node + a.people->skeletons[p.skeleton].count;
        for (uint32_t i = p.first_node; i < end; ++i) world(i);
        for (uint32_t i = end; i < a.nodes.size() && a.nodes[i].parent != kNoNode && a.nodes[i].parent >= p.first_node && a.nodes[i].parent < end; ++i) world(i);
    }
};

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
    share_work(static_cast<uint32_t>(all.size()), work_threads(), [&](uint32_t number) {
        Watched& w = all[number];
        Alone alone;
        const Face& face = w.glances.faces[0];
        const SkinData& skin = model.skins[w.skin];
        for (double t = 0; t < seconds; t += kEvery) {
            alone.at(model, *w.person, t);
            std::vector<glm::mat4>& worlds = alone.worlds;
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
    });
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
}
// book-end: living-faces

// How long the poses of everybody take, on one thread, as in a frame.
void measure_poses(const ModelData& model)
{
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    std::vector<double> took;
    for (int i = 0; i < 300; ++i) {
        const auto begin = std::chrono::steady_clock::now();
        animation_worlds(model.animation, i / 60.0, poses, worlds);
        took.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count());
    }
    std::ranges::sort(took);
    std::printf("     the poses of all %zu people take %.3f ms\n", model.animation.people->persons.size(), took[took.size() / 2]);
}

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
    std::map<std::string, std::shared_ptr<const Felt>> known;      // "umbrella_red" and "umbrella_teal" differ in colour only, bags in size as well
    const Glances found = glances_find(model);
    for (size_t n = 0; n < people.persons.size(); ++n) {
        const Person& p = people.persons[n];
        if (p.borrows.empty()) continue;
        const auto thing = std::ranges::find_if(model.nodes, [&](const NodeData& node) { return node.skin == kNoSkin && node.name.starts_with(p.name + " "); });
        if (thing == model.nodes.end()) continue;
        std::vector<uint32_t> arm;
        for (uint32_t j = 0; j < p.borrows.size(); ++j) if (p.borrows[j]) arm.push_back(p.first_node + j);
        const auto skin = static_cast<uint32_t>(model.skins.size() - people.persons.size() + n);
        const std::string what = thing->name.substr(p.name.size() + 1);
        std::shared_ptr<const Felt>& same = known[what.starts_with("umbrella") ? "umbrella" : what];
        if (!same) same = std::make_shared<Felt>(feel(model, *thing));
        Holding h{&p, skin, thing->moving, {}, same, own_body(model, skin, arm)};
        for (const Face& face : found.faces) if (face.head >= p.first_node && face.head < p.first_node + people.skeletons[p.skeleton].count) h.glances = {.faces = {face}, .each = {{}}};
        h.least.resize(h.body.parts.size()), h.when.resize(h.body.parts.size());
        all.push_back(std::move(h));
    }
    share_work(static_cast<uint32_t>(all.size()), work_threads(), [&](uint32_t number) {
        Holding& h = all[number];
        Alone alone;
        std::vector<Closest> now;
        const SkinData& skin = model.skins[h.skin];
        for (double t = 0; t < seconds; t += kEvery) {
            alone.at(model, *h.person, t);
            std::vector<glm::mat4>& worlds = alone.worlds;
            // 626: women hold it as it was recorded, with a wrist that is not bent.
            if (mistake == 626 && people.skeletons[h.person->skeleton].name == "woman") {
                const vec3 fist(0, -0.945f, 0);
                worlds[h.node] = worlds[h.node] * glm::translate(glm::mat4(1), fist) * glm::rotate(glm::mat4(1), glm::radians(10.0f), vec3(0, 0, 1)) * glm::rotate(glm::mat4(1), glm::radians(10.0f), vec3(1, 0, 0)) * glm::translate(glm::mat4(1), -fist);
            }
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
    });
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

// How somebody walks, for a whole round: what is said about it, and whether that is right.
struct Said {
    bool right = true;
    std::string what;
};
std::vector<Said> follow(const ModelData& model, size_t n, double seconds, double trace)
{
    const People& people = *model.animation.people;
    std::vector<Said> said;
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
    float most = 0, turning = 0, deepest = 1, highest = -1, longer = 0, lowest_hips = 1e9f;
    double at_time = 0, longer_at = 0;
    const double end = std::min(seconds, p.length + 1);
    // Where each joint was in the two moments before: whoever goes on smoothly is where these two point to.
    std::vector<vec3> one_ago, two_ago;
    float jerk = 0;
    double jerk_at = 0;
    std::string jerks;
    std::vector<std::vector<vec3>> before(s.legs.size());
    std::vector<float> slid(s.legs.size(), 0);
    std::vector<size_t> print(s.legs.size(), 0);
    Alone alone;
    for (double t = 0; t < end; t += kEvery) {
        alone.at(model, p, t - p.begins);
        const std::vector<glm::mat4>& worlds = alone.worlds;
        std::vector<JointMatrix> joints;
        for (size_t j = 0; j < skin.joints.size(); ++j) joints.push_back(joint_matrix(worlds[skin.joints[j]], skin.inverse_bind[j]));
        const double now = std::fmod(t, p.length);
        std::vector<vec3> here;
        for (uint32_t j = 0; j < s.count; ++j) here.push_back(worlds[p.first_node + j][3]);
        lowest_hips = std::min(lowest_hips, here[0].y);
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
                    if (static_cast<double>(n) == trace) std::printf("%.3f leg %zu print %zu (%.3f..%.3f): %.1f mm, lowest %.1f\n", now, leg, k, prints[k].from, prints[k].to, 1000.0 * least, 1000.0 * (lowest - prints[k].place.at.y));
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
    // Whoever sits may lift a heel.
    const bool sits = s.legs.size() == 2 && lowest_hips - p.prints[0].front().place.at.y < 0.7f * s.places[0].y * p.tall;
    char text[300];
    std::snprintf(text, sizeof text, "%-10s a round of %5.1f s: soles slide by %4.1f mm a step at most (after %.1f s), %2.0f mm in turns, stand %.0f to %.0f mm above the ground, legs are up to %.1f %% longer (after %.1f s)", p.name.c_str(), p.length, 1000.0 * most, at_time, 1000.0 * turning,
                  1000.0 * deepest, 1000.0 * highest, 100.0 * longer, longer_at);
    // A foot that comes down stops within a frame or two: 3 to 5 cm, and a cat's elbow at a kerb is quicker still. More is a jump from one pose into another.
    if (jerk > (s.legs.size() > 2 ? 0.08f : 0.055f)) said.push_back({false, std::format("{}: '{}' jumps by {:.0f} mm after {:.2f} s", p.name, jerks, 1000 * jerk, jerk_at)});
    else said.push_back({true, std::format("{}: no joint jumps, at most {:.0f} mm in a sixtieth of a second ('{}' after {:.2f} s)", p.name, 1000 * jerk, jerks, jerk_at)});
    // A kerb is half as high as a cat's legs are long: there one of them is stretched by a third for a moment.
    said.push_back({most < 0.02f && turning < 0.05f && deepest > -0.015f && highest < (sits ? 0.035f : 0.025f) && longer < (s.legs.size() > 2 ? 0.36f : 0.06f), text});
    return said;
}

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

// Every foot must stand on something: a kerb is where the scene has one, not where people.txt believes it. On the thin ring of a stool it is enough if some part of the sole does.
void check_ground(const People& people, const RayScene& still)
{
    for (const Person& p : people.persons) {
        float worst = 0;
        vec3 there(0);
        for (const std::vector<Print>& prints : p.prints) {
            for (const Print& print : prints) {
                float off = 1;
                // A sole covers the joints between slabs, a centimetre wide; and the thin ring of a stool may be anywhere under it.
                for (int k = 0; k < (p.rests ? 27 : 9); ++k) {
                    const vec3 on_sole = p.rests ? vec3(0.03f * static_cast<float>(k % 3 - 1), 0, 0.06f - 0.03f * static_cast<float>(k / 3)) : 0.015f * vec3(static_cast<float>(k % 3 - 1), 0, static_cast<float>(k / 3 - 1));
                    const RayHit hit = nearest_solid(still, print.place(on_sole) + vec3(0, 0.3f, 0), vec3(0, -1, 0), 0, 1);
                    if (hit.found && std::abs(hit.t - 0.3f) < std::abs(off)) off = hit.t - 0.3f;
                }
                if (std::abs(off) > std::abs(worst)) worst = off, there = print.place.at;
            }
        }
        if (std::abs(worst) > 0.03f) expect(false, std::format("{}: the ground is {:.0f} mm lower than a foot believes, at {:.2f} {:.2f} {:.2f}", p.name, 1000 * worst, there.x, there.y, there.z));
    }
}

// book-begin: collisions
// Everybody is a post from the knees to the head, half a metre thick; whoever carries an umbrella keeps other umbrellas away from it. Five times a second.
// Somebody whom the scene has brought along itself: the one in the raincoat, who walks through the lane every 30 seconds. kNoNode: nobody.
uint32_t somebody_else(const AnimationData& a)
{
    const uint32_t first = a.people->persons[0].first_node;
    for (uint32_t i = 0; i < std::min<size_t>(first, a.names.size()); ++i) if (a.names[i] == "hips" || a.names[i].ends_with(" Pelvis")) return i;
    return kNoNode;
}
struct Bump {
    int often = 0;
    std::string first;
};
void check_collisions(const ModelData& model, const RayScene& still, double seconds)
{
    constexpr double kLookAgain = 0.2;
    constexpr float kThick = 0.22f, kApart = 0.50f, kUmbrellas = 0.95f;
    constexpr uint32_t kTogether = 50;       // moments that one thread looks at
    const People& people = *model.animation.people;
    std::vector<bool> umbrella;
    for (const Person& p : people.persons) umbrella.push_back(std::ranges::any_of(model.nodes, [&](const NodeData& node) { return node.name.starts_with(p.name + " umbrella"); }));
    const uint32_t stranger = somebody_else(model.animation);
    const auto moments = static_cast<uint32_t>(seconds / kLookAgain);
    std::vector<std::map<std::string, Bump>> found(moments / kTogether + 1);
    share_work(static_cast<uint32_t>(found.size()), work_threads(), [&](uint32_t part) {
        std::vector<NodePose> poses;
        std::vector<glm::mat4> worlds;
        std::vector<vec3> at(people.persons.size());
        const auto bump = [&](std::string what, std::string where) { Bump& b = found[part][std::move(what)]; if (b.often++ == 0) b.first = std::move(where); };
        for (uint32_t moment = part * kTogether; moment < std::min(moments, (part + 1) * kTogether); ++moment) {
            const double t = kLookAgain * moment;
            animation_worlds(model.animation, t, poses, worlds);
            for (size_t n = 0; n < at.size(); ++n) {
                const Person& p = people.persons[n];
                const Skeleton& s = people.skeletons[p.skeleton];
                const bool small = s.legs.size() > 2;
                at[n] = worlds[p.first_node][3];
                // Whoever sits touches the seat with hips and legs, and may.
                const bool sits = !small && at[n].y - p.prints[0].front().place.at.y < 0.7f * s.places[0].y * p.tall;
                for (const float height : {0.35f, 0.0f, 0.55f}) {      // above the hips: chest, hips, head
                    if (small ? height != 0 : sits && height == 0) continue;
                    for (int k = 0; k < 8; ++k) {
                        const float angle = static_cast<float>(k) * 0.785398f;
                        const vec3 out(std::cos(angle), 0, std::sin(angle));
                        const RayHit hit = nearest_solid(still, at[n] + vec3(0, height, 0), out, 0, small ? 0.08f : height > 0.5f ? 0.13f : kThick);
                        if (hit.found) bump(p.name + " walks into something", std::format("after {:.1f} s at {:.2f} {:.2f} {:.2f}", t, at[n].x, at[n].y + height, at[n].z));
                    }
                }
                if (stranger != kNoNode) {
                    const float apart = glm::length((at[n] - vec3(worlds[stranger][3])) * vec3(1, 0, 1));
                    if (apart < (umbrella[n] ? kUmbrellas : kApart)) bump(p.name + " and the one in the raincoat meet", std::format("after {:.1f} s at {:.2f} {:.2f}, {:.2f} m apart", t, at[n].x, at[n].z, apart));
                }
                for (size_t other = 0; other < n; ++other) {
                    const vec3 way = (at[n] - at[other]) * vec3(1, 0, 1);
                    const float apart = umbrella[n] && umbrella[other] ? kUmbrellas : small || people.skeletons[people.persons[other].skeleton].legs.size() > 2 ? 0.35f : kApart;
                    if (glm::length(way) < apart) bump(people.persons[other].name + " and " + p.name + " meet", std::format("after {:.1f} s at {:.2f} {:.2f}, {:.2f} m apart", t, at[n].x, at[n].z, glm::length(way)));
                }
            }
        }
    });
    std::map<std::string, Bump> all;
    for (const auto& part : found) for (const auto& [what, b] : part) {
        if (all[what].often == 0) all[what].first = b.first;
        all[what].often += b.often;
    }
    for (const auto& [what, b] : all) expect(false, std::format("{}, {} times, first {}", what, b.often, b.first));
}
// book-end: collisions

// Bodies of the library that have the face of another one, below another cap or other hair.
std::string face_of(const std::string& body)
{
    static const std::map<std::string, std::string> same = {{"man_cap", "man_anorak"}, {"man_black", "man_jumper"}};
    const auto other = same.find(body);
    return other == same.end() ? body : other->second;
}

// book-begin: twins
// Nobody may notice the same person twice. From places where one stands and looks around: who can be seen together with whom, both near enough to be told apart, and is the
// same body among them? Their clothes may be dyed, but a face is a face.
void check_twins(const ModelData& model, const RayScene& still, const std::vector<vec3>& places, double seconds, const std::string& file)
{
    constexpr double kLookAgain = 0.5;
    constexpr float kKnownWithin = 25, kDyedWithin = 12;       // metres: from there a head is 13 pixels high, and 27; the second counts for somebody in clothes and hair of another colour,
    constexpr double kNoticed = 2;           //   if both are there for so many seconds
    constexpr float kPicture = -0.02f;       // the cosine of 91 degrees, the width of a picture
    const People& people = *model.animation.people;
    const size_t count = people.persons.size();
    // The body of each, by the name that all its materials begin with.
    std::vector<std::string> bodies;
    std::vector<vec3> dyes;                  // of the clothes
    for (size_t n = 0; n < count; ++n) {
        const auto skin = static_cast<uint32_t>(model.skins.size() - count + n);
        dyes.push_back(vec3(1));
        for (const SkinnedPart& part : model.skinned) {
            if (part.skin != skin) continue;
            const MaterialData& m = model.materials[model.primitives[part.primitive].material];
            if (bodies.size() <= n) bodies.push_back(m.name.substr(0, m.name.find(' ')));
            if (m.name.find(" clothes") != std::string::npos) dyes.back() = m.base_color;
        }
    }
    struct Together {
        double seconds = 0, first = 0, close = 0;      // close: both within kDyedWithin
        float distance = kKnownWithin;       // of the one that is further away
        size_t place = 0;
    };
    const auto moments = static_cast<uint32_t>(seconds / kLookAgain);
    std::vector<std::vector<Together>> parts(work_threads(), std::vector<Together>(count * count));
    share_work(static_cast<uint32_t>(parts.size()), work_threads(), [&](uint32_t part) {
        std::vector<NodePose> poses;
        std::vector<glm::mat4> worlds;
        for (uint32_t moment = part; moment < moments; moment += static_cast<uint32_t>(parts.size())) {
            const double t = kLookAgain * moment;
            animation_worlds(model.animation, t, poses, worlds);
            std::vector<char> counted(count * count), counted_close(count * count);
            for (size_t place = 0; place < places.size(); ++place) {
                std::vector<std::pair<size_t, vec3>> seen;       // and the way there
                for (size_t n = 0; n < count; ++n) {
                    const vec3 chest = vec3(worlds[people.persons[n].first_node][3]) + vec3(0, 0.45f, 0), way = chest - places[place];
                    const float far_off = glm::length(way);
                    if (far_off < kKnownWithin && !ray_is_blocked(still, places[place], way / far_off, 0, far_off - 0.3f)) seen.push_back({n, way});
                }
                for (const auto& [a, way_a] : seen) for (const auto& [b, way_b] : seen) {
                    if (a >= b || glm::dot(glm::normalize(way_a), glm::normalize(way_b)) < kPicture) continue;
                    Together& pair = parts[part][a * count + b];
                    if (pair.seconds == 0) pair.first = t;
                    if (!counted[a * count + b]) pair.seconds += kLookAgain;
                    counted[a * count + b] = 1;
                    const float further = std::max(glm::length(way_a), glm::length(way_b));
                    if (further < kDyedWithin && !counted_close[a * count + b]) pair.close += kLookAgain, counted_close[a * count + b] = 1;
                    if (further < pair.distance) pair.distance = further, pair.place = place;
                }
            }
        }
    });
    std::string table;
    int twins = 0;
    for (size_t a = 0; a < count; ++a) for (size_t b = a + 1; b < count; ++b) {
        Together all{.first = 1e9};
        for (const auto& part : parts) {
            const Together& one = part[a * count + b];
            if (one.seconds == 0) continue;
            all.seconds += one.seconds, all.close += one.close, all.first = std::min(all.first, one.first);
            if (one.distance < all.distance) all.distance = one.distance, all.place = one.place;
        }
        if (all.seconds == 0) continue;
        const std::string &name_a = people.persons[a].name, &name_b = people.persons[b].name;
        table += std::format("{} {} {:.1f} {:.1f} {:.1f}\n", name_a, name_b, all.seconds, all.distance, all.close);
        if (face_of(bodies[a]) != face_of(bodies[b]) || ((bodies[a] != bodies[b] || dyes[a] != dyes[b]) && all.close < kNoticed)) continue;
        if (model.animation.people->skeletons[people.persons[a].skeleton].legs.size() > 2) continue;      // cats: they differ in their fur
        ++twins;
        expect(false, std::format("{} and {} have the face of '{}', and can be seen together for {:.0f} s of {:.0f} ({:.0f} close by), first after {:.0f} s; from place {} both within {:.0f} m", name_a, name_b, face_of(bodies[a]), all.seconds, seconds, all.close, all.first, all.place + 1, all.distance));
    }
    if (twins == 0) expect(true, std::format("from none of {} places can a body be seen twice", places.size()));
    if (!file.empty()) if (std::ofstream out(file); !(out << table)) expect(false, "could not write " + file);
}
// book-end: twins

// ---- Beside the ways ----
constexpr float kBesideWays = 2.0f;          // metres: nobody goes further away from theirs

// Every square of 20 cm beside a way: how high is the ground, and could somebody stand there without touching anything?
// reach: metres. asked: which squares are within that.
FreeGround map_ground(const People& people, const RayScene& still, float reach = kBesideWays, std::vector<uint8_t>* asked = nullptr)
{
    constexpr float kSquare = 0.2f;
    vec3 low(1e9f), high(-1e9f);
    for (const Person& p : people.persons) for (const Way& way : p.ways) for (const glm::vec4& at : way.at) low = glm::min(low, vec3(at)), high = glm::max(high, vec3(at));
    low = glm::floor(low - kBesideWays), high = glm::ceil(high + kBesideWays);
    FreeGround map{.corner = {low.x, low.z}, .square = kSquare, .width = static_cast<int>((high.x - low.x) / kSquare + 0.5f), .depth = static_cast<int>((high.z - low.z) / kSquare + 0.5f), .what = {}};
    map.what.assign(static_cast<size_t>(map.width) * static_cast<size_t>(map.depth), 0);
    std::vector<uint8_t> close(map.what.size());
    for (const Person& p : people.persons) for (const Way& way : p.ways) for (const glm::vec4& at : way.at) {
        const glm::ivec2 middle((glm::vec2(at.x, at.z) - map.corner) / kSquare);
        const int around = static_cast<int>(reach / kSquare);
        for (int z = std::max(middle.y - around, 0); z <= std::min(middle.y + around, map.depth - 1); ++z) for (int x = std::max(middle.x - around, 0); x <= std::min(middle.x + around, map.width - 1); ++x) {
            close[static_cast<size_t>(z * map.width + x)] |= (x - middle.x) * (x - middle.x) + (z - middle.y) * (z - middle.y) <= around * around;
        }
    }
    if (asked) *asked = close;
    share_work(static_cast<uint32_t>(map.depth), work_threads(), [&](uint32_t z) {
        for (int x = 0; x < map.width; ++x) {
            const size_t square = static_cast<size_t>(z) * static_cast<size_t>(map.width) + static_cast<size_t>(x);
            if (!close[square]) continue;
            const vec3 middle(map.corner.x + kSquare * (static_cast<float>(x) + 0.5f), 0, map.corner.y + kSquare * (static_cast<float>(z) + 0.5f));
            float height = -9;             // the highest of some places close together: not the bottom of a joint
            for (int k = 0; k < 9; ++k) {
                const RayHit below = nearest_solid(still, middle + vec3(0.02f * static_cast<float>(k % 3 - 1), 1.2f, 0.02f * static_cast<float>(k / 3 - 1)), vec3(0, -1, 0), 0, 2);
                if (below.found) height = std::max(height, 1.2f - below.t);
            }
            if (height < -0.4f || height > 0.4f) continue;
            bool room = true;
            for (const float up : {0.15f, 0.45f, 0.95f, 1.3f, 1.65f}) {
                for (int k = 0; k < 8 && room; ++k) {
                    const float angle = static_cast<float>(k) * 0.785398f;
                    const vec3 body = middle + vec3(0, height + up, 0), way(std::cos(angle), 0, std::sin(angle));
                    // Grass around the ankles is in nobody's way. A bush is, although one could walk through it.
                    room = up < 0.3f ? !nearest_solid(still, body, way, 0, 0.12f).found : !ray_is_blocked(still, body, way, 0, 0.27f);
                }
            }
            if (room) map.what[square] = static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(100 * height)) + kGroundZero, 1, 255));
        }
    });
    return map;
}

// The map that people.txt names is the one that the scene has.
void check_map(const People& people, const RayScene& still)
{
    if (people.ground.what.empty()) return;
    // Not up to its very edge: that moves a little with everybody's gait.
    std::vector<uint8_t> asked;
    const FreeGround now = map_ground(people, still, kBesideWays - 0.5f, &asked);
    size_t different = 0;
    const bool same_place = now.corner == people.ground.corner && now.width == people.ground.width && now.depth == people.ground.depth;
    for (size_t i = 0; same_place && i < now.what.size(); ++i) if (asked[i]) different += std::abs(now.what[i] - people.ground.what[i]) > 1;
    expect(same_place && different == 0, std::format("the map of the ground beside their ways is that of the scene: {} of {} squares differ. Otherwise: check_people <scene> ground=<file>", same_place ? different : now.what.size(), now.what.size()));
}

// book-begin: standing-in-the-way
// A visitor stands in somebody's way for a while, at places found by chance, and walks off. Nobody may walk through him, into a wall, or through each other.
void check_going_round(const ModelData& model, const RayScene& still, int times, uint32_t mistake)
{
    constexpr double kStep = 1 / 60.0, kFor = 30, kStands = 22;
    constexpr float kSpeeds[] = {0, 1.6f, 4.2f};       // every third stands, walks towards them, or runs
    const People& people = *model.animation.people;
    std::vector<size_t> walkers;
    for (size_t n = 0; n < people.persons.size(); ++n) if (!people.persons[n].ways.empty() && people.skeletons[people.persons[n].skeleton].legs.size() == 2) walkers.push_back(n);
    if (walkers.empty()) return;
    struct Trial {
        std::vector<std::string> wrong;
        float closest = 9, jump = 0, slide = 0;
        int passed = 0;
        double waited = 0, step = 0;
    };
    std::vector<Trial> trials(static_cast<size_t>(times));
    share_work(static_cast<uint32_t>(times), work_threads(), [&](uint32_t number) {
        Trial& trial = trials[number];
        std::mt19937 dice(number + 1);
        const auto chance = [&](float from, float to) { return from + (to - from) * static_cast<float>(dice() % 10000) / 10000; };
        // Before somebody who will be there in some seconds.
        const size_t whose = walkers[dice() % walkers.size()];
        const double begin = chance(1, 140);
        const OnWay then = person_on_way(people, people.persons[whose], begin + 6);
        if (then.way == kNoNode) return;
        const glm::vec4 middle = people.persons[whose].ways[then.way](then.ahead);
        const float aside = chance(-0.5f, 0.5f);
        const vec3 stands = vec3(middle) + aside * vec3(std::cos(middle.w), 0, -std::sin(middle.w));
        // Nobody appears out of nothing right before somebody's nose.
        const vec3 starts = stands - 6 * kSpeeds[number % 3] * vec3(std::sin(middle.w), 0, std::cos(middle.w));
        const bool too_close = std::ranges::any_of(walkers, [&](size_t n) { return glm::distance(person_on_way(people, people.persons[n], begin).at, starts) < 3.5f + 1.5f * kSpeeds[number % 3]; });
        if (too_close || !free_ground(people.ground, stands)) return;
        const std::string where = std::format("somebody {} at {:.2f} {:.2f} from {:.1f} s on: ", number % 3 == 0 ? "stands" : number % 3 == 1 ? "walks" : "runs", stands.x, stands.z, begin);
        GoingRound round = going_round(people);
        std::vector<Alone> alone(people.persons.size());
        std::vector<std::vector<vec3>> one_ago(people.persons.size()), two_ago(people.persons.size());
        std::vector<char> close_to_him(people.persons.size(), 0);
        std::vector<vec3> at(people.persons.size());
        for (int k = 0; k < static_cast<int>(kFor / kStep); ++k) {
            const double t = begin + kStep * k;
            // Against the stream, and at the place itself at the moment when that person would be.
            const vec3 against(std::sin(middle.w), 0, std::cos(middle.w));
            const vec3 him = k * kStep < kStands ? stands + kSpeeds[number % 3] * static_cast<float>(k * kStep - 6) * against : stands + vec3(0, 0, 100);
            const auto now = std::chrono::steady_clock::now();
            going_round_step(round, people, t, &him, mistake);
            trial.step += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - now).count() / (kFor / kStep);
            for (size_t n = 0; n < at.size(); ++n) {
                const Person& p = people.persons[n];
                at[n] = person_on_way(people, p, t).at;
                if (glm::distance(at[n], him) > 16 && glm::distance(at[n], stands) > 16) { one_ago[n].clear(), two_ago[n].clear(); continue; }
                alone[n].at(model, p, t, &round.each[n]);
                at[n] = alone[n].worlds[p.first_node][3];
                const float apart = glm::length((at[n] - him) * vec3(1, 0, 1));
                const bool walks = !p.ways.empty() && people.skeletons[p.skeleton].legs.size() == 2;
                if (walks) {
                    // Nobody has eyes in the back of the head: only while he is before them. And whoever stands and waits cannot help it if he runs on.
                    bool seen = round.minds[n].brakes < 0.5f;
                    if (seen && apart < kPasses) {
                        const OnWay on = person_on_way(people, p, t - round.each[n].late);
                        const float yaw = on.way == kNoNode ? 0 : p.ways[on.way](on.ahead).w;
                        // Also half a second ago: who overtakes them comes from behind.
                        const vec3 ahead(-std::sin(yaw), 0, -std::cos(yaw));
                        seen = on.way != kNoNode && glm::dot(him - at[n], ahead) > 0.25f && glm::dot(him - 0.5f * kSpeeds[number % 3] * against - at[n], ahead) > 0;
                    }
                    if (seen) trial.closest = std::min(trial.closest, apart);
                    if (apart < 0.9f && !close_to_him[n]) close_to_him[n] = 1, ++trial.passed;
                    if (seen && apart < 0.45f && trial.wrong.size() < 5) trial.wrong.push_back(where + std::format("{} comes as close as {:.2f} m after {:.1f} s", p.name, apart, t));
                    trial.waited += round.minds[n].brakes > 0.95f ? kStep : 0;
                    std::vector<vec3> here;
                    for (uint32_t j = 0; j < people.skeletons[p.skeleton].count; ++j) here.push_back(alone[n].worlds[p.first_node + j][3]);
                    for (size_t j = 0; j < two_ago[n].size(); ++j) {
                        const float jump = glm::distance(here[j], 2.0f * one_ago[n][j] - two_ago[n][j]);
                        if (jump > 0.075f && trial.jump <= 0.075f) trial.wrong.push_back(where + std::format("{} jumps by {:.0f} mm after {:.2f} s, '{}'", p.name, 1000 * jump, t, model.animation.names[p.first_node + j]));
                        trial.jump = std::max(trial.jump, jump);
                    }
                    two_ago[n] = one_ago[n], one_ago[n] = std::move(here);
                }
            }
            if (k % 12) continue;
            for (size_t n = 0; n < at.size(); ++n) {
                const Person& p = people.persons[n];
                // Whoever has left their way: not into a wall. And not into others.
                if (!p.ways.empty() && people.skeletons[p.skeleton].legs.size() == 2 && (glm::distance(at[n], stands) < 16 || glm::distance(at[n], him) < 16) && (!round.each[n].detours.empty() || round.each[n].late != 0)) {
                    for (int side = 0; side < 8; ++side) {
                        const float angle = static_cast<float>(side) * 0.785398f;
                        if (trial.wrong.size() < 5 && nearest_solid(still, at[n] + vec3(0, 0.3f, 0), vec3(std::cos(angle), 0, std::sin(angle)), 0, 0.2f).found) trial.wrong.push_back(where + std::format("{} walks into something after {:.1f} s at {:.2f} {:.2f}", p.name, t, at[n].x, at[n].z)), side = 8;
                    }
                    for (size_t m = 0; m < at.size(); ++m) {
                        if (m == n || people.skeletons[people.persons[m].skeleton].legs.size() > 2) continue;
                        const float between = glm::length((at[n] - at[m]) * vec3(1, 0, 1));
                        if (between < 0.38f && trial.wrong.size() < 5) trial.wrong.push_back(where + std::format("{} and {} are {:.2f} m apart after {:.1f} s", p.name, people.persons[m].name, between, t));
                    }
                }
            }
        }
    });
    Trial all;
    for (const Trial& trial : trials) {
        for (const std::string& what : trial.wrong) expect(false, what);
        all.closest = std::min(all.closest, trial.closest), all.jump = std::max(all.jump, trial.jump), all.passed += trial.passed, all.waited += trial.waited, all.step = std::max(all.step, trial.step);
    }
    expect(all.closest >= 0.45f, std::format("somebody stood in the way at {} places: {} people passed him, the closest at {:.2f} m, joints jump by {:.0f} mm at most, somebody waited for {:.0f} s; a step takes {:.3f} ms", times, all.passed, all.closest, 1000 * all.jump, all.waited, all.step));
}

// He pushes against somebody for five seconds: walks at them from three metres away, and on, as far as bodies let him; every other time he also turns after them. However narrow it
// is there, nobody may stand face to face with him for longer than three seconds.
void check_pushing(const ModelData& model, int times, uint32_t mistake)
{
    constexpr double kStep = 1 / 60.0, kPushes = 5;
    constexpr float kBodies = 0.55f, kLongest = 3;
    const People& people = *model.animation.people;
    std::vector<size_t> walkers;
    for (size_t n = 0; n < people.persons.size(); ++n) if (!people.persons[n].ways.empty() && people.skeletons[people.persons[n].skeleton].legs.size() == 2) walkers.push_back(n);
    if (walkers.empty()) return;
    struct Trial {
        float longest = 0, jump = 0;
        bool touched = false;
        std::string what;
    };
    std::vector<Trial> trials(static_cast<size_t>(times));
    share_work(static_cast<uint32_t>(times), work_threads(), [&](uint32_t number) {
        Trial& trial = trials[number];
        std::mt19937 dice(1000 + number);
        const size_t n = walkers[dice() % walkers.size()];
        const Person& p = people.persons[n];
        const double begin = 1 + 0.01 * (dice() % 14000);
        const OnWay then = person_on_way(people, p, begin);
        if (then.way == kNoNode || (!p.ways[then.way].closed && then.ahead + 5 > p.ways[then.way].length)) return;
        const glm::vec4 before = p.ways[then.way](then.ahead + 3);
        const float aside = 0.01f * static_cast<float>(static_cast<int>(dice() % 40) - 20);
        vec3 him = vec3(before) + aside * vec3(std::cos(before.w), 0, -std::sin(before.w)), way = glm::normalize((then.at - him) * vec3(1, 0, 1));
        GoingRound round = going_round(people);
        Alone alone;
        std::vector<vec3> one_ago, two_ago;
        vec3 was(1e9f);
        float still = 0;
        double pushed = 0;
        for (int k = 0; pushed < kPushes && k < 1200; ++k) {
            const double t = begin + kStep * k;
            // As far as the nearest body lets him.
            vec3 next = him + 1.6f * static_cast<float>(kStep) * way;
            for (size_t m = 0; m < people.persons.size(); ++m) {
                const vec3 other = m == n && k ? was : person_on_way(people, people.persons[m], t - round.each[m].late).at;
                if (const float apart = glm::length((next - other) * vec3(1, 0, 1)); apart < kBodies && apart < glm::length((him - other) * vec3(1, 0, 1))) next = him;
            }
            him = next;
            going_round_step(round, people, t, &him, mistake);
            alone.at(model, p, t, &round.each[n]);
            std::vector<vec3> here;
            for (uint32_t j = 0; j < people.skeletons[p.skeleton].count; ++j) here.push_back(alone.worlds[p.first_node + j][3]);
            for (size_t j = 0; j < two_ago.size(); ++j) if (const float jump = glm::distance(here[j], 2.0f * one_ago[j] - two_ago[j]); jump > trial.jump) {
                trial.jump = jump;
            }
            const float speed = glm::length((here[0] - was) * vec3(1, 0, 1)) / static_cast<float>(kStep), apart = glm::length((here[0] - him) * vec3(1, 0, 1));
            was = here[0], two_ago = std::move(one_ago), one_ago = std::move(here);
            if (apart > 4 && pushed > 0) break;             // they are past each other
            if (apart < 1.2f) trial.touched = true, pushed += kStep;
            still = apart < 1.2f && speed < 0.08f ? still + static_cast<float>(kStep) : 0.0f;
            if (still > trial.longest) trial.longest = still, trial.what = std::format("{} pushes against {} at {:.2f} {:.2f} after {:.1f} s: they stand still for {:.1f} s", number, p.name, was.x, was.z, t, still);
            if (number % 2) way = glm::normalize((was - him) * vec3(1, 0, 1));
        }
    });
    int touched = 0;
    Trial all;
    for (const Trial& trial : trials) {
        touched += trial.touched, all.jump = std::max(all.jump, trial.jump), all.longest = std::max(all.longest, trial.longest);
        if (trial.longest > kLongest) expect(false, trial.what);
    }
    expect(all.longest <= kLongest && all.jump < 0.075f && touched > times / 4, std::format("he pushed against somebody at {} places: nobody stood still for longer than {:.1f} s, joints jump by {:.0f} mm at most", touched, all.longest, 1000 * all.jump));
}
// book-end: standing-in-the-way

// "name length umbrella x z x z ...": everybody's round, by its own time.
int write_tracks(const ModelData& model, const std::string& file)
{
    const People& people = *model.animation.people;
    std::ofstream out(file);
    for (const Person& p : people.persons) {
        const bool umbrella = std::ranges::any_of(model.nodes, [&](const NodeData& node) { return node.name.starts_with(p.name + " umbrella"); });
        out << std::format("{} {:.4f} {:d}", p.name, p.length, umbrella);
        Alone alone;
        for (double t = 0; t < p.length; t += 0.5) {
            alone.at(model, p, t - p.begins);
            const vec3 at = alone.worlds[p.first_node][3];
            out << std::format(" {:.2f} {:.2f}", at.x, at.z);
        }
        out << "\n";
    }
    if (const uint32_t stranger = somebody_else(model.animation); stranger != kNoNode) {
        constexpr double kFilm = 30;         // seconds, night_alley/walker.cpp
        out << std::format("raincoat {:.4f} 1", kFilm);
        std::vector<NodePose> poses;
        std::vector<glm::mat4> worlds;
        for (double t = 0; t < kFilm; t += 0.5) {
            animation_worlds(model.animation, t, poses, worlds);
            out << std::format(" {:.2f} {:.2f}", worlds[stranger][3].x, worlds[stranger][3].z);
        }
        out << "\n";
    }
    return out ? 0 : 1;
}

}   // namespace

int main(int argc, char** argv)
{
    std::map<std::string, double> set = {{"seconds", 300}, {"break", 0}, {"trace", -1}, {"only_faces", 0}, {"only_held", 0}, {"only_twins", 0}, {"rain", 0}, {"standing", 0}};
    std::vector<vec3> places;
    std::string pairs, tracks, ground;
    for (int i = 2; i < argc; ++i) {
        const std::string text = argv[i];
        const size_t eq = text.find('=');
        if (vec3 place; std::sscanf(text.c_str(), "from=%f,%f,%f", &place.x, &place.y, &place.z) == 3) { places.push_back(place); continue; }
        if (text.starts_with("pairs=")) { pairs = text.substr(6); continue; }
        if (text.starts_with("tracks=")) { tracks = text.substr(7); continue; }
        if (text.starts_with("ground=")) { ground = text.substr(7); continue; }
        if (eq == std::string::npos || !set.contains(text.substr(0, eq))) argc = 0;
        else set[text.substr(0, eq)] = std::strtod(text.c_str() + eq + 1, nullptr);
    }
    if (argc < 2) {
        std::printf("usage: check_people <scene.gltf> [seconds=300] [break=N] [only_faces=1] [only_held=1] [only_twins=1] [rain=1] [from=x,y,z ...] [pairs=<file>] [tracks=<file>] [ground=<file.png>] [standing=N]\n");
        return 2;
    }
    ModelData model;
    if (!model_load(argv[1], model) || !people_of_model(argv[1], model, {}, set["rain"] != 0, static_cast<uint32_t>(set["break"]))) return 1;
    if (!model.animation.people) {
        std::printf("nobody is there\n");
        return 1;
    }
    if (!tracks.empty()) return write_tracks(model, tracks);
    const People& people = *model.animation.people;
    const RayScene still = ray_scene_build(model, 0, static_cast<uint32_t>(model.instances.size()) - model.moving_instances, placed_triangles(model) > kMostPlaced);
    if (!ground.empty()) {
        const FreeGround map = map_ground(people, still);
        std::printf("ground %s %g %g %g        # %d x %d squares\n", std::filesystem::path(ground).filename().string().c_str(), static_cast<double>(map.corner.x), static_cast<double>(map.corner.y), static_cast<double>(map.square), map.width, map.depth);
        return free_ground_write(ground, map) ? 0 : 1;
    }
    if (set["standing"] > 0) {
        check_going_round(model, still, static_cast<int>(set["standing"]), static_cast<uint32_t>(set["break"]));
        check_pushing(model, static_cast<int>(set["standing"]), static_cast<uint32_t>(set["break"]));
        std::printf("%d wrong\n", g_wrong);
        return g_wrong ? 1 : 0;
    }
    if (set["only_twins"] != 0) {
        check_twins(model, still, places, set["seconds"], pairs);
        std::printf("%d wrong\n", g_wrong);
        return g_wrong ? 1 : 0;
    }
    measure_poses(model);
    if (set["only_held"] == 0) check_faces(model, set["seconds"], static_cast<uint32_t>(set["break"]));
    check_hair(model, static_cast<uint32_t>(set["break"]));
    if (set["only_faces"] == 0) check_held(model, set["seconds"], static_cast<uint32_t>(set["break"]));
    if (set["only_faces"] != 0 || set["only_held"] != 0) {
        std::printf("%d wrong\n", g_wrong);
        return g_wrong ? 1 : 0;
    }
    std::vector<std::vector<Said>> all_said(people.persons.size());
    share_work(static_cast<uint32_t>(all_said.size()), set["trace"] >= 0 ? 1 : work_threads(), [&](uint32_t n) { all_said[n] = follow(model, n, set["seconds"], set["trace"]); });
    for (const std::vector<Said>& said : all_said) for (const Said& one : said) expect(one.right, one.what);
    check_ground(people, still);
    check_map(people, still);
    check_collisions(model, still, set["seconds"]);
    if (!places.empty()) check_twins(model, still, places, set["seconds"], pairs);
    std::printf("%d wrong\n", g_wrong);
    return g_wrong ? 1 : 0;
}
