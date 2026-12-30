#include "base/space_bodies.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace {

// Written so that NaN gives the least.
float within(float x, float least, float most) { return x > least ? std::min(x, most) : least; }
glm::vec3 unit(glm::vec3 d, glm::vec3 otherwise)
{
    const float l = glm::length(d);
    return l > 1e-6f && l < 1e6f ? d / l : otherwise;
}

}   // namespace

SkyBody body_seen(const glm::dvec3& from, const glm::dvec3& middle, double radius)
{
    const glm::dvec3 way = middle - from;
    const double away = glm::length(way);
    SkyBody b;
    if (!(away > 0) || !(radius > 0)) return b;
    b.to = glm::vec3(way / away);
    b.half = static_cast<float>(std::min(radius / away, 0.999999));
    b.away = static_cast<float>(away);
    return b;
}

SpaceBodies bodies_checked(const SpaceBodies& wanted)
{
    SpaceBodies out = {.to_sun = unit(wanted.to_sun, {0, 1, 0}), .sun = within(wanted.sun, 0, 1000), .all = {}, .scattered = {within(wanted.scattered.x, 0, 100), within(wanted.scattered.y, 0, 100), within(wanted.scattered.z, 0, 100)}};
    for (SkyBody b : wanted.all) {
        b.half = within(b.half, 0, 0.999999f);
        if (b.half <= 0) continue;
        b.to = unit(b.to, {0, -1, 0}), b.axis = unit(b.axis, {0, 1, 0});
        b.ground = std::min(b.ground, Ground::Ice);
        b.away = within(b.away, 0, 1e30f);
        b.seed = std::isfinite(b.seed) ? std::fmod(b.seed, 1000.0f) : 0.0f;
        b.ring = within(b.ring, 0, 1), b.air = within(b.air, 0, 10);
        for (int i = 0; i < 3; ++i) b.tint[i] = within(b.tint[i], 0, 10);
        if (!(b.half_was > 0) || !(b.half_was < 1) || !(glm::length(b.was) > 0.5f)) b.was = b.to, b.half_was = b.half;
        else b.was = unit(b.was, b.to);
        out.all.push_back(b);
    }
    if (out.all.size() > kMostBodies) {
        std::ranges::stable_sort(out.all, std::greater(), &SkyBody::half);
        out.all.resize(kMostBodies);
    }
    std::ranges::stable_sort(out.all, std::greater(), &SkyBody::away);
    return out;
}

// book-begin: sun-left
float sun_left(const SpaceBodies& bodies, float sun_half)
{
    float left = 1;
    const float sun = std::asin(std::clamp(sun_half, 1e-6f, 1.0f));
    for (const SkyBody& b : bodies.all) {
        if (!(b.half > 0)) continue;
        const float body = std::asin(std::min(b.half, 1.0f)), apart = std::atan2(glm::length(glm::cross(b.to, bodies.to_sun)), glm::dot(b.to, bodies.to_sun));
        // Beside a body that is much larger its edge is a straight line that moves across the disc: what is left of a circle on one side of a line.
        const float over = std::clamp((apart - body) / sun, -1.0f, 1.0f), hidden = (std::acos(over) - over * std::sqrt(1 - over * over)) / 3.14159265f;
        left *= 1 - hidden * std::min(1.0f, (body / sun) * (body / sun));       // a small one hides no more than its own disc
    }
    return left;
}
// book-end: sun-left

glm::vec3 sun_through(const SpaceBodies& bodies, float sun_half)
{
    glm::vec3 colour(sun_left(bodies, sun_half));
    for (const SkyBody& b : bodies.all) {
        const float along = glm::dot(b.to, bodies.to_sun);
        if (!(b.air > 0) || !(b.half > 0) || along <= 0) continue;             // whoever is between the sun and the body has it behind
        const float passes = glm::length(glm::cross(b.to, bodies.to_sun)) / b.half;     // how close the sun's ray comes to its middle, in its radii
        // As in shaders/space_eyes.slang: THIN, AIR, and 2.5 THIN flat for a ray that touches the ground.
        constexpr float kThin = 0.012f;
        const float thick = 2 * kThin * std::sqrt(0.5f * 3.14159265f / kThin) * std::exp(-std::max(passes - 1, 0.0f) / kThin);
        colour *= glm::exp(-b.air * thick * glm::vec3(3.2f, 7.4f, 17.5f));
    }
    return colour;
}

StoredBody body_stored(const SkyBody& b)
{
    return {.to = glm::vec4(b.to, b.half), .was = glm::vec4(b.was, b.half_was), .axis = glm::vec4(b.axis, b.ring), .tint = glm::vec4(b.tint, b.air), .more = {static_cast<float>(b.ground), b.seed, 0, 0}};
}
