// One fight: the place where it happens, who takes part, and who wins.
#pragma once

#include "game/sim/touch.h"
#include "game/sim/world.h"

// ---- The place ------------------------------------------------------------------
// A layer of rocks, 20 x 20 km wide and 4 km thick, with a dozen dense clumps. Everything here is counted from its middle.
constexpr glm::dvec3 kFieldHalf = {10000, 2000, 10000};
constexpr int kClumps = 12;
constexpr double kClumpRadius = 1500;
// One starts at the edge, looks along -Z at the nearest clump, and has the station to the right.
constexpr glm::dvec3 kStart = {0, 0, 7300}, kNearestClump = {0, 0, 5000}, kStation = {3000, 250, 8700};
constexpr double kStartFree = 300, kStationFree = 1500;      // no rock is closer than that
constexpr double kRockGap = 25;                              // between any two rocks: a fighter gets through

std::vector<glm::dvec3> field_clumps(uint64_t seed);
std::vector<Rock> rocks_scatter(uint64_t seed, uint32_t count = 5000);
