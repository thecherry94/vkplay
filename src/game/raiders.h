// Who comes when raiders come: how many of which kind, how good their ships and pilots are. It depends on the place and the way, which one can know beforehand, and not on what the player flies.
#pragma once

#include "game/fight.h"

#include <vector>

struct Journey;

enum class Rank : uint8_t { Novices, Veterans, Aces };
constexpr double kPullsBy[] = {1.15, 1.45, 1.65};       // by rank: Pull::strong, give or take a twelfth
constexpr float kFliesBy[] = {0.60f, 0.72f, 0.92f};     // how good their pilots are,
constexpr float kMadeBy[] = {0.68f, 0.82f, 1.0f};       // their ships (Ship::made),
constexpr float kPurseBy[] = {8, 12, 14};               // and how much they may do to him at the same time (Fight::purse)

// 0: around Kestrel and to the mine. 2: where they live. Of the way between two places the worse one counts.
int danger_of_way(const Journey& journey);
Rank rank_by(int danger, double share);                 // share: 0 to 1, by chance
constexpr const char* kDangerWords[] = {"raiders here are beginners", "raiders here know what they do", "raiders here are the best there are"};

// A gang that is worth so many light raiders. Whom he has never met comes alone, the first time: `met` has a bit for each kind that he knows, and gets another one.
std::vector<ShipKind> gang_of(Rank rank, int lights, uint8_t& met, uint64_t& chance);
constexpr uint8_t kMetAll = 0b111;
constexpr uint8_t met_bit(ShipKind kind) { return kind == ShipKind::Lancer ? 1 : kind == ShipKind::Gnat ? 2 : kind == ShipKind::Bulwark ? 4 : 0; }
