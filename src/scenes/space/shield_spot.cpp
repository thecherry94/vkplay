#include "scenes/space/shield_spot.h"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cmath>

// book-begin: shield-net
EffectPatch shield_spot(const HullShape& shape, const glm::vec3& at, float radius)
{
    EffectPatch out;
    out.radius = radius;
    const glm::dvec3 n = hull_normal(shape, at), size = glm::abs(n);
    // The cells are counted along the two axes of the ship that lie most in the surface here, so they stay where they are when the next shot lands beside this one.
    const int up = size.x > size.y && size.x > size.z ? 0 : size.y > size.z ? 1 : 2, a = (up + 1) % 3, b = (up + 2) % 3;
    glm::dvec3 right = {};
    right[a] = 1;
    right = glm::normalize(right - n * glm::dot(n, right));
    const glm::dvec3 ahead = glm::cross(n, right);
    // The net grows from its middle, ring by ring: each corner goes a step farther along the surface than the one before it, the way that one lies, and is then put onto the surface.
    // So it runs around the edge of a wing as a cloth would. (A flat net that falls onto the ship leaves pieces hanging in space.)
    constexpr int side = static_cast<int>(kPatchSide), half = side / 2;
    const double step = static_cast<double>(radius) / half;
    for (int ring = 0; ring <= half; ++ring)
        for (int i = 0; i < side * side; ++i) {
            const int x = i % side - half, y = i / side - half;
            if (std::max(std::abs(x), std::abs(y)) != ring) continue;
            const int px = x - (std::abs(x) == ring ? (x > 0) - (x < 0) : 0), py = y - (std::abs(y) == ring ? (y > 0) - (y < 0) : 0);
            const EffectPatch::Corner& from = out.corners[static_cast<size_t>((py + half) * side + px + half)];
            glm::dvec3 p = at, slope = n;
            if (ring > 0) {
                const glm::dvec3 lies = from.normal;
                p = glm::dvec3(from.place) + glm::rotation(n, lies) * (right * (step * (x - px)) + ahead * (step * (y - py)));
                slope = lies;
            }
            for (int again = 0; again < 4; ++again) {
                const double off = hull_distance(shape, p, slope) - kShieldAbove, steep = glm::dot(slope, slope);
                if (steep < 1e-4) break;
                p -= slope * (off / std::max(steep, 0.25));
            }
            const double length = glm::length(slope);
            out.corners[static_cast<size_t>(i)] = {.place = p, .normal = length > 1e-6 ? slope / length : n, .cell = glm::vec2(at[a], at[b]) + static_cast<float>(step) * glm::vec2(x, y)};
        }
    return out;
}
// book-end: shield-net

EffectPatch spot_in_world(const EffectPatch& spot, const glm::vec3& place, const glm::quat& facing)
{
    EffectPatch out = spot;
    const glm::mat3 turned = glm::mat3_cast(facing);
    for (EffectPatch::Corner& c : out.corners) c.place = place + turned * c.place, c.normal = turned * c.normal;
    return out;
}
