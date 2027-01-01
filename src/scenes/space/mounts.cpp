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

// Ships out of flat planes (tools/space/facets.py) keep everything in holes below two doors: the middle of each on the skin, which way it looks out, and how wide it is. The same numbers are printed by shrike.py and gyrfalcon.py.
struct Hole { vec3 at, out; float wide, deep; };
constexpr float kDoorsTurn = 155, kMissileDoors = 100;          // degrees: nearly flat on the hull, so that a laser can turn over them; those of missiles hang down
constexpr float kShrikeLasers = 1.25f, kGyrfalconLasers = 1.15f, kGyrfalconGuns = 1.05f;        // times those of a fighter
constexpr Hole kShrikeLaser = {{4.0058f, 1.5239f, -4.3038f}, {0.26277f, 0.94889f, -0.17480f}, 1.10f, 1.05f}, kShrikeRack = {{4.15f, -1.60f, -4.10f}, {0, -0.99597f, -0.08964f}, 1.15f, 1.14f};
constexpr Hole kGyrfalconLaser = {{2.7573f, 1.6178f, 0.5501f}, {0.30447f, 0.95252f, 0.00242f}, 1.00f, 0.92f}, kGyrfalconGun = {{3.05f, -1.86f, -1.60f}, {0, -1, 0}, 0.92f, 0.90f}, kGyrfalconRack = {{0, -1.84f, 2.40f}, {0, -1, 0}, 1.15f, 1.14f};
constexpr float kBuzzardLasers = 1.25f, kBuzzardGuns = 1.4f;
constexpr Hole kBuzzardLaser = {{9.96f, 1.962f, 3.60f}, {0, 1, 0}, 1.10f, 1.05f}, kBuzzardGun = {{3.06f, 3.912f, -1.70f}, {0, 1, 0}, 1.10f, 1.05f}, kBuzzardRack = {{9.96f, -1.062f, 6.30f}, {0, -1, 0}, 1.15f, 1.14f};
constexpr Hole kHarrierLaser = {{5.0635f, 1.2410f, -6.0001f}, {0.24191f, 0.97026f, -0.00856f}, 1.10f, 1.05f}, kHarrierGun = {{0.0000f, -2.5758f, -6.5502f}, {0.00000f, -0.99988f, -0.01538f}, 1.10f, 1.05f}, kHarrierRack = {{6.8435f, -3.1500f, 7.5000f}, {-0.24192f, -0.97029f, 0.00162f}, 1.15f, 1.14f};
// The drums ahead of its shoulders, which throw its bow around: where each lies, how far it is rolled outwards with its block, and how far it turns when he pulls as hard as he can (degrees).
constexpr vec3 kDrum = {4.28f, -0.22f, -9.62f};
constexpr float kDrumRolled = 14, kDrumPitch = 62, kDrumRoll = 40, kDrumYaw = 46;
// What a Lancer carries (tools/space/lancer.py prints these): its lance in a long hole on the crest, below two doors; a gun in each flank, behind one door that swings up. `down`: across that hole, from its upper edge, where the door hangs.
constexpr Hole kLancerLance = {{0, 2.4785f, -2.3025f}, {0, 0.96802f, -0.25088f}, 0.84f, 0.98f}, kLancerGun = {{1.6239f, -0.2198f, -3.2004f}, {0.99889f, 0.01519f, -0.04469f}, 0.86f, 0.82f};
constexpr vec3 kLancerDown = {0.01518f, -0.99988f, -0.00068f};
constexpr float kLancerJacks = 0.88f, kLancerGuns = 0.80f, kLanceMouth = 2.43f, kLanceDoors = 165, kFlankDoor = 112;       // how large jacks and guns are; metres from where the lance turns to its front; degrees
// A Gnat has two small ones, and its sides have nothing in common: a laser in the outer edge of the box over its engine, at the left, and a gun beside the seat (tools/space/gnat.py prints both).
constexpr Hole kGnatLaser = {{-2.0255f, 0.8458f, -0.4200f}, {-0.68232f, 0.73106f, 0}, 0.40f, 0.42f}, kGnatGun = {{1.8043f, 0.3119f, -0.2900f}, {0.53967f, 0.84188f, 0}, 0.40f, 0.42f};
constexpr float kGnatJacks = 0.40f, kGnatLasers = 0.50f, kGnatGuns = 0.38f;
// What a Bulwark carries (tools/space/bulwark.py prints these): a gun in each shoulder, a laser in the belly below each, and at the left only, six tubes for missiles below two flaps.
constexpr Hole kBulwarkGun = {{6.6015f, 2.2577f, -9.4206f}, {0.36773f, 0.91613f, -0.15963f}, 1.10f, 1.00f}, kBulwarkLaser = {{4.75f, -3.6046f, -9.1003f}, {0, -0.99676f, -0.08038f}, 1.10f, 1.05f}, kBulwarkTubes = {{-5.5015f, 2.9483f, -2.5499f}, {-0.37227f, 0.92743f, 0.03596f}, 1.56f, 0.78f};
constexpr float kBulwarkLasers = 1.25f, kBulwarkGuns = 1.12f, kFlaps = 118;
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
// What stands low over the skin looks neither into it nor so far up that its other end does: between these two, the sines of both angles.
vec3 over_skin(const vec3& looks, const vec3& out, float least, float most) { return glm::normalize(looks + (std::clamp(glm::dot(looks, out), least, most) - glm::dot(looks, out)) * out); }
glm::mat4 larger(const glm::mat4& at, float by) { return glm::scale(at, vec3(by)); }
glm::mat4 turned(const vec3& around, float degrees, const vec3& axis) { return glm::rotate(glm::translate(glm::mat4(1), around), glm::radians(degrees), axis); }

}   // namespace

// A turn that takes -z to a direction.
glm::mat4 facing_to(const vec3& way) { return glm::rotate(glm::rotate(glm::mat4(1), std::atan2(-way.x, -way.z), vec3(0, 1, 0)), std::asin(glm::clamp(way.y, -1.0f, 1.0f)), vec3(1, 0, 0)); }

// book-begin: drums
glm::mat4 drum_of(bool left, const vec3& pulls)
{
    const float s = left ? -1.0f : 1.0f, turns = kDrumPitch * pulls.x + s * (kDrumRoll * pulls.z - kDrumYaw * pulls.y);
    return turned(kDrum * vec3(s, 1, 1), -s * kDrumRolled, {0, 0, 1}) * glm::rotate(glm::mat4(1), glm::radians(std::clamp(turns, -80.0f, 80.0f)), vec3(1, 0, 0));
}
// book-end: drums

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

// book-begin: jack
// What carries a weapon out of its hole (tools/space/jack.py, whose numbers these are, for a hole one metre wide): two pairs of arms with elbows, a ram between the elbows, a table, and a fork that turns on it.
constexpr float kLink = 0.72f, kPins = 0.10f, kTableUnder = 0.415f, kRackTableUnder = 0.455f, kFloorPins = 0.045f;
struct Jack { float size, wide; };      // how large all of it is; and how much wider than that, for racks, which fill their hole

// Where the elbows are is all there is to work out: as far from the pin on the floor as from the one below the table. frame: that of the hole. weapon: its middle there. looks: which way it points, seen from the ship; nullptr: a rack, which does not turn.
template <class Add> void jack(const Add& add, const glm::mat4& frame, const Hole& hole, const Jack& j, const vec3& weapon, const vec3* looks)
{
    const float link = kLink * j.size, pins = kPins * j.size, floor = -hole.deep + kFloorPins * j.size;
    const float table = weapon.y - (looks ? kTableUnder : kRackTableUnder) * j.size, half = 0.5f * std::max(table - floor, 0.0f);
    const float reach = std::sqrt(std::max(link * link - half * half, 0.0f));               // from the pins to the elbow, along the ship
    const float middle = 0.5f * (floor + table);
    const auto sized = [&](const glm::mat4& at) { return glm::scale(at, vec3(j.size * j.wide, j.size, j.size)); };
    const auto put = [&](const char* mesh, const vec3& at, const vec3& way) {                // way: where its -z goes, in the plane of the arms
        const vec3 z = -glm::normalize(way);
        add(mesh, 3, frame * sized(glm::mat4(glm::vec4(1, 0, 0, 0), glm::vec4(glm::cross(z, vec3(1, 0, 0)), 0), glm::vec4(z, 0), glm::vec4(at, 1))));
    };
    put("arm_jack_base", {0, floor, weapon.z}, {0, 0, -1});
    vec3 elbows[2];
    for (const int s : {0, 1}) {
        const float to = s ? 1.0f : -1.0f;                                                   // the pair ahead, and the one behind
        const vec3 below = {0, floor, weapon.z + to * pins}, above = {0, table, weapon.z + to * pins};
        elbows[s] = {0, middle, weapon.z + to * (pins + reach)};
        put("arm_jack_lower", below, elbows[s] - below), put("arm_jack_upper", above, elbows[s] - above);
    }
    put("arm_jack_cylinder", elbows[1], {0, 0, -1}), put("arm_jack_rod", elbows[0], {0, 0, -1});
    put(looks ? "arm_jack_table" : "arm_jack_rack", weapon, {0, 0, -1});
    if (!looks) return;
    const vec3 out = vec3(frame[1]), x = glm::normalize(glm::cross(out, -*looks));
    add("arm_jack_swivel", 3, sized(glm::mat4(glm::vec4(x, 0), glm::vec4(out, 0), glm::vec4(glm::cross(x, out), 0), glm::vec4(vec3(frame * glm::vec4(weapon, 1)), 1))));
}
// A weapon between the ears of that fork: it looks there, and its top is away from the hull.
glm::mat4 in_fork(const vec3& looks, const vec3& out)
{
    const vec3 x = glm::normalize(glm::cross(out, -looks));
    return glm::mat4(glm::vec4(x, 0), glm::vec4(glm::cross(-looks, x), 0), glm::vec4(-looks, 0), glm::vec4(0, 0, 0, 1));
}
// book-end: jack

// book-begin: holes
// A Shrike, a Gyrfalcon, a Buzzard and a Harrier: first the doors of each hole, then a jack brings up what lies in it, and at the end it looks where the pilot does.
Mounts holes_of(ShipKind kind, float armed, const vec3& aim, float kick, const Arms& has, const std::array<float, 3>* each, float shut, const vec3& pulls)
{
    Mounts m;
    const auto add = [&](const char* mesh, uint32_t materials, const glm::mat4& at) { m.parts[static_cast<size_t>(m.count++)] = {mesh, materials, at}; };
    const bool shrike = kind == ShipKind::Shrike, buzzard = kind == ShipKind::Buzzard, harrier = kind == ShipKind::Harrier;
    const float shine = each ? (*each)[0] : armed, throw_ = each ? (*each)[1] : armed, let = each ? (*each)[2] : armed;
    const auto doors = [&](const Hole& h, bool left, const char* right_door, const char* left_door, float turns, float out) {
        const glm::mat4 f = frame_of(h, left);
        for (const float side : {1.0f, -1.0f}) add(side > 0 ? right_door : left_door, 3, glm::rotate(glm::translate(f, vec3(side * h.wide / 2, 0, 0)), glm::radians(-side * turns * between(0, 0.40f, out)), vec3(0, 0, 1)));
        return f;
    };
    const auto comes = [&](float out) { return between(0.34f, 0.80f, out) + 0.035f * std::sin(3.14159265f * between(0.80f, 0.96f, out)); };         // a little too far, and back: one sees that it is heavy
    const auto way_of = [&](const GunFit& fit, float out) { return glm::normalize(glm::mix(vec3(0, 0, -1), fit.fixed ? vec3(0, 0, -1) : aim, between(0.82f, 1.0f, out))); };
    // book-begin: lance
    if (kind == ShipKind::Lancer) {
        const float up = -0.42f + 0.90f * comes(shine);
        const glm::mat4 crest = doors(kLancerLance, false, "lancer_lance_door_right", "lancer_lance_door_left", kLanceDoors, shine);
        const vec3 hangs = {0, up, 0.83f}, at = vec3(crest * glm::vec4(hangs, 1)), to = way_of(has.guns[0], shine);
        const vec3 level = glm::normalize(vec3(to.x, std::max(to.y, -0.10f), to.z));                                   // below it is the crest
        const vec3 looks = glm::normalize(glm::mix(-glm::normalize(vec3(crest[2])), level, between(0.62f, 0.90f, shine)));
        jack(add, crest, kLancerLance, {kLancerJacks, kLancerLance.wide / kLancerJacks}, hangs, &looks);
        add("lancer_lance", 3, glm::translate(glm::mat4(1), at) * in_fork(looks, vec3(crest[1])));
        m.beams = 1, m.lasers[0] = m.lasers[1] = at + kLanceMouth * looks, m.bays[0] = m.bays[1] = vec3(crest * glm::vec4(0, 0.30f, -0.7f, 1));
        const float out = -0.34f + 0.96f * comes(throw_), slid = kBarrelSlides * (between(0.66f, 0.95f, throw_) + 0.035f * std::sin(3.14159265f * between(0.88f, 1.0f, throw_)) - 0.13f * kick);
        const vec3 aims = way_of(has.guns[1], throw_);
        for (const int s : {0, 1}) {                        // the right one first. Across it x points down, so at the left z points ahead
            const vec3 mirror = {s ? -1.0f : 1.0f, 1, 1}, x = glm::normalize(kLancerDown * mirror), y = glm::normalize(kLancerGun.out * mirror);
            const glm::mat4 f(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(glm::cross(x, y), 0), glm::vec4(kLancerGun.at * mirror, 1));
            add(s ? "lancer_gun_door_left" : "lancer_gun_door_right", 3, glm::rotate(glm::translate(f, vec3(-kLancerGun.wide / 2, 0, 0)), glm::radians(kFlankDoor * between(0, 0.40f, throw_)), vec3(0, 0, 1)));
            const vec3 lies = {0, out, s ? -0.21f : 0.21f}, place = vec3(f * glm::vec4(lies, 1));
            const vec3 points = glm::normalize(vec3(s ? std::min(aims.x, 0.0f) : std::max(aims.x, 0.0f), std::clamp(aims.y, -0.22f, 0.25f), aims.z));          // not into the ship, and not into the door
            jack(add, f, kLancerGun, {kLancerJacks, kLancerGun.wide / kLancerJacks}, lies, &points);
            const glm::mat4 stands = larger(glm::translate(glm::mat4(1), place) * in_fork(points, y), kLancerGuns);
            add("fighter_gun", 1, stands), add("fighter_barrel", 1, stands * glm::translate(glm::mat4(1), vec3(0, 0, -slid)));
            m.guns[s] = place + kLancerGuns * (kGunMouth + slid) * points;
        }
        m.barrels = 2, m.bays[2] = vec3(0, 2.9f, -3.2f);
        return m;
    }
    // book-end: lance
    // book-begin: bulwark-weapons
    if (kind == ShipKind::Bulwark) {
        const float down = -0.47f + 1.22f * comes(shine), up = -0.45f + 1.29f * comes(throw_), slid = kBarrelSlides * (between(0.66f, 0.95f, throw_) + 0.035f * std::sin(3.14159265f * between(0.88f, 1.0f, throw_)) - 0.13f * kick);
        const vec3 to = way_of(has.guns[0], shine), below = glm::normalize(vec3(to.x, std::min(to.y, 0.10f), to.z)), aims = way_of(has.guns[1], throw_), above = glm::normalize(vec3(aims.x, std::clamp(aims.y, -0.06f, 0.16f), aims.z));       // neither into the hull; and a gun that looked higher would dip its rear into its door
        for (const int s : {0, 1}) {
            const glm::mat4 belly = doors(kBulwarkLaser, s == 0, "bulwark_laser_door_right", "bulwark_laser_door_left", kLanceDoors, shine);
            const vec3 hangs = {0, down, -0.05f}, at = vec3(belly * glm::vec4(hangs, 1)), looks = glm::normalize(glm::mix(-vec3(belly[2]), below, between(0.62f, 0.90f, shine)));
            jack(add, belly, kBulwarkLaser, {kBulwarkLaser.wide, 1}, hangs, &looks);
            add("arm_beam", 6, larger(glm::translate(glm::mat4(1), at) * in_fork(looks, vec3(belly[1])), kBulwarkLasers));
            m.lasers[s] = at + kBulwarkLasers * kMouth * looks;
            const glm::mat4 shoulder = doors(kBulwarkGun, s == 0, "bulwark_gun_door_right", "bulwark_gun_door_left", kLanceDoors, throw_);
            const vec3 lies = {0, up, 0.29f}, place = vec3(shoulder * glm::vec4(lies, 1)), points = glm::normalize(glm::mix(-vec3(shoulder[2]), above, between(0.62f, 0.90f, throw_)));
            jack(add, shoulder, kBulwarkGun, {1.12f, kBulwarkGun.wide / 1.12f}, lies, &points);
            const glm::mat4 stands = larger(glm::translate(glm::mat4(1), place) * in_fork(points, vec3(shoulder[1])), kBulwarkGuns);
            add("fighter_gun", 1, stands), add("fighter_barrel", 1, stands * glm::translate(glm::mat4(1), vec3(0, 0, -slid)));
            m.guns[s] = place + kBulwarkGuns * (kGunMouth + slid) * points, m.bays[s] = vec3(shoulder * glm::vec4(0, 0.30f, 0.9f, 1));
        }
        const glm::mat4 tubes = doors(kBulwarkTubes, false, "bulwark_flap_right", "bulwark_flap_left", kFlaps, let);
        m.barrels = 2, m.shoots = above, m.bays[2] = vec3(tubes * glm::vec4(0, 0.45f, 0, 1));              // in the belly the lamps in the compartments do
        return m;
    }
    // book-end: bulwark-weapons
    const auto shining = std::min<size_t>(static_cast<size_t>(has.guns[0].gun), 2), thrown = std::clamp<size_t>(static_cast<size_t>(has.guns[1].gun), 3, 5) - 3;
    // book-begin: small-holes
    if (is_gnat(kind)) {
        const bool own = kind == ShipKind::GnatOwn;      // the same doors in other paint
        const float up = -0.215f + 0.455f * comes(shine), out = -0.165f + 0.405f * comes(throw_);
        const glm::mat4 f = doors(kGnatLaser, false, own ? "gnat_own_laser_door_right" : "gnat_laser_door_right", own ? "gnat_own_laser_door_left" : "gnat_laser_door_left", kDoorsTurn, shine), g = doors(kGnatGun, false, own ? "gnat_own_gun_door_right" : "gnat_gun_door_right", own ? "gnat_own_gun_door_left" : "gnat_gun_door_left", kDoorsTurn, throw_);
        const vec3 at = vec3(f * glm::vec4(0, up, 0, 1)), stands = vec3(g * glm::vec4(0, out, 0.10f, 1));
        const vec3 looks = glm::normalize(glm::mix(vec3(0, 0, -1), over_skin(way_of(has.guns[0], shine), vec3(f[1]), -0.10f, 0.35f), between(0.62f, 0.90f, shine))), points = over_skin(way_of(has.guns[1], throw_), vec3(g[1]), -0.05f, 0.20f);
        jack(add, f, kGnatLaser, {kGnatJacks, 1}, {0, up, 0}, &looks);
        add(shining ? kLasers[shining] : "arm_beam", 6, larger(glm::translate(glm::mat4(1), at) * in_fork(looks, vec3(f[1])), kGnatLasers));
        jack(add, g, kGnatGun, {kGnatJacks, 1}, {0, out, 0.10f}, &points);
        const float slid = kBarrelSlides * (between(0.66f, 0.95f, throw_) + 0.035f * std::sin(3.14159265f * between(0.88f, 1.0f, throw_)) - 0.13f * kick);
        const glm::mat4 gun = larger(glm::translate(glm::mat4(1), stands) * in_fork(points, vec3(g[1])), kGnatGuns);
        add(kGuns[thrown], thrown ? 6 : 1, gun), add(kGunBarrels[thrown], thrown ? 6 : 1, gun * glm::translate(glm::mat4(1), vec3(0, 0, -slid)));
        m.lasers[0] = m.lasers[1] = at + kGnatLasers * kMouth * looks, m.beams = 1;
        m.guns[0] = m.guns[1] = stands + kGnatGuns * (kGunMouth + slid) * points, m.shoots = points, m.barrels = 1;
        m.bays[0] = m.bays[1] = vec3(f * glm::vec4(0, 0.16f, 0.30f, 1)), m.bays[2] = vec3(g * glm::vec4(0, 0.16f, 0.30f, 1));
        return m;
    }
    // book-end: small-holes
    const Hole& laser = shrike ? kShrikeLaser : buzzard ? kBuzzardLaser : harrier ? kHarrierLaser : kGyrfalconLaser;
    const float size = shrike ? kShrikeLasers : buzzard || harrier ? kBuzzardLasers : kGyrfalconLasers, rests = shrike || buzzard || harrier ? 0.47f : 0.46f, high = -rests + (rests + 0.75f) * comes(shine);
    for (const int s : {0, 1}) {
        const glm::mat4 f = doors(laser, s == 0, shrike ? "shrike_laser_door_right" : buzzard ? "buzzard_laser_door_right" : harrier ? "harrier_laser_door_right" : "gyrfalcon_laser_door_right", shrike ? "shrike_laser_door_left" : buzzard ? "buzzard_laser_door_left" : harrier ? "harrier_laser_door_left" : "gyrfalcon_laser_door_left", kDoorsTurn, shine);
        const vec3 at = vec3(f * glm::vec4(0, high, -0.05f, 1)), lies = -glm::normalize(vec3(f[2]));
        const vec3 looks = glm::normalize(glm::mix(lies, way_of(has.guns[0], shine), between(0.62f, 0.90f, shine)));         // along its hole until it is out of it
        jack(add, f, laser, {laser.wide, 1}, {0, high, -0.05f}, &looks);
        add(shining ? kLasers[shining] : "arm_beam", 6, larger(glm::translate(glm::mat4(1), at) * in_fork(looks, vec3(f[1])), size));
        m.lasers[s] = at + size * kMouth * looks;
        m.bays[s] = vec3(f * glm::vec4(0, 0.25f, 0.5f, 1));
    }
    // Missiles: they come out lower than the doors reach, so that they have a free way ahead.
    const Hole& rack = shrike ? kShrikeRack : buzzard ? kBuzzardRack : harrier ? kHarrierRack : kGyrfalconRack;
    for (const int s : {0, 1}) {
        if (!shrike && !buzzard && !harrier && s == 0) continue;                    // one hole in the middle
        const glm::mat4 f = doors(rack, s == 0, shrike ? "shrike_missile_door_right" : buzzard ? "buzzard_missile_door_right" : harrier ? "harrier_missile_door_right" : "gyrfalcon_missile_door_right", shrike ? "shrike_missile_door_left" : buzzard ? "buzzard_missile_door_left" : harrier ? "harrier_missile_door_left" : "gyrfalcon_missile_door_left", harrier ? kMissileDoors + 6 : kMissileDoors, let);
        const vec3 hangs = {0, -0.62f + 0.98f * comes(let), -0.02f};
        jack(add, f, rack, {1, 1.2f}, hangs, nullptr);
        add(kRacks[has.missile % kArmsOfEach], 6, glm::translate(glm::mat4(1), vec3(f * glm::vec4(hangs, 1))));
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
    if (buzzard) {                                          // one gun, on the roof beside him: it looks over the bow, and down to the sides as far as the roof lets it
        const float up = -0.45f + 1.23f * comes(throw_), slid = kBarrelSlides * (between(0.66f, 0.95f, throw_) + 0.035f * std::sin(3.14159265f * between(0.88f, 1.0f, throw_)) - 0.13f * kick);
        const vec3 to = way_of(has.guns[1], throw_), points = glm::normalize(vec3(to.x, std::clamp(to.y, -0.03f, 0.10f), to.z));
        const glm::mat4 f = doors(kBuzzardGun, false, "buzzard_gun_door_right", "buzzard_gun_door_left", kDoorsTurn, throw_);
        const vec3 at = vec3(f * glm::vec4(0, up, 0.37f, 1));
        jack(add, f, kBuzzardGun, {1.12f, kBuzzardGun.wide / 1.12f}, {0, up, 0.37f}, &points);
        const glm::mat4 stands = larger(glm::translate(glm::mat4(1), at) * in_fork(points, {0, 1, 0}), kBuzzardGuns);
        add(kGuns[thrown], thrown ? 6 : 1, stands), add(kGunBarrels[thrown], thrown ? 6 : 1, stands * glm::translate(glm::mat4(1), vec3(0, 0, -slid)));
        m.guns[0] = m.guns[1] = at + kBuzzardGuns * (kGunMouth + slid) * points, m.shoots = points, m.barrels = 1;
        m.bays[2] = vec3(f * glm::vec4(0, 0.25f, 1.0f, 1));
        return m;
    }
    if (harrier) {                                          // one large gun in the belly, and the two drums
        const float down = -0.45f + 1.23f * comes(throw_), slid = kBarrelSlides * (between(0.66f, 0.95f, throw_) + 0.035f * std::sin(3.14159265f * between(0.88f, 1.0f, throw_)) - 0.13f * kick);
        const vec3 to = way_of(has.guns[1], throw_), points = glm::normalize(vec3(to.x, std::clamp(to.y, -0.10f, 0.03f), to.z));          // up is the hull
        const glm::mat4 f = doors(kHarrierGun, false, "harrier_gun_door_right", "harrier_gun_door_left", kDoorsTurn, throw_);
        const vec3 at = vec3(f * glm::vec4(0, down, 0.37f, 1));
        jack(add, f, kHarrierGun, {1.12f, kHarrierGun.wide / 1.12f}, {0, down, 0.37f}, &points);
        const glm::mat4 stands = larger(glm::translate(glm::mat4(1), at) * facing_to(points), kBuzzardGuns);
        add(kGuns[thrown], thrown ? 6 : 1, stands), add(kGunBarrels[thrown], thrown ? 6 : 1, stands * glm::translate(glm::mat4(1), vec3(0, 0, -slid)));
        for (const int s : {0, 1}) add("harrier_turner", 3, drum_of(s == 0, pulls));
        m.guns[0] = m.guns[1] = at + kBuzzardGuns * (kGunMouth + slid) * points, m.shoots = points, m.barrels = 1;
        m.bays[2] = vec3(f * glm::vec4(0, 0.25f, 1.0f, 1));
        return m;
    }
    const float low = -0.40f + 1.08f * comes(throw_), slid = kBarrelSlides * (between(0.66f, 0.95f, throw_) + 0.035f * std::sin(3.14159265f * between(0.88f, 1.0f, throw_)) - 0.13f * kick);
    const vec3 to = way_of(has.guns[1], throw_), points = glm::normalize(vec3(to.x, std::clamp(to.y, -0.20f, 0.03f), to.z));          // up is the hull
    for (const int s : {0, 1}) {
        const glm::mat4 f = doors(kGyrfalconGun, s == 0, "gyrfalcon_gun_door_right", "gyrfalcon_gun_door_left", kDoorsTurn, throw_);
        const vec3 at = vec3(f * glm::vec4(0, low, 0.27f, 1));
        const glm::mat4 stands = larger(glm::translate(glm::mat4(1), at) * facing_to(points), kGyrfalconGuns);
        jack(add, f, kGyrfalconGun, {0.98f, kGyrfalconGun.wide / 0.98f}, {0, low, 0.27f}, &points);
        add(kGuns[thrown], thrown ? 6 : 1, stands), add(kGunBarrels[thrown], thrown ? 6 : 1, stands * glm::translate(glm::mat4(1), vec3(0, 0, -slid)));
        m.guns[s] = at + kGyrfalconGuns * (kGunMouth + slid) * points;
    }
    m.shoots = points, m.barrels = 2, m.bays[2] = {0, -2.0f, 1.0f};
    return m;
}
// book-end: holes

}   // namespace

// book-begin: mounts-of
Mounts mounts_of(ShipKind kind, uint8_t side, float armed, const vec3& aim, float kick, const Arms& has, const std::array<float, 3>* each, float shut, const vec3& pulls)
{
    Mounts m;
    const auto add = [&](const char* mesh, uint32_t materials, const glm::mat4& at) { m.parts[static_cast<size_t>(m.count++)] = {mesh, materials, at}; };
    const float over = 0.035f * std::sin(3.14159265f * between(0.86f, 1.0f, armed));       // barrels stop a little too far out: one sees that they are heavy
    const glm::mat4 none(1);
    if (kind == ShipKind::Shrike || kind == ShipKind::Gyrfalcon || kind == ShipKind::Buzzard || kind == ShipKind::Harrier || kind == ShipKind::Lancer || kind == ShipKind::Bulwark || is_gnat(kind)) return holes_of(kind, armed, aim, kick, has, each, shut, pulls);
    const auto laser = std::min<size_t>(static_cast<size_t>(has.guns[0].gun), 2), gun_kind = std::clamp<size_t>(static_cast<size_t>(has.guns[1].gun), 3, 5) - 3;       // the numbers in the lists above
    if (is_heavy(kind) || side != 0) {
        const Barrels b = barrels_of(kind);
        const vec3 back = {0, 0, b.slides * (1 - between(0.30f, 0.88f, armed) - over + 0.06f * kick)};
        add(b.mesh, 1, glm::translate(none, back));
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
