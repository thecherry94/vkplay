// A fight for nothing: out of the workshop, against whom he has chosen, and back into it with everything as it was.
#include "check.h"
#include "game/journey.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <cmath>

namespace {

Tuning g_tuning;
System g_system;

struct Visit {
    Journey j;
    std::vector<Event> events;
    double began = 0;                       // the time of everybody else when a fight began
    Visit() : j(journey_begin(3, g_system, g_tuning, false, 0))
    {
        journey_at(j, 0, place_things(g_system, 0, 3));
        j.raid.next = 1e9, j.caught = 0, j.wingman = 0, j.fight.pilots.clear();
        std::erase_if(j.fight.world.ships, [&](const Ship& s) { return s.id != j.fight.player; });
        run(0.05);
        const auto& posts = j.traffic.life->posts;
        (void)docking_asks(j, static_cast<uint32_t>(std::ranges::find(posts, "Kestrel", &Post::name) - posts.begin()));
        j.docking.state = Docking::State::Settles, j.docking.since = 10, j.docking.from = j.docking.way.back();
        run(6);
        j.workshop_hand.opens = true, run(5);
    }
    void run(double seconds, const ShipInput& input = {})
    {
        for (int i = 0; i < static_cast<int>(std::lround(seconds / kStep)); ++i) events.clear(), (void)journey_step(j, input, false, events);
    }
    void hand(WorkshopHand h, double then = 0) { j.workshop_hand = h, run(kStep + then); }
    void fights(int which)
    {
        run(3);                             // until it stands on its supports
        hand({.bay = static_cast<int>(Bay::Practice)}), hand({.enters = true}), hand({.offer = which}), hand({.takes = true}, kSinks + 0.1), began = j.traffic.life->now;
    }
    Ship* me() { return world_find(j.fight.world, j.fight.player); }
};

// What must be the same afterwards.
struct Kept {
    double credits, fuel, now;
    size_t ships, jobs;
    glm::dvec3 place;
    float missiles, hull;
    uint64_t chance;
    explicit Kept(Visit& v) : credits(v.j.purse.credits), fuel(v.j.purse.fuel), now(v.j.traffic.life->now), ships(v.j.fight.world.ships.size()), jobs(v.j.purse.jobs.size()), place(v.me()->place), missiles(static_cast<float>(v.me()->missiles)), hull(v.me()->hull), chance(v.j.chance) {}
};
void is_back(Visit& v, const Kept& was)
{
    CHECK(!practises(v.j) && in_workshop(v.j.workshop) && workshop_here(v.j), "he stands in the hall again");
    CHECK(v.j.purse.credits == was.credits && v.j.purse.fuel == was.fuel && v.j.purse.jobs.size() == was.jobs, "it has cost nothing");
    CHECK(v.me() && glm::distance(v.me()->place, was.place) < 60 && v.me()->hull == was.hull && static_cast<float>(v.me()->missiles) == was.missiles, "his ship is whole");
    CHECK(v.j.traffic.life->now - v.began < 1.1, "and no time has passed: %.1f s", v.j.traffic.life->now - v.began);
}

void begins_and_is_left()
{
    Visit v;
    CHECK(in_workshop(v.j.workshop), "he is in the hall");
    for (int which = 0; which < kTheNight; ++which) {
        const Kept was(v);
        const glm::dvec3 station = v.j.system.places[v.j.traffic.place].place;
        v.fights(which);
        CHECK(practises(v.j) && v.me() && v.me()->id == v.j.fight.player, "%d begins", which);
        if (!practises(v.j) || !v.me()) return;
        CHECK(!workshop_here(v.j) && !in_workshop(v.j.workshop), "outside");
        const double away = glm::distance(v.me()->place, station);
        CHECK(away > 5000 && away < 12000, "%.0f m from the station", away);
        CHECK(std::ranges::none_of(v.j.fight.grid.rocks, [&](const Rock& r) { return glm::distance(r.place, v.me()->place) < static_cast<double>(r.size) + 100; }), "no rock before his nose");
        CHECK(fight_enemies(v.j.fight) > 0 && std::ranges::all_of(v.j.fight.world.ships, [&](const Ship& s) { return s.id == v.j.fight.player || s.side == kTheirs; }), "nobody else is there");
        CHECK(std::ranges::all_of(v.j.fight.world.ships, [&](const Ship& s) { return s.side != kTheirs || glm::distance(s.place, v.me()->place) > 1200; }), "they do not begin in his neck");
        CHECK(v.me()->arms == arms_of(v.j.purse) && v.me()->hull == 1 && v.me()->shield == 1 && v.me()->armed > 0.8f, "his own ship, whole, with its weapons out");
        v.run(6);
        CHECK(practises(v.j), "it goes on");
        v.j.hand.hails = true, v.run(kStep);
        CHECK(!v.j.hand.hails, "that was heard");
        is_back(v, was);
        v.run(3);
        CHECK(in_workshop(v.j.workshop), "and stays there");
    }
}

void won_and_lost()
{
    Visit v;
    const Kept was(v);
    v.fights(0);
    v.run(4);
    for (Ship& s : v.j.fight.world.ships) if (s.side == kTheirs) s.hull = 0;
    v.run(1);
    CHECK(practises(v.j) && !practice_says(v.j).empty(), "one sees them burst before it ends");
    v.run(kPracticeEnds);
    is_back(v, was);
    CHECK(v.j.workshop.says.starts_with("Won") && v.j.workshop.good, "'%s'", v.j.workshop.says.c_str());

    v.fights(5);
    if (Ship* me = v.me()) me->hull = 0;
    v.run(1);
    CHECK(practises(v.j) && v.j.fight.state != Fight::State::Lost, "nobody is lost for good");
    v.run(kPracticeEnds);
    is_back(v, was);
    CHECK(v.j.workshop.says.starts_with("Lost") && !v.j.workshop.good, "'%s'", v.j.workshop.says.c_str());
    // And the hall goes on working.
    v.run(3), v.hand({.leaves = true}, 4);
    CHECK(!in_workshop(v.j.workshop) && v.j.docking.state == Docking::State::Docked, "up again, on the pad");
}

void is_never_saved()
{
    Visit v;
    v.fights(1);
    const Saved kept = save_of(v.j);
    CHECK(kept.berth == "Kestrel", "whoever leaves the game now lies in his berth: '%s'", kept.berth.c_str());
}

void says_all()
{
    Visit v;
    v.hand({.bay = static_cast<int>(Bay::Practice)}), v.hand({.enters = true});
    const WorkshopSeen seen = workshop_seen(v.j);
    CHECK(static_cast<int>(seen.offers.size()) == practice_many(v.j.purse) && practice_many(v.j.purse) == 10 && !seen.button.empty() && !seen.text.empty(), "%zu rows", seen.offers.size());
}

// Whoever owns the corvette can fly it there too, and finds his fighter on the pad afterwards.
void in_the_corvette()
{
    Visit v;
    v.j.purse.corvette = true;
    CHECK(practice_many(v.j.purse) == 12, "%d rows", practice_many(v.j.purse));
    for (int which = kTheNight + 4; which < 12; ++which) {
        const Kept was(v);
        v.fights(which);
        CHECK(practises(v.j) && v.me() && v.me()->kind == ShipKind::Petrel && v.me()->armed > 0.8f, "in the corvette");
        if (!practises(v.j) || !v.me()) return;
        CHECK(std::ranges::count_if(v.j.fight.world.ships, [&](const Ship& s) { return s.rides == v.j.fight.player; }) == 6, "with six turrets");
        CHECK(fight_enemies(v.j.fight) > 0, "against somebody");
        v.run(5);
        v.j.hand.hails = true, v.run(kStep);
        is_back(v, was);
        CHECK(v.me()->kind == ShipKind::Sparrow && !v.j.purse.flies, "his fighter again");
    }
}

// The first night is one of them: out of the hall into it, and back.
void the_night()
{
    Visit v;
    const Kept was(v);
    v.fights(kTheNight);
    CHECK(has_night(v.j.night) && !practises(v.j) && is_aside(v.j) && v.me() && v.me()->kind == ShipKind::Harrier, "years ago");
    v.run(5);
    v.j.night.ends = true;
    night_leaves(v.j);
    v.run(kStep);
    is_back(v, was);
}

}   // namespace

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    begins_and_is_left(), won_and_lost(), is_never_saved(), says_all(), in_the_corvette(), the_night();
    return all_checked("practice");
}
