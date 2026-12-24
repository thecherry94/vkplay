// Whether the people of a scene walk as people do: feet that stand, stand; they are on the ground, not in it; nobody walks through a
// wall, a thing or somebody else. Follows everybody for some minutes, on the CPU.
//   check_people <scene.gltf> [seconds=300] [break=N]
#include "ray_scene.h"

#include "base/animation.h"
#include "base/log.h"
#include "base/people.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <map>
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

}   // namespace

int main(int argc, char** argv)
{
    std::map<std::string, double> set = {{"seconds", 300}, {"break", 0}, {"trace", -1}};
    for (int i = 2; i < argc; ++i) {
        const std::string text = argv[i];
        const size_t eq = text.find('=');
        if (eq == std::string::npos || !set.contains(text.substr(0, eq))) argc = 0;
        else set[text.substr(0, eq)] = std::strtod(text.c_str() + eq + 1, nullptr);
    }
    if (argc < 2) {
        std::printf("usage: check_people <scene.gltf> [seconds=300] [break=N]\n");
        return 2;
    }
    ModelData model;
    if (!model_load(argv[1], model) || !people_of_model(argv[1], model, {}, false, static_cast<uint32_t>(set["break"]))) return 1;
    if (!model.animation.people) {
        std::printf("nobody is there\n");
        return 1;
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
    const RayScene still = ray_scene_build(model, 0, static_cast<uint32_t>(model.instances.size()) - model.moving_instances);
    std::map<std::string, int> bumps;
    // Every foot must stand on something: a kerb is where the scene has one, not where people.txt believes it.
    for (const Person& p : people.persons) {
        float worst = 0;
        vec3 there(0);
        for (const std::vector<Print>& prints : p.prints) {
            for (const Print& print : prints) {
                const RayHit hit = ray_nearest(still, print.place.at + vec3(0, 0.3f, 0), vec3(0, -1, 0), 0, 1);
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
                    const RayHit hit = ray_nearest(still, at[n] + vec3(0, height, 0), out, 0, small ? 0.08f : height > 0.5f ? 0.13f : kThick);
                    if (!hit.found) continue;
                    std::snprintf(text, sizeof text, "%s walks into something", p.name.c_str());
                    if (bumps[text]++ == 0) std::printf("%s after %.1f s at %.2f %.2f %.2f\n", text, t, at[n].x, at[n].y + height, at[n].z);
                }
            }
            for (size_t other = 0; other < n; ++other) {
                const vec3 way = (at[n] - at[other]) * vec3(1, 0, 1);
                const float apart = p.held != kNoNode && people.persons[other].held != kNoNode ? kUmbrellas : small || people.skeletons[people.persons[other].skeleton].legs.size() > 2 ? 0.35f : kApart;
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
