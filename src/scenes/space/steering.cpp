#include "scenes/space/steering.h"

#include "scenes/space/cockpit.h"

#include "game/pilots/pilot.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kStill = 0.03f, kAll = 0.6f;        // shares of half the picture's height
constexpr double kLate = 0.13;                      // seconds
constexpr double kNose = 10.5;                      // metres before the middle of the ship: nothing of it is in the picture

}   // namespace

// book-begin: pointer
glm::vec2 turn_from_pointer(glm::vec2 pointer)
{
    const float away = glm::length(pointer);
    if (!(away > kStill)) return glm::vec2(0);
    const float share = std::min((away - kStill) / (kAll - kStill), 1.0f);
    return glm::vec2(pointer.y, -pointer.x) / away * share * (0.35f + 0.65f * share);     // fine near the middle
}

glm::vec3 within_cone(glm::vec3 to, float degrees)
{
    const float length = glm::length(to);
    if (!(length > 1e-6f) || !std::isfinite(length)) return {0, 0, -1};
    const glm::vec3 d = to / length;
    const float most = glm::radians(degrees);
    if (-d.z >= std::cos(most)) return d;
    const glm::vec2 side = glm::vec2(d);
    const float across = glm::length(side);
    if (!(across > 1e-6f)) return {0, 0, -1};
    return glm::vec3(side / across * std::sin(most), -std::cos(most));
}
// book-end: pointer

ShipInput input_from(const Controls& c, glm::vec3 aim)
{
    const auto held = [&](int key) { return c.held.test(static_cast<size_t>(key)) ? 1.0f : 0.0f; };
    ShipInput in;
    in.turn = glm::vec3(turn_from_pointer(c.pointer), held('Q') - held('E'));
    in.thrust = {held('D') - held('A'), held(Controls::Up) - held(Controls::Down), held('W') - held('S')};
    in.aim = within_cone(aim, kAimCone * 0.999f);
    in.boost = held(Controls::Shift) > 0, in.burst = held(Controls::Ctrl) > 0, in.assist_off = held(Controls::Space) > 0;
    in.first = c.buttons[0], in.second = c.buttons[1];
    in.missile = held('R') > 0, in.flare = held('C') > 0, in.ability = held('B') > 0;
    in.armed = in.first || in.second || in.missile;            // a trigger puts them out as well
    return in;
}

// book-begin: help
Aimed aim_from_pointer(const World& world, const Ship& me, const ChaseCamera& camera, glm::vec2 pointer, uint32_t target, bool gun, const Tuning& tuning, int part)
{
    const float tan_y = std::tan(glm::radians(camera.fov_y) / 2);
    const glm::dvec3 ray = camera.facing * glm::normalize(glm::dvec3(pointer * tan_y, -1));
    const Ship* chosen = world_find(world, target);
    const double away = chosen ? std::clamp(glm::distance(chosen->place, camera.place), 150.0, 1500.0) : 700.0;
    const glm::dvec3 meant = glm::normalize(camera.place + ray * away - me.place);

    // The enemy that is closest to the pointer, as the eye sees it.
    const double reach = static_cast<double>(gun ? shells_of(tuning, me).speed * shells_of(tuning, me).left : light_of(tuning, me).range);
    double closest = glm::radians(static_cast<double>(tuning.hand.helps_none));
    glm::dvec3 goal = meant;
    Aimed out;
    for (const Ship& ship : world.ships) {
        if (ship.side == me.side || glm::distance(ship.place, me.place) > reach) continue;
        Ship other = ship;
        if (const ShipParts& parts = tuning.hulls.parts[static_cast<size_t>(ship.kind)]; ship.id == target && part >= 0 && static_cast<size_t>(part) < parts.size()) other.place = part_place(ship, parts[static_cast<size_t>(part)]);
        const glm::dvec3 at = gun ? lead_place(me, other, static_cast<double>(shells_of(tuning, me).speed)) : other.place;
        const auto beside = [&](const glm::dvec3& place) { return std::acos(std::clamp(glm::dot(ray, glm::normalize(place - camera.place)), -1.0, 1.0)); };
        if (const double angle = std::min(beside(at), beside(other.place)); angle < closest) closest = angle, goal = glm::normalize(at - me.place), out.at = other.id;
    }
    glm::dvec3 way = meant;
    if (out.at != 0) {
        const double all = glm::radians(static_cast<double>(tuning.hand.helps_all)), none = glm::radians(static_cast<double>(tuning.hand.helps_none));
        const double x = none > all ? std::clamp((none - closest) / (none - all), 0.0, 1.0) : 1.0, share = x * x * (3 - 2 * x);
        way = glm::normalize(glm::mix(meant, goal, share));
        if (share < 0.5) out.at = 0;            // the mark tells of help only where there is much of it
    }
    out.aim = within_cone(glm::vec3(glm::inverse(me.facing) * way), kAimCone * 0.999f);
    return out;
}
// book-end: help

void loads_first(const Ship& me, ShipInput& input)
{
    if (me.kind != ShipKind::Lancer) return;
    input.glows = me.armed >= 1 && (input.first || input.second);
    if (me.glow < static_cast<float>(kLancerShows)) input.first = input.second = false;
}

void camera_for(ChaseCamera& c, ShipKind kind)
{
    const bool large = capital(kind);
    const bool broad = kind == ShipKind::Harrier || kind == ShipKind::Shrike || kind == ShipKind::Gyrfalcon || kind == ShipKind::Buzzard;
    c.behind = large ? 158 : kind == ShipKind::Shrike ? 52 : kind == ShipKind::Gyrfalcon || kind == ShipKind::Buzzard ? 56 : broad ? 50 : kind == ShipKind::Lancer ? 42 : is_gnat(kind) ? 21 : 34, c.above = large ? 37 : broad ? 13 : kind == ShipKind::Lancer ? 12 : is_gnat(kind) ? 5.6 : 8.5, c.eyes = large ? glm::dvec3(0, 20.5, -11) : seat_of(kind).eyes;       // over the roof of the bridge, or in the seat
}

void chase_begin(ChaseCamera& c, const glm::dvec3& ship, const glm::dquat& facing, bool first_person)
{
    const double clock = c.clock;
    c = {.behind = c.behind, .above = c.above, .eyes = c.eyes, .facing = facing, .clock = clock};
    chase_step(c, ship, facing, false, first_person, 0);
}

// The eyes sit in front of and above the joint that the head turns on.
constexpr glm::dvec3 kNeck = {0, -0.11, 0.09};

void look_step(LookAround& look, const Controls& c, bool first_person, float dt)
{
    look.held = c.buttons[2];
    if (look.held) {
        constexpr double kFast = 1.9;                           // radians for half the picture's height
        look.turned += glm::dvec2(-c.looked.x, c.looked.y) * kFast;
        look.turned.y = std::clamp(look.turned.y, first_person ? -1.05 : -1.45, first_person ? 1.25 : 1.45);
        if (first_person) look.turned.x = std::clamp(look.turned.x, -2.55, 2.55);
        else look.turned.x = std::remainder(look.turned.x, 2 * glm::pi<double>());        // so that it takes the shorter way back
        return;
    }
    look.turned *= std::exp(-static_cast<double>(dt) / 0.11);
    if (glm::length(look.turned) < 1e-4) look.turned = {};
}

ChaseCamera looked_around(const ChaseCamera& camera, const LookAround& look, const glm::dvec3& ship, bool first_person, const RockGrid* walls)
{
    ChaseCamera c = camera;
    if (look.turned == glm::dvec2(0)) return c;
    const glm::dquat turn = glm::angleAxis(look.turned.x, glm::dvec3(0, 1, 0)) * glm::angleAxis(look.turned.y, glm::dvec3(1, 0, 0));
    c.facing = glm::normalize(camera.facing * turn);
    if (first_person) {
        c.place = camera.place + camera.facing * (kNeck - turn * kNeck);
        return c;
    }
    const glm::dvec3 off = c.facing * (glm::inverse(camera.facing) * (camera.place - ship));
    const double length = glm::length(off), free = walls ? static_cast<double>(ray_to_rock(*walls, ship, off / length, static_cast<float>(length), 1.2f)) / length : 1;
    c.place = ship + off * std::min(1.0, free);
    return c;
}

void chase_step(ChaseCamera& c, const glm::dvec3& ship, const glm::dquat& facing, bool boosts, bool first_person, float dt, const RockGrid* walls)
{
    c.clock += static_cast<double>(dt);
    if (dt > 0) {                                               // a turn throws the head to the side, a push into the seat
        const glm::dquat by = glm::inverse(c.facing) * facing;
        const glm::dvec3 turns = 2.0 * (by.w < 0 ? -1.0 : 1.0) * glm::dvec3(by.x, by.y, by.z) / static_cast<double>(dt);
        const glm::dvec3 wants = first_person ? glm::clamp(-0.0011 * c.felt + 0.022 * glm::dvec3(turns.y, -turns.x, 0), glm::dvec3(-0.05, -0.035, -0.05), glm::dvec3(0.05, 0.03, 0.05)) : glm::dvec3(0);
        c.leans += (wants - c.leans) * (1 - std::exp(-static_cast<double>(dt) / 0.16));
    }
    const double late = first_person ? 0.0 : kLate + 1.5 * static_cast<double>(c.loose * c.loose);
    c.facing = glm::normalize(glm::slerp(c.facing, facing, late > 0 ? 1 - std::exp(-static_cast<double>(dt) / late) : 1.0));
    if (dt <= 0) c.facing = facing;
    c.wider *= std::exp(-dt / 0.45f);
    c.fov_y += ((first_person ? (boosts ? 67.0f : 64.0f) : boosts ? 70.0f : 60.0f) + (first_person ? 0.4f : 1.0f) * c.wider - c.fov_y) * (1 - std::exp(-dt / (c.wider > 1 ? 0.06f : 0.25f)));
    c.shakes *= std::exp(-dt / 0.18f);
    const double s = (first_person ? 0.022 : 0.35) * static_cast<double>(c.shakes), t = c.clock;
    const glm::dvec3 trembles = {s * std::sin(61 * t), s * std::sin(47 * t + 1), 0};
    c.place = ship + c.facing * ((first_person ? c.eyes + c.leans : glm::dvec3(0, c.above, c.behind)) + trembles);
    if (first_person || !walls) return;
    // Close to a wall there is no room behind the ship: then it comes closer, at once, and takes its time to go back.
    const glm::dvec3 off = c.place - ship;
    const double length = glm::length(off), free = static_cast<double>(ray_to_rock(*walls, ship, off / length, static_cast<float>(length), 1.2f)) / length;
    c.out = free < c.out || dt <= 0 ? free : c.out + (free - c.out) * (1 - std::exp(-static_cast<double>(dt) / 0.5));
    c.place = ship + off * c.out;
}
