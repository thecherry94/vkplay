#include "base/roundness.h"

#include "base/log.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <vector>

using glm::dvec3;

// The planes that touch the surface at the three corners bound it from above, the parabola through the normals from below. See
// shaders/roundness.slang; written another way on purpose.
double round_rise(const dvec3 (&corners)[3], const dvec3 (&normals)[3], dvec3 plane)
{
    const dvec3 &a = corners[0], &b = corners[1], &c = corners[2];
    const double twice = glm::dot(glm::cross(b - a, c - a), plane);
    if (twice == 0.0) return 0.0;
    const double shares[3] = {glm::dot(glm::cross(b, c), plane) / twice, glm::dot(glm::cross(c, a), plane) / twice, glm::dot(glm::cross(a, b), plane) / twice};
    // By pairs of corners: how much their normals spread over the way between them.
    double parabola = 0.0, spread = 0.0;
    for (int i = 0; i < 3; ++i) {
        const int k = (i + 1) % 3;
        parabola += shares[i] * shares[k] * glm::dot(corners[i] - corners[k], normals[i] - normals[k]);
        spread = std::max(spread, glm::distance(corners[i], corners[k]) * glm::distance(normals[i], normals[k]));
    }
    double lowest = std::numeric_limits<double>::infinity(), lean = 1.0;
    for (int i = 0; i < 3; ++i) {
        double highest = 0.0;       // of the other corners above the plane at this one
        for (int k = 0; k < 3; ++k) highest = std::max(highest, glm::dot(corners[k] - corners[i], normals[i]));
        lowest = std::min(lowest, std::max(highest + glm::dot(corners[i], normals[i]), 0.0));
        lean = std::min(lean, glm::dot(normals[i], plane));
    }
    return std::clamp(std::max(lowest, parabola / 2.0), 0.0, spread / 2.0) * std::clamp((lean - 0.707) / 0.112, 0.0, 1.0);
}

double round_rise_towards(double rise, double height) { return rise * std::clamp(2.0 - 4.0 * height, 0.0, 1.0); }

float coarse_rise(std::span<const ModelVertex> vertices, std::span<const uint32_t> indices, float share)
{
    const float upright = std::cos(glm::radians(kCoarseLean));
    struct Round {
        float rise, area;
    };
    std::vector<Round> found;
    double whole = 0.0, round = 0.0;
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const ModelVertex* v[3] = {&vertices[indices[i]], &vertices[indices[i + 1]], &vertices[indices[i + 2]]};
        const glm::vec3 across = glm::cross(v[1]->position - v[0]->position, v[2]->position - v[0]->position);
        const float size = glm::length(across);
        if (!(size > 0.0f)) continue;
        whole += size;
        glm::vec3 plane = across / size;
        if (glm::dot(plane, v[0]->normal + v[1]->normal + v[2]->normal) < 0.0f) plane = -plane;
        // Most triangles of most things are flat, and are done with here.
        if (std::min({glm::dot(plane, v[0]->normal), glm::dot(plane, v[1]->normal), glm::dot(plane, v[2]->normal)}) > upright) continue;
        dvec3 corners[3], normals[3];
        const dvec3 middle = (dvec3(v[0]->position) + dvec3(v[1]->position) + dvec3(v[2]->position)) / 3.0;
        for (int k = 0; k < 3; ++k) corners[k] = dvec3(v[k]->position) - middle, normals[k] = dvec3(v[k]->normal);
        const double rise = round_rise(corners, normals, dvec3(plane));
        if (rise > 0.0) found.push_back({static_cast<float>(rise), size}), round += size;
    }
    // From the highest down, until it is as much of the surface as it takes.
    double left = whole * share;
    if (found.empty() || round < left) return 0.0f;
    std::ranges::sort(found, std::greater<>(), &Round::rise);
    for (const Round& r : found) {
        left -= r.area;
        if (left <= 0.0) return r.rise;
    }
    return found.back().rise;
}

bool may_be_coarse(const MaterialData& m) { return !(m.leaf > 0.0f || m.bare || m.pane > 0.0f || m.clear > 0.0f); }

float rise_of(const ModelData& data, uint32_t primitive)
{
    const Primitive& p = data.primitives[primitive];
    return may_be_coarse(data.materials[p.material]) ? p.rise : 0.0f;
}

bool rise_shows(float rise, const glm::mat4& world)
{
    const glm::mat3 turned(world);
    return rise * std::max({glm::length(turned[0]), glm::length(turned[1]), glm::length(turned[2])}) >= kCoarseRise;
}

bool is_coarse(const ModelData& data, const Instance& instance) { return rise_shows(rise_of(data, instance.primitive), instance.world); }

bool say_what_is_coarse(const ModelData& data)
{
    std::vector<bool> coarse(data.primitives.size());
    size_t objects = 0;
    for (const Instance& instance : data.instances) {
        if (!is_coarse(data, instance)) continue;
        coarse[instance.primitive] = true;
        ++objects;
    }
    const auto meshes = std::ranges::count(coarse, true);
    if (meshes > 0) log_info("{} of {} parts of meshes are round and coarse ({} objects): where the sun grazes them, its rays start from the smooth surface", meshes, coarse.size(), objects);
    return meshes > 0;
}
