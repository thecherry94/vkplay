// The hall in which work is done on his ship: hatches that are never cut short, and money that goes only when he says so.
#include "check.h"
#include "game/journey.h"
#include "game/life/about.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

Tuning g_tuning;
System g_system;

struct Visit {
    Journey j;
    std::vector<Event> events;
    double worst_jump = 0;              // of a hatch in one step
    int exchanged = 0;                  // how often something else lay in a hatch than a step before,
    bool seen_exchange = false;         // and whether one could have seen that
    Visit() : j(journey_begin(3, g_system, g_tuning, false, 0))
    {
        journey_at(j, 0, place_things(g_system, 0, 3));
        j.raid.next = 1e9, j.caught = 0, j.wingman = 0, j.fight.pilots.clear();
        std::erase_if(j.fight.world.ships, [&](const Ship& s) { return s.id != j.fight.player; });
        run(0.05);
    }
    void run(double seconds)
    {
        for (int i = 0; i < static_cast<int>(std::lround(seconds / kStep)); ++i) {
            const Workshop before = j.workshop;
            events.clear(), (void)journey_step(j, {}, false, events);
            for (size_t s = 0; s < 3 && in_workshop(before) && in_workshop(j.workshop); ++s) {
                worst_jump = std::max(worst_jump, static_cast<double>(std::abs(before.out[s] - j.workshop.out[s])));
                if (arm_in(before.shown, s) != arm_in(j.workshop.shown, s)) ++exchanged, seen_exchange |= before.out[s] > 0 || j.workshop.out[s] > 0;
            }
        }
    }
    void lands(const char* name)
    {
        docking_ends(j), run(kStep);
        const auto& posts = j.traffic.life->posts;
        const std::string no = docking_asks(j, static_cast<uint32_t>(std::ranges::find(posts, name, &Post::name) - posts.begin()));
        CHECK(no.empty(), "%s", no.c_str());
        j.docking.state = Docking::State::Settles, j.docking.since = 10, j.docking.from = j.docking.way.back();
        run(6);
        CHECK(j.docking.state == Docking::State::Docked, "he is there");
    }
    void hand(WorkshopHand h, double then = 0) { j.workshop_hand = h, run(kStep + then); }
    const Ship& me() { return *world_find(j.fight.world, j.fight.player); }
    glm::dvec3 middle() { return me().place - (j.system.places[j.traffic.place].place + j.docking.way.back()); }
};

void there_and_back()
{
    Visit v;
    v.lands("Dipper");
    v.hand({.opens = true}, 1);
    CHECK(!in_workshop(v.j.workshop), "a small station has none");
    v.lands("Kestrel");
    CHECK(workshop_here(v.j) && glm::length(v.middle()) < 1e-6, "he rests on the pad");
    v.hand({.opens = true});
    CHECK(v.j.workshop.state == Workshop::State::Sinks, "down");
    // Smoothly, but for the moment in the dark.
    double fastest = 0;
    glm::dvec3 last = v.middle();
    for (int i = 0; i < 700; ++i) {
        v.run(kStep);
        const double way = glm::distance(v.middle(), last);
        if (workshop_dark(v.j.workshop) < 0.98f) fastest = std::max(fastest, way / kStep);
        last = v.middle();
    }
    CHECK(v.j.workshop.state == Workshop::State::There && std::abs(glm::length(v.middle()) - kBelow) < 1e-3, "%.1f m below", glm::length(v.middle()));
    CHECK(fastest < 9, "%.1f m/s where one sees it", fastest);
    CHECK(workshop_dark(v.j.workshop) == 0, "light");
    v.hand({.moves = 1}, 3), v.hand({.backs = true});
    CHECK(v.j.workshop.state == Workshop::State::Rises, "up again");
    v.run(kSinks + 1);
    CHECK(!in_workshop(v.j.workshop) && glm::length(v.middle()) < 1e-6 && v.j.docking.state == Docking::State::Docked, "back on the pad, and still docked");
    CHECK(v.j.workshop.out[1] == 0, "all is closed");
}

void exchange()
{
    Visit v;
    v.lands("Kestrel");
    v.j.purse.credits = 20000;
    v.hand({.opens = true}, kSinks + kComesDown + 0.1);
    CHECK(room_of(v.j.workshop.bay) == ShopRoom::Home && v.j.workshop.out[0] == 0, "first he is asked which room");
    v.hand({.takes = true}, kFolds + 0.1);
    CHECK(room_of(v.j.workshop.bay) == ShopRoom::Fit && v.j.workshop.out[0] == 1 && v.j.workshop.out[1] == 0 && v.j.workshop.out[2] == 0, "the first hatch opens, the others do not");
    v.hand({.moves = 1}, kFolds + 0.1);
    CHECK(v.j.workshop.bay == 1 && v.j.workshop.out[0] == 0 && v.j.workshop.out[1] == 1, "from the lasers to the gun");
    // Into the list: his own is chosen, and nothing moves. The next: in, a moment, out.
    v.hand({.enters = true}, 0.5);
    CHECK(v.j.workshop.inside && v.j.workshop.offer == 0 && v.j.workshop.out[1] == 1, "his own");
    v.hand({.turns = true}, 2 * kFolds + 1);
    CHECK(v.j.workshop.by_hand && v.exchanged == 0 && workshop_seen(v.j).by_hand && !v.j.purse.arms.guns[1].fixed, "the same gun in a mount that he aims himself, to look at");
    v.hand({.turns = true}, 2 * kFolds + 1);
    v.hand({.offer = 1}, 0.5);
    CHECK(v.j.workshop.out[1] < 0.7f && v.j.workshop.shown.guns[1].gun == Gun::Autocannon, "it goes in first");
    v.run(2 * kFolds + kExchanges);
    CHECK(v.j.workshop.out[1] == 1 && v.j.workshop.shown.guns[1].gun == Gun::Scatter && v.exchanged == 1, "and the other comes out");
    CHECK(v.j.purse.arms.guns[1].gun == Gun::Autocannon && v.j.purse.credits == 20000 && v.me().arms.guns[1].gun == Gun::Autocannon, "it is not his yet");
    // Quick fingers: all of them, back and forth, in the middle of it.
    for (int i = 0; i < 40; ++i) v.hand({.moves = i % 3 == 0 ? -1 : 1}, 0.13 * (i % 7));
    v.run(4);
    CHECK(!v.seen_exchange && v.worst_jump < 1.01 * kStep / kFolds, "never while it can be seen; %.4f in a step at most", v.worst_jump);
    v.hand({.offer = 2}, 4);
    CHECK(v.j.workshop.shown.guns[1].gun == Gun::Rail && v.j.workshop.out[1] == 1, "the rail gun");
    // Away without paying: his own comes back.
    v.hand({.backs = true}, 4);
    CHECK(!v.j.workshop.inside && v.j.workshop.shown.guns[1].gun == Gun::Autocannon && v.j.workshop.out[1] == 1 && v.j.purse.credits == 20000, "his own again");
    // And now for money.
    v.hand({.enters = true}), v.hand({.offer = 2}, 4), v.hand({.takes = true}, 1);
    CHECK(v.j.purse.arms.guns[1].gun == Gun::Rail && v.me().arms.guns[1].gun == Gun::Rail && std::abs(v.j.purse.credits - (20000 - 8600 + 700)) < 1e-6, "%.0f credits left", v.j.purse.credits);
    v.hand({.takes = true});
    CHECK(std::abs(v.j.purse.credits - 12100) < 1e-6, "once");
    // The same one in a fixed mount is cheaper, and he is paid back a part of the other.
    v.hand({.turns = true}, 4), v.hand({.takes = true}, 1);
    CHECK(v.j.purse.arms.guns[1].fixed && v.j.purse.arms.guns[1].gun == Gun::Rail && std::abs(v.j.purse.credits - (12100 - 0.7 * 8600 + 0.7 * 8600)) < 1e-6, "%.0f credits left", v.j.purse.credits);
    // What fires it: left, right, both, nothing, and round again, for each set by itself, and it is in his ship at once.
    v.hand({.bay = static_cast<int>(Bay::Triggers)}), v.hand({.enters = true}), v.hand({.offer = 3});
    const uint8_t before = v.j.purse.arms.guns[1].groups;
    CHECK((before >> 2 & 3) == 2 && workshop_seen(v.j).offers[3].value == "right button", "%s", workshop_seen(v.j).offers[3].value.c_str());
    for (const char* is : {"both buttons", "nothing", "left button", "right button"}) {
        v.hand({.takes = true});
        CHECK(workshop_seen(v.j).offers[3].value == is && v.me().arms == v.j.purse.arms && (v.j.purse.arms.guns[1].groups & ~(3 << 2)) == (before & ~(3 << 2)), "%s", is);
    }
    CHECK(v.j.purse.arms.guns[1].groups == before && std::abs(v.j.purse.credits - 12100) < 1e-6 && v.j.workshop.shown.guns[1].gun == Gun::Rail, "that costs nothing");
    v.hand({.backs = true}), v.hand({.bay = 1}, 3);
    CHECK(!v.seen_exchange && v.worst_jump < 1.01 * kStep / kFolds, "still never");
}

void other_places()
{
    Visit v;
    v.lands("Kestrel");
    v.j.purse.credits = 9000;
    v.hand({.opens = true}, kSinks + kComesDown + 0.1);
    v.hand({.bay = static_cast<int>(Bay::Shields)}, 2);
    CHECK(v.j.workshop.out[0] == 0, "no hatch is open there");
    v.hand({.enters = true});
    CHECK(v.j.workshop.offer == 0 && workshop_seen(v.j).offers[0].title == "As built" && workshop_seen(v.j).offers[0].his, "it begins with what is there");
    v.hand({.offer = 2}), v.hand({.takes = true});
    CHECK(v.j.purse.coils == 0 && !v.j.workshop.good && workshop_seen(v.j).needs == "You need 2,400 more", "both steps at once cost 11,400: '%s'", workshop_seen(v.j).needs.c_str());
    v.hand({.offer = 1}), v.hand({.takes = true});
    CHECK(v.j.purse.coils == 1 && v.j.purse.credits == 9000 - 3200 && v.me().fitted.coils == kCoils, "coils");
    v.hand({.offer = 2}), v.hand({.takes = true});
    CHECK(v.j.purse.coils == 1 && !v.j.workshop.good, "the second is too dear");
    v.hand({.offer = 0});
    CHECK(workshop_seen(v.j).button == "Take out, get 2,240", "'%s'", workshop_seen(v.j).button.c_str());
    v.hand({.takes = true});
    CHECK(v.j.purse.coils == 0 && v.j.purse.credits == 9000 - 3200 + 2240 && v.me().fitted == Fitted{}, "out again, for seven tenths of the price: %.0f", v.j.purse.credits);
    v.hand({.backs = true}), v.hand({.bay = static_cast<int>(Bay::Racks)}), v.hand({.enters = true}), v.hand({.offer = 1}), v.hand({.takes = true});
    CHECK(v.j.purse.racks == 1 && v.me().missiles == static_cast<uint32_t>(g_tuning.ships[static_cast<size_t>(ShipKind::Sparrow)].missiles) + 2, "%u missiles", v.me().missiles);
    // What is said on the screen fits what is so, for every place and every row.
    for (int bay = 0; bay < kBays; ++bay) {
        v.hand({.bay = bay});
        if (!v.j.workshop.inside) v.hand({.enters = true});
        const size_t many = is_hatch(bay) ? 3 : bay == static_cast<int>(Bay::Triggers) ? 6 : bay == static_cast<int>(Bay::Practice) ? static_cast<size_t>(practice_many(v.j.purse)) : bay == static_cast<int>(Bay::Ships) ? kOwnShips : 3;      // of his six one is not for sale, and the corvette comes last
        for (const bool turned : {false, true}) {
            if (turned) v.hand({.turns = true});
            for (size_t row = 0; row < many; ++row) {
                v.hand({.offer = static_cast<int>(row)});
                const WorkshopSeen seen = workshop_seen(v.j);
                CHECK(v.j.workshop.bay == bay && v.j.workshop.offer == static_cast<int>(row) && seen.offers.size() == many && !seen.title.empty() && !seen.text.empty() && seen.cards.empty(), "%s, row %zu of %zu", kBayNames[bay], row, seen.offers.size());
                CHECK((room_of(bay) == ShopRoom::Fit) == !seen.places.empty() && seen.aims == (bay < 2), "each room shows only its own list");
                for (const WorkshopRow& place : seen.places) CHECK(room_of(place.bay) == ShopRoom::Fit, "'%s' is no part of a ship", place.title.c_str());
                for (const WorkshopBar& b : seen.bars) {
                    CHECK(!b.value.empty(), "%s", b.name.c_str());
                    CHECK(b.better == 0 || !b.says.empty(), "%s: better or worse, and by how much", b.name.c_str());
                }
                if (row < seen.offers.size()) CHECK(seen.button.empty() || (!seen.offers[row].his && !seen.offers[row].dear), "a button only where it does something");
                CHECK(seen.button.empty() != seen.needs.empty(), "either a button or in words why there is none: '%s', '%s'", seen.button.c_str(), seen.needs.c_str());
                for (const WorkshopBar& b : seen.bars) CHECK(b.by >= 0 && b.by <= 1 && (b.better == 0 || (b.by > 0 && !seen.than.empty())), "%s: %.2f against '%s'", b.name.c_str(), static_cast<double>(b.by), seen.than.c_str());
            }
        }
    }
    // A lance reaches farther than a beam, and it takes more energy: the first is good, the second is not.
    v.hand({.bay = 0}), v.hand({.offer = 1});
    if (v.j.workshop.by_hand) v.hand({.turns = true});
    for (const WorkshopBar& b : workshop_seen(v.j).bars) if (b.name == "Range") CHECK(b.better == 1 && b.says == "53 % more", "a pulse laser reaches %s", b.says.c_str());
    // The ship as a whole stands there whatever he looks at, each place for a weapon says how large it is, and each trigger which buttons fire it.
    const WorkshopSeen seen = workshop_seen(v.j);
    const ShipNumbers& sparrow = g_tuning.ships[static_cast<size_t>(ShipKind::Sparrow)];
    CHECK(seen.ship == "Sparrow" && seen.whole.size() == 4 && seen.whole[0].name == "Shield" && seen.whole[0].value == thousands(static_cast<double>(sparrow.shield)), "%zu numbers of a %s", seen.whole.size(), seen.ship.c_str());
    const auto place = [&](Bay bay) { return *std::ranges::find(seen.places, static_cast<int>(bay), &WorkshopRow::bay); };
    CHECK(place(Bay::Laser).size == 1 && place(Bay::Gun).size == 1 && place(Bay::Missiles).size == 0, "sizes %d, %d", place(Bay::Laser).size, place(Bay::Gun).size);
    v.hand({.bay = static_cast<int>(Bay::Triggers)});
    for (const WorkshopRow& row : workshop_seen(v.j).offers) CHECK((row.buttons == 1) == (row.value == "left button") && (row.buttons == 2) == (row.value == "right button") && (row.buttons == 3) == (row.value == "both buttons"), "%d is %s", row.buttons, row.value.c_str());
    // Each heading over the fights stands over its own: the ships that one can try, and what comes for a corvette.
    for (const bool corvette : {false, true}) {
        v.j.purse.corvette = corvette;
        v.hand({.bay = static_cast<int>(Bay::Practice)});
        std::string group;
        const std::vector<WorkshopRow> fights = workshop_seen(v.j).offers;
        for (size_t i = 0; i < fights.size(); ++i) {
            if (!fights[i].group.empty()) group = fights[i].group;
            const PracticeFoes& foes = practice_foes(static_cast<int>(i));
            CHECK((group == "In your Petrel") == (foes.in == ShipKind::Petrel) && (group == "Try another ship") == (foes.in != ShipKind::Petrel && foes.in != ShipKind::Fighter), "'%s' stands below '%s'", foes.name, group.c_str());
        }
        for (const WorkshopRow& row : fights) CHECK(row.of == 5 ? row.level >= 1 && row.level <= 5 : row.title == "The first night", "%s: %d of %d", row.title.c_str(), row.level, row.of);
    }
    v.j.purse.corvette = false;
    // A swarm falls for fewer flares than seekers do. That is less, and it is better.
    v.hand({.bay = static_cast<int>(Bay::Missiles)}), v.hand({.offer = 1});
    for (const WorkshopBar& b : workshop_seen(v.j).bars) if (b.name == "Fooled by flares") CHECK(b.better == 1 && b.says == "66 % less", "a swarm is fooled %s", b.says.c_str());
    // The way back is the same everywhere: out of the list, out of the room, up.
    for (int card = 0; card < 3; ++card) {
        while (room_of(v.j.workshop.bay) != ShopRoom::Home) v.hand({.backs = true});
        CHECK(workshop_seen(v.j).cards.size() == 3 && workshop_seen(v.j).places.empty(), "three rooms");
        v.hand({.card = card});
        CHECK(static_cast<int>(room_of(v.j.workshop.bay)) == card + 1 && v.j.workshop.inside == (card > 0), "room %d", card);
        if (card == 0) v.hand({.enters = true}), v.hand({.backs = true}), (void)0;
        if (card == 0) CHECK(workshop_seen(v.j).places[0].bay == static_cast<int>(Bay::Ready) && workshop_seen(v.j).limits.size() == 3, "what is ready-made stands at the top, and the three limits are always there");
        v.hand({.backs = true});
        CHECK(room_of(v.j.workshop.bay) == ShopRoom::Home && v.j.workshop.state == Workshop::State::There, "back before the rooms");
    }
    v.hand({.backs = true});
    CHECK(v.j.workshop.state == Workshop::State::Rises, "and up");
    v.run(4), v.hand({.opens = true}, 1);
    // Off he flies in the middle of it all: nothing is left of the hall.
    contact_leaves(v.j);
    v.run(0.5);
    CHECK(!in_workshop(v.j.workshop), "gone");
}

// Energy and weight (test_fitting asks whether the rules are good ones; here somebody stands before the screen). He looks, is told why not, does what he is told, and has it.
void limits()
{
    Visit v;
    v.lands("Kestrel");
    v.j.purse.credits = 100000;
    const auto has = [&] { return load_of(g_tuning, outfit_of(v.j.purse)); };
    const auto looks = [&](Bay bay, int offer) { if (v.j.workshop.inside) v.hand({.backs = true}); v.hand({.bay = static_cast<int>(bay)}), v.hand({.enters = true}), v.hand({.offer = offer}, 3); return workshop_seen(v.j); };
    v.hand({.opens = true}, kSinks + kComesDown + 0.1);
    WorkshopSeen seen = looks(Bay::Laser, 2);
    CHECK(seen.limits[0].was == "17" && seen.limits[0].has == "21" && seen.limits[0].of == "of 26" && seen.limits[0].note == "5 left" && seen.limits[1].has == "26" && seen.limits[1].of == "of 36 t", "energy: %s, now %s, %s, %s", seen.limits[0].has.c_str(), seen.limits[0].was.c_str(), seen.limits[0].of.c_str(), seen.limits[0].note.c_str());
    CHECK(seen.limits[2].was == "4.0 s" && seen.limits[2].has == "4.6 s", "heat: %s, now %s", seen.limits[2].has.c_str(), seen.limits[2].was.c_str());
    CHECK(seen.changes == "Turns 2 % slower, guns recharge 4 % slower.", "'%s'", seen.changes.c_str());
    v.hand({.takes = true});
    looks(Bay::Shields, 2), v.hand({.takes = true});
    CHECK(v.j.purse.coils == 2 && has() == (FitLoad{25, 30}), "%d energy, %d t", has().energy, has().tonnes);
    seen = looks(Bay::Engines, 2);
    CHECK(seen.button.empty() && seen.needs == "Needs 2 more energy" && seen.offers[2].value == "no room" && seen.offers[2].dear && seen.limits[0].with > seen.limits[0].most && seen.limits[0].note == "2 too much", "'%s', '%s'", seen.needs.c_str(), seen.limits[0].note.c_str());
    CHECK(seen.advice.starts_with("To make room: one step less for the shield generator"), "'%s'", seen.advice.c_str());
    const double credits = v.j.purse.credits;
    v.hand({.takes = true});
    CHECK(v.j.purse.jets == 0 && v.j.purse.credits == credits && !v.j.workshop.good && v.j.workshop.says.starts_with("Needs 2 more energy. To make room: "), "and nobody gets it: '%s'", v.j.workshop.says.c_str());
    looks(Bay::Shields, 1), v.hand({.takes = true});
    CHECK(looks(Bay::Engines, 2).button == "Buy for 12,300", "he does what it says: '%s'", workshop_seen(v.j).button.c_str());
    v.hand({.takes = true});
    CHECK(v.j.purse.jets == 2 && v.me().burst_more == burst_more(v.j.purse) && v.me().fitted == fitted_of(g_tuning, ShipKind::Sparrow, outfit_of(v.j.purse)) && v.me().fitted.agile < 1, "and has it, in his ship as well");

    // All at once: for a price that is right to the credit, and the buttons stay as he likes them.
    v.j.purse.arms.guns[0].groups = kOnSecond, v.j.purse.hold[0] = 0;
    for (int i = 0; i < kReady; ++i) {
        v.j.purse.credits = 100000;
        seen = looks(Bay::Ready, i);
        CHECK(!seen.button.empty() && seen.limits[0].with <= seen.limits[0].most && seen.limits[1].with <= seen.limits[1].most && seen.bars.size() == 6, "%s: '%s', '%s'", seen.title.c_str(), seen.button.c_str(), seen.needs.c_str());
        const Outfit was = outfit_of(v.j.purse);
        v.hand({.takes = true}, 4);
        const Outfit is = outfit_of(v.j.purse), made = ready_outfit(g_tuning, ShipKind::Sparrow, static_cast<Ready>(i));
        CHECK(is.steps == made.steps && arm_in(is.arms, 0) == arm_in(made.arms, 0) && is.arms.missile == made.arms.missile && is.arms.guns[0].groups == kOnSecond, "%s", outfit_words(is).c_str());
        CHECK(std::abs(v.j.purse.credits - (100000 - outfit_costs(was, is))) < 1e-6, "%.0f credits left", v.j.purse.credits);
        for (size_t s = 0; s < 3; ++s) CHECK(arm_in(v.j.workshop.shown, s) == arm_in(is.arms, s), "and it lies in the hatches");
        CHECK(workshop_seen(v.j).needs == "In your ship" && workshop_seen(v.j).offers[static_cast<size_t>(i)].his, "his: '%s'", workshop_seen(v.j).needs.c_str());
    }
    outfit_put(v.j.purse, outfit_built(ShipKind::Sparrow)), v.j.purse.credits = 3300;
    seen = looks(Bay::Ready, 0);
    CHECK(seen.button.empty() && seen.needs.starts_with("You need ") && seen.advice == "Begin with one step for the shield generator: 3,200.", "'%s', '%s'", seen.needs.c_str(), seen.advice.c_str());
    // What is in the hold stays there, and so does the hold.
    Outfit trade = ready_outfit(g_tuning, ShipKind::Sparrow, Ready::Trade);
    outfit_put(v.j.purse, trade), v.j.purse.hold[0] = 18.5, v.j.purse.credits = 100000, v.run(0.1);
    seen = looks(Bay::Hold, 0);
    CHECK(seen.needs == "Sell 7 t first" && seen.button.empty(), "'%s'", seen.needs.c_str());
    v.hand({.takes = true});
    CHECK(v.j.purse.holds == 2 && hold_used(v.j.purse) <= hold_room(v.j.purse), "nothing falls out");

    // A pilot who has bought all there was, before there were limits: told at the door and inside, everything is his, nothing can be added, and everything can be taken out.
    v.j.purse.hold[0] = 0;
    Outfit all = outfit_built(ShipKind::Sparrow);
    arm_put(all.arms, 0, 2), arm_put(all.arms, 1, 2), all.arms.missile = Arms::Torpedo, all.steps = {2, 2, 2, 2, 1};
    outfit_put(v.j.purse, all), v.run(3);
    while (room_of(v.j.workshop.bay) != ShopRoom::Home) v.hand({.backs = true});
    CHECK(workshop_seen(v.j).cards[0].says == "too much in your ship", "'%s'", workshop_seen(v.j).cards[0].says.c_str());
    seen = looks(Bay::Engines, 2);
    std::printf("%s\n%s: %s\n", seen.warns.c_str(), seen.needs.c_str(), seen.advice.c_str());
    CHECK(seen.warns.starts_with("Too much in your ship: 7 energy and 21 t. It is all yours and it still flies") && seen.button.empty(), "'%s'", seen.warns.c_str());
    for (const Bay bay : {Bay::Shields, Bay::Tank, Bay::Hold, Bay::Racks}) {
        CHECK(!looks(bay, 0).button.empty(), "'%s'", workshop_seen(v.j).needs.c_str());
        v.hand({.takes = true});
    }
    CHECK(load_fits(g_tuning, ShipKind::Sparrow, outfit_of(v.j.purse)) == workshop_seen(v.j).warns.empty(), "%s", workshop_seen(v.j).warns.c_str());
}

}   // namespace

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    there_and_back(), exchange(), other_places(), limits();
    return all_checked("workshop");
}
