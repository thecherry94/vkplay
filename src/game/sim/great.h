// The beam of a giant. It is not meant for small ships: it warns, glows, burns for some seconds along one line that does not change, and then there is a long silence. Whoever breaks its mouth ends it.
#pragma once

#include "game/sim/tuning.h"
#include "game/sim/world.h"

struct GreatBeam {
    enum class State : uint8_t { Rests, Warns, Glows, Burns, Broken } state = State::Rests;
    double since = 0;                   // seconds in it
    uint32_t mouth = 0, whom = 0;       // ships; whom: who it is meant for
    glm::dvec3 from = {}, way = {0, 0, -1};     // the line, fixed when it begins to glow
    double length = 0;                  // metres that it gets now, until something large stops it
    int burnt = 0;                      // how often it has
    double through = 0;                 // seconds since whoever has stopped it broke: from then on it shoots on into the depth, and lasts until one has seen that
};
constexpr double kShootsOn = 1.7;       // seconds that it lasts at least after somebody has broken in it
// Aims at somebody; it must rest, and have a mouth.
bool great_aims(GreatBeam& beam, const World& world, uint32_t whom);
void great_step(GreatBeam& beam, World& world, const Tuning& tuning, std::vector<Event>& events);
// How far somebody is from the line on which it will burn, or burns; 1e300: there is none yet.
double great_beside(const GreatBeam& beam, const Tuning& tuning, const glm::dvec3& place);
