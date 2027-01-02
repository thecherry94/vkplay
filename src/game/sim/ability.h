// What each kind of ship can do that no other can, with the key B. It has its price at once, not only a clock: while it lasts, or longer, the shield is open, and whatever hits then goes into the hull.
#pragma once

#include "game/sim/world.h"

struct ShipNumbers;
struct Tuning;

enum class Ability : uint8_t {
    None,
    Dark,               // it goes out: missiles and enemies lose it. No engines meanwhile: it drifts on
    SnapTurn,           // the nose comes round at once, while the ship drifts on as it flew
    Dive,               // as a falcon does: much faster ahead, and what it shoots hits harder. It hardly turns, and its shield is open
    ThickBow,           // plates close before its bow: what comes from ahead counts a third. No burst and no boost meanwhile
    Splinters,          // a wave of splinters to all sides that ends missiles and small ships. Its price is a third of what its guns shoot with
    Kick                // one old engine gives all it has, straight ahead. Then it coughs: no boost and no burst, and it hardly brakes, so the ship slides on
};
constexpr Ability ability_of(ShipKind kind) { return kind == ShipKind::GnatOwn ? Ability::Kick : kind == ShipKind::Sparrow ? Ability::Dark : kind == ShipKind::Harrier ? Ability::SnapTurn : kind == ShipKind::Shrike ? Ability::ThickBow : kind == ShipKind::Gyrfalcon ? Ability::Dive : kind == ShipKind::Buzzard ? Ability::Splinters : Ability::None; }
struct AbilityNumbers {
    float lasts = 0;                    // seconds
    float open = 0;                     // that the shield is open, from the beginning
    float again = 0;                    // from the beginning until the next one
    bool operator==(const AbilityNumbers&) const = default;
};
const AbilityNumbers& ability_numbers(const Tuning& tuning, Ability ability);

constexpr bool uses(const Ship& ship, Ability ability) { return ship.ability > 0 && ability_of(ship.kind) == ability; }
constexpr bool hidden(const Ship& ship) { return ship.comes > 0 || uses(ship, Ability::Dark); }        // from everybody who is not on its side
constexpr float shield_up(const Ship& ship) { return ship.open > 0 ? 0 : ship.shield; }      // what of its shield stops anything just now
// How far the plates of a thick bow are shut: 0 open, 1 shut. They move at its beginning and at its end.
float bow_shut(const Ship& ship, const Tuning& tuning);
// Whether its engine coughs: after a kick, until the next one is ready.
constexpr bool coughs(const Ship& ship) { return ability_of(ship.kind) == Ability::Kick && ship.ability <= 0 && ship.ability_wait > 0; }
// How far from the ship the wave of splinters is now; 0: there is none.
double splinters_at(const Ship& ship, const Tuning& tuning);
// Whether what it costs is there, and nothing but the clock stands against it.
bool ability_paid(const Ship& ship, const Tuning& tuning);
// How much of the wait is over: 1, it can be used.
float ability_ready(const Ship& ship, const Tuning& tuning);

// Once in a step, before the ship moves: begins it if the key has gone down, and changes what the hand and the engines can do meanwhile.
void ability_step(World& world, Ship& ship, ShipInput& input, ShipNumbers& numbers, const Tuning& tuning, std::vector<Event>& events);
