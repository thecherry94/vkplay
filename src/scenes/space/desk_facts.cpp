// What a station says now, for its screen (hud_station.cpp): the same for the game and for the previews and tests of that screen.
#include "scenes/space/hud.h"

#include "game/journey.h"

#include <format>

void desk_facts(const Journey& j, HudFacts& f)
{
    double all = 0;
    f.paid.clear(), f.paid_for.clear();
    for (const Purse::Paid& paid : j.purse.paid) all += paid.credits, f.paid_for += (f.paid_for.empty() ? "" : ", ") + paid.text;
    if (all > 0) f.paid = std::format("{} credits", thousands(all));
    f.desk = {.on = true, .home = j.desk.home, .card = j.desk.card, .page = static_cast<int>(j.desk.page), .row = j.desk.row, .seen = desk_seen(j), .says = j.desk.says, .good = j.desk.good};
}
