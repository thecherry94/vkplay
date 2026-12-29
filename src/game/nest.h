// A place that belongs to raiders. Whoever comes close is seen (not if Journey::caught is 0: peace for whoever only wants to look); then they come out of its mouths, wave after wave, and whoever is left at the end may take what they have stolen.
// It belongs to a Journey (journey.h), whose step calls this. Numbers in the nest's own space are those of tools/space/nest.py: its throat is open towards +Z.
#pragma once

#include <glm/glm.hpp>

#include <array>
#include <cstdint>

struct Nest {
    enum class State : uint8_t { Quiet, Alarm, Empty, Done } state = State::Quiet;
    double since = 0;                   // seconds in this state
    double come_in = 0;                 // seconds until the next wave is out
    int wave = 0;                       // so many have come out
    bool operator==(const Nest&) const = default;
};
constexpr double kNestSees = 4600;      // metres from its middle
constexpr double kNestTakes = 120;      // metres from the stores: close enough to take something
constexpr int kNestWaves = 3;
struct NestWave {
    int light, heavy;
    float skill;                        // of its pilots
};
constexpr std::array<NestWave, kNestWaves> kNestSends = {{{2, 0, 0.60f}, {3, 0, 0.66f}, {2, 1, 0.74f}}};
// Where its caves end: a place some metres inside, and the way out.
struct NestMouth {
    glm::dvec3 at, out;
};
constexpr std::array<NestMouth, 3> kNestMouths = {{{{58, -70, 640}, {0.1, -0.05, 0.99}}, {{300, 155, 474}, {0.514, 0.266, 0.813}}, {{-720, 75, -234}, {-1, -0.03, 0}}}};
constexpr glm::dvec3 kNestStores = {120, -92, -96};        // what they have taken
