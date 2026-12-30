// A fight for nothing: out of the workshop, with the ship as it stands there, against raiders he has chosen. The world around waits meanwhile, and afterwards everything is as it was: ship, money, and the time.
#pragma once

#include "game/fight.h"
#include "game/life/desk.h"
#include "game/life/docking.h"
#include "game/life/workshop.h"
#include "game/raiders.h"

#include <memory>
#include <string>
#include <vector>

struct Journey;

struct PracticeFoes {
    const char *name, *who;
    Rank rank;
    std::vector<ShipKind> ships;
};
const PracticeFoes& practice_foes(int which);
int practice_many();

struct PracticeKept {                   // what the fight takes the place of
    Fight fight;
    Docking docking;
    Workshop workshop;
    Desk desk;
};
struct Practice {
    std::shared_ptr<const PracticeKept> kept;       // there as long as it lasts
    int which = 0;
    uint64_t rounds = 0;                // so that no two are the same
    double since = 0, over = 0;         // seconds; over: since it was decided
    bool won = false;
    double took = 0;
    float hull = 0;                     // what was left of his, then
};
constexpr double kPracticeEnds = 3.5;   // seconds between the last shot and the hall
constexpr double kPracticeFrom = 2600;  // metres between them at the beginning

bool practises(const Journey& journey);
void practice_begins(Journey& journey, int which);
void practice_step(Journey& journey, const ShipInput& player, std::vector<Event>& events);      // in place of the journey's own
std::string practice_says(const Journey& journey);
