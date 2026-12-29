// Raiders fall upon somebody who carries something, near the player: he calls, a patrol comes after a while, and whether he gets away is decided by whoever fights there. What he carried is lost with
// him, and whoever waited for it goes without (life/life.h).
#pragma once

#include "game/sim/world.h"

#include <string>
#include <vector>

struct Journey;

struct Raid {
    enum class State : uint8_t { None, On, Lost } state = State::None;       // Lost: he is gone, but they are still there
    double next = 140;                  // seconds until the next one, while the player is around and nothing else goes on
    double since = 0;
    uint32_t craft = 0, ship = 0;       // whom they are after, by the numbers of Life and of World
    std::string name;
    bool patrol_came = false;
    std::vector<uint32_t> patrol;       // ships; they leave when it is over
    double leaves = 0;
};
constexpr double kPatrolTakes = 22;     // seconds

// Once in a step, after the fight.
void raid_step(Journey& journey, std::vector<Event>& events);
// The player goes away: how it ends is thrown.
void raid_left(Journey& journey);
