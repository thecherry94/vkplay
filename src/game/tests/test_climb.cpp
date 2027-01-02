// From the first ship to the next one: seen, tried, bought, fitted, changed for the old one and back, kept over night, flown to every station, and lost.
#include "check.h"
#include "game/journey.h"
#include "game/save.h"
#include "game/sim/ability.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <cmath>

namespace {

Tuning g_tuning;
System g_system;
constexpr int kHarrier = 1, kGyrfalcon = 2, kShrike = 3, kBuzzard = 4, kGnat = 5;

struct Visit {
    Journey j;
    std::vector<Event> events;
    float hit = 0;                      // what has struck his ship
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
            for (const Event& e : events) if (e.ship == j.fight.player && (e.what == Event::What::HitHull || e.what == Event::What::HitShield || e.what == Event::What::HitRock)) hit += e.strength + 0.001f;
        }
    }
    uint32_t post(const char* name) { return static_cast<uint32_t>(std::ranges::find(j.traffic.life->posts, name, &Post::name) - j.traffic.life->posts.begin()); }
    const Ship* me() { return world_find(j.fight.world, j.fight.player); }
    void hand(WorkshopHand h, double then = 0.1) { j.workshop_hand = h, run(kStep + then); }
    void hall(Bay bay)
    {
        if (!in_workshop(j.workshop)) docking_lies(j, post("Kestrel")), run(1), hand({.opens = true}, 6);
        hand({.bay = static_cast<int>(bay)});
    }
};

void bought()
{
    Visit v;
    v.j.purse.credits = 21000, v.j.purse.holds = 1, v.j.purse.jets = 2;
    arm_put(v.j.purse.arms, 0, 2);
    v.hall(Bay::Ships);
    WorkshopSeen seen = workshop_seen(v.j);
    CHECK(seen.title == "Sparrow" && seen.offers[0].his && !seen.offers[kHarrier].his && seen.offers[kHarrier].dear && seen.button.empty() && seen.ability == "Go dark", "%s", seen.title.c_str());
    v.hand({.offer = kHarrier});
    seen = workshop_seen(v.j);
    CHECK(seen.title == "Harrier" && seen.button.empty() && seen.needs.starts_with("You need 1,000 more"), "too poor: '%s'", seen.needs.c_str());
    CHECK(std::ranges::all_of(seen.bars, [](const WorkshopBar& b) { return !b.says.empty() && b.better != 0; }), "each number stands against his own");
    CHECK(seen.bars[0].better == 1 && seen.bars[1].better == 1 && seen.bars[3].better == -1, "it hits harder, stands more and turns slower");
    v.hand({.takes = true});
    CHECK(!owns(v.j.purse, kHarrier) && v.j.purse.credits == 21000 && !v.j.workshop.good, "nobody gets one for less");

    v.j.purse.credits = 23000;
    v.run(0.1);
    CHECK(workshop_seen(v.j).button == "Buy for 22,000", "'%s'", workshop_seen(v.j).button.c_str());
    v.hand({.takes = true});
    CHECK(owns(v.j.purse, kHarrier) && v.j.purse.credits == 1000 && v.j.purse.fighter == 0 && v.me()->kind == ShipKind::Sparrow, "his, and he still sits in the old one");
    CHECK(workshop_seen(v.j).button == "Fly this one", "'%s'", workshop_seen(v.j).button.c_str());
    v.hand({.takes = true});
    const Ship& me = *v.me();
    CHECK(me.kind == ShipKind::Harrier && me.arms == arms_built(ShipKind::Harrier) && in_workshop(v.j.workshop) && workshop_here(v.j), "in it, and still in the hall");
    CHECK(me.missiles == 4 && hold_room(v.j.purse) == 16 && tank_room(v.j.purse) == 5 && v.j.purse.fuel == 5 && v.j.purse.jets == 0, "as it left the yard: %u missiles, %.0f t", me.missiles, hold_room(v.j.purse));

    // Its own weapons: the lasers are a pair, one price, one choice.
    v.j.purse.credits = 50000;
    v.hand({.backs = true}), v.hall(Bay::Laser);
    v.hand({.enters = true}), v.hand({.offer = 1});
    const double before = v.j.purse.credits, costs = arm_costs(v.j.purse, 0, 1);
    CHECK(std::abs(costs - (1.6 * 3400 - 0.7 * 1.6 * 1200)) < 1, "larger mounts are dearer: %.0f", costs);
    v.hand({.takes = true});
    CHECK(v.me()->arms.guns[0].gun == Gun::Pulse && v.me()->arms.guns[2] == v.me()->arms.guns[0] && v.me()->arms.guns[0].size == 1 && std::abs(v.j.purse.credits - (before - costs)) < 0.01, "both of them");
    v.hand({.backs = true}), v.hand({.bay = static_cast<int>(Bay::Triggers)}), v.hand({.enters = true}), v.hand({.takes = true});
    CHECK(v.me()->arms.guns[2].groups == v.me()->arms.guns[0].groups && v.me()->arms.guns[0].groups != kOnFirst, "and on the same button");

    // Over night, and then the old one again: as he left it.
    Saved s;
    const std::string wrong = save_read(save_text(save_of(v.j)), s);
    CHECK(wrong.empty(), "%s", wrong.c_str());
    Visit next;
    save_continues(s, next.j);
    CHECK(next.me()->kind == ShipKind::Harrier && next.j.purse.arms == v.j.purse.arms && next.j.purse.parked[0].arms == v.j.purse.parked[0].arms && next.j.purse.parked[0].jets == 2, "the same two ships the next evening");
    next.hall(Bay::Ships), next.hand({.offer = 0}), next.hand({.takes = true});
    CHECK(next.me()->kind == ShipKind::Sparrow && next.me()->arms.guns[0].gun == Gun::Lance && next.me()->arms.guns[2].gun == Gun::None && next.j.purse.holds == 1 && hold_room(next.j.purse) == 20 && next.j.purse.jets == 2, "his Sparrow with its lance");
    CHECK(owns(next.j.purse, kHarrier), "the other one waits");
    // What does not fit stays, and so does he.
    next.j.purse.hold[0] = 18, next.hand({.offer = kHarrier}), next.hand({.takes = true});
    CHECK(next.me()->kind == ShipKind::Sparrow && !next.j.workshop.good, "18 t do not go into 16");
    CHECK(next.hit == 0 && v.hit == 0, "nothing has touched him");
}

// Through every harbour with the broader ship.
void every_station(size_t which)
{
    Visit v;
    const ShipKind kind = kOwn[which].kind;
    std::printf("%s:\n", kOwn[which].name);
    v.j.purse.parked[which] = {.his = true, .arms = arms_built(kind)}, fighter_takes(v.j.purse, which);
    fight_boards(v.j.fight, kind);
    for (uint32_t i = 0; i < v.j.traffic.life->posts.size(); ++i) {
        const Post& p = v.j.traffic.life->posts[i];
        if (p.keeps_away <= 0) continue;
        const float was = v.hit;
        docking_ends(v.j), v.run(10);
        CHECK(v.hit == was, "out again, before %s: struck %.3f", p.name.c_str(), static_cast<double>(v.hit - was));
        const std::string no = docking_asks(v.j, i);
        CHECK(no.empty(), "%s: %s", p.name.c_str(), no.c_str());
        if (!no.empty()) continue;
        Ship& me = *world_find(v.j.fight.world, v.j.fight.player);
        me.place = v.j.system.places[0].place + v.j.docking.way[0] + v.j.docking.out * 900.0, me.speed = {}, me.rest = {};
        docking_automatic(v.j);
        double took = 0;
        for (; took < 200 && v.j.docking.state != Docking::State::Docked; took += 1) v.run(1);
        v.run(2);
        std::printf("  %-8s in after %3.0f s, struck %.3f\n", p.name.c_str(), took, static_cast<double>(v.hit - was));
        CHECK(v.j.docking.state == Docking::State::Docked && v.hit == was, "%s", p.name.c_str());
    }
}

// The heavy one: its gun has a row and no price, and nothing else comes into it; its lasers can be exchanged. Saved and read again it is the same.
void shrike()
{
    Visit v;
    v.j.purse.credits = 60000;
    v.hall(Bay::Ships), v.hand({.offer = kShrike}), v.hand({.takes = true}), v.hand({.takes = true});
    CHECK(v.me()->kind == ShipKind::Shrike && v.me()->arms == arms_built(ShipKind::Shrike) && std::abs(v.j.purse.credits - 24000) < 1e-6, "his, and he sits in it: %.0f", v.j.purse.credits);
    v.hand({.backs = true}), v.hand({.bay = static_cast<int>(Bay::Gun)}), v.hand({.enters = true});
    const WorkshopSeen seen = workshop_seen(v.j);
    CHECK(seen.offers.size() == 1 && seen.title == "Heavy gun" && seen.offers[0].value == "built in" && seen.button.empty() && !seen.aims && seen.bars.size() == 7, "%zu, %s", seen.offers.size(), seen.title.c_str());
    for (const WorkshopHand& h : {WorkshopHand{.takes = true}, WorkshopHand{.turns = true}, WorkshopHand{.moves = 1}, WorkshopHand{.offer = 2}}) v.hand(h);
    v.run(4);
    CHECK(v.me()->arms == arms_built(ShipKind::Shrike) && v.j.workshop.shown == v.j.purse.arms && v.j.workshop.out[1] == 1 && std::abs(v.j.purse.credits - 24000) < 1e-6, "and stays as it is");
    v.hand({.bay = static_cast<int>(Bay::Laser)}), v.hand({.enters = true}), v.hand({.offer = 1}), v.hand({.takes = true});
    CHECK(v.me()->arms.guns[0].gun == Gun::Pulse && v.me()->arms.guns[2].gun == Gun::Pulse && v.me()->arms.guns[1].gun == Gun::Bow, "another pair of lasers");
    // The fast one has two guns of each kind, and each pair is one choice.
    Visit w;
    w.j.purse.credits = 90000;
    w.hall(Bay::Ships), w.hand({.offer = kGyrfalcon}), w.hand({.takes = true}), w.hand({.takes = true});
    w.hand({.backs = true}), w.hand({.bay = static_cast<int>(Bay::Gun)}), w.hand({.enters = true}), w.hand({.offer = 1}), w.hand({.takes = true});
    const Arms& has = w.me()->arms;
    CHECK(w.me()->kind == ShipKind::Gyrfalcon && has.guns[1].gun == Gun::Scatter && has.guns[3] == has.guns[1] && has.guns[2] == has.guns[0] && has.guns[1].size == 1 && w.me()->missiles == 4, "two scatter guns for one price: %.0f left", w.j.purse.credits);
    // The slow one: two large lasers, a large gun on its roof that follows the pointer, and six missiles.
    Visit b;
    b.j.purse.credits = 100000;
    b.hall(Bay::Ships), b.hand({.offer = kBuzzard}), b.hand({.takes = true}), b.hand({.takes = true});
    const Arms& built = b.me()->arms;
    CHECK(b.me()->kind == ShipKind::Buzzard && built.guns[0].size == 2 && built.guns[2] == built.guns[0] && built.guns[1].size == 2 && !built.guns[1].fixed && b.me()->missiles == 6 && std::abs(b.j.purse.credits - 58000) < 1e-6, "his: %.0f left", b.j.purse.credits);
    b.hand({.backs = true}), b.hand({.bay = static_cast<int>(Bay::Gun)}), b.hand({.enters = true}), b.hand({.offer = 2}), b.hand({.takes = true});
    CHECK(b.me()->arms.guns[1].gun == Gun::Rail && b.me()->arms.guns[1].size == 2, "another gun on its roof");
}

// The smallest one. Nobody sells it, so only who has it finds it in the list, on top; and as it has no hatch for missiles, the workshop never comes to one.
void gnat()
{
    const auto row = [](const WorkshopSeen& seen, const char* name) { return static_cast<int>(std::ranges::find(seen.offers, name, &WorkshopRow::title) - seen.offers.begin()); };
    Visit v;
    v.hall(Bay::Ships);
    const WorkshopSeen sold = workshop_seen(v.j);
    CHECK(row(sold, "Gnat") == static_cast<int>(sold.offers.size()) && row(sold, "Petrel") == kGnat, "%zu rows for somebody who has none", sold.offers.size());
    Visit w;
    w.j.purse.parked[kGnat] = {.his = true, .arms = arms_built(ShipKind::GnatOwn)}, fighter_takes(w.j.purse, kGnat), fight_boards(w.j.fight, ShipKind::GnatOwn);
    w.hall(Bay::Ships);
    const WorkshopSeen seen = workshop_seen(w.j);
    CHECK(seen.title == "Gnat" && row(seen, "Gnat") == 0 && row(seen, "Sparrow") == 1 && row(seen, "Petrel") == kGnat + 1 && seen.offers[0].his && seen.ability == "Kick" && w.j.workshop.offer == 0 && w.j.workshop.ship == ShipKind::GnatOwn, "his own: %s", seen.title.c_str());
    w.hand({.bay = static_cast<int>(Bay::Laser)});
    CHECK(workshop_seen(w.j).places.size() == std::size(kFitted) - 2, "%zu places", workshop_seen(w.j).places.size());
    for (const int way : {1, -1})
        for (size_t i = 0; i < 2 * std::size(kFitted); ++i) {
            w.hand({.moves = way});
            const int bay = w.j.workshop.bay;
            CHECK(bay != static_cast<int>(Bay::Missiles) && bay != static_cast<int>(Bay::Racks), "at %s", kBayNames[bay]);
        }
    w.hand({.bay = static_cast<int>(Bay::Missiles)});
    CHECK(w.j.workshop.bay != static_cast<int>(Bay::Missiles), "nor by its name");
    w.j.purse.credits = 9000, w.hand({.bay = static_cast<int>(Bay::Gun)}), w.hand({.enters = true}), w.hand({.offer = 1}), w.hand({.takes = true});
    CHECK(w.me()->arms.guns[1].gun == Gun::Scatter && w.me()->missiles == 0, "another gun, and still no missiles");
    w.hand({.bay = static_cast<int>(Bay::Hold)}), w.hand({.enters = true}), w.hand({.offer = 1}), w.hand({.takes = true});
    CHECK(hold_room(w.j.purse) == 3, "%.0f t", hold_room(w.j.purse));
    // Into the Sparrow, which was his first, and back; and the next evening all of it is there again.
    w.hand({.bay = static_cast<int>(Bay::Ships)}), w.hand({.offer = 1}), w.hand({.takes = true});
    CHECK(w.me()->kind == ShipKind::Sparrow && owns(w.j.purse, kGnat), "the other one waits");
    w.hand({.offer = 0}), w.hand({.takes = true});
    CHECK(w.me()->kind == ShipKind::GnatOwn && w.me()->arms.guns[1].gun == Gun::Scatter, "with its scatter gun");
}

// What a career looks like in the hall: a Gnat, and a Sparrow that costs 6,000. Nobody gets it for less, and lost is never more than what was in the ship.
void begins()
{
    Visit v;
    save_continues(career_begins({}), v.j);
    v.j.raid.next = 1e9, v.j.purse.credits = 5900;
    v.hall(Bay::Ships), v.hand({.offer = 1});
    WorkshopSeen seen = workshop_seen(v.j);
    CHECK(seen.title == "Sparrow" && !seen.offers[1].his && seen.offers[1].value == "6,000" && seen.needs.starts_with("You need 100 more") && seen.advice.empty() && seen.than == "your Gnat", "%s: %s", seen.title.c_str(), seen.needs.c_str());
    CHECK(seen.bars[0].better == 1 && seen.bars[1].better == 1 && seen.bars[2].better == 1 && seen.bars[3].better == -1, "it hits harder, stands more, and turns slower");
    v.hand({.takes = true});
    CHECK(!owns(v.j.purse, 0), "not for 5,900");
    v.j.purse.credits = 6100, v.hand({.takes = true}), v.hand({.takes = true});
    CHECK(owns(v.j.purse, 0) && owns(v.j.purse, kFirstShip) && v.me()->kind == ShipKind::Sparrow && v.me()->missiles == 2 && std::abs(v.j.purse.credits - 100) < 1e-6, "%.0f left, %u missiles", v.j.purse.credits, v.me()->missiles);
    // What the workshop says to somebody with 300 credits: nothing is for him but what is free, and it says so; and what he had better save for.
    Visit first;
    save_continues(career_begins({}), first.j);
    first.j.raid.next = 1e9, first.j.purse.credits = 300;
    first.hall(Bay::Laser);
    first.hand({.enters = true});
    CHECK(workshop_seen(first.j).advice.find("costs nothing") != std::string::npos, "'%s'", workshop_seen(first.j).advice.c_str());
    first.hand({.turns = true});
    CHECK(workshop_seen(first.j).button == "Swap it" && workshop_seen(first.j).advice.empty(), "'%s'", workshop_seen(first.j).button.c_str());
    first.hand({.takes = true});
    CHECK(first.j.purse.arms.guns[0].fixed && first.j.purse.credits == 300, "and it costs nothing");
    first.hand({.backs = true}), first.hand({.bay = static_cast<int>(Bay::Ready)}), first.hand({.enters = true});
    seen = workshop_seen(first.j);
    CHECK(seen.button.empty() && seen.advice.find("Sparrow costs 6,000") != std::string::npos && std::ranges::none_of(seen.bars, [](const WorkshopBar& b) { return b.name.find("issile") != std::string::npos; }) && seen.text.find("eekers") == std::string::npos, "'%s' '%s'", seen.advice.c_str(), seen.text.c_str());
    first.j.purse.credits = 3300, first.run(0.1);
    CHECK(workshop_seen(first.j).advice.starts_with("Begin with one step for the shield generator"), "'%s'", workshop_seen(first.j).advice.c_str());
    first.hand({.backs = true}), first.hand({.backs = true});
    CHECK(workshop_seen(first.j).cards.size() == 3 && workshop_seen(first.j).cards[1].says == "the next one: 6,000", "the card");
    // Lost with next to nothing, and with a debt: the next one stands there, and nobody asks for anything.
    for (const double has : {0.0, 140.0, 5000.0}) {
        Visit w;
        save_continues(career_begins({}), w.j);
        w.j.purse.credits = has, w.j.purse.hold[2] = 2;
        const double owes = w.j.purse.owes;
        purse_lost(w.j.purse);
        CHECK(w.j.purse.credits == std::max(has, 300.0) && w.j.purse.owes == owes && flown_kind(w.j.purse) == ShipKind::GnatOwn && w.j.purse.fuel == tank_room(w.j.purse) && hold_used(w.j.purse) == 0, "with %.0f he has %.0f and owes %.0f", has, w.j.purse.credits, w.j.purse.owes);
    }
}

void lost()
{
    Purse p;
    p.credits = 5000, p.hold[1] = 4, p.parked[kHarrier] = {.his = true, .arms = arms_built(ShipKind::Harrier)};
    fighter_takes(p, kHarrier), p.racks = 1;
    purse_lost(p);
    CHECK(p.credits == 3900 && p.owes == 0 && p.fighter == kHarrier && p.racks == 1 && p.hold[1] == 0 && p.fuel == 5, "a twentieth, the cargo, and the ship is there again: %.0f", p.credits);
    p.credits = 700, purse_lost(p);
    CHECK(p.credits == 300 && p.owes == 700, "what he cannot pay he owes: %.0f, %.0f", p.credits, p.owes);
    Purse first;
    first.credits = 400, purse_lost(first);
    CHECK(first.credits == 300 && first.owes == 0, "nobody gets into debt for his first ship");
}

// The fight with which one tries it: in a Harrier, whoever owns none.
void tried()
{
    Visit v;
    v.hall(Bay::Practice);
    const auto which = kTheNight + 1;
    v.hand({.offer = which});
    CHECK(workshop_seen(v.j).offers[static_cast<size_t>(which)].title == "Harrier", "it has a row");
    v.hand({.takes = true}, 3);
    CHECK(practises(v.j) && v.me()->kind == ShipKind::Harrier && v.me()->arms == arms_built(ShipKind::Harrier) && v.me()->missiles == 4 && fight_enemies(v.j.fight) == 3, "out there in one");
    v.run(kStep, {.ability = true});
    CHECK(uses(*v.me(), Ability::SnapTurn), "with all that it can do");
    v.j.hand.hails = true, v.run(0.2);
    CHECK(!practises(v.j) && v.me()->kind == ShipKind::Sparrow && !owns(v.j.purse, kHarrier) && v.j.purse.fighter == 0, "and afterwards all is as it was");
}

}   // namespace

int main()
{
    if (const std::string no = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning) + hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls) + system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !no.empty()) return std::printf("%s\n", no.c_str()), 1;
    begins(), bought(), lost(), shrike(), tried(), every_station(kHarrier), every_station(kGyrfalcon), every_station(kShrike), every_station(kBuzzard), gnat(), every_station(kGnat);
    return all_checked("the climb");
}
