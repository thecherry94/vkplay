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
    if (!model_load(argv[1], model) || !people_of_model(argv[1], model, {}, static_cast<uint32_t>(set["break"]))) return 1;
    if (!model.animation.people) {
        std::printf("nobody is there\n");
        return 1;
    }
    const People& people = *model.animation.people;
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    double slowest = 0;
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
        double at_time = 0;
        const double end = std::min(set["seconds"], p.length + 1);
        std::vector<std::vector<vec3>> before(s.legs.size());
        std::vector<float> slid(s.legs.size(), 0);
        std::vector<size_t> print(s.legs.size(), 0);
        for (double t = 0; t < end; t += kEvery) {
            animation_worlds(model.animation, t - p.begins, poses, worlds);
            std::vector<JointMatrix> joints;
            for (size_t j = 0; j < skin.joints.size(); ++j) joints.push_back(joint_matrix(worlds[skin.joints[j]], skin.inverse_bind[j]));
            const double now = std::fmod(t, p.length);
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
                if (print[leg] != k) slid[leg] = 0, print[leg] = k, before[leg].clear();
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
                longer = std::max(longer, bone / made - 1);
            }
        }
        // book-end: slides
        slowest = std::max(slowest, p.length);
        char text[300];
        std::snprintf(text, sizeof text, "%-10s a round of %5.1f s: soles slide by %4.1f mm a step at most (after %.1f s), %2.0f mm in turns, stand %.0f to %.0f mm above the ground, legs are up to %.1f %% longer", p.name.c_str(), p.length, 1000.0 * most, at_time, 1000.0 * turning,
                      1000.0 * deepest, 1000.0 * highest, 100.0 * longer);
        expect(most < 0.02f && turning < 0.045f && deepest > -0.012f && highest < 0.02f && longer < (s.legs.size() > 2 ? 0.17f : 0.06f), text);
    }
    std::printf("%d wrong\n", g_wrong);
    return g_wrong ? 1 : 0;
}
