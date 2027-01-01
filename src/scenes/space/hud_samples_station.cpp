// What the screen of a station could be told (hud_samples.h): a journey that lies in Kestrel's harbour, so that what one sees is what the game says.
#include "scenes/space/hud_samples.h"

#include "game/journey.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>

namespace {

// He lies in the harbour and looks at the screen of the station. What stands there is what the game says: a real station, with what the draft of the page Trade has in its stores (docs/superpowers/research/ui-2027-01-01/drafts).
Journey in_harbour(HudSample how)
{
    static const Journey at_kestrel = [] {
        Tuning tuning;
        System system;
        // Built in the container and run outside of it, as out/see.sh does, the program finds them from where it is started.
        const std::filesystem::path game = (std::filesystem::exists(VKPLAY_SOURCE_ASSETS) ? std::filesystem::path(VKPLAY_SOURCE_ASSETS) : std::filesystem::path("assets")) / "game";
        for (const std::string& problem : {tuning_load(game / "tuning.txt", tuning), hulls_load(game / "hulls", tuning.hulls), system_load(game / "system.txt", system)}) if (!problem.empty()) std::printf("%s\n", problem.c_str()), std::exit(1);
        Journey j = journey_begin(4, system, tuning, false, 0);
        journey_at(j, 0, place_things(system, 0, 4));
        j.raid.next = 1e9, j.caught = 0, j.wingman = 0, j.fight.pilots.clear();
        std::erase_if(j.fight.world.ships, [&](const Ship& s) { return s.id != j.fight.player; });
        std::vector<Event> events;
        (void)journey_step(j, {}, false, events), (void)docking_asks(j, 0);
        j.docking.state = Docking::State::Settles, j.docking.since = 10, j.docking.from = j.docking.way.back();
        for (int i = 0; i < 3; ++i) events.clear(), (void)journey_step(j, {}, false, events);
        Post& k = j.traffic.life->posts[0];
        for (const auto& [ware, has] : {std::pair(Ware::Parts, 152.0), {Ware::Plates, 1080.0}, {Ware::Fuel, 805.0}, {Ware::Food, 758.0}}) k.has[static_cast<size_t>(ware)] = has;
        fighter_takes(j.purse, 1);
        j.purse.credits = 12480, j.purse.fuel = 1.8, j.purse.hold = {}, j.purse.hold[static_cast<size_t>(Ware::Parts)] = 4, j.desk.home = false;
        return j;
    }();
    Journey j = at_kestrel;
    if (how == HudSample::Long) j.purse.credits = 1312480, j.purse.flies = j.purse.corvette = true, j.purse.owes = 39000, j.traffic.life->posts[0].has[static_cast<size_t>(Ware::Parts)] = 1150, j.purse.hold[static_cast<size_t>(Ware::Parts)] = 11, j.purse.hold[static_cast<size_t>(Ware::Ice)] = 12;
    if (how == HudSample::Empty) j.purse.credits = 40, j.purse.hold = {}, j.purse.fuel = 0;
    return j;
}
HudFacts docked(const Journey& j)
{
    HudFacts f;
    f.alive = true, f.under_way = true, f.since_begin = 60, f.purse = thousands(j.purse.credits) + " credits", f.hold = std::format("{:.0f} / {:.0f} t", hold_used(j.purse), hold_room(j.purse)), f.pointer = {5, 5};
    desk_facts(j, f);
    return f;
}
HudFacts home(HudSample how)
{
    Journey j = in_harbour(how);
    j.desk.home = true, j.desk.card = 1;
    HudFacts f = docked(j);
    if (how == HudSample::Long) f.paid = "1,302,960 credits", f.paid_for = "10 t of parts to Wren, Kasper Lindqvist to Siskin, Bounty for 5 raiders, Paid off for the Petrel, 36040 are left", f.desk.says = "Press Esc again to leave the game. Your pilot is kept.";
    if (how == HudSample::Plain) f.paid = "1,062 credits", f.paid_for = "10 t of parts to Wren";
    return f;
}
HudFacts page(HudSample how, Desk::Page which, int row)
{
    Journey j = in_harbour(how);
    j.desk.page = which, j.desk.row = row;
    return docked(j);
}
HudFacts trade(HudSample how) { return page(how, Desk::Page::Market, 0); }
// He has brought something: less than all of it, and for a station whose store is nearly full.
HudFacts sells_it(HudSample how)
{
    Journey j = in_harbour(how);
    j.purse.hold = {}, j.purse.hold[static_cast<size_t>(Ware::Food)] = how == HudSample::Long ? 58 : how == HudSample::Empty ? 1 : 9, j.desk.row = 3, j.desk.tonnes = how == HudSample::Plain ? 6 : 0;
    if (how == HudSample::Long) { Post& k = j.traffic.life->posts[0]; k.has[4] = k.most[4] - 31; }
    HudFacts f = docked(j);
    if (how == HudSample::Long) f.desk.says = "31 t of food sold for 2,418";
    return f;
}
// At smaller stations: a smelter, whose ore nobody else wants, and one that is called by the longest words.
HudFacts elsewhere(HudSample how, bool home)
{
    Journey j = in_harbour(how);
    const auto& posts = j.traffic.life->posts;
    j.docking.post = static_cast<uint32_t>(std::ranges::find(posts, how == HudSample::Long ? "Tarn" : how == HudSample::Empty ? "Heron" : "Dipper", &Post::name) - posts.begin());
    j.desk.row = how == HudSample::Long ? 0 : 1, j.desk.home = home;
    return docked(j);
}
HudFacts far_away(HudSample how) { return elsewhere(how, false); }
HudFacts home_far(HudSample how) { return elsewhere(how, true); }
HudFacts brings_none(HudSample how) { return page(how, Desk::Page::Market, 1); }
HudFacts not_traded(HudSample how) { return page(how, Desk::Page::Market, how == HudSample::Plain ? 4 : 5); }
HudFacts full(HudSample how)
{
    Journey j = in_harbour(how);
    j.purse.hold = {}, j.purse.hold[static_cast<size_t>(Ware::Parts)] = hold_room(j.purse), j.desk.says = "12 t of parts bought for 2,861";
    return docked(j);
}
HudFacts jobs(HudSample how)
{
    Journey j = in_harbour(how);
    j.desk.page = Desk::Page::Jobs;
    if (how == HudSample::Long) for (int i = 0; i < 3; ++i) (void)job_taken(j, jobs_at(j, 0)[static_cast<size_t>(i + 2)]);
    if (how == HudSample::Long) j.desk.row = 1, j.desk.says = "It is yours. Good flight.";
    HudFacts f = docked(j);
    if (how == HudSample::Empty) f.desk.seen.rows.clear();
    return f;
}
HudFacts his_jobs(HudSample how)
{
    Journey j = in_harbour(how);
    j.desk.page = Desk::Page::Jobs, j.purse.hold = {};
    const std::vector<Job> open = jobs_at(j, 0);
    for (size_t i = 0; i < std::min<size_t>(open.size(), 4); ++i) (void)job_taken(j, open[how == HudSample::Long ? open.size() - 1 - i : i]);
    for (Job& job : j.purse.jobs) if (job.kind == Job::Kind::Raiders) job.done = 2;
    j.desk.row = how == HudSample::Long ? 1 : how == HudSample::Empty ? static_cast<int>(desk_seen(j).rows.size()) - 1 : 3;
    return docked(j);
}
HudFacts bar(HudSample how)
{
    Journey j = in_harbour(how);
    j.desk.page = Desk::Page::Cantina, j.desk.heard = {1, 1, how == HudSample::Empty ? 0 : 1}, j.desk.row = how == HudSample::Plain ? 0 : 2;
    return docked(j);
}
HudFacts hangar(HudSample how)
{
    Journey j = in_harbour(how);
    j.desk.page = Desk::Page::Workshop, j.desk.row = how == HudSample::Long ? 1 : 0;
    if (how == HudSample::Empty) j.docking.post = 2;
    return docked(j);
}
HudFacts leaves(HudSample how) { return page(how, Desk::Page::Leave, how == HudSample::Empty ? 1 : 0); }

struct Sample { const char* name; HudFacts (*facts)(HudSample); };
constexpr Sample kSamples[] = {{"home", home}, {"trade", trade}, {"sell", sells_it}, {"bring", brings_none}, {"rest", not_traded}, {"full", full}, {"far", far_away}, {"home_far", home_far}, {"jobs", jobs}, {"his", his_jobs}, {"bar", bar}, {"hangar", hangar}, {"leave", leaves}};

}   // namespace

std::vector<std::string> station_sample_names()
{
    std::vector<std::string> out;
    for (const Sample& s : kSamples) out.emplace_back(s.name);
    return out;
}
HudFacts station_sample(const std::string& screen, HudSample how)
{
    for (const Sample& s : kSamples) if (screen == s.name) return s.facts(how);
    return {};
}
