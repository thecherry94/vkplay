// A corvette of his own: bought on credit, boarded and left again, flown to every station, its turrets under his orders, and lost.
#include "check.h"
#include "game/journey.h"
#include "game/sim/station.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <cmath>

namespace {

Tuning g_tuning;
System g_system;

struct Visit {
    Journey j;
    std::vector<Event> events;
    float hit = 0;                      // what has struck his ship: shares of shield and hull
    double off = 0;                     // of a turret from its mount, at most
    Visit(uint64_t seed = 3) : j(journey_begin(seed, g_system, g_tuning, false, 0))
    {
        journey_at(j, 0, place_things(g_system, 0, seed));
        j.raid.next = 1e9, j.caught = 0, j.wingman = 0, j.fight.pilots.clear();
        std::erase_if(j.fight.world.ships, [&](const Ship& s) { return s.id != j.fight.player; });
        run(0.05);
    }
    void run(double seconds, const ShipInput& in = {})
    {
        for (int i = 0; i < static_cast<int>(std::lround(seconds / kStep)); ++i) {
            events.clear(), (void)journey_step(j, in, false, events);
            for (const Event& e : events) if (e.ship == j.fight.player && (e.what == Event::What::HitHull || e.what == Event::What::HitShield || e.what == Event::What::HitRock)) {
                const Ship* by = world_find(j.fight.world, e.other);
                std::printf("  struck: what %d, by %u of kind %d, strength %.3f, at %.0f m/s, %.0f m off\n", static_cast<int>(e.what), e.other, by ? static_cast<int>(by->kind) : -1, static_cast<double>(e.strength), glm::length(me()->speed), glm::distance(e.at, me()->place));
                hit += e.strength + 0.001f;
            }
            if (const Ship* on = world_find(j.fight.world, j.fight.player))
                for (const Ship& s : j.fight.world.ships) if (s.rides == on->id) off = std::max(off, glm::distance(s.place, on->place + on->facing * s.mount));
        }
    }
    uint32_t post(const char* name) { return static_cast<uint32_t>(std::ranges::find(j.traffic.life->posts, name, &Post::name) - j.traffic.life->posts.begin()); }
    const Ship* me() { return world_find(j.fight.world, j.fight.player); }
    int riders() { return static_cast<int>(std::ranges::count(j.fight.world.ships, j.fight.player, &Ship::rides)); }
    void hand(WorkshopHand h, double then = 0) { j.workshop_hand = h, run(kStep + then); }
    void aboard() { j.purse.corvette = true, docking_lies(j, post("Kestrel")); const std::string no = docking_boards(j, true); CHECK(no.empty(), "%s", no.c_str()); run(0.1); }
};

void bought_and_boarded()
{
    Visit v;
    v.j.purse.credits = 11000;
    docking_lies(v.j, v.post("Kestrel")), v.run(1);
    CHECK(workshop_here(v.j), "he lies on the pad");
    v.hand({.opens = true}, 6);
    v.hand({.bay = static_cast<int>(Bay::Ships)}, 0.5);
    const WorkshopSeen seen = workshop_seen(v.j);
    CHECK(seen.title == "Sparrow" && seen.offers.size() == kOwnShips && seen.bars.size() == 6 && seen.places.empty(), "%s", seen.title.c_str());
    v.hand({.offer = static_cast<int>(kOwnShips) - 1}, 0.1);           // the last row: of the fighters one is not for sale
    CHECK(workshop_seen(v.j).button == "Buy, 9,000 now", "%s", workshop_seen(v.j).button.c_str());
    v.hand({.takes = true}, 0.1);
    CHECK(v.j.purse.corvette && v.j.purse.credits == 2000 && v.j.purse.owes == 39000 && !v.j.purse.flies, "%.0f left, %.0f owed", v.j.purse.credits, v.j.purse.owes);
    v.hand({.takes = true}, 3);
    CHECK(v.j.purse.flies && v.me()->kind == ShipKind::Petrel && v.riders() == 6, "in it, with %d turrets", v.riders());
    CHECK(v.j.docking.state == Docking::State::Docked && v.j.docking.dock == Docking::kQuay && !in_workshop(v.j.workshop) && !workshop_here(v.j), "at the quay");
    CHECK(v.me()->arms.guns[1].gun == Gun::Rail && v.me()->missiles == 10 && v.me()->armed == 0 && tank_room(v.j.purse) == 12 && v.j.purse.fuel == 12, "%u missiles", v.me()->missiles);
    // Back again: only with what fits.
    v.j.desk.home = false, v.j.desk.page = Desk::Page::Workshop, v.j.purse.hold[0] = 30;
    v.run(0.1);
    v.j.desk_hand = {.does = 1}, v.run(0.1);
    CHECK(v.j.purse.flies && !v.j.desk.good, "30 t do not go into a fighter");
    v.j.purse.hold[0] = 5;
    v.j.desk_hand = {.does = 1}, v.run(0.1);
    CHECK(!v.j.purse.flies && v.me()->kind == ShipKind::Sparrow && v.riders() == 0 && workshop_here(v.j), "%s", v.j.desk.says.c_str());
    CHECK(std::ranges::none_of(v.j.fight.world.ships, [](const Ship& s) { return s.kind == ShipKind::Mounted; }), "nobody is left behind");
    v.j.desk.home = false, v.j.desk.page = Desk::Page::Workshop, v.j.desk.row = 0;
    v.run(0.1);
    v.j.desk_hand = {.does = 1}, v.run(0.1);
    CHECK(v.j.purse.owes == 37000 && v.j.purse.credits == 0, "%.0f owed after he has paid", v.j.purse.owes);
    CHECK(v.hit == 0, "nothing has touched him: %f", static_cast<double>(v.hit));
}

void owes()
{
    Visit v;
    v.j.purse.corvette = true, v.j.purse.owes = 1000;
    v.j.purse.jobs.push_back({.kind = Job::Kind::Raiders, .pay = 2000, .until = 1e9, .count = 1, .done = 1, .text = "one raider"});
    const double before = v.j.purse.credits;
    purse_lands(v.j, v.post("Rook"));
    CHECK(v.j.purse.credits == before + 1500 && v.j.purse.owes == 500 && v.j.purse.paid.size() == 2, "%.0f", v.j.purse.owes);
    v.j.purse.jobs.push_back({.kind = Job::Kind::Raiders, .pay = 6000, .until = 1e9, .count = 1, .done = 1, .text = "another one"});
    purse_lands(v.j, v.post("Rook"));
    CHECK(v.j.purse.credits == before + 7000 && v.j.purse.owes == 0, "and not a credit more");
}

// To each station by itself, and away from it: nothing is touched on the way, and nothing is in it where it lies.
void every_berth()
{
    Visit v;
    v.aboard();
    v.j.purse.fuel = 12;
    for (const Post& p : v.j.traffic.life->posts) {
        if (p.keeps_away <= 0) continue;
        const uint32_t post = v.post(p.name.c_str());
        docking_ends(v.j), v.run(14);
        CHECK(v.hit == 0, "off from the one before %s", p.name.c_str());
        // From somewhere before it, two kilometres and more away.
        const std::string no = docking_asks(v.j, post);
        CHECK(no.empty(), "%s: %s", p.name.c_str(), no.c_str());
        if (!no.empty()) continue;
        Ship& me = *world_find(v.j.fight.world, v.j.fight.player);
        me.place = v.j.system.places[0].place + v.j.docking.way[0] + v.j.docking.out * 900.0, me.speed = {}, me.rest = {};
        docking_automatic(v.j);
        double took = 0;
        for (; took < 200 && v.j.docking.state != Docking::State::Docked; took += 1) v.run(1);
        CHECK(v.j.docking.state == Docking::State::Docked, "%s: it does not arrive", p.name.c_str());
        // How much room is around it.
        double room = 1e9;
        for (const Dock& d : p.docks) if (d.room > 0 && &d - p.docks.data() != p.guest) room = std::min(room, glm::distance(v.me()->place - v.j.system.places[0].place, d.at));
        const Life& life = *v.j.traffic.life;
        double least = 1e9;
        for (const Craft& c : life.craft) for (double t = 0; t < 600; t += 1) least = std::min(least, glm::distance(craft_at(life, c, life.now + t).at, v.me()->place - v.j.system.places[0].place) - static_cast<double>(kTradeNumbers[static_cast<size_t>(c.trade)].length) / 2);
        std::printf("  %-8s in %3.0f s, the nearest other dock %.0f m away, nobody comes closer than %.0f m, struck %.3f\n", p.name.c_str(), took, room, least, static_cast<double>(v.hit));
        CHECK(least > 95, "%s", p.name.c_str());
        CHECK(v.hit == 0, "%s", p.name.c_str());
        CHECK(room > 100, "%s", p.name.c_str());
        v.run(2);
    }
    CHECK(v.off < 1e-6, "turrets stay where they are: %.6f m", v.off);
    CHECK(v.riders() == 6, " ");
}

// Nobody else flies through where it lies.
void the_quay_is_free()
{
    Visit v;
    v.aboard();
    const glm::dvec3 quay = v.me()->place - v.j.system.places[0].place;
    const SmallStation* post = quay_of(g_system, 0);
    CHECK(post && glm::distance(post->place, v.me()->place) < 0.1 && glm::dot(station_at(post->place, post->looks).stands[0], nose_of(*v.me())) > 0.99999, "the quay is built where he lies");
    // The strut that holds it, in its own frame (tools/space/quay.py): nobody flies through it either.
    const Station s = station_at(post->place, post->looks);
    const glm::dvec3 a = quay + s.stands * glm::dvec3(-34, -16, -58), b = quay + s.stands * glm::dvec3(-34, -186, -12);
    double beside = 1e9;
    for (const Craft& c : v.j.traffic.life->craft) for (double t = 0; t < 900; t += 0.5) {
        const glm::dvec3 at = craft_at(*v.j.traffic.life, c, v.j.traffic.life->now + t).at;
        beside = std::min(beside, glm::distance(at, a + (b - a) * std::clamp(glm::dot(at - a, b - a) / glm::dot(b - a, b - a), 0.0, 1.0)) - static_cast<double>(kTradeNumbers[static_cast<size_t>(c.trade)].length) / 2);
    }
    std::printf("  and to its strut: %.0f m\n", beside);
    CHECK(beside > 20, "%.0f m", beside);
    const Life& life = *v.j.traffic.life;
    double least = 1e9;
    for (const Craft& c : life.craft) for (double t = 0; t < 900; t += 0.5) least = std::min(least, glm::distance(craft_at(life, c, life.now + t).at, quay) - static_cast<double>(kTradeNumbers[static_cast<size_t>(c.trade)].length) / 2);
    std::printf("  the closest that anybody comes to the middle of the quay in a quarter of an hour: %.0f m\n", least);
    CHECK(least > 130, "%.0f m", least);
}

// Two raiders: the one he has chosen is shot at first, more while he presses; with the weapons in nobody shoots.
void orders()
{
    const auto fights = [](bool out, bool all, int chosen) {
        Fight f = fight_in_peace(5, g_tuning, false, {0, 0, 0}, {1, 0, 0, 0});
        fight_boards(f, ShipKind::Petrel);
        uint32_t them[2];
        for (int i : {0, 1}) them[i] = world_add(f.world, g_tuning, ShipKind::Heavy, kTheirs, {i ? 260 : -260, 420, -300}).id;
        f.mark = chosen >= 0 ? them[chosen] : 0;
        std::vector<Event> events;
        for (int i = 0; i < 6 * 120; ++i) fight_step(f, {.first = all, .armed = out}, events);
        std::array<float, 3> lost = {0, 0, 0};
        for (int i : {0, 1}) if (const Ship* s = world_find(f.world, them[i])) lost[static_cast<size_t>(i)] = 2 - s->shield - s->hull; else lost[static_cast<size_t>(i)] = 2;
        lost[2] = world_find(f.world, f.player)->heat;
        return lost;
    };
    const auto rest = fights(false, true, 0), left = fights(true, false, 0), right = fights(true, false, 1), hard = fights(true, true, 0);
    std::printf("  what two raiders have lost in 6 s: put away %.2f %.2f; the left one chosen %.2f %.2f; the right one %.2f %.2f; all at the left one %.2f %.2f, heat %.2f\n", static_cast<double>(rest[0]), static_cast<double>(rest[1]), static_cast<double>(left[0]),
                static_cast<double>(left[1]), static_cast<double>(right[0]), static_cast<double>(right[1]), static_cast<double>(hard[0]), static_cast<double>(hard[1]), static_cast<double>(hard[2]));
    CHECK(rest[0] == 0 && rest[1] == 0 && rest[2] == 0, "nobody shoots");
    CHECK(left[0] > 1.8f * left[1] && right[1] > 1.8f * right[0], "whom he has chosen, by all who see him");
    CHECK(hard[0] > 1.4f * left[0] && hard[2] > 0.5f && left[2] == 0, "all of them, and the ship gets hot");
}

void in_fast_flight()
{
    Visit v;
    v.aboard();
    docking_ends(v.j), v.run(30, {.thrust = {0, 0, 1}, .boost = true});
    v.j.holds_drive = true, v.j.drive.goal = 1;
    v.events.clear(), (void)journey_step(v.j, {}, true, v.events);
    v.run(60);
    CHECK(v.j.drive.state == Drive::State::On && v.riders() == 6 && v.off < 1e-3, "%d turrets, %.4f m off at %.0f km/s", v.riders(), v.off, glm::length(v.me()->speed) / 1000);
}

void lost_and_saved()
{
    Visit v;
    v.aboard();
    v.j.purse.owes = 20000, v.j.purse.credits = 7000, v.j.purse.hold[1] = 50;
    v.run(0.5);
    const Saved s = save_of(v.j);
    Saved again;
    const std::string wrong = save_read(save_text(s), again);
    CHECK(wrong.empty() && again.his && again.flies && again.owes == 20000 && again.hold[1] == 50 && again.berth == "Kestrel", "%s", wrong.c_str());
    Journey j = journey_begin(8, g_system, g_tuning, false, 0);
    save_continues(again, j);
    CHECK(world_find(j.fight.world, j.fight.player)->kind == ShipKind::Petrel && std::ranges::count(j.fight.world.ships, j.fight.player, &Ship::rides) == 6, "he wakes up in it");
    Saved none;
    CHECK(!save_read("pilot 1\npetrel 0 1 0 0\nend\n", none).empty(), "nobody flies what is not his");
    CHECK(!save_read("pilot 1\nhold ore 50\nend\n", none).empty(), "nor has 50 t in a fighter");
    purse_lost(v.j.purse);
    CHECK(v.j.purse.corvette && !v.j.purse.flies && v.j.purse.owes == 24000 && hold_used(v.j.purse) == 0 && v.j.purse.fuel <= 8, "back in the fighter, %.0f owed", v.j.purse.owes);
}

// Somebody who plays, but not well: his nose follows whoever is closest, the long gun fires when it looks at him, and the turrets are told to take him.
ShipInput by_hand(Fight& f)
{
    const Ship* me = world_find(f.world, f.player);
    ShipInput in{.armed = true};
    if (!me) return in;
    const Ship* on = nullptr;
    double least = 1e9;
    for (const Ship& s : f.world.ships) if (s.side == kTheirs && flies(s.kind)) if (const double away = glm::distance(s.place, me->place) * (capital(s.kind) ? 0.5 : 1.0); away < least) least = away, on = &s;
    if (!on) return in;
    f.mark = on->id;
    const glm::dvec3 d = glm::normalize(glm::inverse(me->facing) * (lead_place(*me, *on, 6000) - me->place));
    const double aside = std::hypot(d.x, d.y), angle = std::atan2(aside, -d.z), hard = std::min(1.0, 2 * angle);
    if (aside > 1e-6) in.turn = {hard * d.y / aside, -hard * d.x / aside, 0};
    in.thrust.z = std::clamp((least > 1200 ? 1.0f : 0.35f) - me->throttle, -1.0f, 1.0f);
    const double most = std::sin(glm::radians(17.0));
    in.aim = d.z < 0 && aside < most ? glm::vec3(d) : glm::vec3(0, 0, -1);
    in.second = glm::dot(glm::dvec3(in.aim), d) > std::cos(0.02), in.first = true, in.missile = f.world.step % 1200 > 1100;
    return in;
}

void how_strong()
{
    const auto goes = [](int raiders, bool corvette) {
        int won = 0;
        double seconds = 0, left = 0;
        for (uint64_t seed = 1; seed <= 8; ++seed) {
            Fight f = fight_in_peace(seed, g_tuning, false, {0, 0, 0}, {1, 0, 0, 0});
            fight_boards(f, ShipKind::Petrel);
            uint64_t luck = seed * 77;
            for (int i = 0; i < raiders; ++i) fight_joins(f, world_add(f.world, g_tuning, ShipKind::Light, kTheirs, chance_ball(luck) * 400.0 + glm::dvec3(0, 0, 1500)).id, 0.6f, 0);
            if (corvette) (void)fight_capital(f, ShipKind::Caracara, kTheirs, {300, 100, -2500}, glm::angleAxis(2.0, glm::dvec3(0, 1, 0)), 0.5f);
            std::vector<Event> events;
            int step = 0;
            for (; step < 400 * 120 && fight_enemies(f) > 0 && world_find(f.world, f.player); ++step) events.clear(), fight_step(f, by_hand(f), events);
            const Ship* me = world_find(f.world, f.player);
            won += me && fight_enemies(f) == 0, seconds += step * kStep / 8, left += me ? static_cast<double>(me->hull) / 8 : 0;
        }
        std::printf("  %d raiders%s: won %d of 8, after %.0f s, %.0f %% of the hull left\n", raiders, corvette ? " and a corvette" : "", won, seconds, 100 * left);
        return won;
    };
    CHECK(goes(3, false) == 8, " ");
    CHECK(goes(6, false) >= 6, " ");
    CHECK(goes(0, true) >= 6, " ");
    (void)goes(3, true);
}

}   // namespace

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    bought_and_boarded(), owes(), orders(), in_fast_flight(), lost_and_saved(), the_quay_is_free(), every_berth(), how_strong();
    return all_checked("petrel");
}
