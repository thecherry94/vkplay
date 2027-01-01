// How ships end: at once, tumbling, in two or three parts, or cut by a great beam. Nothing jumps, everything bursts in the end, and to the rest of the fight the ship is gone at once.
#include "check.h"
#include "game/fight.h"
#include "game/sim/great.h"
#include "game/sim/weapons.h"
#include "game/sim/wrecks.h"
#include "numbers.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace {

Tuning g_tuning = committed_tuning();
const RockGrid g_nothing;

struct Scene {
    World world;
    std::vector<Event> events;
    double jumps = 0;                           // of a piece from one step to the next, more than it flies
    int bangs = 0;
    float largest = 0;
    void run(double seconds)
    {
        for (int i = 0; i < static_cast<int>(std::lround(seconds / kStep)); ++i) {
            std::map<uint32_t, std::pair<glm::dvec3, double>> was;
            for (const Wreck& w : world.wrecks) was[w.id] = {wreck_at(w), glm::length(w.speed) + glm::length(w.arm) * static_cast<double>(glm::length(w.spin))};
            events.clear(), wrecks_step(world, g_nothing, g_tuning, events);
            for (const Wreck& w : world.wrecks) if (was.contains(w.id)) jumps = std::max(jumps, glm::distance(wreck_at(w), was[w.id].first) - was[w.id].second * kStep);
            for (const Event& e : events) ++bangs, largest = std::max(largest, e.strength);
        }
    }
    int whole() const { return static_cast<int>(std::ranges::count(world.wrecks, true, &Wreck::whole)); }
    int groups() const { std::set<uint32_t> g; for (const Wreck& w : world.wrecks) if (w.fuse > 0) g.insert(w.group); return static_cast<int>(g.size()); }
};
Ship a_ship(ShipKind kind, uint8_t side)
{
    Ship s;
    s.id = 7, s.kind = kind, s.side = side, s.place = {1000, 200, -300}, s.speed = {0, 0, -150}, s.facing = glm::angleAxis(0.7, glm::normalize(glm::dvec3(0.2, 1, 0.1)));
    return s;
}

void each_way()
{
    for (const ShipKind kind : {ShipKind::Light, ShipKind::Heavy, ShipKind::Sparrow, ShipKind::Harrier, ShipKind::Lancer, ShipKind::Bulwark})
        for (uint64_t luck = 1; luck <= 12; ++luck) {
            {
                Scene s;
                s.world.chance = luck;
                ship_ends(s.world, a_ship(kind, 1), Ends::AtOnce, g_tuning, s.events);
                CHECK(s.world.wrecks.size() == 8 && s.whole() == 0 && s.events.size() == 1, "eight pieces at once");
            }
            Scene t;
            t.world.chance = luck;
            ship_ends(t.world, a_ship(kind, 1), Ends::Tumbles, g_tuning, t.events);
            CHECK(t.world.wrecks.size() == 1 && t.whole() == 1 && t.world.wrecks[0].fuse >= 1.4f && t.world.wrecks[0].fuse <= 3.2f, "whole, and dark");
            t.run(1.2);
            CHECK(t.whole() == 1 && glm::length(t.world.wrecks[0].spin) > 1.2f && t.bangs >= 2 && t.largest < 0.5f * t.world.wrecks[0].size, "it tumbles, and something in it bursts: %d", t.bangs);
            t.run(2.2);
            CHECK(t.whole() == 0 && t.world.wrecks.size() == 8 && t.largest > 25, "then all of it: %zu pieces, %.0f m", t.world.wrecks.size(), static_cast<double>(t.largest));
            CHECK(t.jumps < 0.02, "nothing jumps: %.3f m", t.jumps);

            Scene b;
            b.world.chance = luck;
            ship_ends(b.world, a_ship(kind, 1), Ends::Breaks, g_tuning, b.events);
            const int parts = b.world.wrecks[0].breaks;
            b.run(static_cast<double>(b.world.wrecks[0].fuse) + 2 * kStep);
            CHECK(b.whole() == 0 && b.groups() == parts && (parts == 2 || parts == 3) && b.world.wrecks.size() == 8, "in %d parts: %d, of %zu pieces", parts, b.groups(), b.world.wrecks.size());
            // Put together again they are the ship.
            b.run(3);
            CHECK(b.groups() == 0 && b.world.wrecks.size() == 8 && b.jumps < 0.02, "each of them bursts: %.3f m", b.jumps);
            b.run(60);
            CHECK(b.world.wrecks.empty(), "and nothing flies for ever");
        }
}

// At the moment when it breaks the eight pieces lie where they were in the ship.
void they_fit()
{
    Scene s;
    s.world.chance = 5;
    ship_ends(s.world, a_ship(ShipKind::Light, 1), Ends::Breaks, g_tuning, s.events);
    Wreck was = s.world.wrecks[0];
    while (s.whole()) was = s.world.wrecks[0], s.run(kStep);
    double worst = 0;
    for (const Wreck& w : s.world.wrecks) worst = std::max(worst, glm::distance(wreck_at(w), was.place + was.facing * glm::dvec3(g_tuning.hulls.pieces[1][w.shape])));
    CHECK(worst < 3, "%.2f m", worst);                // it has gone on for a step, at 150 m/s
}

// In a fight: gone at once for everybody, and of many ships some end in each way.
void by_chance()
{
    int at_once = 0, whole = 0, breaks = 0;
    for (uint64_t luck = 1; luck <= 300; ++luck) {
        World world;
        world.chance = luck;
        const uint32_t id = world_add(world, g_tuning, ShipKind::Light, kTheirs, {}).id;
        world_find(world, id)->hull = 0;
        std::vector<Event> events;
        world_step(world, g_nothing, g_tuning, {}, events);
        CHECK(!world_find(world, id) && std::ranges::count(events, Event::What::ShipGone, &Event::what) == 1, "gone, and told once");
        if (world.wrecks.size() > 1) ++at_once; else world.wrecks[0].breaks ? ++breaks : ++whole;
    }
    std::printf("of 300 raiders %d burst at once, %d tumble first, %d break\n", at_once, whole, breaks);
    CHECK(at_once > 25 && whole > 110 && breaks > 60, "some of each");
}

// A great beam: two halves, apart, which burst seconds later.
void cut_in_two()
{
    World world;
    const uint32_t black = world_add(world, g_tuning, ShipKind::Stranger, kTheirs, {0, 0, 3000}).id, mouth = world_add(world, g_tuning, ShipKind::GreatMouth, kTheirs, {}).id;
    world_find(world, mouth)->rides = black, world_find(world, mouth)->mount = {0, 0, -104};
    const uint32_t it = capital_add(world, g_tuning, ShipKind::Goshawk, kOurs, {}, glm::angleAxis(1.5707963, glm::dvec3(0, 1, 0)));
    GreatBeam beam{.mouth = mouth};
    (void)great_aims(beam, world, it);
    std::vector<Event> events;
    double broke = -1, apart = 0;
    size_t halves = 0;
    for (int i = 0; i < 120 * 30; ++i) {
        riders_stow(world, black);
        events.clear(), world_step(world, g_nothing, g_tuning, {}, events), great_step(beam, world, g_tuning, events);
        if (broke < 0 && !world.wrecks.empty()) broke = i * kStep;
        std::map<uint32_t, glm::dvec3> of;
        for (const Wreck& w : world.wrecks) if (w.kind == ShipKind::Goshawk && w.fuse > 0) { of[w.group] = w.place; CHECK(w.cut > 0 && std::abs(w.arm.z) < 60, "a glowing edge"); }
        halves = std::max(halves, of.size());
        if (of.size() == 2) apart = std::max(apart, glm::distance(of.begin()->second, std::next(of.begin())->second));
    }
    std::printf("the beam cuts a corvette after %.1f s; its halves come %.0f m apart before they burst\n", broke, apart);
    CHECK(broke > 0 && halves == 2 && apart > 90 && !world_find(world, it), "%zu halves", halves);
    CHECK(std::ranges::none_of(world.wrecks, [](const Wreck& w) { return w.fuse > 0; }), "and they have burst");
}

}   // namespace

int main()
{
    if (const std::string wrong = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !wrong.empty()) return std::printf("%s\n", wrong.c_str()), 1;
    each_way(), they_fit(), by_chance(), cut_in_two();
    return all_checked("how ships end");
}
