// What those who own something here think of the player. A number for each of them, and a word for it; everybody who belongs to them knows it.
#pragma once

#include "game/life/life.h"

constexpr size_t kOwners = std::size(kOwnerNames);
struct Standing {
    std::array<double, kOwners> of = {0, 0, 0, 5, 0};       // -100 to 100, by Owner. The Watch knows a pilot with papers
    double& operator[](Owner o) { return of[static_cast<size_t>(o)]; }
    double operator[](Owner o) const { return of[static_cast<size_t>(o)]; }
};
enum class Feels : uint8_t { Hostile, Dislikes, Neutral, Likes, Friend };
Feels feels(double standing);
constexpr const char* kFeelsWords[] = {"hostile", "unfriendly", "neutral", "friendly", "trusted"};
constexpr double kHostileBelow = -50;

// Something is done to somebody who belongs to `whose`. His friends hear of it, and think two fifths as much of it; the Watch hears of anything bad at half.
void standing_moves(Standing& standing, Owner whose, double by);
// Time goes by: what was bad is forgotten slowly, but not all of it.
void standing_heals(Standing& standing, double seconds);
