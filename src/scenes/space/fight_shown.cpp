#include "scenes/space/fight_shown.h"

#include "game/sim/ability.h"
#include "base/log.h"
#include "game/ambush.h"
#include "game/sim/lane.h"
#include "game/life/life.h"
#include "game/sim/wrecks.h"
#include "scenes/space/arrivals.h"
#include "scenes/space/mine_shown.h"
#include "scenes/space/mounts.h"
#include "scenes/space/place_loader.h"
#include "scenes/space/yard_shown.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <utility>

using glm::dvec3;
using glm::vec3;

namespace {

constexpr uint32_t kMostShips = 48, kMostWreckage = 200, kMostMissiles = 64, kMostRocks = 5000;
constexpr uint32_t kMostLamps = 112, kBoats = 6;
constexpr uint32_t kPiecesOfPlace = 8;          // of at most 100,000 triangles each
constexpr double kDustAround = 90;              // metres: half the side of the cube of dust that goes along with the eye

// Light of our side and of the others.
vec3 laser_light(uint8_t side) { return side == kOurs ? vec3(0.25f, 1.8f, 0.75f) : vec3(2.0f, 0.28f, 0.12f); }

vec3 shield_light(uint8_t side) { return side == kOurs ? vec3(1.6f, 5.0f, 12.0f) : vec3(12.0f, 5.2f, 1.6f); }

// Out of what its wreckage is torn: a Sparrow and a fighter are the same hull.
const char* wreck_mesh(ShipKind kind, uint8_t side)
{
    return kind == ShipKind::Sparrow ? "fighter" : is_gnat(kind) ? "gnat" : ship_mesh(kind, side);
}
const char* mesh_of(const Ship& s) { return s.kind == ShipKind::Mounted ? s.side == kOurs ? "osprey_turret" : "corvette_turret" : s.kind == ShipKind::Turret ? "turret" : s.kind == ShipKind::Reactor ? "reactor" : s.kind == ShipKind::Dish ? "dish" : ship_mesh(s.kind, s.side); }

// Raiders fly no fighters: whoever does and is against us comes from the Watch (game/life/contact.h).
bool is_watch(const Ship& s) { return s.kind == ShipKind::Fighter && s.side == kTheirs; }

constexpr float kLeavesBarrel = 0.33f;           // seconds
// Two barrels shoot in turn. Which one it is follows from the step, so that nobody has to remember it.
int barrel_of(uint64_t step) { return static_cast<int>(step / 15 % 2); }
uint64_t fired_at(uint64_t now, float age) { return now - static_cast<uint64_t>(std::lround(static_cast<double>(age) / kStep)); }
constexpr double kMountsWithin = 1500;           // metres: farther away nobody sees whether a barrel is there,
double mounts_within(ShipKind kind) { return is_gnat(kind) ? 450 : kMountsWithin; }      // and sooner on a ship of 7 m, of which six come at once

constexpr uint32_t kPieces = 8;                 // of each ship
std::string piece_of(const std::string& ship, uint32_t which) { return "wreck_" + ship + "_" + std::to_string(which % kPieces); }

struct Pose {
    vec3 place;
    glm::quat facing;
    float longer = 1;                                       // times, along its axis: a ship that falls out of fast flight
    bool there = true;
};
template <class T>
const T* same(const std::vector<T>& all, uint32_t id)
{
    const auto found = std::ranges::find(all, id, &T::id);
    return found == all.end() ? nullptr : &*found;
}
template <class T>
dvec3 place_of(const World& before, const std::vector<T> World::* kind, const T& now, double part)
{
    const T* old = same(before.*kind, now.id);
    return old ? glm::mix(old->place, now.place, part) : now.place - now.speed * kStep * (1 - part);
}
template <class T>
Pose pose_of(const FightView& v, const std::vector<T> World::* kind, const T& now)
{
    const T* old = same(v.before.*kind, now.id);
    const glm::dquat facing = old ? glm::normalize(glm::slerp(old->facing, now.facing, v.part)) : now.facing;
    return {vec3(place_of(v.before, kind, now, v.part) - v.origin), glm::quat(facing)};
}
glm::mat4 matrix(const Pose& p, float size = 1) { return glm::scale(glm::translate(glm::mat4(1), p.place) * glm::mat4_cast(p.facing), size * vec3(1, 1, p.longer)); }

// Things that move: those who are new come, those who are gone go, the others go on. Whoever is of another kind than in the last picture goes, and comes as what he is now.
template <class T, class Mesh, class World4>
void follow(Stage& stage, uint32_t run, Followers& have, const std::vector<T>& all, const Mesh& mesh, const World4& world)
{
    std::set<uint32_t> there;
    for (const T& t : all) {
        const std::optional<glm::mat4> at = world(t);
        if (!at) continue;
        there.insert(t.id);
        Follower& f = have[t.id];
        const auto kind = static_cast<uint8_t>(t.kind);
        if (f.is && f.kind != kind) stage.remove(run, f.is, true), f.is = {};
        if (f.is) stage.move(run, f.is, *at);
        else f = {stage.spawn(run, stage.mesh(mesh(t)), *at, true), kind};
    }
    std::erase_if(have, [&](const auto& f) { return !there.contains(f.first) && (stage.remove(run, f.second.is, true), true); });
}

// Ships that are made of more stuffs than fighters are: each kind has places of its own.
struct Large { ShipKind kind; uint32_t run; const char *whole, *fire; };
constexpr Large kLarge[] = {{ShipKind::Harrier, kHarrierRun, "harrier", "harrier_fire"}, {ShipKind::Shrike, kShrikeRun, "shrike", "shrike_fire"}, {ShipKind::Gyrfalcon, kGyrfalconRun, "gyrfalcon", "gyrfalcon_fire"}, {ShipKind::Buzzard, kBuzzardRun, "buzzard", "buzzard_fire"}, {ShipKind::Lancer, kLancerRun, "lancer", "lancer_fire"}, {ShipKind::Bulwark, kBulwarkRun, "bulwark", "bulwark_fire"}, {ShipKind::Gnat, kGnatRun, "gnat", "gnat_fire"}, {ShipKind::GnatOwn, kGnatRun, "gnat_own", "gnat_fire"}};
const Large* large_of(ShipKind kind)
{
    const auto it = std::ranges::find(kLarge, kind, &Large::kind);
    return it == std::end(kLarge) ? nullptr : &*it;
}

// A ship leans into its turns, for whoever looks at it. Somebody who sits in it leans with it, so to him it does not.
glm::quat lean(const FightView& v, const Ship& s) { return v.first_person && s.id == v.player ? glm::quat(1, 0, 0, 0) : lean_of(s); }

}   // namespace

vec3 engine_light(uint8_t side) { return side == kOurs ? vec3(0.35f, 0.75f, 1.9f) : vec3(2.0f, 0.75f, 0.22f); }
const char* ship_mesh(ShipKind kind, uint8_t side)
{
    switch (kind) {
    case ShipKind::Caracara: return "caracara";
    case ShipKind::Goshawk: return "osprey";
    case ShipKind::Petrel: return "petrel";
    case ShipKind::Heavy: case ShipKind::Reactor: return "marabou";
    case ShipKind::Bulwark: return "bulwark";
    case ShipKind::Lancer: return "lancer";
    case ShipKind::Gnat: return "gnat";
    case ShipKind::GnatOwn: return "gnat_own";
    case ShipKind::Sparrow: return "sparrow";
    case ShipKind::Harrier: return "harrier";
    case ShipKind::Shrike: return "shrike";
    case ShipKind::Gyrfalcon: return "gyrfalcon";
    case ShipKind::Buzzard: return "buzzard";
    default: return side == kOurs ? "fighter" : "skua";
    }
}
Engines engines_of(ShipKind kind)
{
    if (kind == ShipKind::Goshawk || kind == ShipKind::Petrel) return {{{21.5f, 0, 69}, {-21.5f, 0, 69}, {0, 0.4f, 62}}, 3, 3.8f, 0, {0, 1, kAllEngines}};
    if (capital(kind)) return {{{9.2f, 0.2f, 70}, {-9.2f, 0.2f, 70}, {}}, 2, 4.4f};
    if (kind == ShipKind::Harrier) return {{{-7.50f, -1.40f, 13.75f}, {7.50f, -1.40f, 13.75f}, {}}, 2, 1.02f};
    if (kind == ShipKind::Shrike) return {{{-4.35f, -0.10f, 12.95f}, {4.35f, -0.10f, 12.95f}, {}}, 2, 0.50f, 0.78f};
    if (kind == ShipKind::Gyrfalcon) return {{{-2.02f, -0.10f, 16.1f}, {2.02f, -0.10f, 16.1f}, {}}, 2, 0.52f, 0.28f};
    if (kind == ShipKind::Buzzard) return {{{-9.96f, 0.45f, 12.95f}, {9.96f, 0.45f, 12.95f}, {0, -0.42f, 14.6f}}, 3, 0.62f, 0.56f, {0, 1, kAllEngines}};
    if (kind == ShipKind::Lancer) return {{{0, 1.85f, 8.05f}, {0, 0.05f, 7.45f}, {0, -1.75f, 6.85f}}, 3, 0.46f, 0, {0, kAllEngines, 1}};
    if (is_gnat(kind)) return {{{-1.08f, 0.08f, 3.35f}, {}, {}}, 1, 0.62f, 0, {kAllEngines}};
    if (kind == ShipKind::Bulwark) return {{{-4.55f, 0.30f, 14.7f}, {4.55f, 0.30f, 14.7f}, {0, -0.35f, 12.6f}}, 3, 1.30f};
    if (is_heavy(kind)) return {{{-7.4f, -1.1f, 16.6f}, {7.4f, -1.1f, 16.6f}, {0, 0.2f, 17.4f}}, 3, 1.5f};
    return {{{-2.3f, -0.1f, 8.7f}, {2.3f, -0.1f, 8.7f}, {}}, 2, 0.75f};
}

// How an engine runs that coughs, so many seconds before it is well again: out at first, then it catches now and then, and at the end for good. 0.08 to 1.
float engine_misfires(float left)
{
    const float turns = 6.2831853f * left, beats = std::sin(1.7f * turns) + 0.7f * std::sin(2.9f * turns + 1);
    const float runs = left > 5.5f ? 0.0f : glm::mix(glm::smoothstep(-0.35f, 0.25f, beats), 1.0f, 1 - glm::smoothstep(0.1f, 1.2f, left));
    return 0.08f + 0.92f * runs;
}
float nozzle_works(const Engines& engines, int nozzle, const ShipParts& parts, const Ship& ship)
{
    const int its = engines.engine[nozzle];
    if (its == kAllEngines) return works(ship, parts, PartKind::Engine);
    int seen = 0;
    for (size_t i = 0; i < parts.size(); ++i) if (parts[i].kind == PartKind::Engine && seen++ == its) return part_works(ship.parts[i]);
    return 1;                                                   // nobody has said what it is made of
}

// book-begin: engine-burns
void engine_burns(Effects& fx, const vec3& at, const glm::quat& stands, float wide, float work, const vec3& light, const vec3& eye, const vec3& right, bool points, float streak)
{
    const float away = glm::distance(at, eye), hot = std::min(work, 1.9f);
    const vec3 back = stands * vec3(0, 0, 1), white = glm::mix(light / std::max({light.x, light.y, light.z}), vec3(1), 0.55f);
    if (points && away < 900) {                                 // farther away they are one point anyway
        const float r = 0.15f * wide, strong = (4.0f + 9.0f * hot) * (1 - glm::smoothstep(500.0f, 900.0f, away));
        effect_show(fx, {.look = Look::Dot, .place = at, .light = strong * white, .size = 1.5f * r});
        for (int k = 0; k < 6; ++k) {
            const float a = 1.0471976f * static_cast<float>(k);
            effect_show(fx, {.look = Look::Dot, .place = at + stands * vec3(0.52f * wide * std::cos(a), 0.52f * wide * std::sin(a), 0), .light = strong * white, .size = r});
        }
    }
    effect_show(fx, {.look = Look::Flame, .place = at - 0.4f * back, .other = at + back * wide * (4 + 11 * work), .light = (1.4f + 2.6f * work) * light, .size = 0.8f * wide});
    effect_show(fx, {.look = Look::Flame, .place = at, .other = at + back * wide * (3 + 6 * work), .light = (0.20f + 0.40f * work) * light, .size = 1.7f * wide});
    effect_show(fx, {.look = Look::Dot, .place = at, .light = (0.10f + 0.16f * hot) * light, .size = wide * (2.4f + 1.4f * hot)});
    effect_show(fx, {.look = Look::Dot, .place = at, .light = (0.012f + 0.022f * hot) * light, .size = wide * (6 + 4 * hot)});
    // The streak runs out to both sides. Who looks into the nozzle sees more of it than somebody beside the ship.
    const float seen = streak * (0.25f + 0.75f * glm::smoothstep(-0.1f, 0.8f, glm::dot(glm::normalize(eye - at), back)));
    if (seen > 0.02f)
        for (const float side : {-1.0f, 1.0f})
            effect_show(fx, {.look = Look::Streak, .place = at, .other = at + right * (side * wide * (5 + 8 * hot)), .light = seen * (0.12f + 0.26f * hot) * light, .size = std::max(0.07f * wide, 0.0009f * away)});
}
// book-end: engine-burns

std::vector<ThingsScript::Run> fight_runs()
{
    std::vector<std::string> rocks, pieces, large;     // of the ships: tools/space/wrecks.py
    for (int i = 0; i < 20; ++i) rocks.push_back("rock_" + std::to_string(i));
    for (const char* ship : {"fighter", "skua", "marabou", "shrike", "gyrfalcon", "buzzard", "harrier", "lancer", "bulwark", "gnat"})
        for (uint32_t i = 0; i < kPieces; ++i) pieces.push_back(piece_of(ship, i));
    for (const char* ship : {"caracara", "goshawk", "meridian"}) for (int i = 0; i < kBigPieces; ++i) large.push_back("wreck_" + std::string(ship) + "_" + std::to_string(i));
    // As many rocks as there are, and no more: each place takes its time in every frame, whether somebody is there or not. Until 2026-12-31 there were twice as many, for another round with other rocks; now those wait (rocks_come).
    return {{.kind = Kind::Rests, .count = kMostRocks, .meshes = rocks},
            {.kind = Kind::Moves, .count = 3 * kPiecesOfPlace, .meshes = {}, .parts = 32},                 // Kestrel turns, and so does its harbour; they arrive in pieces, and each takes a place. In the first night the giants as well
            {.kind = Kind::Moves, .count = kMostShips + 16, .meshes = {"fighter", "skua", "marabou", "sparrow"}},
            {.kind = Kind::Moves, .count = kMostWreckage, .meshes = pieces},
            {.kind = Kind::Moves, .count = kMostMissiles, .meshes = {"missile"}},
            {.kind = Kind::Moves, .count = 2 * kBoats, .meshes = {"boat"}},
            {.kind = Kind::Rests, .count = 4 * kPiecesOfPlace, .meshes = {}, .parts = 40},                 // the other places, and lights that go out
            {.kind = Kind::Moves, .count = 2 * kHaulers, .meshes = {"hauler"}},
            {.kind = Kind::Moves, .count = 2 * kMineTeams, .meshes = {"miner"}},
            {.kind = Kind::Moves, .count = 2 * kMineTeams, .meshes = {"catcher"}},
            {.kind = Kind::Moves, .count = 2 * kMineTeams * kChunksOfTeam, .meshes = rocks},
            {.kind = Kind::Moves, .count = 80, .meshes = {"lane_ring"}},
            {.kind = Kind::Moves, .count = 40, .meshes = {"boat"}},
            {.kind = Kind::Moves, .count = 40, .meshes = {"hauler"}},
            {.kind = Kind::Moves, .count = 2 * kTugs, .meshes = {"tug"}},
            {.kind = Kind::Moves, .count = 2 * kTugs, .meshes = {"panel"}},
            {.kind = Kind::Moves, .count = 24, .meshes = {"skua", "marabou"}},
            {.kind = Kind::Moves, .count = 24, .meshes = {"spacer"}},
            {.kind = Kind::Moves, .count = 6, .meshes = {"boat"}},
            {.kind = Kind::Rests, .count = 4, .meshes = {"reactor_dead"}},
            {.kind = Kind::Moves, .count = 32, .meshes = {"turret"}},
            {.kind = Kind::Moves, .count = 4, .meshes = {"reactor"}},
            {.kind = Kind::Moves, .count = 4, .meshes = {"dish"}},
            {.kind = Kind::Rests, .count = 2 * 20, .meshes = {}, .parts = 40},                             // the smaller stations; the largest of them arrives in two pieces
            {.kind = Kind::Rests, .count = 400, .meshes = {"tube_ring"}},
            {.kind = Kind::Moves, .count = 16, .meshes = {"cutter"}},
            // One for each kind of craft (life/life.h), somewhat more than there are.
            {.kind = Kind::Moves, .count = kFleet[0] + 16, .meshes = {"boat"}},
            {.kind = Kind::Moves, .count = kFleet[1] + 12, .meshes = {"courier"}},
            {.kind = Kind::Moves, .count = kFleet[2] + 12, .meshes = {"hauler_craft"}},
            {.kind = Kind::Moves, .count = kFleet[3] + 12, .meshes = {"freighter_craft"}},
            {.kind = Kind::Moves, .count = kFleet[4] + 10, .meshes = {"tanker"}},
            {.kind = Kind::Moves, .count = kFleet[5] + 12, .meshes = {"digger"}},
            {.kind = Kind::Moves, .count = kFleet[6] + 8, .meshes = {"liner"}},
            {.kind = Kind::Moves, .count = kFleet[7] + 40, .meshes = {"cutter"}},
            {.kind = Kind::Moves, .count = kFleet[8] + 12, .meshes = {"ferry"}},
            {.kind = Kind::Moves, .count = kFleet[9] + 12, .meshes = {"yacht"}},
            {.kind = Kind::Moves, .count = 24, .meshes = {"osprey_armed", "goshawk_armed", "petrel_armed"}},
            {.kind = Kind::Moves, .count = 180, .meshes = {"fighter_gun", "fighter_barrel", "fighter_cradle", "fighter_sled", "fighter_arms", "skua_gun", "marabou_gun", "harrier_fire", "shrike_fire", "gyrfalcon_fire", "buzzard_fire", "lancer_fire", "bulwark_fire", "gnat_fire"}},
            {.kind = Kind::Moves, .count = 180, .meshes = {"shrike_shutter_right", "shrike_shutter_left", "shrike_plate_right", "shrike_plate_left", "sparrow_lid_right_outer", "sparrow_lid_right_inner", "sparrow_lid_left_outer", "sparrow_lid_left_inner", "sparrow_hatch_right", "sparrow_hatch_left", "fighter_hatch_right", "fighter_hatch_left", "fighter_lid_right_outer", "fighter_lid_right_inner", "fighter_lid_left_outer", "fighter_lid_left_inner", "fighter_laser"}},
            // A Lancer has 32 of these, and five may come at once; a Bulwark 46; a Gnat 22, and there may be six or eight.
            {.kind = Kind::Moves, .count = 370, .meshes = {"arm_jack_base", "arm_jack_lower", "arm_jack_upper", "arm_jack_cylinder", "arm_jack_rod", "arm_jack_table", "arm_jack_swivel", "arm_jack_rack", "shrike_gun", "shrike_laser_door_right", "shrike_laser_door_left", "shrike_missile_door_right", "shrike_missile_door_left", "gyrfalcon_laser_door_right", "gyrfalcon_laser_door_left", "gyrfalcon_missile_door_right", "gyrfalcon_missile_door_left", "gyrfalcon_gun_door_right", "gyrfalcon_gun_door_left", "buzzard_laser_door_right", "buzzard_laser_door_left", "buzzard_missile_door_right", "buzzard_missile_door_left", "buzzard_gun_door_right", "buzzard_gun_door_left", "harrier_laser_door_right", "harrier_laser_door_left", "harrier_missile_door_right", "harrier_missile_door_left", "harrier_gun_door_right", "harrier_gun_door_left", "harrier_turner", "lancer_lance", "lancer_lance_door_right", "lancer_lance_door_left", "lancer_gun_door_right", "lancer_gun_door_left", "bulwark_gun_door_right", "bulwark_gun_door_left", "bulwark_laser_door_right", "bulwark_laser_door_left", "bulwark_flap_right", "bulwark_flap_left", "gnat_laser_door_right", "gnat_laser_door_left", "gnat_gun_door_right", "gnat_gun_door_left", "gnat_own_laser_door_right", "gnat_own_laser_door_left", "gnat_own_gun_door_right", "gnat_own_gun_door_left"}},
            {.kind = Kind::Moves, .count = 105, .meshes = {"workshop_arms", "workshop_arms_wide", "arm_pod", "arm_pod_door", "arm_seekers", "arm_swarm", "arm_torpedo", "arm_pulse", "arm_lance", "arm_scatter", "arm_scatter_barrel", "arm_rail", "arm_rail_barrel", "arm_beam"}},
            {.kind = Kind::Moves, .count = 6, .meshes = {"cockpit", "cockpit_shrike", "cockpit_gyrfalcon", "cockpit_buzzard", "cockpit_harrier", "cockpit_gnat"}},
            {.kind = Kind::Moves, .count = 13, .meshes = {"cockpit_stick", "cockpit_throttle", "fighter_open", "stick_shrike", "throttle_shrike", "stick_gyrfalcon", "throttle_gyrfalcon", "stick_buzzard", "throttle_buzzard", "stick_harrier", "throttle_harrier", "stick_gnat", "throttle_gnat"}},
            {.kind = Kind::Moves, .count = 8, .meshes = {"caracara", "osprey", "goshawk", "petrel"}},
            {.kind = Kind::Moves, .count = 64, .meshes = {"corvette_turret", "osprey_turret", "goshawk_turret", "petrel_turret"}},
            {.kind = Kind::Moves, .count = 4 * kBigPieces, .meshes = large},
            {.kind = Kind::Moves, .count = 2, .meshes = {"workshop"}},
            {.kind = Kind::Moves, .count = 4, .meshes = {"harrier"}},
            {.kind = Kind::Moves, .count = 4, .meshes = {"shrike"}},
            {.kind = Kind::Moves, .count = 4, .meshes = {"gyrfalcon"}},
            {.kind = Kind::Moves, .count = 2, .meshes = {"great_mouth"}},
            {.kind = Kind::Moves, .count = 4, .meshes = {"shielder"}},
            {.kind = Kind::Moves, .count = 22, .meshes = {"gyrfalcon_glass", "shrike_glass", "buzzard_glass", "harrier_glass", "lancer_glass", "bulwark_glass", "gnat_glass"}},
            {.kind = Kind::Moves, .count = 22, .meshes = {"gyrfalcon_cabin", "shrike_cabin", "buzzard_cabin", "harrier_cabin", "lancer_cabin", "bulwark_cabin", "gnat_cabin"}},
            {.kind = Kind::Moves, .count = 4, .meshes = {"buzzard"}},
            {.kind = Kind::Moves, .count = 10, .meshes = {"lancer"}},
            {.kind = Kind::Moves, .count = 6, .meshes = {"bulwark"}},
            {.kind = Kind::Moves, .count = 14, .meshes = {"gnat", "gnat_own"}}};
}

// Three berths. The nest is the largest place, with 366,000 triangles and twice 14,000 for its lights; the stations around Kestrel have 833,000 with 1,206,000 vertices (more than a third of all this, and none of them arrives); how much a structure takes differs from card to card (31 bytes for a triangle on an RTX 3080, 100 on the processor), so there is room for the most.
MeshRoom place_room() { return {.vertices = 6'300'000, .triangles = 3'900'000, .materials = 660, .textures = 48, .berths = kBerths}; }

glm::mat4 station_matrix(const Station& s, const dvec3& origin, const glm::dvec2& turned)
{
    const glm::mat3 about = glm::mat3(s.stands * glm::dmat3(turned.x, turned.y, 0, -turned.y, turned.x, 0, 0, 0, 1));
    return glm::translate(glm::mat4(1), vec3(s.place - origin)) * glm::mat4(about);
}

void FightShown::goes(Stage& stage)
{
    cockpit_go(stage);
    for (const Handle h : rocks_) stage.remove(kRocksRun, h, true);
    if (!rocks_.empty()) rocks_gone_ = 0;
    rocks_wait_.clear();
    if (station_) stage.remove(station_run_, station_, true);
    for (const Handle h : boats_) stage.remove(boats_run_, h, true);
    posts_go(stage);
    for (const Handle h : miners_) stage.remove(kMinersRun, h, true);
    for (const Handle h : catchers_) stage.remove(kCatchersRun, h, true);
    for (const Handle h : chunks_) stage.remove(kChunksRun, h, true);
    for (const Handle h : panels_) stage.remove(kPanelsRun, h, true);
    for (const Handle h : parked_) if (h) stage.remove(kParkedRun, h, true);
    for (const Handle h : walkers_) stage.remove(kSpacersRun, h, true);
    for (const Handle h : nest_boats_) stage.remove(kNestBoatsRun, h, true);
    if (core_dead_) stage.remove(kRemainsRun, core_dead_, true);
    if (lights_) stage.remove(kPlacesRun, lights_, true);
    walkers_.clear(), nest_boats_.clear(), core_dead_ = {}, lights_ = {}, lit_.clear();
    parked_.clear(), panels_.clear(), rocks_.clear(), boats_.clear(), miners_.clear(), catchers_.clear(), chunks_.clear(), station_ = {};
}

// A place is free again some frames after somebody has left it (kPlaceRests in base/comings_plan.h), and the leaving itself takes one more.
void FightShown::rocks_come(Stage& stage, const dvec3& origin)
{
    if (rocks_wait_.empty() || rocks_gone_ < static_cast<int>(kPlaceRests) + 3) return;
    for (const Rock& r : rocks_wait_) rocks_.push_back(stage.spawn(kRocksRun, stage.mesh("rock_" + std::to_string(r.shape % 20)), matrix({vec3(r.place - origin), r.turned}, r.size), true));
    rocks_wait_.clear();
}

void FightShown::comes(Stage& stage, const RockGrid& things, const dvec3& origin)
{
    goes(stage);
    rocks_wait_ = things.rocks;
    rocks_come(stage, origin);
    posts_come(stage, things, origin);
    if (!things.station) return;
    // What stands at a place, and what flies there.
    const std::string& file = things.station->file;
    station_run_ = file == "kestrel" ? kStationRun : kPlacesRun, boats_run_ = file == "mine" ? kHaulersRun : file == "shipyard" ? kTugsRun : kBoatsRun;
    if (const Handle mesh = body ? body(file == "kestrel" ? "station" : file) : Handle{}) station_ = stage.spawn(station_run_, mesh, station_matrix(*things.station, origin, {1, 0}), true);
}

glm::vec3 FightShown::any_way() { return vec3(chance_ball(chance_)); }

void FightShown::begin(Stage& stage, Sounds& sounds, const Fight& fight, const dvec3& origin)
{
    goes(stage), hunters_go(stage), signs_go(stage), lane_now_.clear(), lanes_drop(stage);
    for (const auto& [run, all] : {std::pair{kShipsRun, &ships_}, {kTurretsRun, &turrets_}, {kReactorsRun, &reactors_}, {kDishesRun, &dishes_}, {kWatchRun, &watch_}, {kPiecesRun, &pieces_}, {kCapitalsRun, &capitals_}, {kMountedRun, &on_capitals_}, {kBigPiecesRun, &big_pieces_}, {kMissilesRun, &missiles_}, {kGlassRun, &glass_}, {kCabinRun, &cabins_}, {kMountsRun, &fires_}})
        for (const auto& [id, f] : *all) stage.remove(run, f.is, true);
    for (size_t l = 0; l < std::size(kLarge); ++l) for (const auto& [id, f] : large_ones_[l]) stage.remove(kLarge[l].run, f.is, true);
    while (!mounted_.empty()) mounts_go(stage, mounted_.begin()->first);
    for (const auto& [id, e] : endings_) { if (e.ship) stage.remove(e.run, e.ship, true); if (e.sits) stage.remove(kCabinRun, e.sits, true); }
    for (const Handle h : lamps_) lamp_remove(stage.lamps(), h);
    for (const auto* all : {&engines_, &hums_, &howls_, &loads_}) for (const auto& [id, h] : *all) sound_stop(sounds, h);
    sound_stop(sounds, boost_), sound_stop(sounds, music_);
    effects_forget(stage.effects());
    const uint64_t chance = chance_;
    const auto kept = body;
    const int gone = rocks_gone_;
    *this = {};
    rocks_gone_ = gone;
    chance_ = chance, body = kept;

    comes(stage, fight.grid, origin);
}

void FightShown::sparks(Stage& stage, const dvec3& at, const dvec3& speed, vec3 light, int count, float fast, const FightView& v)
{
    for (int i = 0; i < count; ++i) {
        const vec3 way = any_way();
        effect_add(stage.effects(), {.look = Look::Streak, .place = vec3(at - v.origin), .speed = vec3(speed) + fast * way, .light = light, .size = 0.10f, .life = 0.25f + 0.7f * std::abs(way.y), .tail = 0.05f, .along = vec3(speed)});
    }
}

FreeLamp explosion_lamp(const vec3& at, float size) { return {.place = at, .radius = std::min(0.15f * size, 10.0f), .light = vec3(1.0f, 0.62f, 0.32f) * 60.0f * size * size}; }

// book-begin: explode
void FightShown::explode(Stage& stage, const dvec3& at, const dvec3& speed, float size, const FightView& v)
{
    Effects& e = stage.effects();
    const vec3 p = vec3(at - v.origin), u = 0.35f * vec3(speed);
    effect_add(e, {.look = Look::Flash, .place = p, .speed = u, .light = {60, 42, 26}, .size = 0.6f * size, .grows = 3 * size, .life = 0.13f});
    // One large ball of fire, and smaller ones that burst out of it.
    effect_add(e, {.look = Look::Fire, .place = p, .speed = u, .light = vec3(7.5f, 6.8f, 6.0f), .size = 0.55f * size, .grows = 1.35f * size, .life = 2.4f});
    for (int i = 0; i < (size > 28 ? 7 : size > 10 ? 4 : 1); ++i) {
        const vec3 way = any_way();
        effect_add(e, {.look = Look::Fire, .place = p + 0.35f * size * way, .speed = u + 0.55f * size * way, .light = vec3(7.5f, 6.8f, 6.0f), .size = 0.25f * size, .grows = 0.8f * size, .life = 1.3f + 0.7f * std::abs(way.x), .tail = 1.1f});
    }
    // Burning pieces that draw a line of smoke behind them.
    for (int i = 0; size > 10 && i < 9; ++i) embers_.push_back({at, 0.5 * speed + dvec3(any_way()) * (1.6 * static_cast<double>(size)), 0.8f + 0.9f * static_cast<float>(chance_share(chance_)), 0});
    sparks(stage, at, 0.4 * speed, {30, 15, 5}, 45, 5.5f * size, v);
    const FreeLamp lamp = explosion_lamp(p, size);
    bursts_.push_back({at, lamp.light, 0.7f, 0.7f, lamp.radius, size > 6 ? 1.0f : 0.0f});
}
// book-end: explode

void FightShown::pops(Stage& stage, const dvec3& at, const dvec3& speed, float size, const FightView& v)
{
    Effects& e = stage.effects();
    const vec3 p = vec3(at - v.origin), u = 0.92f * vec3(speed), way = glm::normalize(any_way() + vec3(0, 1e-3f, 0));
    effect_add(e, {.look = Look::Flash, .place = p, .speed = u, .light = {60, 40, 24}, .size = 1.1f * size, .grows = 7 * size, .life = 0.13f});
    for (int i = 0; i < 3; ++i) effect_add(e, {.look = Look::Fire, .place = p + 0.3f * size * static_cast<float>(i) * way, .speed = u + (6.0f + 5.0f * static_cast<float>(i)) * way, .light = vec3(7.5f, 6.4f, 5.2f), .size = (0.42f - 0.08f * static_cast<float>(i)) * size, .grows = 1.5f * size, .life = 0.42f + 0.1f * static_cast<float>(i)});
    sparks(stage, at, 0.9 * speed, {30, 16, 6}, 7, 26 + 4 * size, v);
    bursts_.push_back({at, vec3(1, 0.60f, 0.28f) * 5200.0f * size * size, 0.20f, 0.20f, std::min(0.3f * size, 6.0f), 0});
}

// What is left of a large ship: it burns where it has been torn, for a while.
void FightShown::big_pieces_show(Stage& stage, const FightView& v, std::vector<FreeLamp>& wanted)
{
    follow(stage, kBigPiecesRun, big_pieces_, v.now.wrecks, [](const Wreck& w) { return (w.kind == ShipKind::Caracara ? "wreck_caracara_" : giant(w.kind) ? "wreck_meridian_" : "wreck_goshawk_") + std::to_string(w.shape % kBigPieces); },
           [&](const Wreck& w) -> std::optional<glm::mat4> { return capital(w.kind) ? std::optional(wreck_matrix(v, w)) : std::nullopt; });
    for (const Wreck& w : v.now.wrecks) {
        if (!capital(w.kind) || w.left < 25) continue;
        const glm::mat4 stands = wreck_matrix(v, w);
        const Pose p = {vec3(stands[3]), glm::quat_cast(stands)};
        const float burns = std::min(1.0f, (w.left - 25) / 40);
        const float large = giant(w.kind) ? 4.6f : 1.0f;
        for (const float end : {-15.0f, 15.0f}) wanted.push_back({.place = p.place + p.facing * vec3(0, 0, large * end), .radius = 2 * large, .light = burns * (0.8f + 0.2f * std::sin(23 * w.left + end)) * vec3(1, 0.42f, 0.12f) * 2600.0f * large * large});
        float& wait = smoke_[w.id];
        if ((wait -= v.dt) > 0) continue;
        wait = 0.05f;
        const vec3 any = any_way(), at = p.place + p.facing * (large * vec3(6 * any.x, 4 * any.y, any.z < 0 ? -16.0f : 16.0f));
        effect_add(stage.effects(), {.look = Look::Smoke, .place = at, .speed = vec3(w.speed) + 4.0f * any_way(), .light = {0.10f, 0.09f, 0.085f}, .size = 3 * large, .grows = 7 * large, .life = 3.2f, .hides = 0.6f});
        if (any.x > 0) effect_add(stage.effects(), {.look = Look::Fire, .place = at, .speed = vec3(w.speed) + 3.0f * any_way(), .light = burns * vec3(7.5f, 6.0f, 4.6f), .size = 2.2f * large, .grows = 4 * large, .life = 0.9f});
        if (any.y > 0.4f) sparks(stage, dvec3(at) + v.origin, w.speed, {24, 13, 5}, 4, 24, v);
    }
}

// A shield is only seen where something hits it. A laser stays on nearly the same place: then its spot goes along with it, and does not begin anew.
void FightShown::shield_hit(const Event& e, const Ship& ship, const FightView& v, float radius, float light)
{
    const HullShape* shape = v.hulls.of[static_cast<size_t>(ship.kind)].get();
    if (!shape) return;
    const vec3 at = vec3(e.from);
    if (is_heavy(ship.kind)) radius *= 1.35f;
    const auto old = std::ranges::find_if(struck_, [&](const Struck& s) { return s.ship == e.ship && s.left > 0.6f && glm::distance(s.at, at) < 1.2f; });
    if (old == struck_.end()) {
        if (std::ranges::count(struck_, e.ship, &Struck::ship) >= 8) struck_.erase(std::ranges::find(struck_, e.ship, &Struck::ship));      // the oldest one
        struck_.push_back({e.ship, shield_spot(*shape, at, radius), at, light, 1});
        return;
    }
    old->left = 1, old->light = std::max(old->light, light);
    radius = std::max(radius, old->spot.radius);
    if (glm::distance(old->at, at) > 0.05f || radius > old->spot.radius) old->spot = shield_spot(*shape, at, radius), old->at = at;
}

void FightShown::happened(Stage& stage, Sounds& sounds, const std::vector<Event>& events, const FightView& v)
{
    using What = Event::What;
    const std::vector<Beam> last = std::exchange(beams_, {});
    const auto here = [&](const dvec3& at) { return SoundPlace{.at = vec3(at - v.origin)}; };
    for (const Event& e : events) {
        const Ship* whose = world_find(v.now, e.ship);
        const bool own = e.ship == v.player;
        const vec3 at = vec3(e.at - v.origin);
        Effects& fx = stage.effects();
        switch (e.what) {
        case What::Laser:
            if (whose) {
                dvec3 was = e.at;
                for (const std::vector<Beam>* const all : {&last, &std::as_const(beams_)}) for (const Beam& b : *all) if (b.ship == e.ship && b.mount == e.mount && b.hits == (e.other != 0)) was = b.at;
                const Gun kind = static_cast<Gun>(static_cast<int>(e.strength));
                const bool begins = std::ranges::none_of(last, [&](const Beam& b) { return b.ship == e.ship; }) && std::ranges::none_of(beams_, [&](const Beam& b) { return b.ship == e.ship; });
                if (begins && kind == Gun::Pulse) sound_play(sounds, "pulse", own ? SoundPlace{.own = true} : here(whose->place), 0.42f, 0.97f + 0.06f * static_cast<float>(chance_share(chance_)));
                if (whose->kind == ShipKind::Lancer && !std::exchange(lance_shot_, true)) log_info("a Lancer shoots its lance, for the first time in this round");
                if (begins && kind == Gun::Lance) sound_play(sounds, "lance", own ? SoundPlace{.own = true} : here(whose->place), 0.85f);
                std::erase_if(beams_, [&](const Beam& b) { return b.ship == e.ship && b.mount == e.mount; });         // several steps in one picture
                beams_.push_back({e.ship, whose->side, e.at, was, e.other != 0, kind, e.mount});
            }
            break;
        case What::GunShot:
            if (const auto m = mounted_.find(e.ship); m != mounted_.end()) {
                m->second.kick = m->second.flash = 1;
                float youngest = 1e9f;              // which barrel follows from when it was fired, and that from its age
                for (const Shot& s : v.now.shots) if (const float age = (s.kind == Gun::Scatter ? v.scatter_lasts : s.kind == Gun::Rail ? v.rail_lasts : s.kind == Gun::Bow ? v.bow_lasts : v.shot_lasts) - s.left; s.ship == e.ship && age < youngest) youngest = age;
                if (youngest < 1) m->second.barrel = barrel_of(fired_at(v.now.step, youngest));
            }
            if (whose && guns_[e.ship] <= 0) {
                const char* const names[] = {"gun", "scatter", "rail", "bow"};
                const size_t which = std::min(static_cast<size_t>(e.strength) - static_cast<size_t>(Gun::Autocannon), std::size(names) - 1);
                sound_play(sounds, names[which], own ? SoundPlace{.own = true} : here(e.at), (own ? 0.5f : 0.45f) * (which == 3 ? 2.0f : which ? 1.5f : 1.0f), 0.94f + 0.12f * static_cast<float>(chance_share(chance_)));
                guns_[e.ship] = 0.05f;
                if (which == 3 && own) shakes = std::max(shakes, 0.75f);
            }
            break;
        case What::MissileAway: sound_play(sounds, static_cast<uint8_t>(e.strength) == Arms::Torpedo ? "torpedo" : "missile", own ? SoundPlace{.own = true} : here(e.at), 0.8f); break;
        case What::HitShield:
            if (whose) shield_hit(e, *whose, v, std::clamp(2.4f + 14 * e.strength, 2.4f, 6.5f), std::clamp(0.45f + 8 * e.strength, 0.45f, 1.6f));
            if (own) hurt = std::max(hurt, std::min(0.12f + 3 * e.strength, 0.5f)), shakes = std::max(shakes, std::min(5 * e.strength, 0.8f));
            if (e.strength > 0.02f) sound_play(sounds, "shield", own ? SoundPlace{.own = true} : here(e.at), own ? 0.55f : 0.35f);
            break;
        case What::HitHull:
            effect_add(fx, {.look = Look::Flash, .place = at, .speed = whose ? vec3(whose->speed) : vec3(0), .light = {18, 10, 4}, .size = 1.2f, .grows = 6, .life = 0.15f});
            if (chance_share(chance_) < 0.5) sparks(stage, e.at, whose ? whose->speed : dvec3(0), {24, 13, 5}, e.strength > 0.02f ? 9 : 2, 45, v);
            if (own) hurt = std::max(hurt, 0.95f), shakes = std::max(shakes, std::min(0.3f + 8 * e.strength, 1.0f));
            if (e.strength > 0.02f) sound_play(sounds, "hull", own ? SoundPlace{.own = true} : here(e.at), own ? 0.8f : 0.4f, 0.85f + 0.3f * static_cast<float>(chance_share(chance_)));
            break;
        case What::HitRock:
            if (v.station && v.station->file != "mine" && v.station->file != "nest" && station_distance(*v.station, e.at) < 1) {      // metal: no dust, more sparks
                if (chance_share(chance_) < 0.5) sparks(stage, e.at, dvec3(e.normal) * 15.0, {16, 11, 5}, 5, 30, v);
            } else if (chance_share(chance_) < 0.35) {
                effect_add(fx, {.look = Look::Smoke, .place = at + vec3(e.normal), .speed = 7.0f * e.normal + 3.0f * any_way(), .light = {0.30f, 0.26f, 0.22f}, .size = 1.2f, .grows = 5, .life = 1.1f, .hides = 0.6f});
                sparks(stage, e.at, dvec3(e.normal) * 15.0, {14, 9, 4}, 2, 22, v);
            }
            break;
        case What::ShieldDown:
            // Where the last blow went through it breaks: cells fly off, and a large piece of it burns once more.
            if (whose) {
                shield_hit(e, *whose, v, 6.5f, 2.0f);
                sparks(stage, e.at, whose->speed + 12.0 * dvec3(e.normal), 5.0f * shield_light(whose->side), 40, 32, v);
            }
            sound_play(sounds, "shield_down", own ? SoundPlace{.own = true} : here(e.at), own ? 0.9f : 0.5f);
            break;
        case What::ShieldBack: if (own) sound_play(sounds, "shield_back", {.own = true}, 0.5f); break;
        case What::Explosion: {
            // Whatever bursts in a wreck flies on with it.
            const auto in = whose || !e.other ? v.now.wrecks.end() : std::ranges::find_if(v.now.wrecks, [&](const Wreck& w) { return w.id == e.other || glm::distance(wreck_at(w), e.at) < 20; });
            const dvec3 goes = whose ? whose->speed : in != v.now.wrecks.end() ? in->speed : dvec3(0);
            if (in != v.now.wrecks.end() && e.strength < 0.45f * in->size) {        // something small in it: a flash, a tongue of fire, sparks. The ship is what one is to see
                pops(stage, e.at, goes, e.strength, v);
                sound_play(sounds, "burst", here(e.at), 0.8f, 0.8f + 0.5f * static_cast<float>(chance_share(chance_)));
                break;
            }
            explode(stage, e.at, goes, std::clamp(e.strength, 4.0f, 70.0f), v);
            const bool large = e.strength > 10;
            sound_play(sounds, large ? "explosion" : "burst", here(e.at), large ? 1.6f : 1.0f, 0.9f + 0.2f * static_cast<float>(chance_share(chance_)));
            if (large) for (int i = 0; i < 3; ++i) late_.push_back({e.at + 0.6 * static_cast<double>(e.strength) * dvec3(any_way()), whose ? 0.4 * whose->speed : dvec3(0), 0.15f + 0.2f * static_cast<float>(i), std::min(0.45f * e.strength, 40.0f)});
            const float close = static_cast<float>(glm::distance(e.at, v.eye));
            shakes = std::max(shakes, std::clamp(1.2f - close / (18 * e.strength + 1), 0.0f, 1.0f));
            break;
        }
        case What::ShipGone: break;
        case What::FlareOut: sound_play(sounds, "flare", own ? SoundPlace{.own = true} : here(e.at), 0.6f); break;
        case What::PartOut:
            if (whose) {
                const vec3 there = vec3(place_of(v.before, &World::ships, *whose, v.part) - v.origin) + vec3(stands(*whose) * e.from);
                effect_add(fx, {.look = Look::Fire, .place = there, .speed = vec3(whose->speed), .light = vec3(7.0f, 6.0f, 5.0f), .size = 0.8f, .grows = 4, .life = 0.7f});
                sparks(stage, dvec3(there) + v.origin, whose->speed, {26, 14, 5}, 22, 38, v);
                sound_play(sounds, "burst", own ? SoundPlace{.own = true} : here(e.at), own ? 0.8f : 0.7f, 1.25f);
                if (own) shakes = std::max(shakes, 0.7f);
            }
            break;
        case What::PartBack: break;
        case What::Burst:
            if (whose && e.strength == 0) {
                const bool aside = whose->burst_to != vec3(0);
                sound_play(sounds, "kick", own ? SoundPlace{.own = true} : here(e.at), aside ? 0.7f : 1.0f, aside ? 1.35f : 1.0f);
                const vec3 to = aside ? whose->burst_to : vec3(nose_of(*whose));
                if (own) shakes = std::max(shakes, aside ? 0.30f : 0.40f);
                // What has pushed it stays behind as a ring of gas.
                for (int i = 0; i < 10; ++i) effect_add(fx, {.look = Look::Smoke, .place = at - 7.0f * to, .speed = vec3(whose->speed) * 0.3f - 60.0f * to + 34.0f * any_way(), .light = {0.30f, 0.42f, 0.60f}, .size = 1.6f, .grows = 9, .life = 0.8f, .hides = 0.35f});
                effect_add(fx, {.look = Look::Flash, .place = at - 9.0f * to, .speed = vec3(whose->speed), .light = {9, 17, 34}, .size = 4, .grows = 18, .life = 0.18f});
            }
            break;
        case What::AbilityUsed:
            if (const Ship* whose = world_find(v.now, e.ship); whose && e.strength > 0 && ability_of(whose->kind) == Ability::SnapTurn) {
                if (own) shakes = std::max(shakes, 0.30f);
                // The drums at its bow throw it round (drums_blow), and at the stern the round mouths in the sides of its engines stop that again.
                const glm::mat3 stands = glm::mat3_cast(glm::quat(whose->facing));
                for (const float s : {-1.0f, 1.0f}) for (int i = 0; i < 5; ++i) effect_add(fx, {.look = Look::Smoke, .place = at + stands * vec3(s * 9.7f, -1.95f, 9.9f), .speed = vec3(whose->speed) + stands * vec3(s * (22.0f + 7.0f * static_cast<float>(i)), 0, 0) + 2.5f * any_way(), .light = {0.24f, 0.28f, 0.33f}, .size = 0.20f, .grows = 3.6f, .life = 0.34f, .hides = 0.16f});
            }
            if (whose && e.strength > 0 && ability_of(whose->kind) == Ability::Splinters) {
                splinters_go(stage, *whose, v);
                if (own) shakes = std::max(shakes, 0.55f);
                else sound_play(sounds, "explosion", here(e.at), 1.2f, 1.7f);
            }
            break;
        case What::PowerShifts:
            if (own) sound_play(sounds, "lock", {.own = true}, e.strength > 0 ? 0.32f : 0.14f, e.strength == 4 ? 1.25f : e.strength > 0 ? 1.35f + 0.18f * e.strength : 0.7f);
            break;
        case What::WeaponsMove: sound_play(sounds, "servo", own ? SoundPlace{.own = true} : here(e.at), own ? 0.42f : 0.5f, e.strength > 0 ? 1.0f : 1.18f); break;
        case What::WeaponsLock:
            if (own) shakes = std::max(shakes, 0.12f);
            sound_play(sounds, "lock", own ? SoundPlace{.own = true} : here(e.at), own ? 0.6f : 0.6f, e.strength > 0 ? 1.0f : 0.8f); break;
        case What::Arrival:
            if (whose && !giant(whose->kind)) arrives(e.ship, v.hulls.of[static_cast<size_t>(whose->kind)] ? 2 * v.hulls.of[static_cast<size_t>(whose->kind)]->reach : e.strength);      // a giant tears its way in: tear_shows
            break;
        }
    }
}

// The lamps of this picture are given to those of the last one, in order; a lamp costs nothing to change.
void FightShown::lamps(Stage& stage, const FightView& v, std::vector<FreeLamp> wanted)
{
    const vec3 eye = vec3(v.eye - v.origin);
    const auto seen = [&](const FreeLamp& l) { return glm::dot(l.light, vec3(1)) / (100 + glm::dot(l.place - eye, l.place - eye)); };
    std::erase_if(wanted, [&](const FreeLamp& l) { return glm::distance(l.place, eye) > 1e5f; });       // of a station that one leaves behind
    std::ranges::stable_sort(wanted, std::greater(), seen);
    if (wanted.size() > kMostLamps) wanted.resize(kMostLamps);
    for (size_t i = 0; i < wanted.size(); ++i) {
        if (i == lamps_.size()) lamps_.push_back(lamp_add(stage.lamps(), wanted[i]));
        else lamp_change(stage.lamps(), lamps_[i], wanted[i]);
    }
    for (; lamps_.size() > wanted.size(); lamps_.pop_back()) lamp_remove(stage.lamps(), lamps_.back());
}

// ---- What goes on around the station ------------------------------------------------------------
// All of it is counted in the station's own space, which turns: whoever wants to get in has to turn with it.

namespace {

// On its way: from 2600 metres outside, slower and slower, into the hall; there it turns round, and goes out again. `part`: 0 to 1, of all of its way.
glm::mat4 boat_at(int which, float part)
{
    const float lane = 1.05f * static_cast<float>(which) + 0.4f;
    const auto way = [](float x) { return 176 + 2424 * x * x; };          // x: 1 far out, 0 in the hall
    const float in = std::clamp(part / 0.44f, 0.0f, 1.0f), out = std::clamp((part - 0.56f) / 0.44f, 0.0f, 1.0f), turn = glm::smoothstep(0.42f, 0.58f, part);
    const float z = part < 0.5f ? way(1 - in) : way(out);
    const float angle = lane + 0.5f * turn + 0.0003f * z, r = 33 + 0.05f * (z - 176);
    const vec3 outwards = {std::cos(angle), std::sin(angle), 0}, up = -outwards, ahead = glm::normalize(glm::angleAxis(3.14159265f * turn, up) * vec3(0, 0, -1)), side = glm::cross(ahead, up);
    const float there = std::max(0.02f, std::min(1.0f, 25 * std::min(part, 1 - part)));      // it comes out of nowhere where nobody can see it
    return glm::mat4(glm::vec4(side * there, 0), glm::vec4(up * there, 0), glm::vec4(-ahead * there, 0), glm::vec4(outwards * r + vec3(0, 0, z), 1));
}
float some_number(uint32_t n)       // 0 to 1, always the same one
{
    n = (n ^ 61u ^ (n >> 16)) * 9u;
    n = (n ^ (n >> 4)) * 0x27d4eb2du;
    return static_cast<float>((n ^ (n >> 15)) & 0xffffu) / 65535.0f;
}

}   // namespace

void FightShown::station_lives(Stage& stage, const FightView& v, const glm::mat4& station, std::vector<FreeLamp>& wanted)
{
    Effects& fx = stage.effects();
    const double now = (static_cast<double>(v.now.step) + v.part) * kStep;
    const auto fract = [](double x) { return static_cast<float>(x - std::floor(x)); };
    const auto place = [&](float angle, float r, float z) { return vec3(station * glm::vec4(r * std::cos(angle), r * std::sin(angle), z, 1)); };
    const auto shines = [&](const vec3& at, const vec3& light, float size) { effect_show(fx, {.look = Look::Dot, .place = at, .light = light, .size = size}); };
    constexpr float kTurn = 6.2831853f, kSector = kTurn / 48;

    // book-begin: boats
    for (uint32_t i = 0; i < kBoats; ++i) {
        const float part = fract(now / 96 + static_cast<double>(i) / kBoats);
        const glm::mat4 at = station * boat_at(static_cast<int>(i), part);
        if (i == boats_.size()) boats_.push_back(stage.spawn(kBoatsRun, stage.mesh("boat"), at, true));
        else stage.move(kBoatsRun, boats_[i], at);
        const float work = part < 0.40f ? 0.45f : part < 0.60f ? 0.15f : 1.0f;
        const auto on_it = [&](const vec3& p) { return vec3(at * glm::vec4(p, 1)); };
        for (const float x : {-4.3f, 4.3f}) effect_show(fx, {.look = Look::Flame, .place = on_it({x, -0.3f, 4.2f}), .other = on_it({x, -0.3f, 5 + 9 * work}), .light = (1 + 2 * work) * vec3(0.5f, 0.8f, 1.5f), .size = 0.6f});
        shines(on_it({-5.4f, -0.4f, 1.5f}), {5, 0.3f, 0.2f}, 0.8f);
        shines(on_it({5.4f, -0.4f, 1.5f}), {0.3f, 5, 0.8f}, 0.8f);
        if (fract(now / 1.3 + 0.37 * i) < 0.07f) shines(on_it({0, 2.2f, 3}), vec3(16), 2.2f);
    }
    // book-end: boats

    // Whatever sticks out blinks, all at once; a light runs along the arms and shows the way in.
    const float blink = std::exp(-5 * fract(now / 1.6));
    for (int i = 0; i < 3; ++i) shines(place(kTurn / 3 * static_cast<float>(i) + 0.5f, 174, 190), blink * vec3(14, 1.4f, 0.7f), 4);
    for (int i = 0; i < 4; ++i) shines(place(kTurn / 8 + kTurn / 4 * static_cast<float>(i), 206, -340), blink * vec3(14, 1.4f, 0.7f), 5);
    for (int i = 0; i < 6; ++i) shines(place((8 * static_cast<float>(i) + 4.5f) * kSector, 623, 0), blink * vec3(14, 1.4f, 0.7f), 4);
    for (int i = 0; i < 4; ++i)
        for (int k = 0; k <= 8; ++k) {
            const float far_out = static_cast<float>(k) / 8, runs = std::exp(-7 * fract(now * 0.9 + static_cast<double>(far_out)));
            shines(place(kTurn / 8 + kTurn / 4 * static_cast<float>(i), 101 + 14 * far_out - 5, 236 + 92 * far_out), (0.4f + 9 * runs) * vec3(0.35f, 0.75f, 1.3f), 1.6f + 1.5f * runs);
        }

    // Three sectors are being built: somebody welds here for a few seconds, then there.
    for (uint32_t i = 0; i < 5; ++i) {
        const double turn = now / 3.1 + 0.29 * i;
        const uint32_t which = static_cast<uint32_t>(turn) * 5 + i;
        if (some_number(which) < 0.35f || fract(turn) > 0.35f + 0.6f * some_number(which + 1000)) continue;
        const float bright = 0.35f + 0.65f * some_number(static_cast<uint32_t>(now * 47) * 5 + i);       // an arc is never still
        const vec3 at = place((33.1f + 2.8f * some_number(which + 2000)) * kSector, 553 + 42 * some_number(which + 3000), 60 * some_number(which + 4000) - 30);
        shines(at, bright * vec3(20, 28, 42), 2.6f);
        wanted.push_back({.place = at, .radius = 0.4f, .light = bright * vec3(0.55f, 0.75f, 1.2f) * 900.0f});
        if (chance_share(chance_) < 14 * static_cast<double>(v.dt) && glm::distance(at, vec3(v.eye - v.origin)) < 900)
            sparks(stage, dvec3(at) + v.origin, dvec3(0), {16, 10, 4}, 3, 14, v);
    }
}

// book-begin: lines-of-speed
// In fast flight nothing is near. What says that one flies are threads of light that come out of the point one flies to, and pass: each with its own way and its own turn, so nothing has to be remembered.
static void lines_of_speed(Effects& fx, const vec3& eye, const vec3& ahead, float strong, double now, const vec3& tint)
{
    const vec3 right = glm::normalize(glm::cross(ahead, std::abs(ahead.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0))), up = glm::cross(right, ahead);
    uint64_t chance = 77;
    for (int i = 0; i < 150; ++i) {
        const double turn = now * (0.45 + 0.5 * chance_share(chance)) + chance_share(chance);
        const auto which = static_cast<uint64_t>(turn);
        uint64_t own = which * 9973 + static_cast<uint64_t>(i) * 31337;
        const float part = static_cast<float>(turn - std::floor(turn)), angle = 6.2831853f * static_cast<float>(chance_share(own)), beside = 14 + 70 * static_cast<float>(chance_share(own));
        const vec3 off = beside * (std::cos(angle) * right + std::sin(angle) * up);
        const float z = 900 * (1 - part) * (1 - part) - 60 * part;              // it gets faster as it comes closer
        const float shown = std::min(1.0f, 5 * part) * strong * (0.25f + 0.75f * static_cast<float>(chance_share(own)));
        effect_show(fx, {.look = Look::Beam, .place = eye + off + z * ahead, .other = eye + off + (z + 30 + 160 * strong * (1 - part)) * ahead, .light = 0.55f * shown * tint, .size = 0.10f});
    }
}
// book-end: lines-of-speed

// What comes out of the drums of a Harrier while they push: short cold gas that is gone a few metres on. Two mouths of each look where the bow shall not go.
void FightShown::drums_blow(Stage& stage, const FightView& v, const Ship& ship, const glm::mat4& at, const vec3& pulls)
{
    const float snaps = uses(ship, Ability::SnapTurn) ? 1.0f : 0.0f;
    for (const bool left : {false, true}) {
        const float side = left ? -1.0f : 1.0f, lifts = pulls.x + side * (0.7f * pulls.z + 0.8f * pulls.y), hard = std::min(1.0f, std::abs(lifts));
        if (hard < 0.16f) continue;
        const glm::mat4 drum = at * drum_of(left, pulls);
        const float up = lifts > 0 ? -1.0f : 1.0f;                       // it blows down to lift the bow
        for (const float x : {-0.24f, 0.24f}) {
            const vec3 mouth = vec3(drum * glm::vec4(x, up * 0.70f, 0, 1)), way = vec3(drum * glm::vec4(0, up, 0, 0));
            // Soft and short: a breath of it in every frame, wide as the mouth, and a pale glow where it comes out. Never a line.
            const auto breath = static_cast<float>(0.55 + 0.45 * chance_share(chance_));
            effect_add(stage.effects(), {.look = Look::Smoke, .place = mouth + 0.25f * breath * way, .speed = vec3(ship.speed) + (11.0f + 9.0f * snaps) * breath * way + 1.1f * any_way(), .light = (0.30f + 0.16f * snaps) * hard * vec3(0.80f, 0.92f, 1.0f), .size = 0.20f, .grows = 4.2f + 2.0f * snaps, .life = 0.17f + 0.12f * snaps, .hides = 0.07f * hard});
            const float long_ = 0.9f + 0.5f * hard + 0.8f * snaps;
            for (int k = 0; k < 7; ++k) {                                // a cone that gets wider and fainter
                const float t = static_cast<float>(k) / 6;
                effect_show(stage.effects(), {.look = Look::Dot, .place = mouth + t * long_ * way, .light = (0.26f + 0.40f * snaps) * hard * breath * (1 - t) * (1 - 0.6f * t) * vec3(0.66f, 0.84f, 1.0f), .size = 0.24f + 0.62f * t});
            }
        }
    }
}

// The parts of a ship's weapons, moved along with it.
void FightShown::mounts_show(Stage& stage, Sounds& sounds, const FightView& v, uint32_t id, const glm::mat4& at, std::vector<FreeLamp>& wanted)
{
    const Ship& ship = *world_find(v.now, id);
    Mounted& m = mounted_[id];
    m.aim = glm::normalize(glm::mix(m.aim, glm::inverse(lean(v, ship)) * mounts_aim(ship), 1 - std::exp(-v.dt / 0.045f)));
    const bool shop = v.workshop && in_workshop(*v.workshop) && id == v.player;
    m.shut = uses(ship, Ability::ThickBow) && ship.ability > 0.35f ? std::min(1.0f, m.shut + v.dt / 0.28f) : std::max(0.0f, m.shut - v.dt / 0.35f);
    if (ship.kind == ShipKind::Harrier) {                   // how hard its drums push: as much as its turning changes, and all they can while it snaps round
        constexpr float kMost = 1.1f;                       // rad/s: about as fast as it turns when nothing snaps
        const vec3 wants = glm::clamp((ship.spin - m.spin) / (0.10f * kMost) / 4.0f, vec3(-1), vec3(1)) + 0.35f * ship.spin / kMost;
        m.spin += (ship.spin - m.spin) * (1 - std::exp(-v.dt / 0.10f)), m.pulls += (glm::clamp(wants, vec3(-1), vec3(1)) - m.pulls) * (1 - std::exp(-v.dt / 0.07f));
        if (!shop) drums_blow(stage, v, ship, at, m.pulls);
    }
    const Mounts mounts = shop ? mounts_of(ship.kind, ship.side, 0, {0, 0, -1}, 0, v.workshop->bay == static_cast<int>(Bay::Ships) ? ship.arms : v.workshop->shown, &v.workshop->out) : mounts_of(ship.kind, ship.side, ship.armed, m.aim, ship.kind == ShipKind::Shrike ? m.kick * m.kick * (3 - 2 * m.kick) : m.kick, ship.arms, nullptr, m.shut, m.pulls);
    if (ship.kind == ShipKind::Lancer) m.lance = mounts.lasers[0], m.lance_looks = glm::normalize(vec3(m.aim.x, std::max(m.aim.y, -0.10f), m.aim.z));
    for (size_t k = 0; k < m.parts.size(); ++k)             // something else lies in a hatch now: it is closed, so nobody sees them come and go
        if (k >= static_cast<size_t>(mounts.count) || std::strcmp(m.meshes[k], mounts.parts[k].mesh) != 0) {
            for (const auto& [run, h] : m.parts) stage.remove(run, h, true);
            m.parts.clear(), m.meshes.clear();
        }
    for (int i = 0; i < mounts.count; ++i) {
        const MountPart& part = mounts.parts[static_cast<size_t>(i)];
        const auto k = static_cast<size_t>(i);
        const uint32_t run = part.materials == 1 ? kMountsRun : part.materials == 2 ? kMounts2Run : part.materials == 3 ? kMounts3Run : kMounts6Run;
        if (k == m.parts.size()) m.meshes.push_back(part.mesh), m.parts.push_back({run, stage.spawn(run, stage.mesh(part.mesh), at * part.at, true)});
        else stage.move(run, m.parts[k].second, at * part.at);
    }
    if (m.flash > 0) {
        for (const int which : {m.barrel, 1 - m.barrel}) {
        if (which != m.barrel && ship.kind != ShipKind::Gyrfalcon) continue;            // its two guns shoot together
        const vec3 mouth = vec3(at * glm::vec4(mounts.guns[which] + 0.2f * mounts.shoots, 1)), ahead = vec3(at * glm::vec4(mounts.shoots, 0));
        const float small = is_gnat(ship.kind) ? 0.45f : 1.0f;                          // and a small one beside the seat does not blind whoever sits there
        effect_show(stage.effects(), {.look = Look::Flash, .place = mouth, .light = m.flash * vec3(16, 9, 3.5f), .size = 0.42f * small});
        effect_show(stage.effects(), {.look = Look::Flame, .place = mouth - 0.15f * ahead, .other = mouth + small * (0.6f + 1.6f * m.flash) * ahead, .light = m.flash * vec3(16, 9, 3.5f), .size = 0.17f * small});
        wanted.push_back({.place = mouth, .radius = 0.2f * small, .light = m.flash * vec3(1, 0.6f, 0.25f) * 160.0f * small * small * small});
        }
    }
    if (ship.kind == ShipKind::Shrike && !shop) bow_shows(stage, sounds, v, id, at, mounts.guns[0], wanted);
    // A light in each bay: it pulses while something moves there, and stays on, weaker, until all of it is closed.
    if (mounts.count > 1 && !shop && ship.armed > 0.05f) {
        const auto pulse = static_cast<float>(0.5 + 0.5 * std::sin(19 * (static_cast<double>(v.now.step) + v.part) * kStep));
        const float bright = std::min(1.0f, 5 * ship.armed) * (ship.armed < 1 ? 0.7f + 1.6f * pulse : 0.7f);
        for (const vec3& bay : mounts.bays) wanted.push_back({.place = vec3(at * glm::vec4(bay, 1)), .radius = 0.12f, .light = bright * (seat_of(ship.kind).own ? 0.55f * vec3(1, 0.74f, 0.45f) : vec3(1, 0.52f, 0.16f)) * (is_gnat(ship.kind) ? 1.0f : bay.y > 0 ? 14.0f : 5.0f)});
    }
    m.kick = std::max(0.0f, m.kick - v.dt / (ship.kind == ShipKind::Shrike ? 0.55f : 0.11f)), m.flash = std::max(0.0f, m.flash - v.dt / 0.045f);
}

void FightShown::cockpit_show(Stage& stage, const FightView& v, const glm::mat4& ship, std::vector<FreeLamp>& wanted)
{
    const Ship* own = world_find(v.now, v.player);
    const Seat& seat = seat_of(own ? own->kind : ShipKind::Fighter);
    if (seat_ && seat_ != &seat) cockpit_go(stage);
    seat_ = &seat;
    const StickAndThrottle held = hands(seat, *v.cockpit);
    const std::tuple<uint32_t, const char*, glm::mat4> parts[] = {{kCockpitRun, seat.room, ship}, {kCockpitPartsRun, seat.stick, ship * held.stick}, {kCockpitPartsRun, seat.throttle, ship * held.throttle}, {kCockpitPartsRun, "fighter_open", ship}};
    for (size_t i = 0; i < cockpit_.size() - (seat.own ? 1 : 0); ++i) {
        const auto& [run, mesh, at] = parts[i];
        if (cockpit_[i]) stage.move(run, cockpit_[i], at);
        else cockpit_[i] = stage.spawn(run, stage.mesh(mesh), at, true);
    }
    for (FreeLamp lamp : cockpit_lamps(seat, *v.cockpit)) {
        lamp.place = vec3(ship * glm::vec4(lamp.place, 1)), lamp.ahead = vec3(ship * glm::vec4(lamp.ahead, 0));
        wanted.push_back(lamp);
    }
}
void FightShown::cockpit_go(Stage& stage)
{
    for (size_t i = 0; i < cockpit_.size(); ++i) if (cockpit_[i]) stage.remove(i > 0 ? kCockpitPartsRun : kCockpitRun, cockpit_[i], true), cockpit_[i] = {};
    seat_ = nullptr;
}
void FightShown::mounts_go(Stage& stage, uint32_t id)
{
    for (const auto& [run, h] : mounted_[id].parts) stage.remove(run, h, true);
    mounted_.erase(id);
}

void FightShown::show(Stage& stage, Sounds& sounds, const FightView& v)
{
    Effects& fx = stage.effects();
    const float dt = v.dt;
    const vec3 eye = vec3(v.eye - v.origin);
    hurt = std::max(0.0f, hurt - 2.2f * dt);
    ++rocks_gone_, rocks_come(stage, v.origin);
    std::vector<FreeLamp> wanted;
    if (music_ && !(v.station && v.station->file == "nest")) sound_stop(sounds, music_), music_ = {};
    if (v.station && station_ && v.station->file == "nest") nest_lives(stage, sounds, v, station_matrix(*v.station, v.origin, {1, 0}), wanted);
    else if (v.station && station_ && v.station->file == "shipyard") yard_lives(stage, v, station_matrix(*v.station, v.origin, {1, 0}), wanted);
    else if (v.station && station_ && v.station->file == "mine") mine_lives(stage, v, station_matrix(*v.station, v.origin, {1, 0}), wanted);
    else if (v.station && station_) {
        // `now` is the world after a step, in which the station stood as at its beginning.
        const glm::mat4 station = station_matrix(*v.station, v.origin, glm::normalize(glm::mix(station_turned(v.now.step + kStationSteps - 2), station_turned(v.now.step + kStationSteps - 1), v.part)));
        stage.move(kStationRun, station_, station);
        // Its hall is lit, and its reactor glows: what shines there is large, a few lamps stand for all of it.
        for (int i = 0; i < 4; ++i) {
            const float a = 1.5708f * static_cast<float>(i);
            wanted.push_back({.place = vec3(station * glm::vec4(48 * std::cos(a), 48 * std::sin(a), i % 2 ? 160 : 212, 1)), .radius = 3, .light = vec3(1, 0.90f, 0.76f) * 420.0f});
        }
        // The street on the inner side of the ring (`street` in tools/space/station.py): a lamp in each of its sectors, for whoever is close enough to see what it lights.
        for (int i = 0; i < 48; ++i) {
            if (i % 8 == 7 || (i >= 33 && i <= 35)) continue;                   // a bulkhead, and where they still build
            const float a = 6.2831853f * (static_cast<float>(i) + 0.5f) / 48;
            const vec3 lamp = vec3(station * glm::vec4(548.5f * std::cos(a), 548.5f * std::sin(a), 0, 1));
            if (const float close = 1 - glm::smoothstep(450.0f, 900.0f, glm::distance(lamp, vec3(v.eye - v.origin))); close > 0) wanted.push_back({.place = lamp, .radius = 0.8f, .light = close * vec3(1, 0.74f, 0.45f) * 70.0f});
        }
        wanted.push_back({.place = vec3(station * glm::vec4(0, 0, -522, 1)), .radius = 6, .light = vec3(0.3f, 0.62f, 1) * 6000.0f});
        // Where there is a harbour, boats have nothing to do in the bay behind it.
        if (!v.system || std::ranges::none_of(v.system->posts, [](const SmallStation& p) { return p.kind == "harbour"; })) station_lives(stage, v, station, wanted);
    }
    std::map<uint32_t, Pose> poses;
    for (const Ship& s : v.now.ships) poses[s.id] = pose_of(v, &World::ships, s);
    arrivals_show(stage, sounds, v, wanted);
    if (v.night && v.night->on && v.night->beat == Night::Beat::FallsOut && tear_look(static_cast<float>(v.night->since)).out < 0.99f)
        for (const Ship& s : v.now.ships) if (s.rides && s.rides == v.night->stranger) poses[s.id].there = false;       // its guns are seen when it stands
    for (const Ship& s : v.now.ships) {                     // and whatever is mounted on it comes along
        const auto a = arrivals_.find(s.rides ? s.rides : s.id);
        if (a == arrivals_.end()) continue;
        const ArrivalLook look = arrival_look(a->second.since, a->second.length);
        Pose& p = poses[s.id];
        p.there = look.there, p.place -= vec3(a->second.way) * (look.back + (s.rides ? 0.0f : 0.5f * (look.longer - 1) * a->second.length));
        if (!s.rides) p.longer = look.longer;
    }

    follow(stage, kShipsRun, ships_, v.now.ships, mesh_of, [&](const Ship& s) -> std::optional<glm::mat4> {
        if (!flies(s.kind) || capital(s.kind) || is_watch(s) || seat_of(s.kind).cabin || !poses[s.id].there || (s.id == v.player && v.first_person)) return std::nullopt;
        Pose p = poses[s.id];
        p.facing = p.facing * lean(v, s);
        return matrix(p);
    });
    // What burns in their engines is a thing of its own: when all of them have gone out it goes, and the ship stays as it is.
    const auto stands = [&](const Ship& s) -> std::optional<glm::mat4> {
        if (!poses[s.id].there || (s.id == v.player && v.first_person && !seat_of(s.kind).own)) return std::nullopt;
        Pose p = poses[s.id];
        p.facing = p.facing * lean(v, s);
        return matrix(p);
    };
    for (size_t l = 0; l < std::size(kLarge); ++l)
        follow(stage, kLarge[l].run, large_ones_[l], v.now.ships, [&](const Ship&) { return kLarge[l].whole; }, [&](const Ship& s) { return s.kind == kLarge[l].kind ? stands(s) : std::nullopt; });
    follow(stage, kMountsRun, fires_, v.now.ships, [](const Ship& s) { return large_of(s.kind)->fire; }, [&](const Ship& s) { return large_of(s.kind) && works(s, v.hulls.parts[static_cast<size_t>(s.kind)], PartKind::Engine) > 0 ? stands(s) : std::nullopt; });
    // What of a ship is made of glass, and the lamps on its hull: they light the plates around them, and that is what tells its shape where no sun gets to.
    // Who sits behind that glass is seen from outside only: from his seat one sees the room (cockpit_show), and the same ship around it.
    const auto behind_glass = [&](const Ship& s) -> std::optional<glm::mat4> {
        if (!seat_of(s.kind).cabin || !poses[s.id].there || (s.id == v.player && v.first_person)) return std::nullopt;
        Pose p = poses[s.id];
        p.facing = p.facing * lean(v, s);
        return matrix(p);
    };
    follow(stage, kGlassRun, glass_, v.now.ships, [](const Ship& s) { return seat_of(s.kind).glass; }, behind_glass);
    follow(stage, kCabinRun, cabins_, v.now.ships, [](const Ship& s) { return seat_of(s.kind).cabin; }, behind_glass);
    for (const Ship& s : v.now.ships) {
        const std::vector<HullLamp>& own = v.hulls.lamps[static_cast<size_t>(s.kind)];
        const float close = 1 - glm::smoothstep(90.0f, 160.0f, glm::distance(poses[s.id].place, eye));
        const bool seated = s.id == v.player && v.first_person;
        if (own.empty() || !poses[s.id].there || close <= 0 || hidden(s) || (seated && !seat_of(s.kind).own)) continue;
        const glm::quat stands = poses[s.id].facing * lean(v, s);
        for (const HullLamp& l : own) if (!seated || glm::distance(l.place, vec3(seat_of(s.kind).eyes)) > 1.7f) wanted.push_back({.place = poses[s.id].place + stands * l.place, .radius = 0.05f, .light = close * l.light, .ahead = l.cone > 0 ? stands * l.ahead : vec3(0, 0, -1), .cone = l.cone, .edge = 0.35f * l.cone});
    }
    for (const Ship& s : v.now.ships) {
        if (!flies(s.kind) || capital(s.kind) || is_watch(s) || !poses[s.id].there || glm::distance(poses[s.id].place, eye) > static_cast<float>(mounts_within(s.kind))) continue;
        if (s.id == v.player && v.first_person && !seat_of(s.kind).own && s.kind != ShipKind::Fighter && s.kind != ShipKind::Sparrow) {        // the hull around him is the Sparrow's: weapons of another would hang in the air
            mounts_go(stage, s.id);
            continue;
        }
        Pose p = poses[s.id];
        p.facing = p.facing * lean(v, s);
        mounts_show(stage, sounds, v, s.id, matrix(p), wanted);
    }
    for (auto m = mounted_.begin(); m != mounted_.end();) {
        const uint32_t id = (m++)->first;
        const auto p = poses.find(id);
        if (const Ship* s = world_find(v.now, id); !s || capital(s->kind) || p == poses.end() || glm::distance(p->second.place, eye) > static_cast<float>(mounts_within(s->kind))) mounts_go(stage, id);
    }
    if (const auto own = poses.find(v.player); v.first_person && v.cockpit && own != poses.end()) cockpit_show(stage, v, matrix(own->second), wanted);
    else cockpit_go(stage);
    follow(stage, kWatchRun, watch_, v.now.ships, [](const Ship&) { return "cutter"; }, [&](const Ship& s) -> std::optional<glm::mat4> { return is_watch(s) && poses[s.id].there ? std::optional(matrix(poses[s.id])) : std::nullopt; });
    for (const auto& [run, all, kind] : {std::tuple{kTurretsRun, &turrets_, ShipKind::Turret}, {kReactorsRun, &reactors_, ShipKind::Reactor}, {kDishesRun, &dishes_, ShipKind::Dish}})
        follow(stage, run, *all, v.now.ships, mesh_of, [&](const Ship& s) -> std::optional<glm::mat4> { return s.kind == kind ? std::optional(matrix(poses[s.id])) : std::nullopt; });
    follow(stage, kCapitalsRun, capitals_, v.now.ships, mesh_of, [&](const Ship& s) -> std::optional<glm::mat4> { return capital(s.kind) && !giant(s.kind) && poses[s.id].there ? std::optional(matrix(poses[s.id])) : std::nullopt; });
    night_show(stage, sounds, v, wanted);
    const Ship* const mine = world_find(v.now, v.player);
    const auto turret_of = [&](const Ship& s) { return mine && s.rides == v.player && mine->kind == ShipKind::Petrel ? "petrel_turret" : mesh_of(s); };
    follow(stage, kMountedRun, on_capitals_, v.now.ships, turret_of, [&](const Ship& s) -> std::optional<glm::mat4> { return s.kind == ShipKind::Mounted && poses[s.id].there ? std::optional(matrix(poses[s.id])) : std::nullopt; });
    if (const auto me = poses.find(v.player); me != poses.end()) ambush_shows(stage, v, matrix(me->second), wanted);
    else hunters_go(stage);
    signs_show(stage, v, wanted);
    air_ = false;
    traffic_show(stage, v, wanted);
    if (const auto own = poses.find(v.player); own != poses.end()) workshop_shows(stage, v, matrix({own->second.place, own->second.facing}), wanted);
    if (!air_) stage.air({}, 0, {0, 0, 1}, 0, 0, 0);                    // out there is none
    lanes_show(stage, v, poses.contains(v.player) ? poses[v.player].place : vec3(v.eye - v.origin), wanted);
    // The pieces of one ship have numbers that follow each other, so no two of them are the same one. At the end of its time a piece gets smaller until it is gone.
    follow(stage, kPiecesRun, pieces_, v.now.wrecks, [](const Wreck& w) { return piece_of(wreck_mesh(w.kind, w.side), w.shape); },
           [&](const Wreck& w) -> std::optional<glm::mat4> { return capital(w.kind) || w.whole ? std::nullopt : std::optional(wreck_matrix(v, w)); });
    wrecks_show(stage, v, wanted), cuts_show(stage, v, wanted);
    big_pieces_show(stage, v, wanted);
    follow(stage, kMissilesRun, missiles_, v.now.missiles, [](const Missile&) { return "missile"; }, [&](const Missile& m) -> std::optional<glm::mat4> {
        const dvec3 to = glm::normalize(m.speed + dvec3(0, 1e-9, 0));
        return matrix({vec3(place_of(v.before, &World::missiles, m, v.part) - v.origin), glm::quat(glm::quatLookAt(to, std::abs(to.y) < 0.99 ? dvec3(0, 1, 0) : dvec3(1, 0, 0)))}, m.kind == Arms::Torpedo ? 2.1f : m.kind == Arms::Swarm ? 0.6f : 1.0f);
    });

    // Engines: a glow, a flame as long as they work hard, a light on whatever is behind them.
    std::set<uint32_t> humming;
    for (const Ship& s : v.now.ships) {
        const Pose& p = poses[s.id];
        if (!p.there) continue;
        if (!flies(s.kind)) {
            if (on_rails(s.kind) && s.hull > 0.4f) continue;
            if (s.hull < 0.4f && (smoke_[s.id] -= dt) <= 0) {
                smoke_[s.id] = 0.08f;
                effect_add(fx, {.look = Look::Smoke, .place = p.place + 0.3f * v.hulls.of[static_cast<size_t>(s.kind)]->reach * any_way(), .speed = 5.0f * any_way(), .light = {0.12f, 0.11f, 0.10f}, .size = 1.6f, .grows = 5, .life = 1.8f, .hides = 0.6f});
            }
            continue;
        }
        if (s.dying > 0 || giant(s.kind) || (capital(s.kind) && glm::distance(p.place, eye) > 12000)) continue;
        const Engines engines = engines_of(s.kind);
        const float thrown = uses(s, Ability::Kick) ? 0.9f : s.burst_to == vec3(0) ? std::min(1.0f, s.kick / 1500) : 0.0f;       // in a burst
        // After a kick it coughs: it goes out, catches again with a knock, and throws out what has not burnt. Flame, light, trail and hum all follow `work`.
        const float misfires = coughs(s) ? engine_misfires(s.ability_wait) : 1.0f;
        if (coughs(s)) {
            float& was = misfires_.try_emplace(s.id, 1.0f).first->second;
            if (was < 0.5f && misfires >= 0.5f) {
                const vec3 mouth = p.place + p.facing * engines.at[0];
                for (int i = 0; i < 4; ++i) effect_add(fx, {.look = Look::Smoke, .place = mouth, .speed = vec3(s.speed) + p.facing * vec3(0, 0, 14) + 3.0f * any_way(), .light = {0.10f, 0.095f, 0.09f}, .size = 0.5f, .grows = 4, .life = 0.9f, .hides = 0.5f});
                effect_add(fx, {.look = Look::Flash, .place = mouth, .speed = vec3(s.speed), .light = {20, 11, 4}, .size = 0.8f, .grows = 9, .life = 0.10f});
                if (s.id == v.player) sound_play(sounds, "kick", {.own = true}, 0.28f, 0.55f);
                else if (glm::distance(p.place, eye) < 600) sound_play(sounds, "kick", {.at = p.place}, 0.4f, 0.55f);
            }
            was = misfires;
        } else misfires_.erase(s.id);
        const float work = hidden(s) ? 0.0f : (s.boosts ? 1.7f + 2.6f * thrown : 0.25f + 0.75f * s.throttle) * (1 + 0.06f * static_cast<float>(std::sin(61.0 * static_cast<double>(v.now.step) * kStep + s.id))) * misfires;
        const vec3 light = engine_light(s.side), back = p.facing * vec3(0, 0, 1);
        const glm::quat leans = p.facing * lean(v, s);
        const ShipParts& made_of = v.hulls.parts[static_cast<size_t>(s.kind)];
        for (size_t i = 0; i < made_of.size(); ++i) {           // what is badly hurt smokes, what is out spits sparks as well
            if (s.parts[i] >= 0.4f || glm::distance(p.place, eye) > 3000) continue;
            float& wait = part_smoke_[{s.id, static_cast<uint32_t>(i)}];
            if ((wait -= dt) > 0) continue;
            wait = s.parts[i] <= 0 ? 0.06f : 0.13f;
            const dvec3 at = dvec3(p.place + leans * (made_of[i].place + 0.8f * made_of[i].radius * vec3(0, 1, 0))) + v.origin;
            effect_add(fx, {.look = Look::Smoke, .place = vec3(at - v.origin), .speed = 0.8f * vec3(s.speed) + 3.0f * any_way(), .light = {0.10f, 0.095f, 0.09f}, .size = 0.5f + 0.3f * made_of[i].radius, .grows = 3, .life = 1.1f, .hides = 0.55f});
            if (s.parts[i] <= 0 && chance_share(chance_) < 0.22) sparks(stage, at, s.speed, {18, 11, 5}, 3, 16, v);
        }
        for (int i = 0; i < engines.count; ++i) {
            const vec3 at = p.place + leans * engines.at[i];
            const float runs = nozzle_works(engines, i, made_of, s);
            if (runs <= 0 || (runs < 1 && chance_share(chance_) > 0.35 + 0.65 * static_cast<double>(runs))) continue;      // a hurt one misfires
            if (s.id == v.player && v.workshop && in_workshop(*v.workshop) && v.workshop->state != Workshop::State::Sinks) continue;           // nobody works beside an engine that runs
            for (const float side : {-1.0f, 1.0f}) if (engines.apart > 0 || side > 0) engine_burns(fx, at + leans * vec3(side * engines.apart, 0, 0), leans, engines.wide, work, light, eye, v.right, capital(s.kind), s.id == v.player ? 0.25f : 1.0f);
        }
        // What it leaves behind: a thread of light that hangs in space where it has flown, and goes out within a second or so.
        Trail& trail = trails_[s.id];
        if (v.fast > 0) trail.at.clear();
        if ((trail.wait -= dt) <= 0) {
            trail.wait = 0.035f;
            trail.at.push_front({dvec3(p.place) + v.origin, leans, trail_time_, work});
        }
        const float lasts = s.id == v.player ? 0.45f : 1.5f;
        while (!trail.at.empty() && trail_time_ - trail.at.back().when > static_cast<double>(lasts)) trail.at.pop_back();
        if (glm::distance(p.place, eye) < 4000) {
            for (int i = 0; i < engines.count; ++i) {
                vec3 from = p.place + leans * engines.at[i];
                for (const Trail::Point& was : trail.at) {
                    const vec3 to = vec3(was.at - v.origin) + was.facing * engines.at[i];
                    const float left = std::max(1 - static_cast<float>(trail_time_ - was.when) / lasts, 0.0f);
                    if (glm::distance(from, to) > 0.5f) effect_show(fx, {.look = Look::Beam, .place = from, .other = to, .light = (s.id == v.player ? 0.10f : 0.40f) * was.work * left * left * light, .size = engines.wide * (0.35f + 0.5f * (1 - left))});
                    from = to;
                }
            }
        }
        wanted.push_back({.place = p.place + back * (engines.at[0].z + 1.5f), .radius = engines.wide, .light = 90.0f * engines.wide * engines.wide * work * light});
        const float far_away = glm::distance(p.place, eye);
        if (far_away < 1200 || s.id == v.player) {
            const SoundPlace from = s.id == v.player ? SoundPlace{.own = true} : SoundPlace{.at = p.place};
            const float loud = s.id == v.player ? 0.16f + 0.16f * work : 0.5f * work, pitch = (capital(s.kind) ? 0.35f : is_heavy(s.kind) ? 0.6f : 0.85f) + 0.35f * work;
            Handle& hum = engines_[s.id];
            if (!hum) hum = sound_loop(sounds, "engine", from, loud, pitch);
            else sound_change(sounds, hum, from, loud, pitch);
            humming.insert(s.id);
        }
        if (s.id == v.player) {
            const bool roars = s.boosts && s.kick <= 0;                  // a burst has a sound of its own, and that ends by itself
            if (roars && !boost_) boost_ = sound_loop(sounds, "boost", {.own = true}, 0.45f);
            if (!roars && boost_) sound_stop(sounds, boost_), boost_ = {};
        }
        // Badly hurt: it trails smoke and sparks.
        if (s.hull < 0.34f && (smoke_[s.id] -= dt) <= 0) {
            smoke_[s.id] = 0.045f;
            effect_add(fx, {.look = Look::Smoke, .place = p.place + p.facing * vec3(0, 0.5f, 5), .speed = 0.75f * vec3(s.speed) + 4.0f * any_way(), .light = {0.12f, 0.11f, 0.10f}, .size = 1.2f, .grows = 5, .life = 1.5f, .hides = 0.6f});
            if (chance_share(chance_) < 0.2) sparks(stage, dvec3(p.place) + v.origin, s.speed, {20, 11, 4}, 4, 20, v);
        }
    }
    std::erase_if(engines_, [&](const auto& h) { return !humming.contains(h.first) && (sound_stop(sounds, h.second), true); });
    if (boost_ && !world_find(v.now, v.player)) sound_stop(sounds, boost_), boost_ = {};
    std::erase_if(smoke_, [&](const auto& s) { return !world_find(v.now, s.first) && std::ranges::find(v.now.wrecks, s.first, &Wreck::id) == v.now.wrecks.end(); });
    std::erase_if(part_smoke_, [&](const auto& s) { return !world_find(v.now, s.first.first); });
    std::erase_if(trails_, [&](const auto& t) { return !world_find(v.now, t.first); });
    trail_time_ += static_cast<double>(dt);
    for (auto& [id, wait] : guns_) wait -= dt;

    // Lasers.
    std::set<uint32_t> fires;
    for (const Beam& b : beams_) {
        const Ship* s = world_find(v.now, b.ship);
        if (!s) continue;
        const Pose& p = poses[b.ship];
        const vec3 at = vec3(glm::mix(b.was, b.at, v.part) - v.origin), light = laser_light(b.side);
        // A lance is as thick as an arm and nearly white; a pulse is thinner than a beam, and brighter while it is there.
        const float bright = b.kind == Gun::Lance ? 5.0f : b.kind == Gun::Pulse ? 1.7f : 1.0f, thick = b.kind == Gun::Lance ? 2.6f : b.kind == Gun::Pulse ? 0.8f : 1.0f;
        const auto aimed = mounted_.find(b.ship);
        const Mounts mounts = mounts_of(s->kind, s->side, s->armed, aimed != mounted_.end() ? aimed->second.aim : s->aim, 0, s->arms);
        const ShipParts& has = v.hulls.parts[static_cast<size_t>(s->kind)];
        size_t which = 0;
        for (const vec3& mouth : std::span(mounts.lasers).first(static_cast<size_t>(mounts.beams))) {
            size_t i = 0, seen = 0;                             // the part that makes this beam
            for (; i < has.size(); ++i) if ((has[i].kind == PartKind::Laser || has[i].kind == PartKind::Weapon) && seen++ == which) break;
            ++which;
            if (i < has.size() && s->parts[i] <= 0) continue;
            const std::vector<GunMount>& mount = v.hulls.guns[static_cast<size_t>(s->kind)];        // where each laser is a mount of its own, it makes its own beam and no other
            if (b.mount < mount.size() && mount[b.mount].place.x * mouth.x < 0) continue;
            const vec3 from = p.place + p.facing * lean(v, *s) * mouth;
            if (v.first_person && b.ship == v.player) {
                const vec3 turns = p.place + p.facing * beam_turns_at(seat_of(s->kind), mouth, glm::inverse(p.facing) * (at - p.place));
                for (const auto& [begins, ends] : {std::pair{from, turns}, {turns, at}}) effect_show(fx, {.look = Look::Beam, .place = begins, .other = ends, .light = 9.0f * bright * light, .size = 0.055f * thick});
            } else {
                effect_show(fx, {.look = Look::Beam, .place = from, .other = at, .light = 9.0f * bright * light, .size = 0.16f * thick});
            }
        }
        const float dazzles = v.first_person ? glm::smoothstep(4.0f, 40.0f, glm::distance(at, eye)) : 1.0f;      // right before the canopy it would hide the whole fight
        if (b.hits) effect_show(fx, {.look = Look::Flash, .place = at, .light = (0.6f + 8.4f * dazzles) * std::min(bright, 3.0f) * light, .size = (0.5f + 1.0f * dazzles) * thick});
        wanted.push_back({.place = b.hits ? at + 1.5f * glm::normalize(p.place - at) : p.place + p.facing * vec3(0, 0, -9), .radius = 0.3f, .light = 160.0f * bright * light});
        if (b.kind != Gun::Beam) continue;                     // these have sounds of their own
        fires.insert(b.ship);
        Handle& hum = hums_[b.ship];
        const SoundPlace from = b.ship == v.player ? SoundPlace{.own = true} : SoundPlace{.at = p.place};
        if (!hum) hum = sound_loop(sounds, "laser", from, 0.35f, b.side == kOurs ? 1.0f : 0.8f);
        else sound_change(sounds, hum, from, 0.35f, b.side == kOurs ? 1.0f : 0.8f);
    }
    std::erase_if(hums_, [&](const auto& h) { return !fires.contains(h.first) && (sound_stop(sounds, h.second), true); });

    // Lances that take their power: a light at each mouth that grows, and a sound that climbs.
    std::set<uint32_t> loading;
    for (const Ship& ship : v.now.ships) {
        size_t lance = 0;
        while (lance < kMostGuns && !(ship.arms.guns[lance].gun == Gun::Lance && ship.guns[lance].charge > 0)) ++lance;
        if (lance == kMostGuns) continue;
        const auto p = poses.find(ship.id);
        if (p == poses.end()) continue;
        const float share = std::min(1.0f, ship.guns[lance].charge / std::max(v.lance_charge, 0.01f));
        const auto aimed = mounted_.find(ship.id);
        const Mounts mounts = mounts_of(ship.kind, ship.side, ship.armed, aimed != mounted_.end() ? aimed->second.aim : ship.aim, 0, ship.arms);
        for (const vec3& mouth : std::span(mounts.lasers).first(static_cast<size_t>(mounts.beams))) {
            const vec3 at = p->second.place + p->second.facing * lean(v, ship) * mouth;
            effect_show(fx, {.look = Look::Dot, .place = at, .light = (2 + 22 * share * share) * laser_light(ship.side), .size = 0.12f + 0.22f * share});
            effect_show(fx, {.look = Look::Dot, .place = at, .light = 0.5f * share * laser_light(ship.side), .size = 0.8f + 1.1f * share});
        }
        loading.insert(ship.id);
        Handle& sound = loads_[ship.id];
        const SoundPlace from = ship.id == v.player ? SoundPlace{.own = true} : SoundPlace{.at = p->second.place};
        if (!sound) sound = sound_loop(sounds, "lance_loads", from, 0.5f);
        else sound_change(sounds, sound, from, 0.5f, 1);
    }
    std::erase_if(loads_, [&](const auto& h) { return !loading.contains(h.first) && (sound_stop(sounds, h.second), true); });

    // book-begin: lancer-lamp
    // A Lancer shows that he is about to shoot: light runs through the coils of his lance to its tip, and grows there for more than a second, with a howl that climbs.
    std::set<uint32_t> howling;
    for (const Ship& ship : v.now.ships) {
        if (ship.glow <= 0) continue;
        const auto p = poses.find(ship.id);
        if (p == poses.end()) continue;
        const float share = std::min(1.0f, ship.glow / static_cast<float>(kLancerShows));
        const glm::quat stands = p->second.facing * lean(v, ship);
        const auto there = [&](const vec3& own) { return p->second.place + stands * own; };
        const auto known = mounted_.find(ship.id);                   // one who is far away shows no weapons, and has his lance where it always is
        const Mounted m = known != mounted_.end() ? known->second : Mounted{};
        const vec3 at = there(m.lance), ahead = stands * m.lance_looks, light = vec3(1.0f, 0.80f, 0.52f);
        // From far away he is a star that grows: as large on the screen at 1300 metres as at 600, or nobody would see it before a planet.
        const float metres = glm::distance(at, eye), away = glm::smoothstep(60.0f, 600.0f, metres);
        for (int i = 0; i < 4; ++i)                                  // one pair of coils after the other, from behind
            if (const float lit = glm::smoothstep(0.18f * static_cast<float>(i), 0.18f * static_cast<float>(i) + 0.25f, share) * (1 - away); lit > 0) effect_show(fx, {.look = Look::Dot, .place = at - (2.1f - 0.41f * static_cast<float>(i)) * ahead, .light = 1.5f * lit * vec3(1, 0.45f, 0.14f), .size = 0.30f});
        effect_show(fx, {.look = Look::Dot, .place = at - 0.45f * ahead, .light = (4 + 16 * share * share) * light, .size = 0.14f + 0.16f * share});         // between its prongs
        effect_show(fx, {.look = Look::Dot, .place = at, .light = (5 + (22 + 130 * away) * share * share) * light, .size = 0.16f + (0.18f + 0.0085f * away * metres) * share});
        for (const float side : {-1.0f, 1.0f}) effect_show(fx, {.look = Look::Streak, .place = at, .other = at + v.right * (side * 0.045f * metres * away * share), .light = (0.2f + 1.5f * share) * away * light, .size = 0.0011f * metres * away + 0.01f});
        // The halo is a warning for whoever is far away. From close by there is the ship itself to see, and nothing may lie over that.
        effect_show(fx, {.look = Look::Dot, .place = at, .light = (0.10f + 1.1f * away) * share * light, .size = 1.0f + (0.8f + 0.034f * away * metres) * share});
        wanted.push_back({.place = at - 0.3f * ahead, .radius = 0.16f, .light = 75 * share * share * light});            // on its crest, its doors and the glass behind it
        wanted.push_back({.place = at + 0.8f * ahead, .radius = 0.35f, .light = 2600 * share * share * light, .ahead = ahead, .cone = 50, .edge = 25});     // and on whoever is meant
        howling.insert(ship.id);
        Handle& sound = howls_[ship.id];
        const SoundPlace from = {.at = p->second.place};
        if (!sound) sound = sound_loop(sounds, "howl", from, 0.75f, 0.7f);
        else sound_change(sounds, sound, from, 0.35f + 0.5f * share, 0.7f + 0.6f * share);
    }
    std::erase_if(howls_, [&](const auto& h) { return !howling.contains(h.first) && (sound_stop(sounds, h.second), true); });
    // book-end: lancer-lamp

    constexpr float kRailSeen = 0.34f;                      // seconds
    for (RailTrail& t : rails_) {
        const float share = t.left / kRailSeen;
        effect_show(fx, {.look = Look::Beam, .place = vec3(t.from - v.origin), .other = vec3(t.to - v.origin), .light = share * share * vec3(5, 9, 20), .size = 0.20f + 0.25f * (1 - share)});
        t.left -= dt;
    }
    std::erase_if(rails_, [](const RailTrail& t) { return t.left <= 0; });
    // Shots have no names: each is where its speed has brought it.
    for (const Shot& s : v.now.shots) {
        vec3 at = vec3(s.place - s.speed * kStep * (1 - v.part) - v.origin);
        // For the rules it comes out of the middle of a ship. One sees it leave a barrel, and within a third of a second it is where it belongs.
        const float age = (s.kind == Gun::Scatter ? v.scatter_lasts : s.kind == Gun::Rail ? v.rail_lasts : s.kind == Gun::Bow ? v.bow_lasts : v.shot_lasts) - s.left;
        if (const Ship* ship = age < kLeavesBarrel ? world_find(v.now, s.ship) : nullptr; ship && ship->kind == ShipKind::Mounted) {
            const Pose& p = poses[s.ship];
            at += p.facing * vec3(barrel_of(fired_at(v.now.step, age)) ? 0.95f : -0.95f, 0, 0) * (1 - glm::smoothstep(0.0f, kLeavesBarrel, age));
            if (age < 0.05f) effect_show(fx, {.look = Look::Flash, .place = p.place + p.facing * vec3(barrel_of(fired_at(v.now.step, age)) ? 0.95f : -0.95f, 0, -8.2f), .light = {30, 15, 5}, .size = 1.1f});
        } else if (ship && capital(ship->kind)) {               // the long gun ends in its bow
            if (age < 0.05f) effect_show(fx, {.look = Look::Flash, .place = poses[s.ship].place + poses[s.ship].facing * vec3(0, 0.2f, -78), .light = {40, 60, 110}, .size = 5});
        } else if (ship && flies(ship->kind) && (v.hulls.guns[static_cast<size_t>(ship->kind)].size() < 2 || v.hulls.guns[static_cast<size_t>(ship->kind)][1].place == vec3(0))) {        // whose guns have places of their own shoots out of them
            const Pose& p = poses[s.ship];
            const vec3 mouth = p.facing * lean(v, *ship) * mounts_of(ship->kind, ship->side, ship->armed, ship->aim, 0, ship->arms).guns[barrel_of(fired_at(v.now.step, age))], begins = 0.5f * (is_heavy(ship->kind) ? 35.0f : is_gnat(ship->kind) ? 6.0f : 18.0f) * glm::normalize(vec3(s.speed - ship->speed));
            at += (mouth - begins) * (1 - glm::smoothstep(0.0f, kLeavesBarrel, age));
        }
        const vec3 light = s.side == kOurs ? vec3(26, 20, 8) : vec3(30, 10, 3);
        if (s.kind == Gun::Rail) {                             // one sees where it has been, for a third of a second
            const float flown = std::min(dt, age - static_cast<float>(kStep * (1 - v.part)));        // since the last picture, or since it has left its ship
            if (flown <= 0) continue;
            const vec3 way = vec3(s.speed) * flown;
            effect_show(fx, {.look = Look::Beam, .place = at - way, .other = at, .light = vec3(40, 60, 110), .size = 0.24f});
            if (dt > 0) rails_.push_back({dvec3(at - way) + v.origin, dvec3(at) + v.origin, kRailSeen});
            continue;
        }
        if (s.kind == Gun::Bow) { bow_shell_shows(stage, v, s, at, age, wanted); continue; }
        const float back = s.kind == Gun::Scatter ? 0.010f : 0.022f;
        effect_show(fx, {.look = Look::Streak, .place = at, .other = at - std::clamp(age - 0.012f, 0.0f, back) * vec3(s.speed), .light = light, .size = s.kind == Gun::Scatter ? 0.15f : 0.22f});
    }
    for (const Missile& m : v.now.missiles) {
        const vec3 at = vec3(place_of(v.before, &World::missiles, m, v.part) - v.origin), back = -glm::normalize(vec3(m.speed) + vec3(0, 1e-6f, 0));
        const float large = m.kind == Arms::Torpedo ? 2.1f : m.kind == Arms::Swarm ? 0.6f : 1.0f;
        effect_show(fx, {.look = Look::Dot, .place = at + 1.6f * large * back, .light = {30, 17, 7}, .size = 1.3f * large});
        wanted.push_back({.place = at + 2.5f * back, .radius = 0.3f, .light = {700, 400, 170}});
        if ((smoke_[m.id] -= dt) <= 0) {
            smoke_[m.id] = 0.02f;
            effect_add(fx, {.look = Look::Smoke, .place = at + 2.5f * back, .speed = 0.12f * vec3(m.speed) + 1.5f * any_way(), .light = {0.55f, 0.52f, 0.50f}, .size = 0.5f * large, .grows = 2.2f, .life = 1.4f * large, .hides = 0.55f});
        }
    }
    for (const Flare& f : v.now.flares) {
        const vec3 at = vec3(place_of(v.before, &World::flares, f, v.part) - v.origin);
        const float flickers = 0.7f + 0.3f * static_cast<float>(chance_share(chance_));
        effect_show(fx, {.look = Look::Flash, .place = at, .light = flickers * vec3(60, 45, 30), .size = 5});
        wanted.push_back({.place = at, .radius = 0.4f, .light = flickers * vec3(1800, 1300, 800)});
    }

    // book-begin: shields
    for (Struck& s : struck_) {
        const auto p = poses.find(s.ship);
        const Ship* ship = world_find(v.now, s.ship);
        if (p == poses.end() || !ship) continue;
        EffectPatch spot = spot_in_world(s.spot, p->second.place, p->second.facing * lean(v, *ship));
        spot.light = s.light * s.left * s.left * (s.ship == v.player ? v.first_person ? 0.16f : 0.6f : 1.0f) * shield_light(ship->side);
        spot.strong = ship->shield, spot.ring = std::min(s.since / 0.35f, 1.0f);
        effect_show(fx, spot);
        s.since += dt;
    }
    // book-end: shields
    for (Struck& s : struck_) s.left -= dt / 0.45f;
    std::erase_if(struck_, [&](const Struck& s) { return s.left <= 0 || !world_find(v.now, s.ship); });

    for (Ember& b : embers_) {
        b.at += b.speed * static_cast<double>(dt);
        b.left -= dt;
        const vec3 at = vec3(b.at - v.origin);
        effect_show(fx, {.look = Look::Dot, .place = at, .light = std::min(b.left, 1.0f) * vec3(24, 11, 4), .size = 0.7f});
        if ((b.wait -= dt) <= 0) {
            b.wait = 0.03f;
            effect_add(fx, {.look = Look::Smoke, .place = at, .speed = 0.12f * vec3(b.speed) + 1.2f * any_way(), .light = {0.13f, 0.11f, 0.095f}, .size = 0.6f, .grows = 2.2f, .life = 1.1f, .hides = 0.55f});
        }
    }
    std::erase_if(embers_, [](const Ember& b) { return b.left <= 0; });
    for (Late& l : late_) if ((l.in -= dt) <= 0) explode(stage, l.at, l.speed, l.size, v);
    std::erase_if(late_, [](const Late& l) { return l.in <= 0; });
    flak_shows(stage, v);
    for (Burst& b : bursts_) {
        const float x = b.left / b.life;
        wanted.push_back({.place = vec3(b.at - v.origin), .radius = std::max(b.radius, 0.1f), .light = x * x * b.light});
        if (b.glare > 0) effect_show(fx, {.look = Look::Glare, .place = vec3(b.at - v.origin), .other = {b.radius, 0, 0}, .light = 1.1f * x * x * x * x * x * b.light / std::max({b.light.r, b.light.g, b.light.b}), .size = 0.35f});
        b.left -= dt;
    }
    std::erase_if(bursts_, [](const Burst& b) { return b.left <= 0; });
    // With the sun ahead one would see one's own ship as a black hole. A weak light goes along with the eye, as in every film.
    if (const auto own = poses.find(v.player); own != poses.end() && !v.first_person) {
        const vec3 above = glm::normalize(eye - own->second.place) * 26.0f + own->second.facing * vec3(-14, 16, 0);
        const Ship* const me = world_find(v.now, v.player);
        const float weak = v.photo ? 0.12f : me && !v.hulls.lamps[static_cast<size_t>(me->kind)].empty() ? 0.45f : 1.0f;         // light from where one looks makes everything flat, and who has lamps needs less of it
        if (glm::distance(eye, own->second.place) > 15) wanted.push_back({.place = own->second.place + above, .radius = 4, .light = weak * vec3(420, 440, 480)});
        else wanted.push_back({.place = eye + own->second.facing * vec3(2.5f, -1.5f, -1.5f), .radius = 1.2f, .light = weak * vec3(105, 110, 120)});       // somebody looks at it from close by (--set close)
    }
    // The others get one, too, as long as they are close: who that is has to be seen on their dark side as well.
    for (const Ship& s : v.now.ships) {
        const vec3 at = poses[s.id].place;
        const float away = glm::distance(at, eye), size = is_heavy(s.kind) ? 1.9f : 1.0f, fades = std::clamp(2.5f - away / 260, 0.0f, 1.0f) * std::clamp((away - 40) / 80, 0.0f, 1.0f);      // not so close that it lights the player's ship as well
        if (s.id == v.player || fades <= 0 || away < 1 || !flies(s.kind)) continue;
        wanted.push_back({.place = at + size * (24.0f * (eye - at) / away + vec3(0, 16, 0)), .radius = 4, .light = fades * size * size * vec3(1300, 1300, 1350)});
    }
    lamps(stage, v, std::move(wanted));

    // book-begin: dust
    // Without anything close by one does not feel that one flies. Specks of dust stand still in space, and those that the cube around the eye leaves behind come in again at its front.
    const Ship* me = world_find(v.now, v.player);
    const vec3 speed = me ? vec3(me->speed) : vec3(0);
    // Thrown ahead by a burst, or torn out of fast flight and flung away.
    const float flung = me && v.ambush && tumble_answers(v.ambush->tumble) < 1 ? glm::smoothstep(400.0f, 2400.0f, glm::length(speed)) : 0.0f, rushes = me ? std::max(std::min(1.0f, me->kick / 1600), flung) : 0.0f;
    if (me && v.fast <= 0 && rushes > 0) lines_of_speed(fx, eye, glm::normalize(vec3(me->speed) + vec3(0, 0, 1e-3f)), 0.75f * rushes, (static_cast<double>(v.now.step) + v.part) * kStep, vec3(0.55f, 0.75f, 1.25f));
    if (v.fast > 0 && me) {
        lines_of_speed(fx, eye, v.ride && v.ride->track ? vec3(v.ride->track->ahead) : vec3(me->facing * dvec3(0, 0, -1)), v.fast, (static_cast<double>(v.now.step) + v.part) * kStep,
                       v.ambush && v.ambush->state == Ambush::State::Pulls ? glm::mix(vec3(2.4f, 0.55f, 0.25f), vec3(0.55f, 0.75f, 1.25f), static_cast<float>(v.ambush->pull.balance)) : vec3(0.55f, 0.75f, 1.25f));       // red as far as raiders are winning
        return;
    }
    uint64_t dust = 4242;
    for (int i = 0; i < 220; ++i) {
        const dvec3 own = kDustAround * (2.0 * dvec3(chance_share(dust), chance_share(dust), chance_share(dust)) - 1.0);
        const dvec3 off = glm::mod(own - v.eye + kDustAround, dvec3(2 * kDustAround)) - kDustAround;       // from the eye
        const auto away = static_cast<float>(glm::length(off));
        const float shown = std::clamp(1.6f - 1.6f * away / static_cast<float>(kDustAround), 0.0f, 1.0f) * std::clamp((away - 4) / 8, 0.0f, 1.0f);
        if (shown <= 0) continue;
        const vec3 at = eye + vec3(off);
        effect_show(fx, {.look = Look::Beam, .place = at, .other = at + 0.012f * speed + vec3(0.01f), .light = 0.35f * shown * vec3(0.8f, 0.9f, 1.0f), .size = 0.035f});
    }
    // book-end: dust
}
