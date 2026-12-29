#include "scenes/space/mounts.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

using glm::vec3;

namespace {

// Out of tools/space/fighter.py: what the arms turn around, what a laser hangs on while it lies in its bay, and where the four lids are hinged.
constexpr vec3 kArms = {0, 0.16f, 1.40f}, kLaser = {2.3f, 0.34f, 0.264f};
constexpr float kSwing = 59, kOpens = 118;                      // degrees
constexpr float kMouth = 0.96f;                                 // metres from what a laser turns around to its front
struct Lid { const char* mesh; vec3 hinge; float way; };
constexpr Lid kLids[] = {{"fighter_lid_right_outer", {2.90f, 0.735f, 0.42f}, -1}, {"fighter_lid_right_inner", {1.70f, 0.738f, 0.42f}, 1},
                         {"fighter_lid_left_outer", {-2.90f, 0.735f, 0.42f}, 1}, {"fighter_lid_left_inner", {-1.70f, 0.738f, 0.42f}, -1}};

// The barrels: how far they slide back into their houses, and where they end when they are out.
struct Barrels { const char* mesh; float slides; vec3 mouth; };
Barrels barrels_of(ShipKind kind, uint8_t side)
{
    if (kind == ShipKind::Heavy) return {"marabou_gun", 4.0f, {3.2f, -1.6f, -15.0f}};
    if (side == 0) return {"fighter_gun", 3.2f, {3.6f, -0.45f, -6.6f}};
    return {"skua_gun", 2.0f, {1.4f, -0.45f, -6.6f}};
}

float between(float a, float b, float x) { return glm::smoothstep(a, b, x); }
glm::mat4 turned(const vec3& around, float degrees, const vec3& axis) { return glm::rotate(glm::translate(glm::mat4(1), around), glm::radians(degrees), axis); }

}   // namespace

// book-begin: mounts-of
Mounts mounts_of(ShipKind kind, uint8_t side, float armed, const vec3& aim, float kick)
{
    Mounts m;
    const auto add = [&](const char* mesh, uint32_t materials, const glm::mat4& at) { m.parts[static_cast<size_t>(m.count++)] = {mesh, materials, at}; };
    // The barrels come last and stop a little too far out: one sees that they are heavy.
    const Barrels b = barrels_of(kind, side);
    const float out = between(0.30f, 0.88f, armed), over = 0.035f * std::sin(3.14159265f * between(0.84f, 1.0f, armed));
    const float back = b.slides * (1 - out - over) + 0.06f * b.slides * kick;
    add(b.mesh, 1, glm::translate(glm::mat4(1), vec3(0, 0, back)));
    for (const int s : {0, 1}) m.guns[s] = m.lasers[s] = b.mouth * vec3(s ? 1 : -1, 1, 1) + vec3(0, 0, back);
    if (kind == ShipKind::Heavy || side != 0) return m;

    // First the lids, then the arms, and at the end each laser looks where the pilot does.
    for (const Lid& lid : kLids) add(lid.mesh, 2, turned(lid.hinge, lid.way * kOpens * between(0, 0.36f, armed), {0, 0, 1}));
    const glm::mat4 arms = turned(kArms, kSwing * between(0.22f, 0.86f, armed), {1, 0, 0});
    add("fighter_arms", 1, arms);
    const float looks = between(0.80f, 1.0f, armed);
    const vec3 way = glm::normalize(glm::mix(vec3(0, 0, -1), aim, looks));
    const glm::mat4 facing = glm::rotate(glm::rotate(glm::mat4(1), std::atan2(-way.x, -way.z), vec3(0, 1, 0)), std::asin(glm::clamp(way.y, -1.0f, 1.0f)), vec3(1, 0, 0));
    for (const int s : {0, 1}) {
        const vec3 hangs = vec3(arms * glm::vec4(vec3(0, kLaser.y, kLaser.z) - kArms, 1)) + vec3(s ? kLaser.x : -kLaser.x, 0, 0);
        add("fighter_laser", 2, glm::translate(glm::mat4(1), hangs) * facing);
        m.lasers[s] = hangs + kMouth * way;
    }
    return m;
}
// book-end: mounts-of
