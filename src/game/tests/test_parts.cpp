// What a ship is made of: who hits what, what is missing then, who mends it, and how long one can breathe.
#include "game/journey.h"
#include "game/sim/hull.h"
#include "game/sim/weapons.h"
#include "game/tests/check.h"
#include "game/tests/numbers.h"

#include <algorithm>
#include <cmath>

namespace {

Tuning g_tuning = committed_tuning();
const ShipParts& parts_of(ShipKind kind) { return g_tuning.hulls.parts[static_cast<size_t>(kind)]; }
size_t first(ShipKind kind, PartKind part) { return static_cast<size_t>(std::ranges::find(parts_of(kind), part, &PartNumbers::kind) - parts_of(kind).begin()); }

void lists()
{
    std::array<ShipParts, kPartShips> out;
    out[0].push_back({});
    for (const char* bad : {"fighter engine 0 0 0 1", "fighter engine 0 0 0 1 2 3", "figther engine 0 0 0 1 2", "fighter engin 0 0 0 1 2", "fighter engine 0 0 0 0 2", "fighter engine nan 0 0 1 2", "fighter engine 0 0 0 1 -2", "fighter engine 0 0 1e9 1 2"})
        CHECK(!parts_read(bad, out).empty() && out[0].size() == 1, "'%s' is taken", bad);
    std::string many;
    for (size_t i = 0; i < kMostShipParts; ++i) many += "heavy engine 0 0 0 1 2 # one more\n";
    CHECK(parts_read(many, out).empty() && out[1].size() == kMostShipParts && out[0].empty(), "as many as a ship may have");
    CHECK(!parts_read(many + "heavy engine 0 0 0 1 2", out).empty(), "and not one more");
    // All of ours lie in their ships.
    for (const ShipKind kind : {ShipKind::Fighter, ShipKind::Light, ShipKind::Heavy}) {
        const HullShape& shape = *g_tuning.hulls.of[static_cast<size_t>(kind)];
        CHECK(parts_of(kind).size() >= 7, "%zu parts", parts_of(kind).size());
        for (const PartNumbers& p : parts_of(kind)) CHECK(hull_distance(shape, glm::dvec3(p.place)) < 0.3, "%s of ship %d is %.2f m outside", kPartNames[static_cast<size_t>(p.kind)], static_cast<int>(kind), hull_distance(shape, glm::dvec3(p.place)));
    }
}

// Somebody shoots at a part of a ship that stands still, from a side.
struct Range {
    World world;
    std::vector<Event> events;
    uint32_t me = 0, you = 0;
    Range(ShipKind kind, float shield, const glm::dvec3& from)
    {
        Ship& it = world_add(world, g_tuning, kind, 1, {});
        it.shield = shield, it.hull = 1, you = it.id;
        me = world_add(world, g_tuning, ShipKind::Fighter, 0, from, glm::quatLookAt(glm::normalize(-from), std::abs(glm::normalize(from).y) < 0.9 ? glm::dvec3(0, 1, 0) : glm::dvec3(0, 0, 1))).id;
        world_find(world, me)->armed = 1;
    }
    Ship& it() { return *world_find(world, you); }
    void shoots(size_t part, bool gun, double seconds)
    {
        for (int i = 0; i < static_cast<int>(seconds / kStep) && world_find(world, you); ++i) {
            it().hull = std::max(it().hull, 0.9f), it().unhurt = 0;           // only its parts count here
            ShipInput in;
            in.armed = true, in.second = gun, in.first = !gun, in.assist_off = true;
            in.aim = aim_at(*world_find(world, me), part_place(it(), parts_of(it().kind)[part]));
            world_step(world, {}, g_tuning, std::vector<Command>{{me, in}}, events);
        }
    }
    int count(Event::What what) const { return static_cast<int>(std::ranges::count(events, what, &Event::what)); }
};

void hits()
{
    // Each part of each ship is hurt by whoever aims at it, from at least one side.
    for (const ShipKind kind : {ShipKind::Fighter, ShipKind::Light, ShipKind::Heavy})
        for (size_t i = 0; i < parts_of(kind).size(); ++i) {
            float best = 1;
            for (const glm::dvec3 from : {glm::dvec3(0, 260, 30), glm::dvec3(0, -260, 30), glm::dvec3(260, 20, 20), glm::dvec3(-260, 20, 20), glm::dvec3(10, 15, 260), glm::dvec3(10, 15, -260)}) {
                Range r(kind, 0, from);
                r.shoots(i, true, 1.5);
                best = std::min(best, r.it().parts[i]);
            }
            CHECK(best < 0.75f, "%s %zu of ship %d cannot be hit: %.2f", kPartNames[static_cast<size_t>(parts_of(kind)[i].kind)], i, static_cast<int>(kind), static_cast<double>(best));
        }
    // The gun takes an engine apart, the laser hardly; with a shield neither.
    const size_t engine = first(ShipKind::Light, PartKind::Engine);
    Range gun(ShipKind::Light, 0, {-40, 30, 250}), laser(ShipKind::Light, 0, {-40, 30, 250}), shield(ShipKind::Light, 1, {-40, 30, 250});
    gun.shoots(engine, true, 2), laser.shoots(engine, false, 2);
    for (int i = 0; i < 8; ++i) shield.it().shield = 1, shield.shoots(engine, true, 0.25);
    std::printf("two seconds at an engine: the gun leaves %.2f of it, the laser %.2f, and behind a shield %.2f\n", static_cast<double>(gun.it().parts[engine]), static_cast<double>(laser.it().parts[engine]), static_cast<double>(shield.it().parts[engine]));
    CHECK(gun.it().parts[engine] == 0 && gun.count(Event::What::PartOut) == 1, "out, and told once");
    CHECK(laser.it().parts[engine] > 0.45f && laser.it().parts[engine] < 1 && shield.it().parts[engine] == 1, "barely, and not at all");

    // A missile hurts what is near, and nothing at the other end.
    Ship s = world_add(gun.world, g_tuning, ShipKind::Heavy, 1, {});
    std::vector<Event> events;
    parts_hit(s, parts_of(ShipKind::Heavy), 1, 50, {-7.4, 1, 14}, {0, -1, 0}, static_cast<double>(g_tuning.missile.parts_near), events);
    CHECK(s.parts[0] < 0.6f && s.parts[1] == 1 && s.parts[first(ShipKind::Heavy, PartKind::Sensors)] == 1, "%.2f of the engine beside it", static_cast<double>(s.parts[0]));
}

void failures()
{
    World world;
    Ship ship = world_add(world, g_tuning, ShipKind::Fighter, 0, {});
    const ShipNumbers& n = g_tuning.ships[0];
    const ShipParts& parts = parts_of(ShipKind::Fighter);
    const auto now = [&] { return weakened(n, ship, parts); };
    CHECK(now() == n, "a whole ship can do what the table says");
    const size_t left = first(ShipKind::Fighter, PartKind::Engine), generator = first(ShipKind::Fighter, PartKind::Generator), shields = first(ShipKind::Fighter, PartKind::Shields), laser = first(ShipKind::Fighter, PartKind::Laser);
    ship.parts[left] = 0.55f;
    CHECK(now() == n, "down to one half nobody notices");
    ship.parts[left] = 0;
    CHECK(std::abs(now().speed - 0.5f * n.speed) < 0.01f && now().turning < 0.7f * n.turning && now().turning > 0.4f * n.turning, "one engine: half as fast");
    ship.parts[left + 1] = 0;
    CHECK(std::abs(now().speed - kLeastEngine * n.speed) < 0.01f && now().turning > 0.3f * n.turning, "none: no stone either");
    ship.parts = whole_parts(), ship.parts[generator] = 0;
    CHECK(now().boost == n.speed && std::abs(now().shield_back - 0.5f * n.shield_back) < 1e-5f, "no power: no boost, half a shield");
    ship.parts = whole_parts(), ship.parts[shields] = 0;
    CHECK(now().shield_back == 0, "it does not come back");
    ship.parts = whole_parts(), ship.parts[laser] = 0;
    CHECK(std::abs(now().laser - 0.5f * n.laser) < 0.01f, "one of two lasers");

    // A gun that is out does not shoot, sensors that are out find nobody.
    for (const PartKind kind : {PartKind::Gun, PartKind::Sensors}) {
        Range r(ShipKind::Heavy, 1, {0, 0, 600});
        world_find(r.world, r.me)->parts[first(ShipKind::Fighter, kind)] = 0;
        for (int i = 0; i < 360; ++i) {
            world_find(r.world, r.me)->mending = 0;
            ShipInput in;
            in.armed = in.second = in.missile = true, in.aim = aim_at(*world_find(r.world, r.me), r.it().place);
            world_step(r.world, {}, g_tuning, std::vector<Command>{{r.me, in}}, r.events);
        }
        CHECK((r.count(Event::What::GunShot) == 0) == (kind == PartKind::Gun) && (r.count(Event::What::MissileAway) == 0) == (kind == PartKind::Sensors), "%s: %d shots, %d missiles", kPartNames[static_cast<size_t>(kind)], r.count(Event::What::GunShot), r.count(Event::What::MissileAway));
    }
}

// A Lancer has a lance on its crest and guns in its flanks, and each of them is a part of its own: the one that is out does not shoot, and the other shoots as before.
void lance_or_guns()
{
    const ShipParts& parts = parts_of(ShipKind::Lancer);
    std::vector<size_t> weapons;
    for (size_t i = 0; i < parts.size(); ++i) if (parts[i].kind == PartKind::Weapon || parts[i].kind == PartKind::Laser || parts[i].kind == PartKind::Gun) weapons.push_back(i);
    CHECK(weapons.size() == 2 && parts[weapons[0]].place.y > 1 && parts[weapons[1]].place.y < 0, "the lance, then the guns");
    int whole[2] = {};
    for (const int out : {-1, 0, 1}) {
        World world;
        std::vector<Event> events;
        const uint32_t id = world_add(world, g_tuning, ShipKind::Lancer, 1, {}).id;
        world_find(world, id)->armed = 1;
        if (out >= 0) world_find(world, id)->parts[weapons[static_cast<size_t>(out)]] = 0;
        for (int i = 0; i < 240; ++i) {
            ShipInput in;
            in.armed = in.first = in.second = true;
            world_step(world, {}, g_tuning, std::vector<Command>{{id, in}}, events);
        }
        const int shines = static_cast<int>(std::ranges::count(events, Event::What::Laser, &Event::what)), shots = static_cast<int>(std::ranges::count(events, Event::What::GunShot, &Event::what));
        if (out < 0) whole[0] = shines, whole[1] = shots;
        CHECK(shines == (out == 0 ? 0 : whole[0]) && shots == (out == 1 ? 0 : whole[1]) && whole[0] > 0 && whole[1] > 0, "out: %d, %d steps of light and %d shots, whole %d and %d", out, shines, shots, whole[0], whole[1]);
    }
}

void mends()
{
    World world;
    const uint32_t id = world_add(world, g_tuning, ShipKind::Fighter, 0, {}).id;
    std::vector<Event> events;
    const auto run = [&](double seconds) { for (int i = 0; i < static_cast<int>(seconds / kStep); ++i) world_step(world, {}, g_tuning, {}, events); };
    const auto ship = [&]() -> Ship& { return *world_find(world, id); };
    ship().parts[0] = ship().parts[3] = 0;
    run(kMendsAfter - 1);
    CHECK(ship().parts[0] == 0, "it takes its time");
    run(2);
    CHECK(ship().parts[0] == kMendedTo && ship().parts[3] == 0, "one after the other");
    run(kMendsAfter + 1);
    CHECK(ship().parts[3] == kMendedTo && std::ranges::count(events, Event::What::PartBack, &Event::what) == 2, "then the next");
    ship().parts[0] = 0;
    run(3 * kMendsAfter);
    CHECK(ship().parts[0] == 0, "only once for each");
    parts_mend(ship(), 0.5f, 0.6f);
    CHECK(ship().parts[0] == 0 && ship().parts[3] == 0.6f, "under way what is out stays out");
    parts_mend(ship(), 0.5f, 1), parts_mend(ship(), 0.5f, 1);
    CHECK(ship().parts[0] == 1 && ship().mended == 0, "a yard mends all of it, and then he can do it again");
}

void breathes()
{
    // In a fight, and in fast flight: two minutes, and it is over.
    System system;
    CHECK(system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", system).empty(), "a system");
    const size_t air = first(ShipKind::Fighter, PartKind::Air);
    for (const bool flies_fast : {false, true}) {
        Journey j = journey_begin(3, system, g_tuning, false);
        j.holds_drive = true;               // the whole drive
        j.caught = 0;
        std::vector<Event> events;
        const auto me = [&] { return world_find(j.fight.world, j.fight.player); };
        me()->place += glm::dvec3(4e8, 3e8, 0);
        if (flies_fast) {
            me()->facing = glm::quatLookAt(glm::normalize(glm::dvec3(0.3, 1, 0.2)), glm::dvec3(1, 0, 0)), j.drive.goal = 1;
            (void)journey_step(j, {}, true, events);
            for (int i = 0; i < 120 * 5; ++i) (void)journey_step(j, {}, false, events);
            CHECK(j.drive.state == Drive::State::On, "under way");
        }
        me()->parts[air] = 0, me()->mended = ~0ull;
        double seconds = 0;
        for (; seconds < 200 && me(); seconds += kStep) (void)journey_step(j, {}, false, events);
        std::printf("without life support%s: %.1f s\n", flies_fast ? ", in fast flight" : "", seconds);
        CHECK(std::abs(seconds - kAir) < 1, "%.1f s", seconds);
    }
    // Mended in time, he has all of it again.
    Fight f = fight_begin(3, g_tuning, false);
    std::vector<Event> events;
    f.next_wave = 1e9;
    world_find(f.world, f.player)->parts[air] = 0;
    for (int i = 0; i < 120 * 30; ++i) fight_step(f, {}, events);
    CHECK(std::abs(f.air - (kAir - 30)) < 0.1, "%.1f s are left", f.air);
    for (int i = 0; i < 120 * 12; ++i) fight_step(f, {}, events);
    CHECK(f.air == kAir && world_find(f.world, f.player), "somebody on board has brought it back");
}

}   // namespace

int main()
{
    if (const std::string wrong = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !wrong.empty()) return std::printf("FAIL %s\n", wrong.c_str()), 1;
    lists(), hits(), failures(), lance_or_guns(), mends(), breathes();
    return all_checked("parts");
}
