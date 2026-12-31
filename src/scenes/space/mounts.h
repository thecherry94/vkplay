// Weapons that come out of a ship's hull. Each part is a thing of its own (tools/space/fighter.py, raider.py: `moves`); where it is follows from one number of the rules, Ship::armed, so nothing
// is remembered and it can turn round at any moment.
#pragma once

#include "game/sim/world.h"

#include <array>

struct MountPart {
    const char* mesh = nullptr;
    uint32_t materials = 1;             // how many it has: places for things are kept apart by that
    glm::mat4 at = glm::mat4(1);        // in the ship's own frame
};
struct Mounts {
    std::array<MountPart, 24> parts;
    int count = 0;
    glm::vec3 lasers[2] = {}, guns[2] = {};         // where light and shots come out
    glm::vec3 shoots = {0, 0, -1};      // which way the guns look
    int barrels = 0;                    // so many of the guns there are: one after the other shoots
    glm::vec3 bays[3] = {};             // they come out of: there is a light in each
};
// Where the weapons of this ship point that turn, seen from the ship: the first that is not fixed says so. Which mount that is differs from ship to ship.
glm::vec3 mounts_aim(const Ship& ship);
// aim: where the weapons point, seen from the ship; a laser on a mount follows it once it is up. kick: 1 when the gun has just fired, going down to 0.
// `arms`: what lies in the hatches of a fighter. `each`: in the workshop each hatch opens by itself; how far out lasers, gun and missiles are, instead of `armed`. shut: the plates before the bow of a Gyrfalcon (bow_shut in ability.h).
Mounts mounts_of(ShipKind kind, uint8_t side, float armed, const glm::vec3& aim, float kick = 0, const Arms& arms = {}, const std::array<float, 3>* each = nullptr, float shut = 0);
