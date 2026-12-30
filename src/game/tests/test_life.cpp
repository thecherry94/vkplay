// The space around a large station, by itself: wares go round, nobody flies through a station, nobody jumps, and what is shot is missing.
#include "check.h"
#include "game/chatter.h"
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
    Life life = life_begin(some_posts(), kFleet, 7, highway_around(some_posts()), beats_around(some_posts()));
    const size_t many = life.craft.size();
    std::vector<double> least(kWares, 1e9);
    double works = 0;
    int looks = 0, flying = 0, idle = 0;
    const auto start = std::chrono::steady_clock::now();
    for (double t = 0; t < 4 * 3600; t += 30) {
        life_until(life, t);
        if (t < 1200) continue;
        ++looks;
        for (const Post& p : life.posts) if (p.kind == Post::Kind::Smelter || p.kind == Post::Kind::Farm || p.kind == Post::Kind::Depot || p.kind == Post::Kind::Habitat) works += p.works / 5;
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
    Life a = life_begin(some_posts(), kFleet, 3, highway_around(some_posts()), beats_around(some_posts())), b = a;
    life_until(a, 5000);
    for (double t = 0; t <= 5000; t += 1.0 / 3) life_until(b, t);
    life_until(b, 5000);
    CHECK(a.craft.size() == b.craft.size() && a.facts.trips == b.facts.trips && std::ranges::equal(a.craft, b.craft, [](const Craft& x, const Craft& y) { return x.id == y.id && x.arrives == y.arrives && x.to == y.to && x.tonnes == y.tonnes; }), "in one step or in many");
}

void nobody_jumps()
{
    Life life = life_begin(some_posts(), kFleet, 11, highway_around(some_posts()), beats_around(some_posts()));
    std::map<uint32_t, Flown> before;
    double far = 0, turns = 0, large = 0, closest = 1e9;
    std::vector<Station> stations = {station_at(g_system.places[0].place, kStationLooks)};
    for (const SmallStation& p : g_system.posts) stations.push_back(station_at(p.place, p.looks, p.shape, p.file));
    double deepest = 1e9;
    int64_t carried = 0, all = 0;
    int through = 0, close = 0, looks = 0;
    constexpr double kLook = 1.0 / 30;
    for (double t = 0; t < 1500; t += kLook) {
        life_until(life, t);
        std::vector<glm::dvec3> there;
        for (const Craft& c : life.craft) {
            const Flown f = craft_at(life, c, t);
            const TradeNumbers& n = kTradeNumbers[static_cast<size_t>(c.trade)];
            const bool at_gate = f.docked && life.posts[c.order != Craft::Order::Waits && c.leaves < c.arrives ? c.from : c.to].kind == Post::Kind::Gate;
            if (const auto was = before.find(c.id); was != before.end() && !at_gate && !was->second.in_lane) {
                far = std::max(far, glm::distance(f.at, was->second.at) / kLook / (f.carried || was->second.carried ? kTubeSpeed : n.speed));
                double& most = n.length > 100 ? large : turns;
                most = std::max(most, glm::degrees(2 * std::acos(std::min(1.0, std::abs(glm::dot(f.facing, was->second.facing))))) / kLook);
            }
            before[c.id] = f;
            if (!f.docked)
                for (const Station& s : stations) if (const double room = station_distance(s, g_system.places[0].place + f.at); room < 4.5) {
                    if (++through < 6) { const glm::dvec3 own = glm::transpose(s.stands) * (g_system.places[0].place + f.at - s.place); std::printf("  %s (%s to %s) in %s at %.0f %.0f %.0f\n", c.name.c_str(), life.posts[c.from].name.c_str(), life.posts[c.to].name.c_str(), s.file.c_str(), own.x, own.y, own.z); }
                    deepest = std::min(deepest, room);
                }
            if (!f.carried && !at_gate) there.push_back(f.at);      // whoever is at a gate is somewhere else
            carried += f.carried, ++all;
        }
        if (static_cast<int>(t / kLook) % 90) continue;
        for (size_t i = 0; i < there.size(); ++i)
            for (size_t k = i + 1; k < there.size(); ++k) closest = std::min(closest, glm::distance(there[i], there[k])), close += glm::distance(there[i], there[k]) < 25, ++looks;
    }
    std::printf("nobody is faster than %.2f times his highest speed, no small one turns faster than %.0f degrees a second, no large one than %.0f; two are closer than 25 m in %.4f %% of all pairs\n", far, turns, large, 100.0 * close / looks);
    std::printf("%.0f %% of all craft are on the highway\n", 100.0 * static_cast<double>(carried) / static_cast<double>(all));
    CHECK(carried > all / 50, "it is used");
    CHECK(far < 1.02 && turns < 200 && large < 45, "nobody jumps");
    CHECK(through == 0, "%d times somebody was in a station, %.0f m deep", through, deepest);
    CHECK(100.0 * close / looks < 0.02, "they keep apart");
}

void what_is_shot()
{
    Life life = life_begin(some_posts(), kFleet, 5, highway_around(some_posts()), beats_around(some_posts()));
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
    Life poor = life_begin(some_posts(), kFleet, 5, highway_around(some_posts()), beats_around(some_posts())), rich = poor;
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

// The highway: round, clear of everything, gentle; it takes somebody in who flies into it, carries him round, and lets him out through its side.
void highway()
{
    const std::vector<Post> posts = some_posts();
    const Highway h = highway_around(posts);
    CHECK(h.there() && highway_past({}).there() == false, "there is one, and none without stations");
    const glm::dvec3 middle = g_system.places[0].place;
    const RockGrid things = place_things(g_system, 0, 1);
    for (const Tube& t : h.tubes) {
        double bends = 0, uneven = 0, room = 1e9, lane = 1e9, steep = 0;
        for (size_t i = 0; i < t.at.size(); ++i) {
            const double s = t.piece * static_cast<double>(i);
            bends = std::max(bends, glm::degrees(std::acos(std::min(1.0, glm::dot(tube_ahead(t, s), tube_ahead(t, s + kTubeSpeed / 10))))) * 10);
            uneven = std::max(uneven, std::abs(glm::distance(t.at[i], t.at[(i + 1) % t.at.size()]) / t.piece - 1)), steep = std::max(steep, std::abs(tube_ahead(t, s).y));
            for (const Station& p : things.others) room = std::min(room, station_distance(p, middle + t.at[i]));
            room = std::min(room, station_distance(*things.station, middle + t.at[i]));
            for (const Rock& r : things.rocks) room = std::min(room, glm::distance(r.place, middle + t.at[i]) - 1.4 * static_cast<double>(r.size));
            for (size_t l = 0; l < g_system.lanes.size(); ++l)
                for (const bool back : {false, true}) {
                    const Track k = track_of(g_system, l, back);
                    for (const auto& [end, way] : {std::pair{k.begin, k.ahead}, {k.end, -k.ahead}}) {
                        const glm::dvec3 off = middle + t.at[i] - end;
                        lane = std::min(lane, glm::length(off - way * std::clamp(glm::dot(off, way), -1200.0, 60000.0)));
                    }
                }
        }
        std::printf("highway: %.1f km round, %.0f s; it turns by at most %.0f degrees a second, climbs by %.0f degrees, %.0f m from everything, %.0f m from the lanes\n", t.length() / 1000, t.length() / kTubeSpeed, bends, glm::degrees(std::asin(steep)), room, lane);
        CHECK(t.length() > 30000 && t.length() < 90000 && bends < 40 && uneven < 0.05 && steep < 0.7, "a gentle ring");
        CHECK(room > kTubeRadius + 60 && lane > 500, "nothing stands in it");
    }
    CHECK(glm::dot(tube_ahead(h.tubes[0], 0), tube_ahead(h.tubes[1], tube_near(h.tubes[1], h.tubes[0].at[0]).along)) < -0.8, "the other one goes the other way");

    // A journey into it.
    Tuning tuning;
    CHECK(tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", tuning).empty() && hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", tuning.hulls).empty(), "numbers and shapes");
    for (const bool brakes : {false, true}) {
        Journey j = journey_begin(3, g_system, tuning, false, 0);
        j.caught = 0;
        journey_at(j, 0, place_things(g_system, 0, 1));
        Ship& me = *world_find(j.fight.world, j.fight.player);
        const Tube& t = j.traffic.life->highway.tubes[0];
        glm::dvec3 right, up;
        tube_sides(t, 5000, right, up);
        me.facing = glm::quatLookAt(glm::normalize(tube_ahead(t, 5000) - 0.8 * right), glm::dvec3(0, 1, 0));
        me.place = middle + tube_at(t, 5000) + right * 400.0 - tube_ahead(t, 5000) * 500.0, me.speed = 100.0 * (me.facing * glm::dvec3(0, 0, -1));
        std::vector<Event> events;
        double most = 0, jumps = 0, aside = 0;
        int taken = -1, step = 0;
        glm::dvec3 before = me.place;
        for (; step < 120 * 70; ++step) {
            ShipInput input;
            input.thrust.z = 1;
            const bool on = j.carried.tube >= 0;
            if (on && taken < 0) taken = step;
            if (on && step > taken + 120 * 50) { if (brakes) input.thrust.z = -1; else input.turn.y = -1; }
            events.clear();
            (void)journey_step(j, input, false, events);
            const Ship* s = world_find(j.fight.world, j.fight.player);
            CHECK(s != nullptr, "he lives");
            if (!s) return;
            most = std::max(most, glm::length(s->speed)), jumps = std::max(jumps, glm::distance(s->place, before) / kStep), before = s->place;
            if (on && j.carried.tube >= 0) aside = std::max(aside, glm::length(j.carried.aside));
            if (taken >= 0 && j.carried.tube < 0) break;
        }
        const Ship& s = *world_find(j.fight.world, j.fight.player);
        std::printf("taken in after %.1f s, up to %.0f m/s, out after %.1f s with %.0f m/s; never more than %.0f m from the middle\n", taken * kStep, most, (step - taken) * kStep, glm::length(s.speed), aside);
        CHECK(taken > 0 && most > 1300 && jumps < 1.05 * most && step - taken > 120 * 50 && step - taken < 120 * 53 && glm::length(s.speed) < 1.2 * kTubeLeaves, "in, along, and out");
        CHECK(j.said == AmbushSays::TubeLeft && world_find(j.fight.world, j.wingman) && glm::distance(world_find(j.fight.world, j.wingman)->place, s.place) < 400, "and the wingman with him");
    }
}

// Raiders fall upon a freighter: how that ends, with a player who only looks on; and what is said about it.
void raids()
{
    Tuning tuning;
    CHECK(tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", tuning).empty() && hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", tuning.hulls).empty(), "numbers and shapes");
    int came = 0, saved = 0, lost = 0, alone = 0, open = 0;
    double lasted = 0;
    size_t words = 0;
    for (uint64_t seed = 1; seed <= 12; ++seed) {
        Journey j = journey_begin(seed, g_system, tuning, false, 0);
        journey_at(j, 0, place_things(g_system, 0, seed));
        Ship& me = *world_find(j.fight.world, j.fight.player);
        me.place = g_system.places[0].place + glm::dvec3(2500, 900, 1200), me.speed = {};
        j.wingman = 0, std::erase_if(j.fight.world.ships, [&](const Ship& s) { return s.id != j.fight.player; }), j.fight.pilots.clear();
        j.raid.next = 5;
        Chatter chatter{.chance = seed, .names = seed};
        std::vector<Event> events;
        bool on = false, done = false, patrol = false;
        for (int step = 0; step < 120 * 150 && !done; ++step) {
            events.clear();
            (void)journey_step(j, {}, false, events);
            if (const auto said = chatter_hears(chatter, j, events, kStep)) {
                ++words;
                if (seed < 3) std::printf("    %5.1f  %s: %s\n", step * kStep, said->who.c_str(), said->words.c_str());
                CHECK(!said->words.empty() && said->words.size() < 90 && !said->who.empty(), "%s", said->words.c_str());
            }
            if (j.said == AmbushSays::RaidCalls) on = true, ++came;
            patrol |= j.said == AmbushSays::RaidPatrol;
            if (j.said == AmbushSays::RaidSaved) ++saved, done = true, lasted += j.raid.since;
            if (j.said == AmbushSays::RaidLost) ++lost, alone += !patrol, done = true;
            if (!world_find(j.fight.world, j.fight.player)) break;
        }
        open += on && !done;
        if (on) { raid_left(j); CHECK(j.raid.state == Raid::State::None && fight_enemies(j.fight) == 0 && j.fight.prey == 0, "whoever leaves leaves all of it"); }
    }
    std::printf("raids: %d came, %d freighters saved, %d lost (%d before the patrol was there), %d undecided after 145 s; one that is saved takes %.0f s; %zu things said\n", came, saved, lost, alone, open, lasted / std::max(saved, 1), words);
    CHECK(came >= 10 && saved >= 2 && lost >= 2 && open <= 3, "it goes the one way or the other");
}

// Groups keep together, and in a gate everybody is faster and faster, without a jump, in the direction in which the lane goes.
void formations_and_gates()
{
    const Life begun = life_begin(some_posts(), kFleet, 7, highway_around(some_posts()), beats_around(some_posts()));
    Life life = begun;
    CHECK(life.beats.size() >= 5, "%zu rounds", life.beats.size());
    const glm::dvec3 middle = g_system.places[0].place;
    const RockGrid things = place_things(g_system, 0, 1);
    for (size_t b = 0; b < life.beats.size(); ++b) {
        const Beat& beat = life.beats[b];
        double room = 1e9, turns = 0;
        for (double s = 0; s < beat.way.length(); s += 60) {
            const glm::dvec3 at = middle + tube_at(beat.way, s);
            for (const Station& p : things.others) room = std::min(room, station_distance(p, at));
            room = std::min(room, station_distance(*things.station, at));
            for (const Rock& r : things.rocks) room = std::min(room, glm::distance(r.place, at) - 1.4 * static_cast<double>(r.size));
            turns = std::max(turns, glm::degrees(std::acos(std::min(1.0, glm::dot(tube_ahead(beat.way, s), tube_ahead(beat.way, s + beat.speed))))));
        }
        std::printf("round %zu: %u of %s, %.0f km, %.0f m from everything, turns by at most %.0f degrees a second\n", b, beat.ships, kOwnerNames[static_cast<size_t>(beat.owner)], beat.way.length() / 1000, room, turns);
        CHECK(room > 90 && turns < 12, "a round");
    }
    double widest = 0, closest = 1e9, step = 0;
    int entered = 0, left = 0;
    std::map<uint32_t, Flown> before;
    constexpr double kLook = 1.0 / 30;
    for (double t = 0; t < 400; t += kLook) {
        life_until(life, t);
        for (const Craft& c : life.craft) {
            const Flown f = craft_at(life, c, t);
            if (c.beat >= 0)
                for (const Craft& o : life.craft)
                    if (o.beat == c.beat && o.id > c.id) { const double away = glm::distance(f.at, craft_at(life, o, t).at); widest = std::max(widest, away), closest = std::min(closest, away); }
            if (const auto was = before.find(c.id); was != before.end() && (f.in_lane || was->second.in_lane) && !(was->second.docked && f.docked && !(f.in_lane && was->second.in_lane))) {
                const double went = glm::distance(f.at, was->second.at) / kLook, should = std::max(glm::length(f.speed), glm::length(was->second.speed));
                step = std::max(step, went / should), entered += f.in_lane && !was->second.in_lane, left += !f.in_lane && was->second.in_lane;
                CHECK(went < 1.3 * should + 5, "%s jumps at a gate: %.0f m/s instead of %.0f", c.name.c_str(), went, should);
                CHECK(glm::dot(f.facing * glm::dvec3(0, 0, -1), glm::normalize(f.speed + glm::dvec3(0, 1e-9, 0))) > 0.9, "it flies ahead");
            }
            before[c.id] = f;
        }
    }
    std::printf("groups: between %.0f and %.0f m from each other; %d flew into a lane and %d out of one in 400 s\n", closest, widest, entered, left);
    CHECK(closest > 25 && widest < 360 && entered > 5 && left > 5, "they keep together, and lanes are used");
    // One of them is lost, and after a while there is another one.
    const auto one = std::ranges::find_if(life.craft, [](const Craft& c) { return c.beat == 1 && c.slot == 2; });
    craft_lost(life, one->id);
    life_until(life, 1000);
    CHECK(std::ranges::any_of(life.craft, [](const Craft& c) { return c.beat == 1 && c.slot == 2; }), "somebody takes his place");
}

// All of it, or one part: they run side by side.
int main(int count, char** words)
{
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    constexpr struct { const char* name; void (*run)(); } kParts[] = {{"economy", goes_round}, {"ways", nobody_jumps}, {"lost", what_is_shot}, {"near", among_them}, {"highway", highway}, {"raids", raids}, {"groups", formations_and_gates}};
    int ran = 0;
    for (const auto& part : kParts) if (count < 2 || std::string_view(words[1]) == part.name) part.run(), ++ran;
    CHECK(ran > 0, "there is no such part");
    return all_checked("life");
}
