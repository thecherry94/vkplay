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
    v.hand({.enters = true}), v.hand({.offer = 1}), v.hand({.takes = true});
    CHECK(v.j.purse.coils == 0 && !v.j.workshop.good, "not the second before the first");
    v.hand({.offer = 0}), v.hand({.takes = true});
    CHECK(v.j.purse.coils == 1 && v.j.purse.credits == 9000 - 3200, "coils");
    v.hand({.offer = 1}), v.hand({.takes = true});
    CHECK(v.j.purse.coils == 1 && !v.j.workshop.good, "the second is too dear");
    v.hand({.backs = true}), v.hand({.bay = static_cast<int>(Bay::Racks)}), v.hand({.enters = true}), v.hand({.takes = true});
    CHECK(v.j.purse.racks == 1 && v.me().missiles == static_cast<uint32_t>(g_tuning.ships[static_cast<size_t>(ShipKind::Sparrow)].missiles) + 2, "%u missiles", v.me().missiles);
    // What is said on the screen fits what is so, for every place and every row.
    for (int bay = 0; bay < kBays; ++bay) {
        v.hand({.bay = bay});
        if (!v.j.workshop.inside) v.hand({.enters = true});
        const size_t many = is_hatch(bay) ? 3 : bay == static_cast<int>(Bay::Triggers) ? 6 : bay == static_cast<int>(Bay::Practice) ? static_cast<size_t>(practice_many(v.j.purse)) : bay == static_cast<int>(Bay::Ships) ? kOwnShips : 2;      // of his six one is not for sale, and the corvette comes last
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
    CHECK(seen.places[0].size == 1 && seen.places[1].size == 1 && seen.places[2].size == 0, "sizes %d, %d", seen.places[0].size, seen.places[1].size);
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

}   // namespace

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    there_and_back(), exchange(), other_places();
    return all_checked("workshop");
}
