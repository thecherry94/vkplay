#include "game/sim/ability.h"

#include "game/sim/tuning.h"
#include "game/sim/weapons.h"

#include <algorithm>

const AbilityNumbers& ability_numbers(const Tuning& tuning, Ability ability)
{
    static const AbilityNumbers none;
    return ability == Ability::Dark ? tuning.dark : ability == Ability::SnapTurn ? tuning.snap : ability == Ability::ThickBow ? tuning.plates : ability == Ability::Dive ? tuning.dive : ability == Ability::Splinters ? tuning.splinters : ability == Ability::Kick ? tuning.kick : none;
}

float ability_ready(const Ship& ship, const Tuning& tuning)
{
    const AbilityNumbers& n = ability_numbers(tuning, ability_of(ship.kind));
    return n.again > 0 ? 1 - std::clamp(ship.ability_wait / n.again, 0.0f, 1.0f) : 0;
}

float bow_shut(const Ship& ship, const Tuning& tuning)
{
    if (!uses(ship, Ability::ThickBow)) return 0;
    constexpr float kMoves = 0.35f;                         // seconds
    return glm::smoothstep(0.0f, 1.0f, std::min(tuning.plates.lasts - ship.ability, ship.ability) / kMoves);
}

double splinters_at(const Ship& ship, const Tuning& tuning)
{
    return uses(ship, Ability::Splinters) ? static_cast<double>(tuning.splinters_reach * std::clamp(1 - ship.ability / tuning.splinters.lasts, 0.0f, 1.0f)) : 0;
}
bool ability_paid(const Ship& ship, const Tuning& tuning) { return ability_of(ship.kind) != Ability::Splinters || ship.store >= tuning.splinters_take; }

// book-begin: ability
void ability_step(World& world, Ship& ship, ShipInput& input, ShipNumbers& numbers, const Tuning& tuning, std::vector<Event>& events)
{
    constexpr auto kDt = static_cast<float>(kStep);
    const Ability can = ability_of(ship.kind);
    const bool asks = input.ability && !ship.ability_held;
    ship.ability_held = input.ability;
    for (float* clock : {&ship.ability, &ship.ability_wait, &ship.open}) *clock = std::max(0.0f, *clock - kDt);
    if (can == Ability::None) return;
    const AbilityNumbers& n = ability_numbers(tuning, can);
    if (asks) {
        const bool goes = ship.ability_wait <= 0 && ship.hull > 0 && ability_paid(ship, tuning);
        if (goes) ship.ability = n.lasts, ship.open = n.open, ship.ability_wait = n.again;
        if (goes && can == Ability::Splinters) ship.store -= tuning.splinters_take;
        events.push_back({.what = Event::What::AbilityUsed, .ship = ship.id, .from = ship.place, .at = ship.place, .strength = goes ? 1.0f : 0.0f});
    }
    if (coughs(ship)) input.boost = input.burst = false, numbers.grip *= tuning.kick_slides, numbers.full_after /= tuning.kick_slides;      // the larger of both brakes (flight.cpp)
    if (ship.ability <= 0) return;
    switch (can) {
    case Ability::Dark:
        input.thrust = {}, input.boost = input.burst = false, input.assist_off = true, input.first = input.second = input.missile = false;
        for (Missile& m : world.missiles) if (m.target == ship.id) m.target = 0;
        break;
    case Ability::SnapTurn:
        input.assist_off = true, input.boost = false, input.thrust = {};
        numbers.turning *= tuning.snap_turns;
        break;
    case Ability::Dive:
        input.boost = true, input.assist_off = false;
        numbers.boost *= tuning.dive_faster, numbers.full_after *= 0.45f, numbers.grip *= 2;
        numbers.turning *= tuning.dive_turns;                  // how hard it hits: hits_with in weapons.cpp
        break;
    case Ability::ThickBow:
        input.boost = false, ship.steady = std::max(ship.steady, 2 * kDt);
        break;
    case Ability::Splinters: {
        const double at = splinters_at(ship, tuning), step = static_cast<double>(tuning.splinters_reach / tuning.splinters.lasts) * kStep;
        splinters_fly(world, ship, at, at + step, tuning, events);
        break;
    }
    // book-begin: kick
    case Ability::Kick:
        input.boost = true, input.burst = input.assist_off = false, input.thrust = {0, 0, input.thrust.z};
        numbers.boost *= tuning.kick_faster, numbers.full_after *= 0.5f, numbers.turning *= tuning.kick_turns;
        break;
    // book-end: kick
    case Ability::None: break;
    }
}
// book-end: ability
