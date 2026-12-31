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
constexpr Lid kSparrowLids[] = {{"sparrow_lid_right_outer", {2.90f, 0.735f, 0.42f}, -1}, {"sparrow_lid_right_inner", {1.70f, 0.738f, 0.42f}, 1},
                         {"sparrow_lid_left_outer", {-2.90f, 0.735f, 0.42f}, 1}, {"sparrow_lid_left_inner", {-1.70f, 0.738f, 0.42f}, -1}};

// The same on a Harrier, whose lids and doors are drawn where they are when they are shut (tools/space/harrier.py, in quarters of a metre there).
constexpr Lid kHarrierLids[] = {{"harrier_lid_right_outer", {4.90f, 2.80f, 0}, -1}, {"harrier_lid_right_inner", {3.30f, 2.80f, 0}, 1}, {"harrier_lid_left_outer", {-4.90f, 2.80f, 0}, 1}, {"harrier_lid_left_inner", {-3.30f, 2.80f, 0}, -1}};
constexpr Lid kHarrierDoors[] = {{"harrier_door_right", {0.90f, -2.79f, 0}, 1}, {"harrier_door_left", {-0.90f, -2.79f, 0}, -1}};
constexpr float kHarrierOpens = 118, kHarrierDrops = 174;       // degrees
// Its weapons are those of a fighter, larger: what the arms of a laser turn around, where a laser hangs while it lies in its bay, and the gun below the nose, which comes straight down.
constexpr float kLasersLarger = 1.4f, kGunLarger = 1.7f, kHarrierSwing = 72, kGunComesDown = 1.17f;
constexpr vec3 kHarrierArms = {4.10f, 2.10f, 1.60f}, kHarrierLaser = {4.10f, 2.352f, 0.01f}, kHarrierGun = {0, -2.28f, -3.75f};

// Ships out of flat planes (tools/space/facets.py) keep everything in holes below two doors: the middle of each on the skin, which way it looks out, and how wide it is. The same numbers are printed by shrike.py and gyrfalcon.py.
struct Hole { vec3 at, out; float wide, deep; };
constexpr float kDoorsTurn = 155, kMissileDoors = 100;          // degrees: nearly flat on the hull, so that a laser can turn over them; those of missiles hang down
constexpr float kShrikeLasers = 1.25f, kGyrfalconLasers = 1.15f, kGyrfalconGuns = 1.05f;        // times those of a fighter
constexpr Hole kShrikeLaser = {{4.0058f, 1.5239f, -4.3038f}, {0.26277f, 0.94889f, -0.17480f}, 1.10f, 1.05f}, kShrikeRack = {{4.15f, -1.60f, -4.10f}, {0, -0.99597f, -0.08964f}, 1.15f, 1.14f};
constexpr Hole kGyrfalconLaser = {{2.7573f, 1.6178f, 0.5501f}, {0.30447f, 0.95252f, 0.00242f}, 1.00f, 0.92f}, kGyrfalconGun = {{3.05f, -1.86f, -1.60f}, {0, -1, 0}, 0.92f, 0.90f}, kGyrfalconRack = {{0, -1.84f, 2.40f}, {0, -1, 0}, 1.15f, 1.14f};
// The gun of a Shrike lies below the seat, behind two shutters, and slides straight ahead; it jumps back when it fires. Two plates along the walls of the notch shut before it (key B).
constexpr vec3 kShrikeGun = {0, -0.66f, -5.47f}, kShrikePlate = {1.93f, 0, -12.0f};
constexpr float kShrikeSlides = 2.5f, kShrikeJumps = 0.7f, kShrikeMouth = 3.2f, kShutters = 0.40f, kPlateRests = 3.4f;

// The gun in the belly: its two lids, what its two pairs of arms turn around, where these hold its sled while it lies there, and the middle of the ring on which it turns.
constexpr Lid kHatches[] = {{"fighter_hatch_right", {0.42f, -1.119f, -1.63f}, 1}, {"fighter_hatch_left", {-0.42f, -1.119f, -1.63f}, -1}};
constexpr Lid kSparrowHatches[] = {{"sparrow_hatch_right", {0.42f, -1.119f, -1.63f}, 1}, {"sparrow_hatch_left", {-0.42f, -1.119f, -1.63f}, -1}};
constexpr vec3 kCradle[] = {{0, -0.50f, 0.25f}, {0, -0.50f, -1.55f}}, kSled = {0, -0.574f, -0.597f}, kGun = {0, -0.80f, -1.497f};
constexpr float kLowers = 75, kHatchOpens = 174, kBarrelSlides = 1.45f, kGunMouth = 2.18f, kGunUp = 0.04f, kGunDown = 0.10f;      // degrees; metres, the last from kGun to the end of the barrel while it is in

// What lies in the hatches, by the numbers of Arms (tools/space/arms.py). A pod hangs where it stands in the ship's frame, at both sides; in its own: the hinges of its doors, and how far its rack comes down.
constexpr const char* kLasers[kArmsOfEach] = {"fighter_laser", "arm_pulse", "arm_lance"};
constexpr const char* kGuns[kArmsOfEach] = {"fighter_gun", "arm_scatter", "arm_rail"};
constexpr const char* kGunBarrels[kArmsOfEach] = {"fighter_barrel", "arm_scatter_barrel", "arm_rail_barrel"};
constexpr const char* kRacks[kArmsOfEach] = {"arm_seekers", "arm_swarm", "arm_torpedo"};
constexpr vec3 kPod = {3.90f, -0.60f, 2.30f}, kDoor = {0.525f, -0.495f, 0};
constexpr float kDoorOpens = 97, kOuterOpens = 142, kRackDown = 0.42f;          // degrees, the outer one has more room; metres

// The barrels of raiders: how far they slide back into their houses, and where they end when they are out.
struct Barrels { const char* mesh; float slides; vec3 mouth; };
Barrels barrels_of(ShipKind kind)
{
    if (is_heavy(kind)) return {"marabou_gun", 4.0f, {3.2f, -1.6f, -15.0f}};
    return {"skua_gun", 2.0f, {1.4f, -0.45f, -6.6f}};
}

float between(float a, float b, float x) { return glm::smoothstep(a, b, x); }
glm::mat4 larger(const glm::mat4& at, float by) { return glm::scale(at, vec3(by)); }
glm::mat4 turned(const vec3& around, float degrees, const vec3& axis) { return glm::rotate(glm::translate(glm::mat4(1), around), glm::radians(degrees), axis); }

}   // namespace

// A turn that takes -z to a direction.
glm::mat4 facing_to(const vec3& way) { return glm::rotate(glm::rotate(glm::mat4(1), std::atan2(-way.x, -way.z), vec3(0, 1, 0)), std::asin(glm::clamp(way.y, -1.0f, 1.0f)), vec3(1, 0, 0)); }

vec3 mounts_aim(const Ship& ship)
{
    for (size_t i = 0; i < kMostGuns; ++i) if (ship.arms.guns[i].gun != Gun::None && !ship.arms.guns[i].fixed) return ship.guns[i].aim;
    return ship.guns[0].aim;
}

namespace {

// The frame of a hole: its middle, y out of the hull, z back along it.
glm::mat4 frame_of(const Hole& h, bool left)
{
    const vec3 mirror = {left ? -1.0f : 1.0f, 1, 1}, y = glm::normalize(h.out * mirror), z = glm::normalize(glm::cross(vec3(y.y > 0 ? 1.0f : -1.0f, 0, 0), y));
    return glm::mat4(glm::vec4(glm::cross(y, z), 0), glm::vec4(y, 0), glm::vec4(z, 0), glm::vec4(h.at * mirror, 1));
}

// book-begin: holes
// A Shrike and a Gyrfalcon: first the doors of each hole, then a lift brings up what lies in it, and at the end it looks where the pilot does.
Mounts holes_of(ShipKind kind, float armed, const vec3& aim, float kick, const Arms& has, const std::array<float, 3>* each, float shut)
{
    Mounts m;
    const auto add = [&](const char* mesh, uint32_t materials, const glm::mat4& at) { m.parts[static_cast<size_t>(m.count++)] = {mesh, materials, at}; };
    const bool shrike = kind == ShipKind::Shrike;
    const float shine = each ? (*each)[0] : armed, throw_ = each ? (*each)[1] : armed, let = each ? (*each)[2] : armed;
    const auto doors = [&](const Hole& h, bool left, const char* right_door, const char* left_door, float turns, float out) {
        const glm::mat4 f = frame_of(h, left);
        for (const float side : {1.0f, -1.0f}) add(side > 0 ? right_door : left_door, 3, glm::rotate(glm::translate(f, vec3(side * h.wide / 2, 0, 0)), glm::radians(-side * turns * between(0, 0.40f, out)), vec3(0, 0, 1)));
        return f;
    };
    const auto comes = [&](float out) { return between(0.34f, 0.80f, out) + 0.035f * std::sin(3.14159265f * between(0.80f, 0.96f, out)); };         // a little too far, and back: one sees that it is heavy
    const auto way_of = [&](const GunFit& fit, float out) { return glm::normalize(glm::mix(vec3(0, 0, -1), fit.fixed ? vec3(0, 0, -1) : aim, between(0.82f, 1.0f, out))); };
    const auto shining = std::min<size_t>(static_cast<size_t>(has.guns[0].gun), 2), thrown = std::clamp<size_t>(static_cast<size_t>(has.guns[1].gun), 3, 5) - 3;
    const auto lifted = [&](const glm::mat4& f, const Hole& h, float high, float back) { return glm::scale(glm::translate(f, vec3(0, high, back)), vec3(0.9f, (high + h.deep - 0.02f) / 0.6f, 0.9f)); };

    const Hole& laser = shrike ? kShrikeLaser : kGyrfalconLaser;
    const float size = shrike ? kShrikeLasers : kGyrfalconLasers, rests = shrike ? 0.47f : 0.46f, high = -rests + (rests + 0.75f) * comes(shine);
    for (const int s : {0, 1}) {
        const glm::mat4 f = doors(laser, s == 0, shrike ? "shrike_laser_door_right" : "gyrfalcon_laser_door_right", shrike ? "shrike_laser_door_left" : "gyrfalcon_laser_door_left", kDoorsTurn, shine);
        const vec3 at = vec3(f * glm::vec4(0, high, -0.05f, 1)), lies = -glm::normalize(vec3(f[2]));
        const vec3 looks = glm::normalize(glm::mix(lies, way_of(has.guns[0], shine), between(0.62f, 0.90f, shine)));         // along its hole until it is out of it
        add(shrike ? "shrike_lift" : "gyrfalcon_lift", 2, lifted(f, laser, high - 0.05f, 0.05f));
        add(shining ? kLasers[shining] : "arm_beam", 6, larger(glm::translate(glm::mat4(1), at) * facing_to(looks), size));
        m.lasers[s] = at + size * kMouth * looks;
        m.bays[s] = vec3(f * glm::vec4(0, 0.25f, 0.5f, 1));
    }
    // Missiles: they come out lower than the doors reach, so that they have a free way ahead.
    const Hole& rack = shrike ? kShrikeRack : kGyrfalconRack;
    for (const int s : {0, 1}) {
        if (!shrike && s == 0) continue;                    // one hole in the middle
        const glm::mat4 f = doors(rack, s == 0, shrike ? "shrike_missile_door_right" : "gyrfalcon_missile_door_right", shrike ? "shrike_missile_door_left" : "gyrfalcon_missile_door_left", kMissileDoors, let);
        add(kRacks[has.missile % kArmsOfEach], 6, glm::translate(glm::mat4(1), vec3(f * glm::vec4(0, -0.62f + 0.98f * comes(let), -0.02f, 1))));
    }
    if (shrike) {
        const float open = between(0, 0.34f, throw_), slides = kShrikeSlides * comes(throw_);
        add("shrike_shutter_right", 2, glm::translate(glm::mat4(1), vec3(kShutters * open, 0, 0))), add("shrike_shutter_left", 2, glm::translate(glm::mat4(1), vec3(-kShutters * open, 0, 0)));
        const vec3 at = kShrikeGun - vec3(0, 0, slides - kShrikeJumps * kick);
        add("shrike_gun", 3, glm::translate(glm::mat4(1), at));
        const float turned_by = kPlateRests + (90 - kPlateRests) * shut;
        add("shrike_plate_right", 2, turned(kShrikePlate, -turned_by, {0, 1, 0})), add("shrike_plate_left", 2, turned(kShrikePlate * vec3(-1, 1, 1), turned_by, {0, 1, 0}));
        m.guns[0] = m.guns[1] = kShrikeGun - vec3(0, 0, slides + kShrikeMouth), m.shoots = {0, 0, -1}, m.barrels = 1;
        m.bays[2] = {0, 0.1f, -9.9f};
        return m;
    }
    const float low = -0.40f + 1.08f * comes(throw_), slid = kBarrelSlides * (between(0.66f, 0.95f, throw_) + 0.035f * std::sin(3.14159265f * between(0.88f, 1.0f, throw_)) - 0.13f * kick);
    const vec3 to = way_of(has.guns[1], throw_), points = glm::normalize(vec3(to.x, std::clamp(to.y, -0.20f, 0.03f), to.z));          // up is the hull
    for (const int s : {0, 1}) {
        const glm::mat4 f = doors(kGyrfalconGun, s == 0, "gyrfalcon_gun_door_right", "gyrfalcon_gun_door_left", kDoorsTurn, throw_);
        const vec3 at = vec3(f * glm::vec4(0, low, 0.27f, 1));
        const glm::mat4 stands = larger(glm::translate(glm::mat4(1), at) * facing_to(points), kGyrfalconGuns);
        add("gyrfalcon_lift", 2, lifted(f, kGyrfalconGun, low - 0.05f, 0.55f));
        add(kGuns[thrown], thrown ? 6 : 1, stands), add(kGunBarrels[thrown], thrown ? 6 : 1, stands * glm::translate(glm::mat4(1), vec3(0, 0, -slid)));
        m.guns[s] = at + kGyrfalconGuns * (kGunMouth + slid) * points;
    }
    m.shoots = points, m.barrels = 2, m.bays[2] = {0, -2.0f, 1.0f};
    return m;
}
// book-end: holes

}   // namespace

// book-begin: mounts-of
Mounts mounts_of(ShipKind kind, uint8_t side, float armed, const vec3& aim, float kick, const Arms& has, const std::array<float, 3>* each, float shut)
{
    Mounts m;
    const auto add = [&](const char* mesh, uint32_t materials, const glm::mat4& at) { m.parts[static_cast<size_t>(m.count++)] = {mesh, materials, at}; };
    const float over = 0.035f * std::sin(3.14159265f * between(0.86f, 1.0f, armed));       // barrels stop a little too far out: one sees that they are heavy
    const glm::mat4 none(1);
    if (kind == ShipKind::Gnat) {                    // so small that its two guns are a part of it
        for (const int s : {0, 1}) m.guns[s] = m.lasers[s] = vec3(s ? 0.7f : -0.7f, -0.2f, -3.0f);
        m.barrels = 2;
        return m;
    }
    if (kind == ShipKind::Shrike || kind == ShipKind::Gyrfalcon) return holes_of(kind, armed, aim, kick, has, each, shut);
    if (kind == ShipKind::Harrier) {                 // tools/space/harrier.py: on each engine two lids and a laser that swings up on its arms, below the nose two doors and a gun that comes down
        const float shine = each ? (*each)[0] : armed, throw_ = each ? (*each)[1] : armed;          // of the lasers, and of the gun
        for (const Lid& lid : kHarrierLids) add(lid.mesh, 2, glm::translate(turned(lid.hinge, lid.way * kHarrierOpens * between(0, 0.38f, shine), {0, 0, 1}), -lid.hinge));
        for (const Lid& lid : kHarrierDoors) add(lid.mesh, 2, glm::translate(turned(lid.hinge, lid.way * kHarrierDrops * between(0, 0.38f, throw_), {0, 0, 1}), -lid.hinge));
        const auto way_of = [&](const GunFit& fit, float out) { return glm::normalize(glm::mix(vec3(0, 0, -1), fit.fixed ? vec3(0, 0, -1) : aim, between(0.80f, 1.0f, out))); };
        const auto shining = std::min<size_t>(static_cast<size_t>(has.guns[0].gun), 2), thrown = std::clamp<size_t>(static_cast<size_t>(has.guns[1].gun), 3, 5) - 3;
        const glm::mat4 swings = turned(kHarrierArms * vec3(0, 1, 1), kHarrierSwing * between(0.22f, 0.86f, shine), {1, 0, 0});
        add("harrier_arms", 2, swings);
        const vec3 looks = way_of(has.guns[0], shine);
        for (const int s : {0, 1}) {
            const vec3 hangs = vec3(swings * glm::vec4((kHarrierLaser - kHarrierArms) * vec3(0, 1, 1), 1)) + vec3(s ? kHarrierLaser.x : -kHarrierLaser.x, 0, 0);
            add(kLasers[shining], shining ? 6 : 2, larger(glm::translate(none, hangs) * facing_to(looks), kLasersLarger));
            m.lasers[s] = hangs + kLasersLarger * kMouth * looks;
        }
        const vec3 low = kHarrierGun - vec3(0, kGunComesDown * between(0.24f, 0.72f, throw_), 0), to = way_of(has.guns[1], throw_);
        const vec3 points = glm::normalize(vec3(to.x, std::clamp(to.y, -kGunDown, kGunUp), to.z));
        add("harrier_gun_posts", 1, glm::translate(none, low));
        const glm::mat4 stands = larger(glm::translate(none, low) * facing_to(points), kGunLarger);
        const float slid = kBarrelSlides * (between(0.62f, 0.94f, throw_) + 0.035f * std::sin(3.14159265f * between(0.86f, 1.0f, throw_)) - 0.13f * kick);
        add(kGuns[thrown], thrown ? 6 : 1, stands), add(kGunBarrels[thrown], thrown ? 6 : 1, stands * glm::translate(none, vec3(0, 0, -slid)));
        m.guns[0] = m.guns[1] = low + kGunLarger * (kGunMouth + slid) * points, m.shoots = points;
        m.barrels = 1;
        m.bays[0] = {-4.1f, 2.62f, 0.2f}, m.bays[1] = {4.1f, 2.62f, 0.2f}, m.bays[2] = {0, -2.6f, -5.6f};
        return m;
    }
    const auto laser = std::min<size_t>(static_cast<size_t>(has.guns[0].gun), 2), gun_kind = std::clamp<size_t>(static_cast<size_t>(has.guns[1].gun), 3, 5) - 3;       // the numbers in the lists above
    if (is_heavy(kind) || side != 0) {
        const Barrels b = barrels_of(kind);
        const vec3 back = {0, 0, b.slides * (1 - between(0.30f, 0.88f, armed) - over + 0.06f * kick)};
        add(b.mesh, 1, glm::translate(none, back));
        if (kind == ShipKind::Lancer) add("lancer_more", 6, none);              // what is not on every Skua, and every Marabou
        if (kind == ShipKind::Bulwark) add("bulwark_more", 6, none);
        for (const int s : {0, 1}) m.guns[s] = m.lasers[s] = b.mouth * vec3(s ? 1 : -1, 1, 1) + back;
        m.barrels = 2;
        return m;
    }

    const float lit = each ? (*each)[0] : armed, low = each ? (*each)[1] : armed, let = each ? (*each)[2] : armed;
    // On the engines: first the lids, then the arms, and at the end each laser looks where the pilot does.
    const bool sparrow = kind == ShipKind::Sparrow;     // the same hull in paint of its own
    for (const Lid& lid : sparrow ? kSparrowLids : kLids) add(lid.mesh, 2, turned(lid.hinge, lid.way * kOpens * between(0, 0.36f, lit), {0, 0, 1}));
    const glm::mat4 arms = turned(kArms, kSwing * between(0.22f, 0.86f, lit), {1, 0, 0});
    add("fighter_arms", 1, arms);
    const vec3 way = glm::normalize(glm::mix(vec3(0, 0, -1), has.guns[0].fixed ? vec3(0, 0, -1) : aim, between(0.80f, 1.0f, lit)));
    const vec3 looks = glm::normalize(vec3(way.x, std::min(way.y, kLaserUp), way.z));      // its rear end stays out of the engine
    for (const int s : {0, 1}) {
        const vec3 hangs = vec3(arms * glm::vec4(vec3(0, kLaser.y, kLaser.z) - kArms, 1)) + vec3(s ? kLaser.x : -kLaser.x, 0, 0);
        add(kLasers[laser], laser ? 6 : 2, glm::translate(none, hangs) * facing_to(looks));
        m.lasers[s] = hangs + kMouth * looks;
    }

    // In the belly: the lids fold back until they lie flat below the hull, the gun comes down on its cradle, deeper than they are, and the barrel slides out of it. So it can turn to all sides.
    for (const Lid& lid : sparrow ? kSparrowHatches : kHatches) add(lid.mesh, 2, turned(lid.hinge, lid.way * kHatchOpens * between(0, 0.32f, low), {0, 0, 1}));
    const vec3 gun_way = glm::normalize(glm::mix(vec3(0, 0, -1), has.guns[1].fixed ? vec3(0, 0, -1) : aim, between(0.80f, 1.0f, low)));
    const float lowers = -kLowers * between(0.22f, 0.76f, low);
    for (const vec3& hinge : kCradle) add("fighter_cradle", 1, turned(hinge, lowers, {1, 0, 0}));
    const vec3 sled = vec3(turned(kCradle[0], lowers, {1, 0, 0}) * glm::vec4(kSled - kCradle[0], 1)), gun = sled + kGun - kSled;
    add("fighter_sled", 1, glm::translate(none, sled));
    const vec3 points = glm::normalize(vec3(gun_way.x, std::clamp(gun_way.y, -kGunDown, kGunUp), gun_way.z));        // neither end into the hull
    const glm::mat4 stands = glm::translate(none, gun) * facing_to(points);
    const float heavy = 0.035f * std::sin(3.14159265f * between(0.86f, 1.0f, low));
    const float slid = kBarrelSlides * (between(0.62f, 0.94f, low) + heavy - 0.13f * kick);
    const uint32_t made = gun_kind ? 6 : 1;
    add(kGuns[gun_kind], made, stands), add(kGunBarrels[gun_kind], made, stands * glm::translate(none, vec3(0, 0, -slid)));

    // Below the wings: a pod at each side. Its doors swing down, and then what is in it comes lower, until it has a free way ahead.
    for (const int s : {0, 1}) {
        const glm::mat4 pod = glm::translate(none, vec3(s ? kPod.x : -kPod.x, kPod.y, kPod.z));
        add("arm_pod", 6, pod);
        for (const float side : {-1.0f, 1.0f}) {
            const glm::mat4 door = turned({side * kDoor.x, kDoor.y, 0}, side * ((side > 0) == (s == 1) ? kOuterOpens : kDoorOpens) * between(0, 0.42f, let), {0, 0, 1});
            add("arm_pod_door", 6, pod * (side > 0 ? glm::rotate(door, glm::radians(180.0f), vec3(0, 1, 0)) : door));
        }
        add(kRacks[has.missile % kArmsOfEach], 6, glm::translate(pod, vec3(0, -kRackDown * between(0.30f, 1.0f, let), 0)));
    }
    m.shoots = points;
    m.guns[0] = m.guns[1] = gun + (kGunMouth + slid) * points;
    m.barrels = 1;
    m.bays[0] = {-2.3f, 0.75f, -0.35f}, m.bays[1] = {2.3f, 0.75f, -0.35f}, m.bays[2] = {0, -0.98f, -2.9f};
    return m;
}
// book-end: mounts-of
