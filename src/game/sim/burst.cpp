#include "game/sim/burst.h"

#include "game/sim/parts.h"
#include "game/sim/tuning.h"

#include <algorithm>
#include <cmath>

// book-begin: burst
double burst_share(double t)
{
    // Soft at both ends: Philipp, about one that was there at once and gone at once: "too clunky".
    const double x = std::clamp(t < kBurstRises + kBurstHolds ? t / kBurstRises : (kBurstLasts - t) / kBurstFalls, 0.0, 1.0);
    return x * x * (3 - 2 * x);
}

double burst_free(const Ship& ship, const glm::dvec3& way, const World& world, const RockGrid& rocks, const Tuning& tuning, double most)
{
    double free = static_cast<double>(ray_to_rock(rocks, ship.place, way, static_cast<float>(most), 16));
    for (const Ship& other : world.ships) {                  // a ball around each of them, with room to pass
        if (other.id == ship.id) continue;
        const glm::dvec3 to = other.place - ship.place;
        const double along = glm::dot(to, way), wide = 0.5 * static_cast<double>(tuning.ships[static_cast<size_t>(other.kind)].length) + 22;
        if (along <= 0 || along - wide > free) continue;
        const double beside = glm::length(to - along * way);
        if (beside < wide) free = std::min(free, std::max(0.0, along - std::sqrt(wide * wide - beside * beside)));
    }
    return free;
}

void burst_step(Ship& ship, const ShipInput& input, const ShipNumbers& n, const World& world, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events)
{
    const float power = works(ship, tuning.hulls.parts[static_cast<size_t>(ship.kind)], PartKind::Generator);
    const bool asks = input.burst && !ship.burst_held;
    ship.burst_held = input.burst, ship.kick = 0;
    double top = static_cast<double>(n.burst * ship.burst_more);
    if (top <= 0) {                                          // it cannot, or cannot any more
        if (asks) events.push_back({.what = Event::What::Burst, .ship = ship.id, .from = ship.place, .at = ship.place, .strength = static_cast<float>(BurstSays::NoPower)});
        return burst_ends(ship);
    }
    if (ship.burst <= 0) {
        burst_charges(ship, tuning, power, kStep);
        if (!asks) return;
        // Where to: what the hand on the thrusters says, unless that is ahead.
        const glm::vec3 to = {input.thrust.x, input.thrust.y, std::max(-input.thrust.z, 0.0f)};
        ship.burst_to = input.thrust.z <= 0 && glm::length(to) > 0.3f ? glm::vec3(ship.facing * glm::normalize(glm::dvec3(to))) : glm::vec3(0);
        const bool aside = ship.burst_to != glm::vec3(0);
        const double needs = aside ? kKickNeeds : kBurstNeeds;
        const BurstSays says = burst_asked(ship, n, burst_free(ship, aside ? glm::dvec3(ship.burst_to) : nose_of(ship), world, rocks, tuning, needs), needs);
        events.push_back({.what = Event::What::Burst, .ship = ship.id, .from = ship.place, .at = ship.place, .strength = static_cast<float>(says)});
        if (says != BurstSays::Goes) return;
        ship.charges -= 1;
    }
    const bool aside = ship.burst_to != glm::vec3(0);
    ship.burst += static_cast<float>(aside ? kKickQuicker * kStep : kStep);
    const double stops = aside ? kKickStops : kBurstStops;
    if (aside) top = std::min(top, kKickMost);
    double way = top * burst_share(static_cast<double>(ship.burst));
    // The pilot could never turn away in time, so the ship looks ahead for him.
    const double free = burst_free(ship, aside ? glm::dvec3(ship.burst_to) : nose_of(ship), world, rocks, tuning, stops + top / kBurstBrakes);
    const double room = std::max(free - stops, 0.0) * kBurstBrakes;
    const bool stopped = room < static_cast<double>(n.speed) && glm::length(ship.speed) < 1.3 * static_cast<double>(n.speed) && static_cast<double>(ship.burst) > kBurstRises;
    if (static_cast<double>(ship.burst) >= kBurstLasts || stopped) return burst_ends(ship);
    way = std::min(way, room);
    ship.kick = static_cast<float>(std::max(way, 1.0));
}
// book-end: burst

BurstSays burst_asked(const Ship& ship, const ShipNumbers& n, double free, double needs)
{
    if (!(n.burst > 0)) return BurstSays::NoPower;
    if (ship.steady > 0) return BurstSays::Steady;
    if (ship.charges < 1) return BurstSays::Empty;
    return free < needs ? BurstSays::Blocked : BurstSays::Goes;
}

double burst_reach(const Ship& ship, const ShipNumbers& n) { return static_cast<double>(n.burst * ship.burst_more) * kBurstWay; }

void burst_charges(Ship& ship, const Tuning& tuning, float power, double seconds)
{
    ship.charges = std::min(tuning.burst.charges, ship.charges + power * power_does(ship, power::kCharges) * static_cast<float>(seconds) / tuning.burst.every);
}

void burst_ends(Ship& ship) { ship.burst = ship.kick = 0, ship.burst_to = {}; }
