#include "game/sim/flight.h"

#include "game/sim/tuning.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kSpinLag = 0.12;       // seconds: how long the nose takes to follow the hand

float share(float x) { return std::isnan(x) ? 0.0f : std::clamp(x, -1.0f, 1.0f); }
glm::vec3 shares(const glm::vec3& v) { return {share(v.x), share(v.y), share(v.z)}; }

glm::vec3 aim_in_cone(const glm::vec3& aim)
{
    const glm::vec3 ahead = {0, 0, -1};
    const float length = glm::length(aim);
    if (!std::isfinite(length) || length < 1e-6f) return ahead;
    const glm::vec3 to = aim / length;
    const float edge = glm::radians(kAimCone);
    if (-to.z >= std::cos(edge)) return to;
    const glm::vec2 aside = {to.x, to.y};
    const float off = glm::length(aside);
    if (off < 1e-6f) return ahead;                       // straight back: no edge is nearer than another
    return {aside * (std::sin(edge) / off), -std::cos(edge)};
}

// Towards the wanted speed, with at most this acceleration.
glm::dvec3 approach(const glm::dvec3& speed, const glm::dvec3& wanted, double acceleration)
{
    const glm::dvec3 lacks = wanted - speed;
    const double much = glm::length(lacks), most = acceleration * kStep;
    return much <= most ? wanted : speed + lacks * (most / much);
}

}   // namespace

ShipInput input_cleaned(const ShipInput& input)
{
    ShipInput out = input;
    out.turn = shares(input.turn);
    out.thrust = shares(input.thrust);
    // Up and left at once is no quicker than one of them, nor is sliding.
    const float turn = std::hypot(out.turn.x, out.turn.y), slide = std::hypot(out.thrust.x, out.thrust.y);
    if (turn > 1) out.turn.x /= turn, out.turn.y /= turn;
    if (slide > 1) out.thrust.x /= slide, out.thrust.y /= slide;
    out.aim = aim_in_cone(input.aim);
    out.set = std::min<uint8_t>(input.set, kGunSets - 1);
    return out;
}

void go_on(glm::dvec3& place, glm::dvec3& rest, const glm::dvec3& way)
{
    // book-begin: rest
    const glm::dvec3 all = way + rest;
    const glm::dvec3 next = place + all;                 // rounded
    rest = all - (next - place);                         // and by how much
    place = next;
    // book-end: rest
}

void nose_step(Ship& ship, const ShipInput& input, const ShipNumbers& n)
{
    const glm::vec3 wanted_spin = {input.turn.x * glm::radians(n.turning), input.turn.y * glm::radians(n.turning), input.turn.z * glm::radians(n.rolling)};
    ship.reels = std::max(0.0f, ship.reels - static_cast<float>(kStep));
    ship.spin += (wanted_spin - ship.spin) * static_cast<float>(1 - std::exp(-kStep / (ship.reels > 0 ? 0.6 : kSpinLag)));
    if (glm::length(ship.spin) < 1e-6f) ship.spin = {};
    const glm::dvec3 turned = glm::dvec3(ship.spin) * kStep;
    if (const double angle = glm::length(turned); angle > 0) ship.facing = glm::normalize(ship.facing * glm::angleAxis(angle, turned / angle));
}

// book-begin: flight
void flight_step(Ship& ship, const ShipInput& input, const ShipNumbers& n)
{
    if (ship.kick > 0) {                                 // thrown (burst.h): along the nose, which hardly turns then, or aside, while it turns as always
        const bool aside = ship.burst_to != glm::vec3(0);
        ShipInput steers = input;
        steers.turn *= aside ? 1.0f : 0.35f, ship.boosts = !aside || input.boost;
        nose_step(ship, steers, n);
        const double way = std::max<double>(ship.kick, input.boost ? n.boost : std::max(ship.throttle, 0.0f) * n.speed);
        const glm::dvec3 wanted = aside ? glm::dvec3(ship.burst_to) * static_cast<double>(ship.kick) + nose_of(ship) * static_cast<double>(ship.throttle * n.speed) : nose_of(ship) * way;
        ship.speed += (wanted - ship.speed) * (1 - std::exp(-kStep / 0.05));
        return go_on(ship.place, ship.rest, ship.speed * kStep);
    }
    nose_step(ship, input, n);                           // it follows the hand a little late, and then turns evenly
    ship.boosts = input.boost;
    const double highest = input.boost ? n.boost : n.speed;
    const double push = highest / n.full_after;          // the acceleration that gets it there in time
    const double onward = input.boost ? 1.0 : static_cast<double>(input.thrust.z);
    if (!input.assist_off) {
        // The hand moves a lever, and the assist keeps the speed that it says, along the nose.
        ship.throttle = std::clamp(ship.throttle + input.thrust.z * static_cast<float>(kStep / n.full_after), 0.0f, 1.0f);
        double way = static_cast<double>(ship.throttle) * n.speed;
        if (input.boost) way = std::min<double>(n.boost, std::max(way, glm::dot(ship.speed, nose_of(ship))) + push * kStep);
        const glm::dvec3 wanted = ship.facing * glm::dvec3(input.thrust.x * n.sideways, input.thrust.y * n.sideways, -way);
        ship.speed = approach(ship.speed, wanted, std::max<double>(n.grip, push));
    } else if (input.boost || input.thrust != glm::vec3(0)) {
        // Only thrust acts. It makes nobody faster than the table allows, and slows down nobody who already is.
        const double before = glm::length(ship.speed);
        ship.speed += ship.facing * glm::dvec3(input.thrust.x, input.thrust.y, -onward) * (push * kStep);
        const double after = glm::length(ship.speed), most = std::max(before, highest);
        if (after > most) ship.speed *= most / after;
    }
    go_on(ship.place, ship.rest, ship.speed * kStep);
}
// book-end: flight
