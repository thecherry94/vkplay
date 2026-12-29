// Is the station of the rules (src/game/sim/station.cpp) the one that is seen? Sends rays by chance at both.
//
//     check_station <station.gltf> [rays=200000] [catch=moved] [hull=<file>] [open=1] [only=nest]      hull: a place that has been measured, such as the mine
//
// open=1: a place out of thin girders, far apart, such as the shipyard. A thin ray slips past them, so there a ball as large as a part of a ship is sent as well, and that has to be stopped.
// only=nest: of all the things in the file only the one of that name; the others stand somewhere else.
// Says how far apart the two surfaces are. `catch=moved` shifts what is seen by ten metres: that must be noticed.
#include "base/model_data.h"
#include "game/sim/station.h"
#include "game/sim/world.h"
#include "ray_scene.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

int main(int argc, char** argv)
{
    int rays = 200000;
    double moved = 0;
    bool open = false;
    std::string only;
    std::shared_ptr<HullShape> shape;
    for (int i = 2; i < argc; ++i) {
        const std::string word = argv[i];
        if (word.starts_with("rays=")) rays = std::clamp(std::atoi(argv[i] + 5), 1, 10'000'000);
        else if (word == "catch=moved") moved = 10;
        else if (word == "open=1") open = true;
        else if (word.starts_with("only=")) only = word.substr(5);
        else if (word.starts_with("hull=")) {
            shape = std::make_shared<HullShape>();
            if (const std::string wrong = hull_load(word.substr(5), *shape); !wrong.empty()) return std::printf("%s: %s\n", word.c_str() + 5, wrong.c_str()), 1;
        }
        else argc = 0;
    }
    ModelData model;
    if (argc < 2) return std::printf("check_station <station.gltf> [rays=200000] [catch=moved]\n"), 2;
    if (!model_load(argv[1], model)) return 1;
    if (!only.empty()) {
        const auto node = std::ranges::find(model.nodes, only, &NodeData::name);
        if (node == model.nodes.end()) return std::printf("there is no '%s' in it\n", only.c_str()), 1;
        const auto first = model.instances.begin() + node->first_instance;
        model.instances = std::vector<Instance>(first, first + model.meshes[node->mesh].primitive_count);
    }
    const RayScene scene = ray_scene_build(model);
    const Station rules = station_at({}, {0, 0, 1}, shape);

    // Where one flies: a ray begins outside of both. What a ship of 2.5 m would run into without seeing it, and what it sees and flies through.
    // `through`: seen, and felt only so much farther on. `block`: felt before it is seen, as with a lattice, whose beams leave no room for a ship.
    std::vector<double> through, block;
    std::map<std::pair<int, int>, int> places;          // squares of 25 m, by distance from the axis and along it: how many rays fly into something there by more than 3 m
    int slips = 0, seen = 0;                            // of the balls
    int both = 0, only_seen = 0, only_felt = 0, neither = 0;
    uint64_t chance = 11;
    double worst = 0;
    glm::dvec3 worst_at = {};
    for (int i = 0; i < rays; ++i) {
        const glm::dvec3 from = chance_ball(chance) * 900.0, to = glm::normalize(chance_ball(chance) * 620.0 - from);
        if (station_distance(rules, from) < 5) continue;
        const RayHit hit = ray_nearest(scene, glm::vec3(from + glm::dvec3(moved, 0, 0)), glm::vec3(to), 0.01f, 1500);
        const double felt = ray_to_station(rules, from, to, 1500, 0);
        if (open && hit.found) {
            constexpr double kBall = 2.5;
            ++seen;
            const double stops = ray_to_station(rules, from, to, 1500, kBall);
            slips += stops > static_cast<double>(hit.t) + kBall && station_distance(rules, from) > kBall + 1;
        }
        if (!hit.found && felt >= 1500) ++neither;
        else if (!hit.found) ++only_felt;
        else if (felt >= 1500) ++only_seen;
        else {
            ++both;
            // Measured from where the ray ends to the other surface, since a ray that grazes one may run on for long.
            const glm::dvec3 at = from + to * static_cast<double>(hit.t);
            const double off = station_distance(rules, at);
            through.push_back(std::max(off, 0.0)), block.push_back(std::max(-off, 0.0));
            if (off > 3) ++places[{static_cast<int>(std::floor(std::hypot(at.x, at.y) / 25)), static_cast<int>(std::floor(at.z / 25))}];
            if (off > worst) worst = off, worst_at = at;
        }
    }
    std::sort(through.begin(), through.end()), std::sort(block.begin(), block.end());
    const auto share = [](const std::vector<double>& all, double s) { return all.empty() ? 1e9 : all[static_cast<size_t>(s * static_cast<double>(all.size() - 1))]; };
    const double hits = both + only_seen + only_felt;
    std::printf("%d rays meet both, %.1f %% only what is seen, %.1f %% only what is felt, %d neither\n", both, 100 * only_seen / hits, 100 * only_felt / hits, neither);
    std::printf("one flies into what is seen by %.2f m (9 of 10 at most), %.2f (99 of 100), %.2f (998 of 1000), at worst %.2f at %.0f %.0f %.0f\n", share(through, 0.9), share(through, 0.99), share(through, 0.998), worst, worst_at.x, worst_at.y, worst_at.z);
    std::printf("one is stopped before it by %.2f m (median), %.2f (9 of 10), %.2f (99 of 100)\n", share(block, 0.5), share(block, 0.9), share(block, 0.99));
    if (open) std::printf("%.2f %% of %d balls get through what is seen\n", 100.0 * slips / std::max(seen, 1), seen);
    std::vector<std::pair<int, std::pair<int, int>>> most;
    for (const auto& [where, count] : places) most.push_back({count, where});
    std::sort(most.rbegin(), most.rend());
    for (size_t i = 0; i < std::min<size_t>(most.size(), 12); ++i)
        std::printf("  %4.1f %% are flown into by more than 3 m, %d m from the axis and %d m along it\n", 100.0 * most[i].first / std::max(both, 1), 25 * most[i].second.first, 25 * most[i].second.second);
    const bool right = share(through, 0.99) < 5 && share(through, 0.998) < 12 && share(block, 0.5) < 1.5 && share(block, 0.9) < 9.5 && only_felt < 0.12 * hits && (open ? slips < 0.002 * seen : only_seen < (shape ? 0.02 : 0.015) * hits);       // what has been measured in cells of 8 metres misses a few thin masts
    std::printf(right ? "both are the same station\n" : "WRONG: they are not the same\n");
    return right ? 0 : 1;
}
