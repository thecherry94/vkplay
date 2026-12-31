#include "game/sim/world.h"

#include "game/sim/ability.h"
#include "game/sim/burst.h"
#include "game/sim/flight.h"
#include "game/sim/touch.h"
#include "game/sim/tuning.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <utility>

uint64_t chance_next(uint64_t& state)
{
    uint64_t z = (state += 0x9e3779b97f4a7c15ull);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}

double chance_share(uint64_t& state) { return static_cast<double>(chance_next(state) >> 11) * 0x1p-53; }

double chance_in(uint64_t& state, double low, double high) { return low + (high - low) * chance_share(state); }

glm::dvec3 chance_ball(uint64_t& state)
{
    // Half of all points of a cube lie in its ball. 64 misses in a row: 1 in 10^20.
    for (int i = 0; i < 64; ++i) {
        const double x = chance_in(state, -1, 1), y = chance_in(state, -1, 1), z = chance_in(state, -1, 1);
        if (x * x + y * y + z * z <= 1) return {x, y, z};
    }
    return {};
}

Ship& world_add(World& world, const Tuning& tuning, ShipKind kind, uint8_t side, const glm::dvec3& place, const glm::dquat& facing)
{
    Ship ship;
    ship.id = world.next_id++;
    ship.kind = kind;
    ship.side = side;
    ship.place = place;
    ship.facing = facing;
    ship.armed = puts_away(kind) ? 0.0f : 1.0f;
    ship.arms = arms_built(kind);
    ship.missiles = static_cast<uint32_t>(tuning.ships[static_cast<size_t>(kind)].missiles);
    ship.flares = static_cast<uint32_t>(tuning.ships[static_cast<size_t>(kind)].flares);
    return world.ships.emplace_back(ship);
}

uint32_t capital_add(World& world, const Tuning& tuning, ShipKind kind, uint8_t side, const glm::dvec3& place, const glm::dquat& facing)
{
    const uint32_t id = world_add(world, tuning, kind, side, place, facing).id;
    for (const HullMount& m : tuning.hulls.mounts[static_cast<size_t>(kind)]) {
        Ship& turret = world_add(world, tuning, ShipKind::Mounted, side, place);
        turret.rides = id, turret.mount = m.place, turret.out = m.out, turret.shield = 0;
    }
    riders_stow(world, id);
    return id;
}

void riders_stow(World& world, uint32_t id)
{
    const Ship* on = world_find(world, id);
    if (!on || !capital(on->kind)) return;
    for (Ship& ship : world.ships) {
        if (ship.rides != id) continue;
        // It looks ahead, or away from the deck if ahead is into it.
        const glm::dvec3 out = on->facing * glm::dvec3(ship.out), ahead = on->facing * glm::dvec3(0, 0, -1), nose = std::abs(glm::dot(ahead, out)) < 0.9 ? glm::normalize(ahead - out * glm::dot(ahead, out)) : out;
        const glm::dvec3 right = glm::normalize(std::abs(glm::dot(nose, out)) < 0.9 ? glm::cross(nose, out) : on->facing * glm::dvec3(1, 0, 0));
        ship.place = on->place + on->facing * ship.mount, ship.rest = {}, ship.speed = on->speed, ship.facing = glm::normalize(glm::quat_cast(glm::dmat3(right, glm::cross(right, nose), -nose)));
    }
}

glm::quat lean_of(const Ship& ship) { return !flies(ship.kind) || capital(ship.kind) ? glm::quat(1, 0, 0, 0) : glm::angleAxis(std::clamp(0.32f * ship.spin.y, -0.7f, 0.7f), glm::vec3(0, 0, 1)); }
glm::dquat stands(const Ship& ship) { return ship.facing * glm::dquat(lean_of(ship)); }

const Ship* world_find(const World& world, uint32_t id)
{
    const auto found = std::find_if(world.ships.begin(), world.ships.end(), [id](const Ship& s) { return s.id == id; });
    return id != 0 && found != world.ships.end() ? &*found : nullptr;
}

Ship* world_find(World& world, uint32_t id) { return const_cast<Ship*>(world_find(std::as_const(world), id)); }

void power_step(Ship& ship, uint8_t asks, std::vector<Event>& events)
{
    if (std::exchange(ship.power_held, asks) == asks || asks < 1 || asks > 4) return;
    const Powers before = ship.power;
    if (asks == 4) ship.power = {kPowerEven, kPowerEven, kPowerEven};
    else (void)power_shift(ship.power, static_cast<Power>(asks - 1));
    events.push_back({.what = Event::What::PowerShifts, .ship = ship.id, .from = ship.place, .at = ship.place, .strength = ship.power == before ? 0.0f : static_cast<float>(asks)});
}

// book-begin: rides
// What is mounted on a ship goes and turns with it, and looks where it likes above its deck. Its up is always the deck's, so that its barrels lie side by side.
void riders_step(World& world, std::span<const Before> before)
{
    for (Ship& ship : world.ships) {
        if (!ship.rides) continue;
        const auto on = std::ranges::find(world.ships, ship.rides, &Ship::id);
        if (on == world.ships.end()) continue;                                  // lost_step takes it
        const Before& was = before[static_cast<size_t>(on - world.ships.begin())];
        const glm::dvec3 out = on->facing * glm::dvec3(ship.out);
        glm::dvec3 nose = on->facing * (glm::inverse(was.facing) * nose_of(ship));
        if (const double high = glm::dot(nose, out); high < kLowest) {
            const glm::dvec3 flat = nose - out * high;
            nose = glm::length(flat) > 1e-6 ? glm::normalize(flat) * std::sqrt(1 - kLowest * kLowest) + out * kLowest : on->facing * glm::dvec3(0, 0, -1);
        }
        const glm::dvec3 across = glm::cross(nose, out), right = glm::length(across) > 0.02 ? glm::normalize(across) : glm::normalize(ship.facing * glm::dvec3(1, 0, 0) - nose * glm::dot(nose, ship.facing * glm::dvec3(1, 0, 0)));
        ship.facing = glm::normalize(glm::quat_cast(glm::dmat3(right, glm::cross(right, nose), -nose)));
        const glm::dvec3 arm = on->facing * ship.mount;
        ship.place = on->place + arm, ship.rest = {};
        ship.speed = on->speed + glm::cross(on->facing * glm::dvec3(on->spin), arm);
    }
}
// book-end: rides

// book-begin: step
void world_step(World& world, const RockGrid& rocks, const Tuning& tuning, std::span<const Command> commands, std::vector<Event>& events)
{
    std::vector<Before> before;
    std::vector<ShipInput> inputs;
    before.reserve(world.ships.size()), inputs.reserve(world.ships.size());
    for (Ship& ship : world.ships) {
        const auto said = std::find_if(commands.begin(), commands.end(), [&](const Command& c) { return c.ship == ship.id; });
        inputs.push_back(input_cleaned(said != commands.end() && ship.dying <= 0 ? said->input : ShipInput{}));
        before.push_back({ship.place, ship.facing});
        const ShipNumbers& n = tuning.ships[static_cast<size_t>(ship.kind)];
        ship.comes = std::max(0.0f, ship.comes - static_cast<float>(kStep));
        if (ship.comes > 0) inputs.back().first = inputs.back().second = inputs.back().missile = inputs.back().ability = false;       // whoever cannot be seen yet does not shoot either
        if (flies(ship.kind)) {
            power_step(ship, inputs.back().power, events);
            ShipNumbers now = weakened(n, ship, tuning.hulls.parts[static_cast<size_t>(ship.kind)]);
            ability_step(world, ship, inputs.back(), now, tuning, events);
            burst_step(ship, inputs.back(), now, world, rocks, tuning, events);
            flight_step(ship, inputs.back(), now);
        }
        else if (!on_rails(ship.kind)) nose_step(ship, inputs.back(), n);
    }
    touch_step(world, before, rocks, tuning, events);
    riders_step(world, before);
    weapons_step(world, before, inputs, rocks, tuning, events);
    lost_step(world, tuning, events);
    ++world.step;
}
// book-end: step
