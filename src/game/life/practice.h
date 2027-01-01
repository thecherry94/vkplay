// A fight for nothing: out of the workshop, with the ship as it stands there, against raiders he has chosen. The world around waits meanwhile, and afterwards everything is as it was: ship, money, and the time.
#pragma once

#include "game/fight.h"
#include "game/life/purse.h"
#include "game/raiders.h"

#include <string>
#include <vector>

struct Journey;

struct PracticeFoes {
    const char *name, *who;
    Rank rank;
    int hard;                           // of five; 0: a story
    std::vector<ShipKind> ships;
    ShipKind in = ShipKind::Fighter;    // which ship he flies there; Fighter: the one that stands in the hall
};
const PracticeFoes& practice_foes(int which);
int practice_many(const Purse& purse);       // those for the corvette only if he has one. One in each fighter that is for sale is always there: so one can try it

struct Practice {
    bool on = false;                    // the world is aside for it (aside.h)
    int which = 0;
    uint64_t rounds = 0;                // so that no two are the same
    double since = 0, over = 0;         // seconds; over: since it was decided
    bool won = false;
    double took = 0;
    float hull = 0;                     // what was left of his, then
};
constexpr int kTheNight = 6;            // the number of the first night among them (story/night.h)
constexpr double kPracticeEnds = 3.5;   // seconds between the last shot and the hall
constexpr double kPracticeFrom = 2600;  // metres between them at the beginning

bool practises(const Journey& journey);
void practice_begins(Journey& journey, int which);
void practice_step(Journey& journey, const ShipInput& player, std::vector<Event>& events);      // in place of the journey's own
std::string practice_says(const Journey& journey);
