#include "scenes/space/steering.h"

#include "game/sim/weapons.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kStill = 0.03f, kAll = 0.6f;        // shares of half the picture's height
constexpr double kBehind = 34, kAbove = 8.5;        // metres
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
    in.boost = held(Controls::Shift) > 0, in.assist_off = held(Controls::Space) > 0;
    in.laser = c.buttons[0], in.gun = c.buttons[1];
    in.missile = c.buttons[2] || held('R') > 0, in.flare = held('C') > 0;
    in.armed = in.laser || in.gun || in.missile;            // a trigger puts them out as well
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
    const double reach = static_cast<double>(gun ? tuning.gun.speed * tuning.gun.left : tuning.laser.range);
    double closest = glm::radians(static_cast<double>(tuning.hand.helps_none));
    glm::dvec3 goal = meant;
    Aimed out;
    for (const Ship& ship : world.ships) {
        if (ship.side == me.side || glm::distance(ship.place, me.place) > reach) continue;
        Ship other = ship;
        if (const ShipParts& parts = tuning.hulls.parts[static_cast<size_t>(ship.kind)]; ship.id == target && part >= 0 && static_cast<size_t>(part) < parts.size()) other.place = part_place(ship, parts[static_cast<size_t>(part)]);
        const glm::dvec3 at = gun ? lead_place(me, other, static_cast<double>(tuning.gun.speed)) : other.place;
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

void chase_begin(ChaseCamera& c, const glm::dvec3& ship, const glm::dquat& facing, bool first_person)
{
    const double clock = c.clock;
    c = {.facing = facing, .clock = clock};
    chase_step(c, ship, facing, false, first_person, 0);
}

void chase_step(ChaseCamera& c, const glm::dvec3& ship, const glm::dquat& facing, bool boosts, bool first_person, float dt, const RockGrid* walls)
{
    c.clock += static_cast<double>(dt);
    const double late = first_person ? 0.0 : kLate + 1.5 * static_cast<double>(c.loose * c.loose);
    c.facing = glm::normalize(glm::slerp(c.facing, facing, late > 0 ? 1 - std::exp(-static_cast<double>(dt) / late) : 1.0));
    if (dt <= 0) c.facing = facing;
    c.wider *= std::exp(-dt / 0.45f);
    c.fov_y += ((boosts ? 70.0f : 60.0f) + c.wider - c.fov_y) * (1 - std::exp(-dt / (c.wider > 1 ? 0.06f : 0.25f)));
    c.shakes *= std::exp(-dt / 0.18f);
    const double s = 0.35 * static_cast<double>(c.shakes), t = c.clock;
    const glm::dvec3 trembles = {s * std::sin(61 * t), s * std::sin(47 * t + 1), 0};
    c.place = ship + c.facing * ((first_person ? glm::dvec3(0, 0.6, -kNose) : glm::dvec3(0, kAbove, kBehind)) + trembles);
    if (first_person || !walls) return;
    // Close to a wall there is no room behind the ship: then it comes closer, at once, and takes its time to go back.
    const glm::dvec3 off = c.place - ship;
    const double length = glm::length(off), free = static_cast<double>(ray_to_rock(*walls, ship, off / length, static_cast<float>(length), 1.2f)) / length;
    c.out = free < c.out || dt <= 0 ? free : c.out + (free - c.out) * (1 - std::exp(-static_cast<double>(dt) / 0.5));
    c.place = ship + off * c.out;
}
