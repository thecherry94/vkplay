#include "scenes/space/mounts.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

using glm::vec3;

namespace {

// Out of tools/space/fighter.py: what the arms turn around, what a laser hangs on while it lies in its bay, and where the four lids are hinged.
constexpr vec3 kArms = {0, 0.16f, 1.40f}, kLaser = {2.3f, 0.34f, 0.264f};
constexpr float kSwing = 72, kOpens = 118, kLaserUp = 0.22f;                      // degrees
constexpr float kMouth = 0.96f;                                 // metres from what a laser turns around to its front
struct Lid { const char* mesh; vec3 hinge; float way; };
constexpr Lid kLids[] = {{"fighter_lid_right_outer", {2.90f, 0.735f, 0.42f}, -1}, {"fighter_lid_right_inner", {1.70f, 0.738f, 0.42f}, 1},
                         {"fighter_lid_left_outer", {-2.90f, 0.735f, 0.42f}, 1}, {"fighter_lid_left_inner", {-1.70f, 0.738f, 0.42f}, -1}};

// The gun in the belly: its two lids, what its two pairs of arms turn around, where these hold its sled while it lies there, and the middle of the ring on which it turns.
constexpr Lid kHatches[] = {{"fighter_hatch_right", {0.42f, -1.119f, -1.63f}, 1}, {"fighter_hatch_left", {-0.42f, -1.119f, -1.63f}, -1}};
constexpr vec3 kCradle[] = {{0, -0.50f, 0.25f}, {0, -0.50f, -1.55f}}, kSled = {0, -0.574f, -0.597f}, kGun = {0, -0.80f, -1.497f};
constexpr float kLowers = 75, kHatchOpens = 174, kBarrelSlides = 1.45f, kGunMouth = 2.18f, kGunUp = 0.04f, kGunDown = 0.10f;      // degrees; metres, the last from kGun to the end of the barrel while it is in

// The barrels of raiders: how far they slide back into their houses, and where they end when they are out.
struct Barrels { const char* mesh; float slides; vec3 mouth; };
Barrels barrels_of(ShipKind kind)
{
    if (kind == ShipKind::Heavy) return {"marabou_gun", 4.0f, {3.2f, -1.6f, -15.0f}};
    return {"skua_gun", 2.0f, {1.4f, -0.45f, -6.6f}};
}

float between(float a, float b, float x) { return glm::smoothstep(a, b, x); }
glm::mat4 turned(const vec3& around, float degrees, const vec3& axis) { return glm::rotate(glm::translate(glm::mat4(1), around), glm::radians(degrees), axis); }

}   // namespace

// A turn that takes -z to a direction.
glm::mat4 facing_to(const vec3& way) { return glm::rotate(glm::rotate(glm::mat4(1), std::atan2(-way.x, -way.z), vec3(0, 1, 0)), std::asin(glm::clamp(way.y, -1.0f, 1.0f)), vec3(1, 0, 0)); }

// book-begin: mounts-of
Mounts mounts_of(ShipKind kind, uint8_t side, float armed, const vec3& aim, float kick)
{
    Mounts m;
    const auto add = [&](const char* mesh, uint32_t materials, const glm::mat4& at) { m.parts[static_cast<size_t>(m.count++)] = {mesh, materials, at}; };
    const float over = 0.035f * std::sin(3.14159265f * between(0.86f, 1.0f, armed));       // barrels stop a little too far out: one sees that they are heavy
    const glm::mat4 none(1);
    if (kind == ShipKind::Heavy || side != 0) {
        const Barrels b = barrels_of(kind);
        const vec3 back = {0, 0, b.slides * (1 - between(0.30f, 0.88f, armed) - over + 0.06f * kick)};
        add(b.mesh, 1, glm::translate(none, back));
        for (const int s : {0, 1}) m.guns[s] = m.lasers[s] = b.mouth * vec3(s ? 1 : -1, 1, 1) + back;
        m.barrels = 2;
        return m;
    }

    // On the engines: first the lids, then the arms, and at the end each laser looks where the pilot does.
    for (const Lid& lid : kLids) add(lid.mesh, 2, turned(lid.hinge, lid.way * kOpens * between(0, 0.36f, armed), {0, 0, 1}));
    const glm::mat4 arms = turned(kArms, kSwing * between(0.22f, 0.86f, armed), {1, 0, 0});
    add("fighter_arms", 1, arms);
    const vec3 way = glm::normalize(glm::mix(vec3(0, 0, -1), aim, between(0.80f, 1.0f, armed)));
    const vec3 looks = glm::normalize(vec3(way.x, std::min(way.y, kLaserUp), way.z));      // its rear end stays out of the engine
    for (const int s : {0, 1}) {
        const vec3 hangs = vec3(arms * glm::vec4(vec3(0, kLaser.y, kLaser.z) - kArms, 1)) + vec3(s ? kLaser.x : -kLaser.x, 0, 0);
        add("fighter_laser", 2, glm::translate(none, hangs) * facing_to(looks));
        m.lasers[s] = hangs + kMouth * looks;
    }

    // In the belly: the lids fold back until they lie flat below the hull, the gun comes down on its cradle, deeper than they are, and the barrel slides out of it. So it can turn to all sides.
    for (const Lid& lid : kHatches) add(lid.mesh, 2, turned(lid.hinge, lid.way * kHatchOpens * between(0, 0.32f, armed), {0, 0, 1}));
    const float lowers = -kLowers * between(0.22f, 0.76f, armed);
    for (const vec3& hinge : kCradle) add("fighter_cradle", 1, turned(hinge, lowers, {1, 0, 0}));
    const vec3 sled = vec3(turned(kCradle[0], lowers, {1, 0, 0}) * glm::vec4(kSled - kCradle[0], 1)), gun = sled + kGun - kSled;
    add("fighter_sled", 1, glm::translate(none, sled));
    const vec3 points = glm::normalize(vec3(way.x, std::clamp(way.y, -kGunDown, kGunUp), way.z));        // neither end into the hull
    const glm::mat4 stands = glm::translate(none, gun) * facing_to(points);
    const float slid = kBarrelSlides * (between(0.62f, 0.94f, armed) + over - 0.13f * kick);
    add("fighter_gun", 1, stands), add("fighter_barrel", 1, stands * glm::translate(none, vec3(0, 0, -slid)));
    m.shoots = points;
    m.guns[0] = m.guns[1] = gun + (kGunMouth + slid) * points;
    m.barrels = 1;
    return m;
}
// book-end: mounts-of
