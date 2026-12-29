// A burst: how fast, how far, how often, and what stops it.
#include "game/sim/burst.h"
#include "game/sim/hull.h"
#include "game/sim/parts.h"
#include "game/sim/tuning.h"
#include "game/tests/check.h"

#include <algorithm>
#include <cmath>

namespace {

Tuning g_tuning;

struct Try {
    World world;
    RockGrid rocks;
    std::vector<Event> events;
    double most = 0;
    int asked[4] = {}, hits = 0;
    Try() { world_add(world, g_tuning, ShipKind::Fighter, 0, {}, {1, 0, 0, 0}).throttle = 1; }
    Ship& ship() { return world.ships[0]; }
    void fly(double seconds, const ShipInput& in)
    {
        const Command command = {ship().id, in};
        for (int i = 0; i < std::lround(seconds / kStep) && !world.ships.empty(); ++i) {
            events.clear();
            world_step(world, rocks, g_tuning, {&command, 1}, events);
            for (const Event& e : events) asked[std::clamp(static_cast<int>(e.strength), 0, 3)] += e.what == Event::What::Burst, hits += e.what == Event::What::HitRock;
            if (!world.ships.empty()) most = std::max(most, glm::length(ship().speed));
        }
    }
    void press(double seconds = 0.05) { ShipInput in; in.burst = true; fly(seconds, in); }
};

void far_and_fast()
{
    for (const float more : {1.0f, 1.8f, 3.0f}) {
        Try t;
        t.fly(3, {});
        t.ship().burst_more = more;
        const double top = 2000.0 * static_cast<double>(more), from = t.ship().place.z;
        t.press();
        double until = 0.05;
        for (; t.ship().burst > 0 && until < 5; until += kStep) t.fly(kStep, {});
        const double way = from - t.ship().place.z;
        t.fly(0.15, {});
        std::printf("%4.0f m/s: %.2f s and %.0f m, then %.0f m/s\n", t.most, until, way, glm::length(t.ship().speed));
        CHECK(t.most > 0.97 * top && t.most < 1.01 * top && until < 1.7, "quick, and short");
        CHECK(std::abs(way - burst_reach(t.ship(), g_tuning.ships[0])) < 0.16 * way, "as far as the pilots think: %.0f", burst_reach(t.ship(), g_tuning.ships[0]));
        CHECK(glm::length(t.ship().speed) < 200, "and it is an ordinary ship again");
    }
    // Drifting is no way to keep it.
    Try t;
    ShipInput drifts;
    drifts.assist_off = true;
    t.press(), t.fly(2, drifts);
    CHECK(glm::length(t.ship().speed) < 420, "%.0f m/s kept", glm::length(t.ship().speed));
}

// Out of a line of fire: with a hand on the keys for the sides it goes there, and the nose is free.
void aside()
{
    const struct { glm::vec3 hand; glm::dvec3 way; } kWays[] = {{{1, 0, 0}, {1, 0, 0}}, {{-1, 0, 0}, {-1, 0, 0}}, {{0, 1, 0}, {0, 1, 0}}, {{0, 0, -1}, {0, 0, 1}}, {{1, 0, -1}, {0.7071, 0, 0.7071}}, {{0, 0, 1}, {0, 0, -1}}, {{1, 0, 1}, {0, 0, -1}}};
    for (const auto& [hand, way] : kWays) {
        Try t;
        t.ship().burst_more = 3;
        t.fly(2, {});
        const glm::dvec3 from = t.ship().place;
        ShipInput in;
        in.thrust = hand, in.burst = true;
        t.fly(0.1, in);
        ShipInput turns;
        turns.turn = {0, 1, 0};
        const bool ahead = hand.z > 0;
        t.fly(0.5, ahead ? ShipInput{} : turns);
        const glm::dvec3 gone = t.ship().place - from;
        CHECK(glm::dot(glm::normalize(gone), way) > (ahead ? 0.999 : 0.9), "%.1f %.1f %.1f: it went %.2f %.2f %.2f", static_cast<double>(hand.x), static_cast<double>(hand.y), static_cast<double>(hand.z), gone.x, gone.y, gone.z);
        if (ahead) continue;
        CHECK(glm::degrees(std::acos(glm::dot(nose_of(t.ship()), glm::dvec3(0, 0, -1)))) > 30, "the nose turns as always");
        t.fly(1.4, {});
        const double moved = glm::dot(t.ship().place - from, way);
        CHECK(moved > 350 && moved < 1000 && glm::length(t.ship().speed) < 260, "%.0f m: far enough, and still in the fight", moved);
    }
    // A wall beside him.
    Try t;
    t.rocks = RockGrid(std::vector<Rock>{{.place = {500, 0, 0}, .size = 150.0f}});
    t.ship().throttle = 0;
    ShipInput in;
    in.thrust = {1, 0, 0}, in.burst = true;
    t.fly(0.05, in), t.fly(2, {});
    CHECK(t.hits == 0 && t.ship().place.x > 200 && t.ship().place.x < 330, "it stops at %.0f m", t.ship().place.x);
}

void stored()
{
    Try t;
    ShipInput holds;
    holds.burst = true;
    t.fly(6, holds);
    CHECK(t.asked[0] == 1 && t.ship().charges < 3, "one press, one burst");
    for (int i = 0; i < 4; ++i) t.fly(1.7, {}), t.press();
    CHECK(t.asked[static_cast<int>(BurstSays::Goes)] == 3 && t.asked[static_cast<int>(BurstSays::Empty)] == 2, "%d went, %d did not", t.asked[0], t.asked[1]);
    t.fly(16, {}), t.press();
    CHECK(t.asked[0] == 4, "another one is stored after a while");
    t.fly(120, {});
    CHECK(t.ship().charges == 3, "never more than three: %.2f", t.ship().charges);
    const ShipParts& parts = g_tuning.hulls.parts[0];
    for (size_t i = 0; i < parts.size(); ++i) if (parts[i].kind == PartKind::Generator) t.ship().parts[i] = 0;
    t.press();
    CHECK(t.asked[static_cast<int>(BurstSays::NoPower)] == 1 && t.ship().burst == 0, "not without a generator");
}

void brakes()
{
    for (const float more : {1.0f, 3.0f})
        for (const double away : {500.0, 900.0, 1500.0, 2600.0}) {
            Try t;
            t.ship().burst_more = more, t.ship().throttle = 0;
            t.rocks = RockGrid(std::vector<Rock>{{.place = {0, 0, -away - 60}, .size = 60.0f}});
            t.press(), t.fly(2, {});
            const double left = away + t.ship().place.z;
            CHECK(t.hits == 0 && left > 90 && t.ship().hull == 1, "a rock %.0f m ahead: %.0f m are left", away, left);
            CHECK((t.asked[static_cast<int>(BurstSays::Blocked)] == 1) == (away < kBurstNeeds), "%.0f m", away);
        }
    // Another ship: he comes to a stop before it, where he can shoot.
    Try t;
    t.ship().throttle = 0;
    world_add(t.world, g_tuning, ShipKind::Light, 1, {5, 0, -1200}, {1, 0, 0, 0});
    t.press(), t.fly(2, {});
    CHECK(t.ship().place.z > -1100 && t.ship().place.z < -700, "at %.0f m", t.ship().place.z);

    // Wildly through a field of rocks, turning all the time: whatever is hit is hit at the speed of an ordinary flight.
    uint64_t chance = 77;
    int went = 0, hurt = 0;
    double worst = 0;
    for (int round = 0; round < 120; ++round) {
        Try f;
        f.ship().burst_more = 3;
        std::vector<Rock> rocks;
        for (int i = 0; i < 300; ++i) if (const glm::dvec3 at = chance_ball(chance) * 4000.0; glm::length(at) > 300) rocks.push_back({at, static_cast<float>(chance_in(chance, 8, 90))});
        f.rocks = RockGrid(rocks);
        ShipInput in;
        in.turn = {static_cast<float>(chance_in(chance, -1, 1)), static_cast<float>(chance_in(chance, -1, 1)), 0}, in.burst = true;
        double before = 0;
        for (int i = 0; i < 220 && !f.world.ships.empty(); ++i) {
            before = glm::length(f.ship().speed);
            const int hits = f.hits;
            f.fly(kStep, in);
            if (f.hits > hits) ++hurt, worst = std::max(worst, before);
        }
        went += f.asked[0];
    }
    std::printf("%d bursts through rocks: %d hits, the fastest at %.0f m/s\n", went, hurt, worst);
    CHECK(went > 60 && worst < 650 && hurt < went / 5, "it brakes in time");
}

}   // namespace

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    far_and_fast(), aside(), stored(), brakes();
    return all_checked("burst");
}
