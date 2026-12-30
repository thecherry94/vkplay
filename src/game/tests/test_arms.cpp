// The weapons that a yard sells: does each do what is said about it, and is it a way to fly and not only a number?
#include "game/life/purse.h"
#include "game/sim/weapons.h"
#include "game/tests/check.h"
#include "game/tests/numbers.h"

#include <algorithm>
#include <cmath>

namespace {

const Tuning g_tuning = committed_tuning();
const ShipNumbers& kOurNumbers = g_tuning.ships[static_cast<size_t>(ShipKind::Fighter)];

// A fighter with these weapons, and before its nose somebody of this kind who does nothing.
struct Range {
    World world;
    RockGrid rocks;
    std::vector<Event> events;
    uint32_t me = 0, foe = 0;
    ShipInput input;
    const Tuning* tuning = &g_tuning;

    Range(Arms arms, double away, ShipKind kind = ShipKind::Light, glm::dvec3 flies = {})
    {
        Ship& s = world_add(world, g_tuning, ShipKind::Fighter, 0, {}, {1, 0, 0, 0});
        s.arms = arms, s.armed = 1, s.missiles = missiles_full(g_tuning, s, 0), me = s.id;
        Ship& f = world_add(world, g_tuning, kind, 1, {0, 0, -away}, {1, 0, 0, 0});
        f.speed = flies, foe = f.id;
        input.armed = true;
    }
    Ship* ship(uint32_t id) { return world_find(world, id); }
    void run(double seconds, bool aims = true)
    {
        for (int i = 0; i < static_cast<int>(std::lround(seconds / kStep)); ++i) {
            Ship* s = ship(me);
            const Ship* f = ship(foe);
            if (s && f && aims) input.aim = aim_at(*s, f->place);
            const Command own{me, input};
            world_step(world, rocks, *tuning, std::span(&own, 1), events);
        }
    }
    int count(Event::What what) const { return static_cast<int>(std::ranges::count(events, what, &Event::what)); }
    // Points that the other one has lost so far.
    double lost(ShipKind kind = ShipKind::Light)
    {
        const ShipNumbers& n = g_tuning.ships[static_cast<size_t>(kind)];
        const Ship* f = ship(foe);
        return f ? (1 - static_cast<double>(f->shield)) * static_cast<double>(n.shield) + (1 - static_cast<double>(f->hull)) * static_cast<double>(n.hull) : 1e9;
    }
};
constexpr ShipKind kLarge = ShipKind::Caracara;         // takes everything and stays

void lasers()
{
    const auto fires = [](uint8_t laser, double away, double seconds) {
        Range r({.laser = laser}, away, kLarge);
        r.input.laser = true;
        r.run(seconds);
        return r;
    };
    // A pulse is a pulse: most of the time it is dark.
    Range pulse = fires(Arms::Pulse, 900, 3), beam = fires(Arms::Beam, 900, 3);
    const double lit = pulse.count(Event::What::Laser) / (3 / kStep);
    CHECK(beam.count(Event::What::Laser) == 360 && lit > 0.2 && lit < 0.4, "%s", "beam.count(Event::What::Laser) == 360 && lit > 0.2 && lit < 0.4");
    CHECK(pulse.lost(kLarge) > 0.62 * beam.lost(kLarge) && pulse.lost(kLarge) < 0.85 * beam.lost(kLarge), "%s", "pulse.lost(kLarge) > 0.62 * beam.lost(kLarge) && pulse.lost(kLarge) < 0.85 * beam.lost(kLarge)");
    CHECK(pulse.ship(pulse.me)->heat < 0.4f * beam.ship(beam.me)->heat, "%s", "pulse.ship(pulse.me)->heat < 0.4f * beam.ship(beam.me)->heat");
    // Over a long time it gives more, since the beam has to rest; and it reaches farther.
    CHECK(fires(Arms::Pulse, 900, 20).lost(kLarge) > 1.1 * fires(Arms::Beam, 900, 20).lost(kLarge), "%s", "fires(Arms::Pulse, 900, 20).lost(kLarge) > 1.1 * fires(Arms::Beam, 900, 20).lost(kLarge)");
    CHECK(fires(Arms::Pulse, 2100, 1).lost(kLarge) > 0 && fires(Arms::Beam, 2100, 1).lost(kLarge) == 0, "%s", "fires(Arms::Pulse, 2100, 1).lost(kLarge) > 0 && fires(Arms::Beam, 2100, 1).lost(kLarge) == 0");

    // The lance: nothing for most of a second, then all at once, though the finger has let go.
    Range lance({.laser = Arms::Lance}, 900, kLarge);
    lance.input.laser = true;
    lance.run(0.85);
    CHECK(lance.count(Event::What::Laser) == 0 && lance.lost(kLarge) == 0, "%s", "lance.count(Event::What::Laser) == 0 && lance.lost(kLarge) == 0");
    lance.run(0.07);
    lance.input.laser = false;
    lance.run(0.4);
    CHECK(lance.count(Event::What::Laser) >= 13 && lance.count(Event::What::Laser) <= 16 && lance.lost(kLarge) > 60, "%s", "lance.count(Event::What::Laser) >= 13 && lance.count(Event::What::Laser) <= 16 && lance.lost(kLarge) > 60");
    // Who lets go too soon has to begin again.
    Range soon({.laser = Arms::Lance}, 900, kLarge);
    for (int k = 0; k < 6; ++k) soon.input.laser = true, soon.run(0.7), soon.input.laser = false, soon.run(0.05);
    CHECK(soon.count(Event::What::Laser) == 0, "%s", "soon.count(Event::What::Laser) == 0");
    // It gets through a shield that is up, and nothing else does.
    CHECK(lance.ship(lance.foe)->shield > 0.9f && lance.ship(lance.foe)->hull < 1 && beam.ship(beam.foe)->hull == 1, "%s", "lance.ship(lance.foe)->shield > 0.9f && lance.ship(lance.foe)->hull < 1 && beam.ship(beam.foe)->hull == 1");
    // Three or four hits, and it is too hot.
    Range hot({.laser = Arms::Lance}, 900, kLarge);
    hot.input.laser = true;
    hot.run(5.2);
    CHECK(hot.ship(hot.me)->overheated, "%s", "hot.ship(hot.me)->overheated");
}

void guns()
{
    Tuning lasting = g_tuning;                          // somebody as small as a fighter, but who stays until all have been counted
    lasting.ships[static_cast<size_t>(ShipKind::Light)].hull = 1e4f;
    const auto hits = [&](uint8_t gun, double away) {
        Range r({.gun = gun}, away);
        r.tuning = &lasting;
        r.ship(r.foe)->shield = 0;
        r.input.gun = true;
        r.run(kStep);
        r.input.gun = false;
        r.run(3);
        return std::pair{r.count(Event::What::HitHull), (1 - static_cast<double>(r.ship(r.foe)->hull)) * 1e4};
    };
    const auto [close, much] = hits(Arms::Scatter, 200);
    const auto [middle, some] = hits(Arms::Scatter, 500);
    const auto [distant, none] = hits(Arms::Scatter, 1100);
    std::printf("  a shot of the scatter gun: %d pieces hit at 200 m (%.0f points), %d at 500 m (%.0f), %d at 1100 m\n", close, much, middle, some, distant);
    CHECK(close >= 8 && middle >= 1 && middle <= 7 && distant == 0 && none == 0, "%s", "close >= 8 && middle >= 1 && middle <= 7 && distant == 0 && none == 0");

    // The rail gun: one bolt that is there at once, even with somebody who flies across.
    Range rail({.gun = Arms::Rail}, 1500, ShipKind::Light, {160, 0, 0});
    rail.ship(rail.foe)->shield = 0;
    rail.ship(rail.foe)->throttle = 1, rail.ship(rail.foe)->facing = glm::angleAxis(glm::radians(-90.0), glm::dvec3(0, 1, 0));      // that is where it flies
    Ship* me = rail.ship(rail.me);
    rail.input.aim = aim_at(*me, lead_place(*me, *rail.ship(rail.foe), static_cast<double>(gun_of(g_tuning, *me).speed)));
    rail.input.gun = true;
    rail.run(0.4, false);
    std::printf("  the rail gun: %d shots, %d hits, he flies with %.0f m/s along x\n", rail.count(Event::What::GunShot), rail.count(Event::What::HitHull), rail.ship(rail.foe) ? rail.ship(rail.foe)->speed.x : 0);
    CHECK(rail.count(Event::What::GunShot) == 1 && rail.count(Event::What::HitHull) == 1, "%s", "rail.count(Event::What::GunShot) == 1 && rail.count(Event::What::HitHull) + rail.count(Event::What::ShipGone) ");
    CHECK(rail.ship(rail.me)->heat > 0.10f, "%s", "rail.ship(rail.me)->heat > 0.10f");
    // Held down it overheats, and then it waits like a laser.
    Range hot({.gun = Arms::Rail}, 900, kLarge);
    hot.input.gun = true, hot.input.laser = true;
    hot.run(6);
    CHECK(hot.count(Event::What::GunShot) <= 3 && hot.ship(hot.me)->overheated, "%s", "hot.count(Event::What::GunShot) <= 3 && hot.ship(hot.me)->overheated");
}

void missiles()
{
    Range swarm({.missile = Arms::Swarm}, 900, kLarge);
    CHECK(swarm.ship(swarm.me)->missiles == 4, "%s", "swarm.ship(swarm.me)->missiles == 4");
    swarm.input.missile = true;
    swarm.run(1.35);
    CHECK(swarm.world.missiles.size() == 4 && swarm.count(Event::What::MissileAway) == 1 && swarm.ship(swarm.me)->missiles == 3, "%s", "swarm.world.missiles.size() == 4 && swarm.count(Event::What::MissileAway) == 1 && swarm.ship(swarm.me)->missil");
    swarm.input.missile = false;
    swarm.run(4);
    CHECK(swarm.count(Event::What::Explosion) == 4 && std::abs(swarm.lost(kLarge) - 4 * 52 * 0.8) < 12, "%s", "swarm.count(Event::What::Explosion) == 4 && std::abs(swarm.lost(kLarge) - 4 * 52 * 0.8) < 12");

    // A torpedo takes a quarter of a corvette, and no fighter that flies away.
    Range torpedo({.missile = Arms::Torpedo}, 1200, kLarge);
    CHECK(torpedo.ship(torpedo.me)->missiles == 2, "%s", "torpedo.ship(torpedo.me)->missiles == 2");
    torpedo.input.missile = true;
    torpedo.run(3.6);
    torpedo.input.missile = false;
    torpedo.run(8);
    const double all = 2400 + 4200, took = torpedo.lost(kLarge) / all;
    std::printf("  a torpedo takes %.0f %% of a corvette\n", 100 * took);
    CHECK(took > 0.2 && took < 0.32, "%s", "took > 0.2 && took < 0.32");
    Range quick({.missile = Arms::Torpedo}, 700, ShipKind::Light, {0, 0, -300});
    quick.input.missile = true;
    for (int i = 0; i < 25 * 60; ++i) {
        quick.run(2 * kStep);
        if (Ship* f = quick.ship(quick.foe)) f->speed = {0, 0, -300};
        if (quick.count(Event::What::MissileAway)) quick.input.missile = false;
    }
    CHECK(quick.ship(quick.foe) && quick.ship(quick.foe)->hull == 1, "%s", "quick.ship(quick.foe) && quick.ship(quick.foe)->hull == 1");
    // Racks: two seekers more, one salvo or torpedo more.
    Ship s;
    CHECK(missiles_full(g_tuning, s, 2) == static_cast<uint32_t>(kOurNumbers.missiles) + 4, "%s", "missiles_full(g_tuning, s, 2) == static_cast<uint32_t>(kOurNumbers.missiles) + 4");
    s.arms.missile = Arms::Torpedo;
    CHECK(missiles_full(g_tuning, s, 0) == 2 && missiles_full(g_tuning, s, 2) == 4, "%s", "missiles_full(g_tuning, s, 0) == 2 && missiles_full(g_tuning, s, 2) == 4");
}

void prices()
{
    Purse p;
    CHECK(p.arms == Arms(), "%s", "p.arms == Arms()");
    for (size_t slot = 0; slot < 3; ++slot)
        for (uint8_t which = 0; which < kArmsOfEach; ++which) {
            CHECK(kArmsForSale[slot][which].price > 0 && std::string_view(kArmsForSale[slot][which].does).size() > 40, "%s", "kArmsForSale[slot][which].price > 0 && std::string_view(kArmsForSale[slot][which].does).size() > 40");
            // There and back again costs something: nobody lives from it.
            Purse q;
            const double there = arm_costs(q, slot, which);
            arm_in(q.arms, slot) = which;
            CHECK(which == 0 || (there > 0 && there + arm_costs(q, slot, 0) > 0), "%s", "which == 0 || (there > 0 && there + arm_costs(q, slot, 0) > 0)");
        }
}

}   // namespace

int main()
{
    lasers();
    guns();
    missiles();
    prices();
    return all_checked("arms");
}
