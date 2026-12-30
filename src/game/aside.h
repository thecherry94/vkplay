// The world of a journey, put aside for a while: a practice fight takes its place, or a night from long ago. Meanwhile nothing in it moves, and afterwards it goes on where it was. So nobody has to undo anything.
#pragma once

#include "game/fight.h"
#include "game/life/desk.h"
#include "game/life/docking.h"
#include "game/life/workshop.h"
#include "game/sim/drive.h"

#include <memory>
#include <optional>

struct Journey;

struct Aside {
    Fight fight;
    Docking docking;
    Workshop workshop;
    Desk desk;
    Drive drive;
    std::optional<size_t> here;         // the place whose things stand around him
};
// Afterwards his ship is alone in that world, at rest where it was, with weapons out. Numbers of ships go on, so that nobody here is taken for somebody there.
void aside_put(Journey& journey);
void aside_back(Journey& journey);
bool is_aside(const Journey& journey);
// Where he really is, whatever he is shown.
const Fight& true_fight(const Journey& journey);
const Docking& true_docking(const Journey& journey);
