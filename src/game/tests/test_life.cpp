// The space around a large station, by itself: wares go round, nobody flies through a station, nobody jumps, and what is shot is missing.
#include "check.h"
#include "game/journey.h"
#include "game/life/life.h"
#include "game/sim/world.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>

namespace {

System g_system;
std::vector<Post> some_posts()
{
    static const RockGrid things = place_things(g_system, 0, 1);
    std::vector<Dock> digs = things.lives->posts.back().docks;
    return posts_around(g_system, 0, digs);
}

void goes_round()
{
    Life life = life_begin(some_posts(), kFleet, 7);
    const size_t many = life.craft.size();
    std::vector<double> least(kWares, 1e9);
    double works = 0;
    int looks = 0, flying = 0, idle = 0;
    const auto start = std::chrono::steady_clock::now();
    for (double t = 0; t < 4 * 3600; t += 30) {
        life_until(life, t);
        if (t < 1200) continue;
        ++looks;
        for (const Post& p : life.posts) if (p.kind == Post::Kind::Smelter || p.kind == Post::Kind::Farm || p.kind == Post::Kind::Depot || p.kind == Post::Kind::Habitat) works += p.works / 4;
        for (const Craft& c : life.craft) flying += c.order != Craft::Order::Waits, idle += c.order == Craft::Order::Waits;
    }
    const double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::printf("four hours with %zu craft: %llu trips, %.0f %% of them under way at any moment; posts work %.0f %% of the time; %.1f ms to calculate\n", many, static_cast<unsigned long long>(life.facts.trips), 100.0 * flying / (flying + idle), 100 * works / looks, took);
    for (size_t w = 0; w < kWares; ++w) std::printf("  %s: %.0f t carried\n", kWareNames[w], life.facts.carried[w]);
    for (const Post& p : life.posts) {
        std::printf("  %-9s works %3.0f %%:", p.name.c_str(), 100 * p.works);
        for (size_t w = 0; w < kWares; ++w) if (p.most[w] > 0) std::printf("  %s %.0f/%.0f", kWareNames[w], p.has[w], p.most[w]);
        std::printf("\n");
    }
    CHECK(works / looks > 0.6, "everybody gets what he needs, most of the time");
    CHECK(flying > 1.2 * idle, "most are under way");
    for (size_t w = 0; w < kWares; ++w) CHECK(life.facts.carried[w] > 300, "%s", kWareNames[w]);
    for (const Post& p : life.posts) for (size_t w = 0; w < kWares; ++w) CHECK(p.has[w] >= -1e-6 && p.has[w] <= p.most[w] + 400 && p.coming[w] >= -1e-6, "stores");

    // In one step or in many: the same.
    Life a = life_begin(some_posts(), kFleet, 3), b = a;
    life_until(a, 5000);
    for (double t = 0; t <= 5000; t += 1.0 / 3) life_until(b, t);
    life_until(b, 5000);
    CHECK(a.craft.size() == b.craft.size() && a.facts.trips == b.facts.trips && std::ranges::equal(a.craft, b.craft, [](const Craft& x, const Craft& y) { return x.id == y.id && x.arrives == y.arrives && x.to == y.to && x.tonnes == y.tonnes; }), "in one step or in many");
}

void nobody_jumps()
{
    Life life = life_begin(some_posts(), kFleet, 11);
    std::map<uint32_t, Flown> before;
    double far = 0, turns = 0, large = 0, closest = 1e9;
    std::vector<Station> stations = {station_at(g_system.places[0].place, kStationLooks)};
    for (const SmallStation& p : g_system.posts) stations.push_back(station_at(p.place, p.looks, p.shape, p.file));
    double deepest = 1e9;
    int through = 0, close = 0, looks = 0;
    constexpr double kLook = 1.0 / 30;
    for (double t = 0; t < 1500; t += kLook) {
        life_until(life, t);
        std::vector<glm::dvec3> there;
        for (const Craft& c : life.craft) {
            const Flown f = craft_at(life, c, t);
            const TradeNumbers& n = kTradeNumbers[static_cast<size_t>(c.trade)];
            if (const auto was = before.find(c.id); was != before.end()) {
                far = std::max(far, glm::distance(f.at, was->second.at) / kLook / n.speed);
                double& most = n.length > 100 ? large : turns;
                most = std::max(most, glm::degrees(2 * std::acos(std::min(1.0, std::abs(glm::dot(f.facing, was->second.facing))))) / kLook);
            }
            before[c.id] = f;
            if (!f.docked)
                for (const Station& s : stations) if (const double room = station_distance(s, g_system.places[0].place + f.at); room < 6) ++through, deepest = std::min(deepest, room);
            there.push_back(f.at);
        }
        if (static_cast<int>(t / kLook) % 90) continue;
        for (size_t i = 0; i < there.size(); ++i)
            for (size_t k = i + 1; k < there.size(); ++k) closest = std::min(closest, glm::distance(there[i], there[k])), close += glm::distance(there[i], there[k]) < 25, ++looks;
    }
    std::printf("nobody is faster than %.2f times his highest speed, no small one turns faster than %.0f degrees a second, no large one than %.0f; two are closer than 25 m in %.4f %% of all pairs\n", far, turns, large, 100.0 * close / looks);
    CHECK(far < 1.02 && turns < 200 && large < 45, "nobody jumps");
    CHECK(through == 0, "%d times somebody was in a station, %.0f m deep", through, deepest);
    CHECK(100.0 * close / looks < 0.02, "they keep apart");
}

void what_is_shot()
{
    Life life = life_begin(some_posts(), kFleet, 5);
    const auto is_loaded = [](const Craft& c) { return c.order == Craft::Order::Carries && c.trade == Trade::Freighter; };
    double t = 0;
    while (t < 3000 && std::ranges::none_of(life.craft, is_loaded)) life_until(life, t += 20);
    const auto loaded = std::ranges::find_if(life.craft, is_loaded);
    if (loaded == life.craft.end()) {
        CHECK(false, "no freighter ever has something in it");
        return;
    }
    const Craft was = *loaded;
    const double coming = life.posts[was.to].coming[static_cast<size_t>(was.ware)];
    const size_t many = life.craft.size();
    craft_lost(life, was.id);
    CHECK(!craft_find(life, was.id) && life.craft.size() == many - 1 && std::abs(life.posts[was.to].coming[static_cast<size_t>(was.ware)] - (coming - was.tonnes)) < 1e-6, "it and its load are missing");
    CHECK(craft_says(life, was).find(" t ") != std::string::npos, "%s", craft_says(life, was).c_str());
    life_until(life, t + 600);
    CHECK(life.craft.size() == many && life.missing.empty(), "after a while another one comes: %zu of %zu, %zu are missing", life.craft.size(), many, life.missing.size());
    // All who bring ore are shot, again and again: what is made of it runs out.
    Life poor = life_begin(some_posts(), kFleet, 5), rich = poor;
    double plates[2] = {};
    for (double t = 0; t < 4 * 3600; t += 20) {
        life_until(poor, t), life_until(rich, t);
        std::vector<uint32_t> hit;
        for (const Craft& c : poor.craft) if (c.ware == Ware::Ore && c.tonnes > 0) hit.push_back(c.id);
        for (const uint32_t id : hit) craft_lost(poor, id);
    }
    plates[0] = poor.facts.carried[static_cast<size_t>(Ware::Plates)], plates[1] = rich.facts.carried[static_cast<size_t>(Ware::Plates)];
    std::printf("without ore: %.0f t of plates are carried in four hours instead of %.0f\n", plates[0], plates[1]);
    CHECK(plates[0] < 0.5 * plates[1], "one feels that");
}

}   // namespace

// In the game: those near the player are ships, they are where the list says, and one that is shot is missing there.
void among_them()
{
    Tuning tuning;
    CHECK(tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", tuning).empty() && hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", tuning.hulls).empty(), "numbers and shapes");
    Journey j = journey_begin(3, g_system, tuning, false, 0);
    j.caught = 0;
    journey_at(j, 0, place_things(g_system, 0, 3));
    CHECK(j.traffic.life && j.fight.grid.others.size() == g_system.posts.size(), "somebody lives here");
    Ship& me = *world_find(j.fight.world, j.fight.player);
    me.place = g_system.places[0].place + j.traffic.life->posts[0].docks[3].at + glm::dvec3(0, 300, 0), me.speed = {};
    std::vector<Event> events;
    size_t most = 0;
    int hurt = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int step = 0; step < 120 * 60; ++step) {
        events.clear();
        (void)journey_step(j, {}, false, events);
        most = std::max(most, j.traffic.near.size());
        for (const Event& e : events) hurt += e.what == Event::What::HitHull || e.what == Event::What::HitRock;
        CHECK(world_find(j.fight.world, j.fight.player) != nullptr, "nobody runs into somebody who stands still");
    }
    const double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::printf("beside the port: up to %zu craft are near; %d knocks in a minute; a step takes %.3f ms\n", most, hurt, took / (120 * 60));
    CHECK(most > 12 && took / 7200 < 0.6, "there is something going on, and it can be calculated");
    // One of them is shot.
    const auto [craft, ship] = *j.traffic.near.begin();
    const size_t many = j.traffic.life->craft.size();
    world_find(j.fight.world, ship)->hull = 0;
    events.clear();
    (void)journey_step(j, {}, false, events), (void)journey_step(j, {}, false, events);
    CHECK(!craft_find(*j.traffic.life, craft) && j.traffic.life->craft.size() == many - 1 && std::ranges::any_of(events, [&](const Event& e) { return e.what == Event::What::ShipGone && e.ship == ship; }), "it is missing");
    // Away, and back: it has gone on.
    const double before = j.traffic.life->now;
    journey_at(j, {}, {});
    for (int i = 0; i < 1200; ++i) (void)journey_step(j, {}, false, events);
    CHECK(j.traffic.near.empty() && std::ranges::none_of(j.fight.world.ships, [](const Ship& s) { return on_rails(s.kind); }) && j.traffic.life->now > before + 9, "it goes on without him");
}

int main()
{
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    goes_round();
    nobody_jumps();
    what_is_shot();
    among_them();
    return all_checked("life");
}
