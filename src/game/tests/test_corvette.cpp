// Large ships: what is mounted on them, who takes the shots, how they end, and whether one can win against them.
#include "check.h"
#include "game/fight.h"
#include "game/pilots/captain.h"
#include "game/pilots/gunner.h"
#include "game/sim/flight.h"
#include "game/sim/hull.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace {

Tuning g_tuning;

struct Scene {
    Fight fight;
    uint32_t it = 0;
    std::vector<Event> events;
    Scene(uint64_t seed, const glm::dvec3& at, const glm::dquat& facing, float skill = 0.5f) : fight(fight_in_peace(seed, g_tuning, true, {0, 0, 0}, {1, 0, 0, 0})) { it = fight_capital(fight, ShipKind::Caracara, kTheirs, at, facing, skill); }
    const Ship& corvette() { return *world_find(fight.world, it); }
    std::vector<const Ship*> turrets()
    {
        std::vector<const Ship*> all;
        for (const Ship& s : fight.world.ships) if (s.rides == it) all.push_back(&s);
        return all;
    }
    void step() { fight_step(fight, {}, events); }
};

void they_ride()
{
    Scene s(3, {300, 40, -900}, glm::angleAxis(0.7, glm::normalize(glm::dvec3(0.2, 1, 0.1))));
    CHECK(s.turrets().size() == 6, " ");
    double off = 0, low = 1, tilted = 0, turned = 0;
    const glm::dquat began = s.corvette().facing;
    for (int i = 0; i < 40 * 120; ++i) {
        s.step();
        const Ship* on = world_find(s.fight.world, s.it);
        if (!on) break;
        for (const Ship* t : s.turrets()) {
            off = std::max(off, glm::distance(t->place, on->place + on->facing * t->mount));
            const glm::dvec3 out = on->facing * glm::dvec3(t->out);
            low = std::min(low, glm::dot(nose_of(*t), out));
            if (std::abs(glm::dot(nose_of(*t), out)) < 0.99) tilted = std::max(tilted, std::abs(glm::dot(t->facing * glm::dvec3(1, 0, 0), out)));
        }
    }
    if (const Ship* on = world_find(s.fight.world, s.it)) turned = glm::degrees(glm::angle(on->facing * glm::inverse(began)));
    std::printf("the ship has turned by %.0f degrees; its turrets %.6f m from their mounts at most, the lowest look %.3f, tilted by %.4f\n", turned, off, low, tilted);
    CHECK(turned > 5, " ");
    CHECK(off < 1e-6, " ");
    CHECK(low > kLowest - 1e-6, " ");
    CHECK(tilted < 1e-6, " ");
}

// Shots straight at one turret from above, without anybody else.
void who_takes_it()
{
    World world;
    const uint32_t it = capital_add(world, g_tuning, ShipKind::Caracara, kTheirs, {0, 0, 0}, {1, 0, 0, 0});
    std::vector<Event> events;
    const auto shoot = [&](float points) {
        world.shots.push_back({0, kOurs, {0, 60, 4}, {0, -1500, 0}, points, 1});
        for (int i = 0; i < 12; ++i) world_step(world, {}, g_tuning, {}, events);
    };
    shoot(20);
    Ship& on = *world_find(world, it);
    Ship& turret = *world_find(world, it + 1);
    CHECK(turret.mount.y > 10, " ");
    CHECK((on.shield < 1 && on.hull == 1), " ");
    CHECK(turret.hull == 1, " ");
    on.shield = 0;
    shoot(20);
    CHECK(world_find(world, it + 1)->hull < 1, " ");
    CHECK(world_find(world, it)->hull == 1, " ");
    events.clear();
    for (int i = 0; i < 20 && world_find(world, it + 1); ++i) shoot(20), world_find(world, it)->shield = 0;
    CHECK(!world_find(world, it + 1), " ");
    CHECK(world_find(world, it) != nullptr, " ");
    CHECK(std::ranges::count_if(events, [](const Event& e) { return e.what == Event::What::ShipGone; }) == 1, " ");
}

void how_it_ends()
{
    World world;
    const uint32_t it = capital_add(world, g_tuning, ShipKind::Caracara, kTheirs, {0, 0, 0}, {1, 0, 0, 0});
    world_find(world, it)->hull = 0;
    std::vector<Event> events;
    double lasted = 0;
    while (world_find(world, it) && lasted < 60) world_step(world, {}, g_tuning, {}, events), lasted += kStep;
    const auto bursts = std::ranges::count_if(events, [&](const Event& e) { return e.what == Event::What::Explosion && e.ship == it; });
    std::printf("it breaks up for %.2f s, with %d explosions\n", lasted, static_cast<int>(bursts));
    CHECK(std::abs(lasted - static_cast<double>(kDiesFor)) < 0.1, " ");
    CHECK(bursts > 8, " ");
    CHECK(world.ships.empty(), " ");
    CHECK(std::ranges::count_if(events, [](const Event& e) { return e.what == Event::What::ShipGone; }) == 7, " ");
}

// Three who fly by themselves against one corvette alone.
void a_fight()
{
    int won = 0, rammed = 0, left = 0, lost_turrets = 0;
    double time = 0;
    constexpr int kFights = 12;
    for (int k = 0; k < kFights; ++k) {
        Scene s(static_cast<uint64_t>(k) * 77 + 5, {200, 100, -2600}, glm::angleAxis(1.2, glm::dvec3(0, 1, 0)), 0.5f);
        for (int i = 0; i < 2; ++i) {
            const uint32_t id = world_add(s.fight.world, g_tuning, ShipKind::Fighter, kOurs, {80.0 * (i ? 1 : -1), 0, 60}).id;
            fight_joins(s.fight, id, 0.6f, s.fight.player);
        }
        double t = 0;
        size_t turrets = 6;
        for (; t < 420; t += kStep) {
            s.events.clear();
            s.step();
            for (const Event& e : s.events) if (e.what == Event::What::HitHull && e.other == s.it && e.strength > 0.02f && e.from == e.at) ++rammed;
            if (world_find(s.fight.world, s.it)) turrets = s.turrets().size();
            if (!world_find(s.fight.world, s.it) || std::ranges::none_of(s.fight.world.ships, [](const Ship& x) { return x.side == kOurs; })) break;
        }
        const bool gone = !world_find(s.fight.world, s.it);
        won += gone, time += t, lost_turrets += static_cast<int>(6 - turrets);
        left += static_cast<int>(std::ranges::count_if(s.fight.world.ships, [](const Ship& x) { return x.side == kOurs; }));
    }
    std::printf("%d of %d won by three fighters, %.0f s each, %d of 36 of them left, %d collisions, %.1f turrets lost\n", won, kFights, time / kFights, left, rammed, lost_turrets / static_cast<double>(kFights));
    CHECK((won >= 3 && won <= 10), " ");
    CHECK(rammed <= 6, " ");
}

void files_from_outside()
{
    std::array<std::vector<HullMount>, kPartShips> out;
    CHECK(mounts_read("caracara 1 2 3 0 1 0\n# x\n", out).empty(), " ");
    CHECK(out[static_cast<size_t>(ShipKind::Caracara)].size() == 1, " ");
    for (const char* bad : {"caracara 1 2 3 0 1", "boat 1 2 3 0 1 0", "caracara 1 2 3 0 0 0", "caracara 1e9 2 3 0 1 0", "caracara 1 2 nan 0 1 0", "caracara 1 2 3 0 1 0 7"}) CHECK(!mounts_read(bad, out).empty(), " ");
    CHECK(out[static_cast<size_t>(ShipKind::Caracara)].size() == 1, " ");
    std::string many;
    for (size_t i = 0; i <= kMostMounts; ++i) many += "caracara 1 2 3 0 1 0\n";
    CHECK(!mounts_read(many, out).empty(), " ");
}

}   // namespace

int main()
{
    if (const std::string wrong = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !wrong.empty()) { std::printf("FAIL %s\n", wrong.c_str()); return 1; }
    if (const std::string wrong = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !wrong.empty()) { std::printf("FAIL %s\n", wrong.c_str()); return 1; }
    files_from_outside();
    they_ride();
    who_takes_it();
    how_it_ends();
    a_fight();
    return all_checked("corvettes");
}
