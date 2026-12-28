#include "scenes/space/steering.h"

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
    return in;
}

void chase_begin(ChaseCamera& c, const glm::dvec3& ship, const glm::dquat& facing, bool first_person)
{
    const double clock = c.clock;
    c = {.facing = facing, .clock = clock};
    chase_step(c, ship, facing, false, first_person, 0);
}

void chase_step(ChaseCamera& c, const glm::dvec3& ship, const glm::dquat& facing, bool boosts, bool first_person, float dt)
{
    c.clock += static_cast<double>(dt);
    const double late = first_person ? 0.0 : kLate;
    c.facing = glm::normalize(glm::slerp(c.facing, facing, late > 0 ? 1 - std::exp(-static_cast<double>(dt) / late) : 1.0));
    if (dt <= 0) c.facing = facing;
    c.fov_y += ((boosts ? 70.0f : 60.0f) - c.fov_y) * (1 - std::exp(-dt / 0.25f));
    c.shakes *= std::exp(-dt / 0.18f);
    const double s = 0.35 * static_cast<double>(c.shakes), t = c.clock;
    const glm::dvec3 trembles = {s * std::sin(61 * t), s * std::sin(47 * t + 1), 0};
    c.place = ship + c.facing * ((first_person ? glm::dvec3(0, 0.6, -kNose) : glm::dvec3(0, kAbove, kBehind)) + trembles);
}
