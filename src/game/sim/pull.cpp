#include "game/sim/pull.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kGains = 0.10, kLoses = 0.115;        // of the balance, each second
constexpr double kTires = 14, kTiresBy = 0.012;         // after so many seconds the raiders pull harder with every one: nobody hangs between them for ever
constexpr double kLeaves = 52;                          // degrees: the way out is led back before it is so far from where it began
constexpr double kDrags = 9;                           // degrees a second
constexpr double kKickFades = 0.16;                     // seconds

glm::dvec3 turned(const glm::dvec3& v, const glm::dvec3& by)
{
    const double angle = glm::length(by);
    return angle > 1e-12 ? glm::normalize(glm::angleAxis(angle, by / angle) * v) : v;
}
void turn(Ship& ship, const glm::dvec3& by)             // in its own frame
{
    if (const double angle = glm::length(by); angle > 1e-12) ship.facing = glm::normalize(ship.facing * glm::angleAxis(angle, by / angle));
}
double angle_between(const glm::dvec3& a, const glm::dvec3& b) { return glm::degrees(std::atan2(glm::length(glm::cross(a, b)), glm::dot(a, b))); }

}   // namespace

Pull pull_begin(const Ship& ship, uint64_t chance, double strong)
{
    Pull p;
    p.strong = strong;
    p.chance = chance;
    p.about = nose_of(ship);
    // It begins a little beside the nose, so that there is something to do at once.
    glm::dvec3 aside = ship.facing * glm::dvec3(chance_in(p.chance, -1, 1), chance_in(p.chance, -1, 1), 0);
    if (glm::length(aside) < 0.1) aside = ship.facing * glm::dvec3(1, 0, 0);
    p.to = glm::normalize(p.about + 0.27 * glm::normalize(aside));
    return p;
}

// book-begin: pull
PullEnds pull_step(Pull& p, Ship& ship)
{
    p.since += kStep;
    // The way out drifts, now here, now there, and is led back before it is behind somebody.
    if ((p.turns_in -= kStep) <= 0) {
        p.turns_in = chance_in(p.chance, 0.8, 2.1);
        const glm::dvec3 any = glm::cross(p.to, chance_ball(p.chance));
        const double length = glm::length(any);
        p.wants = length > 1e-3 ? any / length * glm::radians(p.strong * chance_in(p.chance, 6, 20)) : glm::dvec3(0);
        if (angle_between(p.to, p.about) > 0.7 * kLeaves) p.wants = glm::normalize(glm::cross(p.to, p.about)) * glm::radians(16.0 * p.strong);
    }
    p.drifts += (p.wants - p.drifts) * (1 - std::exp(-kStep / 0.45));
    p.to = turned(p.to, p.drifts * kStep);

    // The raiders drag the nose away from it, and jerk.
    const glm::dvec3 off = glm::inverse(ship.facing) * p.to;            // the way out as the pilot sees it
    const double grip = 1 + std::max(0.0, p.since - kTires) * 0.05, slack = 0.75 + 0.25 * std::sin(2.1 * p.since);
    const glm::dvec3 away = glm::cross(off, glm::dvec3(0, 0, -1));
    if (const double length = glm::length(away); length > 1e-6) turn(ship, away / length * (glm::radians(kDrags * p.strong) * grip * slack * kStep));
    if ((p.jerks_in -= kStep) <= 0) {
        p.jerks_in = chance_in(p.chance, 0.9, 2.4);
        const double side = chance_in(p.chance, 0, 1) < 0.5 ? -1 : 1, much = glm::radians(p.strong * chance_in(p.chance, 28, 58));
        p.kick = glm::dvec3(chance_in(p.chance, -1, 1), side * chance_in(p.chance, 0.4, 1), 1.4 * side) * much;
        p.jerk = 1;
    }
    turn(ship, p.kick * kStep);
    p.kick *= std::exp(-kStep / kKickFades), p.jerk *= std::exp(-kStep / 0.25);

    const double beside = angle_between(nose_of(ship), p.to);
    p.held = std::clamp((kHoldsNot - beside) / (kHoldsNot - kHoldsWithin), 0.0, 1.0);
    p.balance += (kGains * p.held - kLoses * (1 - p.held) - std::max(0.0, p.since - kTires) * kTiresBy) * kStep;
    if (p.balance >= 1) return p.balance = 1, PullEnds::Free;
    if (p.balance <= 0) return p.balance = 0, PullEnds::Torn;
    return PullEnds::NotYet;
}
// book-end: pull

Tumble tumble_begin(uint64_t& chance)
{
    const double side = chance_share(chance) < 0.5 ? -1 : 1;
    return {.spin = {chance_in(chance, -4.5, 4.5), side * chance_in(chance, 3.5, 5), side * chance_in(chance, 4, 6.5)}, .since = 0};
}

double tumble_answers(const Tumble& t)
{
    const double x = std::clamp((t.since - kDeadFor) / (kBackAfter - kDeadFor), 0.0, 1.0);
    return x * x * (3 - 2 * x);
}

ShipInput tumble_step(Tumble& t, Ship& ship, const ShipInput& input)
{
    const double answers = tumble_answers(t);
    if (answers >= 1) return input;
    t.since += kStep;
    if (const double fast = glm::length(ship.speed); fast > 260) ship.speed *= std::max(std::exp(-kStep / kFlungFades), 260 / fast);      // it was flung, and what holds everybody back in space holds it back
    // Whatever the engines do against it does little at first.
    turn(ship, t.spin * kStep);
    t.spin *= std::exp(-kStep * (0.45 + 2.6 * answers));
    if (answers <= 0) ship.throttle = 0;
    ShipInput out = input;
    const auto share = static_cast<float>(answers);
    out.turn *= share, out.thrust *= share;
    out.assist_off = answers < 0.5 || input.assist_off;                 // it drifts on where it was thrown
    if (answers < 0.6) out.boost = out.burst = out.first = out.second = out.missile = false;
    return out;
}
