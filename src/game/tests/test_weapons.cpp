// Lasers, guns, missiles, flares, shields and hulls, on ships that do as they are told.
#include "game/sim/touch.h"
#include "game/sim/weapons.h"
#include "game/tests/check.h"
#include "game/tests/numbers.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <optional>
#include <set>

namespace {

const Tuning g_tuning = committed_tuning();
const ShipNumbers& numbers(ShipKind kind) { return g_tuning.ships[static_cast<int>(kind)]; }

// Ships that do what a function says, and all that happened to them.
struct Range {
    World world;
    RockGrid rocks;
    std::vector<Event> events;                     // of all steps
    std::map<uint32_t, std::function<ShipInput(const World&, const Ship&)>> hands;

    uint32_t add(ShipKind kind, uint8_t side, glm::dvec3 place, glm::dvec3 speed = {}, bool looks_back = false)
    {
        Ship& s = world_add(world, g_tuning, kind, side, place, looks_back ? glm::angleAxis(glm::radians(180.0), glm::dvec3(0, 1, 0)) : glm::dquat(1, 0, 0, 0));
        s.speed = speed, s.armed = 1;
        s.throttle = std::clamp(static_cast<float>(glm::dot(speed, nose_of(s)) / static_cast<double>(numbers(kind).speed)), 0.0f, 1.0f);
        return s.id;
    }
    void step()
    {
        std::vector<Command> commands;
        for (const Ship& s : world.ships)
            if (const auto hand = hands.find(s.id); hand != hands.end()) commands.push_back({s.id, hand->second(world, s)});
        world_step(world, rocks, g_tuning, commands, events);
    }
    // Steps until something is true: the seconds that it took, or -1.
    double until(double most, const std::function<bool()>& done)
    {
        for (int i = 0; i < static_cast<int>(most / kStep); ++i) {
            if (done()) return i * kStep;
            step();
        }
        return done() ? most : -1;
    }
    void run(double seconds) { until(seconds, [] { return false; }); }
    int count(Event::What what, uint32_t ship = 0) const
    {
        return static_cast<int>(std::count_if(events.begin(), events.end(), [&](const Event& e) { return e.what == what && (!ship || e.ship == ship); }));
    }
    const Ship* ship(uint32_t id) const { return world_find(world, id); }
};

// Pulls some triggers and aims at the middle of somebody, or at the place where a shot meets them.
auto shooter(uint32_t target, bool laser, bool gun, bool missile = false)
{
    return [=](const World& w, const Ship& me) {
        ShipInput in;
        if (const Ship* t = world_find(w, target)) {
            in.aim = aim_at(me, gun ? lead_place(me, *t, g_tuning.gun.speed) : t->place);
            in.laser = laser, in.gun = gun, in.missile = missile, in.armed = true;
        }
        return in;
    };
}

// Out of the hull and into it: how long that takes, what shoots meanwhile, and that one may think better of it.
void mounts()
{
    const auto fires = [](const Range& r, uint32_t id) { return r.count(Event::What::Laser, id) + r.count(Event::What::GunShot, id) + r.count(Event::What::MissileAway, id); };
    Range r;
    const uint32_t me = r.add(ShipKind::Fighter, 0, {}), you = r.add(ShipKind::Heavy, 1, {0, 0, -900});
    world_find(r.world, me)->armed = 0;
    bool out = false, flare = false;
    r.hands[me] = [&](const World& w, const Ship& s) {
        ShipInput in = shooter(you, true, true, true)(w, s);
        in.armed = out, in.flare = flare;
        return in;
    };
    r.run(5);
    CHECK(fires(r, me) == 0 && r.ship(me)->lock == 0 && r.ship(me)->heat == 0 && r.count(Event::What::WeaponsMove, me) == 0, "with its weapons in the hull it shoots, or looks for a target");
    flare = true, r.step(), flare = false;
    CHECK(r.count(Event::What::FlareOut, me) == 1, "flares are no weapons");

    out = true;
    const double took = r.until(5, [&] { return fires(r, me) > 0; });
    CHECK(std::abs(took - static_cast<double>(g_tuning.mount.out)) < 0.02, "the first shot after %.2f s", took);
    CHECK(r.count(Event::What::WeaponsMove, me) == 1 && r.count(Event::What::WeaponsLock, me) == 1 && r.ship(me)->armed == 1, "told once: they move, they lock");
    CHECK(r.until(20, [&] { return r.count(Event::What::MissileAway, me) > 0; }) >= 0, "a missile finds its target then");

    out = false;
    r.step();
    r.events.clear();
    r.run(0.5 * static_cast<double>(g_tuning.mount.in));
    CHECK(fires(r, me) == 0 && r.ship(me)->armed > 0.3f && r.ship(me)->armed < 0.7f, "on the way in nothing fires: %.2f", static_cast<double>(r.ship(me)->armed));
    out = true;
    const double back = r.until(5, [&] { return fires(r, me) > 0; });
    CHECK(back > 0.3 * static_cast<double>(g_tuning.mount.out) && back < 0.7 * static_cast<double>(g_tuning.mount.out), "half of the way back is half of the time: %.2f s", back);

    // Those who stand have nothing to put away, and nobody else begins with his weapons out.
    World w;
    for (int k = 0; k < kShipKinds; ++k) {
        const Ship& s = world_add(w, g_tuning, static_cast<ShipKind>(k), 1, {});
        CHECK(s.armed == (flies(s.kind) && !capital(s.kind) ? 0.0f : 1.0f), "kind %d begins with %.1f", k, static_cast<double>(s.armed));
    }
}

void laser()
{
    Range r;
    const uint32_t me = r.add(ShipKind::Fighter, 0, {}), you = r.add(ShipKind::Heavy, 1, {0, 0, -900});
    r.hands[me] = shooter(you, true, false);
    r.step();
    CHECK(r.count(Event::What::Laser) == 1 && r.count(Event::What::HitShield) == 1, "it hits in the same step");
    for (const Event& e : r.events) {
        if (e.what == Event::What::Laser) CHECK(e.ship == me && std::abs(e.at.z + 900) < 30, "the beam ends at %.1f", e.at.z);
        if (e.what == Event::What::HitShield) CHECK(e.ship == you && e.other == me && e.normal.z > 0.9f, "whom, by whom, and on which side");
    }
    const float per_step = numbers(ShipKind::Fighter).laser * static_cast<float>(kStep);
    CHECK(std::abs((1 - r.ship(you)->shield) - per_step * g_tuning.laser.on_shield / numbers(ShipKind::Heavy).shield) < 1e-6f, "the shield loses %f", 1 - r.ship(you)->shield);
    r.world.ships[1].shield = 0;
    r.step();
    CHECK(std::abs((1 - r.ship(you)->hull) - per_step * g_tuning.laser.on_hull / numbers(ShipKind::Heavy).hull) < 1e-6f, "the hull loses %f", 1 - r.ship(you)->hull);
    CHECK(g_tuning.laser.on_shield == 1.5f && g_tuning.laser.on_hull == 0.6f, "the plan's factors");

    // Out of range, beside it, one's own side, and behind a rock.
    const auto harmless = [](glm::dvec3 at, uint8_t side, std::vector<Rock> rocks, glm::vec3 aside) {
        Range q;
        q.rocks = RockGrid(std::move(rocks));
        const uint32_t a = q.add(ShipKind::Fighter, 0, {}), b = q.add(ShipKind::Light, side, at);
        q.hands[a] = [=](const World& w, const Ship& s) {
            ShipInput in = shooter(b, true, true)(w, s);
            in.aim += aside;
            return in;
        };
        q.run(3);
        return q.ship(b) && q.ship(b)->shield == 1 && q.count(Event::What::HitShield) == 0;
    };
    CHECK(!harmless({0, 0, -600}, 1, {}, {}), "nothing in the way");
    CHECK(harmless({0, 0, -600}, 0, {}, {}), "one's own side");
    CHECK(harmless({0, 0, -600}, 1, {}, {0.05f, 0, 0}), "30 m beside it");
    CHECK(harmless({0, 0, -3500}, 1, {}, {}), "too far");
    Rock rock;
    rock.place = {0, 0, -300}, rock.size = 20;
    CHECK(harmless({0, 0, -600}, 1, {rock}, {}), "behind a rock");
}

void heat()
{
    Range r;
    const uint32_t me = r.add(ShipKind::Fighter, 0, {}), you = r.add(ShipKind::Heavy, 1, {0, 0, -900});
    r.hands[me] = shooter(you, true, false);
    const auto fires = [&] {
        const size_t before = r.events.size();
        r.step();
        return std::any_of(r.events.begin() + static_cast<std::ptrdiff_t>(before), r.events.end(), [](const Event& e) { return e.what == Event::What::Laser; });
    };
    int on = 0, off = 0, again = 0;
    while (fires() && on < 5000) ++on;
    CHECK(std::abs(on * kStep - 4) < 0.05, "%.2f s of fire", on * kStep);
    CHECK(r.ship(me)->overheated, "it says so");
    while (!fires() && off < 5000) ++off;
    CHECK(std::abs(r.ship(me)->heat - 0.5f) < 0.02f && !r.ship(me)->overheated, "it fires again with %.2f of its heat", r.ship(me)->heat);
    CHECK(std::abs(off * kStep - 2) < 0.05, "after %.2f s", off * kStep);
    while (fires() && again < 5000) ++again;
    CHECK(std::abs(again * kStep - 2) < 0.05, "and %.2f s long", again * kStep);
    r.hands.clear();
    r.run(5);
    CHECK(r.ship(me)->heat == 0, "cold: %f", r.ship(me)->heat);
}

void gun()
{
    // Whoever flies steadily is hit where the mark says, at any distance, whatever both do.
    for (const double distance : {200.0, 800.0, 1500.0})
        for (const glm::dvec3 speed : {glm::dvec3(0), glm::dvec3(120, 30, 0), glm::dvec3(0, 0, -180), glm::dvec3(-100, 0, 60)}) {
            Range r;
            const uint32_t me = r.add(ShipKind::Fighter, 0, {}, {0, 0, -180}), you = r.add(ShipKind::Heavy, 1, {0, 0, -distance});
            Ship* target = world_find(r.world, you);
            target->speed = speed;
            bool fired = false;
            r.hands[me] = [&](const World& w, const Ship& s) {
                ShipInput in = shooter(you, false, true)(w, s);
                in.gun = !fired, in.armed = true;
                fired = true;
                return in;
            };
            r.hands[you] = [](const World&, const Ship&) { ShipInput in; in.assist_off = true; return in; };
            const double lead = glm::degrees(std::acos(glm::dot(glm::normalize(lead_place(*r.ship(me), *r.ship(you), 900)), glm::dvec3(0, 0, -1))));
            if (lead > kAimCone) continue;
            const double after = r.until(2.5, [&] { return r.count(Event::What::HitShield) > 0; });
            CHECK(after > 0, "missed at %.0f m, target at (%.0f, %.0f, %.0f) m/s", distance, speed.x, speed.y, speed.z);
            CHECK(r.count(Event::What::GunShot) == 1, "%d shots", r.count(Event::What::GunShot));
        }
    // A shot carries the speed of its ship.
    Range r;
    const uint32_t me = r.add(ShipKind::Fighter, 0, {}, {50, 0, -180});
    r.hands[me] = [](const World&, const Ship&) { ShipInput in; in.gun = in.assist_off = in.armed = true; return in; };
    r.step();
    CHECK(r.world.shots.size() == 1 && glm::length(r.world.shots[0].speed - glm::dvec3(50, 0, -1080)) < 1e-3, "its speed");
    r.run(1);
    CHECK(std::abs(r.count(Event::What::GunShot) - 1 / g_tuning.gun.every) < 2, "%d shots in a second", r.count(Event::What::GunShot));
    r.hands.clear();
    r.run(3);
    CHECK(r.world.shots.empty(), "shots do not fly for ever");
    // Nobody can be overtaken by nothing: a target that is faster than the shot has no place to aim at.
    Ship a, b;
    b.place = {0, 0, -100}, b.speed = {0, 0, -2000};
    CHECK(lead_place(a, b, 900) == b.place, "no such place");
    // Rocks stop shots, also small ones.
    for (const float size : {1.0f, 40.0f}) {
        Range q;
        Rock rock;
        rock.place = {0, 0, -200}, rock.size = size;
        q.rocks = RockGrid({rock});
        const uint32_t from = q.add(ShipKind::Fighter, 0, {}), to = q.add(ShipKind::Heavy, 1, {0, 0, -600});
        q.hands[from] = shooter(to, false, true);
        q.run(2);
        CHECK(q.count(Event::What::HitShield) == 0 && q.count(Event::What::HitRock) > 5, "through a rock of %.0f m", size);
    }
}

void shields()
{
    // With both weapons for a moment, until the shield is gone; then nobody shoots.
    Range r;
    const uint32_t me = r.add(ShipKind::Fighter, 0, {}), you = r.add(ShipKind::Heavy, 1, {0, 0, -500});
    r.hands[me] = shooter(you, true, true);
    CHECK(r.until(20, [&] { return r.ship(you)->hull < 0.97f; }) > 0, "it holds for ever");
    CHECK(r.count(Event::What::ShieldDown, you) == 1 && r.ship(you)->shield == 0, "down, told once");
    r.hands.clear();
    r.run(1);                                      // the last shots arrive
    const float hull = r.ship(you)->hull;
    CHECK(r.until(10, [&] { return r.ship(you)->shield > 0; }) > 2, "it does not come back at once");
    CHECK(r.count(Event::What::ShieldBack, you) == 1, "told %d times", r.count(Event::What::ShieldBack, you));
    r.run(60);
    CHECK(r.ship(you)->shield == 1 && r.ship(you)->hull == hull, "all of the shield, nothing of the hull");

    // Exactly: one hit, then 4 seconds.
    Range q;
    const uint32_t one = q.add(ShipKind::Fighter, 0, {}), two = q.add(ShipKind::Heavy, 1, {0, 0, -500});
    q.hands[one] = shooter(two, true, false);
    q.step();
    q.hands.clear();
    const float left = q.ship(two)->shield;
    const double after = q.until(10, [&] { return q.ship(two)->shield > left; });
    CHECK(std::abs(after - 4) < 0.05, "it comes back after %.2f s", after);
}

// How long a kind of ship lasts, if so many others hold their lasers on it.
double lasts(ShipKind target, ShipKind from, int how_many)
{
    Range r;
    const uint32_t you = r.add(target, 1, {0, 0, -400});
    for (int i = 0; i < how_many; ++i) {
        const uint32_t me = r.add(from, 0, {60 * i, 0, 0});
        r.hands[me] = shooter(you, true, false);
    }
    return r.until(120, [&] { return !r.ship(you); });
}

void how_long()
{
    const double light = lasts(ShipKind::Light, ShipKind::Fighter, 1), player = lasts(ShipKind::Fighter, ShipKind::Light, 2), heavy = lasts(ShipKind::Heavy, ShipKind::Fighter, 1);
    std::printf("under a steady laser: a light enemy %.1f s, a heavy one %.1f s, the player under two enemies %.1f s\n", light, heavy, player);
    CHECK(light >= 4 && light <= 8, "a light enemy lasts %.1f s", light);
    CHECK(player >= 15 && player <= 25, "the player lasts %.1f s", player);
    CHECK(heavy > 2 * light, "a heavy one lasts %.1f s", heavy);
}

void aims()
{
    Range r;
    const uint32_t me = r.add(ShipKind::Fighter, 0, {}), left = r.add(ShipKind::Light, 1, {-60, 0, -600}), right = r.add(ShipKind::Light, 1, {60, 0, -900});
    r.add(ShipKind::Light, 0, {0, 0, -300});                 // a friend
    r.add(ShipKind::Light, 1, {600, 0, -600});               // beside the cone
    r.add(ShipKind::Light, 1, {0, 0, 300});                  // behind
    Ship& ship = *world_find(r.world, me);
    CHECK(aimed_at(r.world, ship) == right, "the one that is nearest to the aim, not the closest");
    ship.aim = aim_at(ship, {-60, 0, -600});
    CHECK(aimed_at(r.world, ship) == left, "the other one");
    CHECK(glm::length(aim_of(ship) - glm::normalize(glm::dvec3(-60, 0, -600))) < 1e-6, "as a direction in the world");
    ship.facing = glm::angleAxis(glm::radians(90.0), glm::dvec3(0, 1, 0));
    CHECK(aimed_at(r.world, ship) == 0, "nobody there");
}

// One missile from behind at somebody who flies on, and does something when it is that many seconds away. True: hit.
struct Chase { bool hit = false, went_off = false; double nearest = 1e9; };
Chase chase(double distance, const glm::dvec3& turn, double moment, bool flares, glm::dvec3 speed = {0, 0, -150}, bool back = false, ShipKind from = ShipKind::Light, uint32_t luck = 0)
{
    Range r;
    r.world.next_id += luck;
    const uint32_t me = r.add(from, 0, {}, {0, 0, -100}), you = r.add(ShipKind::Fighter, 1, {0, 0, -distance}, speed, back);
    r.hands[me] = shooter(you, false, false, true);
    CHECK(r.until(5, [&] { return !r.world.missiles.empty(); }) > 0, "no missile");
    r.world.ships.erase(r.world.ships.begin());              // one is enough
    Chase c;
    bool turns = false;
    if (from == ShipKind::Fighter) std::ranges::find(r.world.ships, you, &Ship::id)->flares = 1;           // as many as a raider has
    r.hands[you] = [&](const World& w, const Ship& s) {
        ShipInput in;
        if (!w.missiles.empty()) {
            const glm::dvec3 off = s.place - w.missiles[0].place;
            const double far_now = glm::length(off), closing = glm::dot(w.missiles[0].speed - s.speed, off) / far_now;
            if (closing > 0 && far_now / closing < moment) turns = true;
        }
        if (turns && !flares) in.turn = turn, in.boost = true;
        if (turns && flares) in.flare = true;
        return in;
    };
    for (int i = 0; i < 1200 && !r.world.missiles.empty(); ++i) {
        r.step();
        if (const Ship* s = r.ship(you); s && !r.world.missiles.empty()) c.nearest = std::min(c.nearest, glm::length(s->place - r.world.missiles[0].place));
    }
    c.hit = r.count(Event::What::HitShield, you) + r.count(Event::What::HitHull, you) > 0;
    c.went_off = r.count(Event::What::Explosion) > 0;
    return c;
}

void missiles()
{
    // Two seconds of aim, without a break.
    Range r;
    const uint32_t me = r.add(ShipKind::Fighter, 0, {}), you = r.add(ShipKind::Heavy, 1, {0, 0, -1500});
    r.hands[me] = shooter(you, false, false, true);
    const double after = r.until(10, [&] { return r.count(Event::What::MissileAway) > 0; });
    CHECK(std::abs(after - 2) < 0.05, "after %.2f s", after);
    CHECK(r.ship(me)->missiles == numbers(ShipKind::Fighter).missiles - 1, "one less");
    CHECK(r.until(10, [&] { return r.count(Event::What::HitShield, you) > 0; }) > 0, "it hits");
    Range q;
    const uint32_t a = q.add(ShipKind::Fighter, 0, {}), b = q.add(ShipKind::Heavy, 1, {0, 0, -1500});
    q.hands[a] = [&](const World& w, const Ship& s) {
        ShipInput in = shooter(b, false, false, true)(w, s);
        if (w.step % 200 == 199) in.aim = aim_at(s, {0, 100, 100}), q.world.ships[0].facing = glm::angleAxis(glm::radians(90.0), glm::dvec3(0, 1, 0));
        else q.world.ships[0].facing = {1, 0, 0, 0};
        return in;
    };
    q.run(10);
    CHECK(q.count(Event::What::MissileAway) == 0, "somebody who looks away every 1.7 s gets none");
    // They run out.
    r.run(60);
    CHECK(r.count(Event::What::MissileAway) == static_cast<int>(numbers(ShipKind::Fighter).missiles) || !r.ship(you), "%d missiles", r.count(Event::What::MissileAway));

    // Whoever flies on is hit: away, across, towards it, and with boost.
    for (const double distance : {700.0, 1500.0}) {
        CHECK(chase(distance, {}, 0, false).hit, "flies away, %.0f m", distance);
        CHECK(chase(distance, {}, 0, false, {0, 0, 150}, true).hit, "comes closer, %.0f m", distance);
    }
    CHECK(chase(700, {0, 0.1, 0}, 9, false, {0, 0, -100}).hit, "a slow turn is not enough");
    // A hard turn with boost at the right moment.
    int missed = 0, all = 0;
    for (const double distance : {800.0, 1400.0})
        for (const glm::dvec3 turn : {glm::dvec3(1, 0, 0), glm::dvec3(0, 1, 0), glm::dvec3(-0.7, 0.7, 0)})
            for (const double moment : {0.5, 0.6, 0.7, 0.8, 0.9, 1.0}) {
                const Chase c = chase(distance, turn, moment, false);
                missed += !c.hit, ++all;
                if (c.hit) std::printf("  hit all the same: %.0f m, a turn %.1f s before\n", distance, moment);
                CHECK(c.went_off, "it goes off somewhere");
            }
    std::printf("a hard turn 0.5 to 1 s before: %d of %d missiles miss\n", missed, all);
    CHECK(missed * 10 >= all * 8, "only %d of %d miss", missed, all);
    // Too early does not help, and too late neither.
    int early = 0, late = 0;
    for (const double distance : {800.0, 1400.0}) early += chase(distance, {1, 0, 0}, 2.5, false).hit, late += chase(distance, {1, 0, 0}, 0.1, false).hit;
    std::printf("2.5 s before: %d of 2 hit; 0.1 s before: %d of 2\n", early, late);
    CHECK(early == 2 && late == 2, "there is a right moment, and it is neither early nor late");
    // A flare, whenever.
    for (const double moment : {0.6, 1.0, 1.5}) {
        const Chase c = chase(1200, {}, moment, true);
        CHECK(!c.hit && c.went_off, "a flare %.1f s before: hit %d, nearest %.0f m", moment, c.hit, c.nearest);
    }
    // Those of a fighter are better ones: hardly anybody turns away from them, most flares do not help, and a raider who is hit has not much left.
    int ours = 0, tries = 0, fooled = 0;
    for (const double distance : {800.0, 1400.0})
        for (const glm::dvec3 turn : {glm::dvec3(1, 0, 0), glm::dvec3(0, 1, 0), glm::dvec3(-0.7, 0.7, 0)})
            for (const double moment : {0.5, 0.7, 0.9}) ours += chase(distance, turn, moment, false, {0, 0, -150}, false, ShipKind::Fighter).hit, ++tries;
    for (int i = 0; i < 60; ++i) fooled += !chase(1200, {}, 1, true, {0, 0, -150}, false, ShipKind::Fighter, 10 * static_cast<uint32_t>(i)).hit;
    std::printf("a fighter's missiles: %d of %d hit in spite of a hard turn, %d of 60 follow a flare\n", ours, tries, fooled);
    CHECK(ours * 10 >= tries * 7 && fooled > 9 && fooled < 33, "they are better");
    Range h;
    const uint32_t from = h.add(ShipKind::Fighter, 0, {}, {0, 0, -100}), raider = h.add(ShipKind::Light, 1, {0, 0, -900}, {0, 0, -100});
    h.hands[from] = shooter(raider, false, false, true);
    CHECK(h.until(12, [&] { return h.count(Event::What::HitHull) > 0; }) > 0 && (!h.ship(raider) || (h.ship(raider)->shield <= 0 && h.ship(raider)->hull < 0.4f)), "one hit: hull %.2f", h.ship(raider) ? h.ship(raider)->hull : 0);
    // Rocks stop them.
    Range s;
    const uint32_t x = s.add(ShipKind::Fighter, 0, {}), y = s.add(ShipKind::Heavy, 1, {0, 0, -1500});
    s.hands[x] = shooter(y, false, false, true);
    s.until(5, [&] { return !s.world.missiles.empty(); });
    Rock rock;
    rock.place = {0, 0, -700}, rock.size = 30;
    s.rocks = RockGrid({rock});
    s.hands.clear();
    s.run(8);
    CHECK(s.ship(y)->shield == 1 && s.count(Event::What::Explosion) == 1, "a missile through a rock");
}

void bursts()
{
    int fewest = 100, most = 0;
    for (uint64_t chance = 1; chance < 40; ++chance) {
        Range r;
        r.world.chance = chance;
        const uint32_t you = r.add(ShipKind::Light, 1, {0, 0, -400}, {0, 0, -150});
        world_find(r.world, you)->hull = 0;
        r.step();
        CHECK(!r.ship(you) && r.count(Event::What::ShipGone, you) == 1 && r.count(Event::What::Explosion, you) == 1, "gone, told once");
        const int pieces = static_cast<int>(r.world.wrecks.size());
        fewest = std::min(fewest, pieces), most = std::max(most, pieces);
        for (const Wreck& w : r.world.wrecks) CHECK(glm::length(w.speed - glm::dvec3(0, 0, -150)) < 40, "a piece keeps the ship's speed");
        r.run(120);
        CHECK(r.world.wrecks.empty(), "pieces do not fly for ever");
    }
    CHECK(fewest >= 4 && most <= 8 && fewest < most, "%d to %d pieces", fewest, most);
}

// Every number that names somebody names somebody who is there, or nobody.
void names_somebody(const World& w, const char* when)
{
    std::set<uint32_t> ships, all = {0};
    for (const Ship& s : w.ships) CHECK(ships.insert(s.id).second && s.id != 0 && s.id < w.next_id, "%s: a number twice", when);
    all.insert(ships.begin(), ships.end());
    for (const Flare& f : w.flares) all.insert(f.id);
    ships.insert(0);
    for (const Ship& s : w.ships) CHECK(ships.count(s.lock_on) && ships.count(s.hurt_by), "%s: ship %u names %u, %u", when, s.id, s.lock_on, s.hurt_by);
    for (const Shot& s : w.shots) CHECK(ships.count(s.ship), "%s: a shot of %u", when, s.ship);
    for (const Missile& m : w.missiles) CHECK(ships.count(m.ship) && all.count(m.target), "%s: a missile of %u after %u", when, m.ship, m.target);
    for (const Flare& f : w.flares) CHECK(ships.count(f.ship), "%s: a flare of %u", when, f.ship);
}

// Shooter, target, a bystander and a missile vanish in the same step, in every combination and every order of the list.
void gone_together()
{
    for (int order = 0; order < 6; ++order)
        for (int who = 1; who < 8; ++who)
            for (const bool missile_too : {false, true}) {
                Range r;
                const glm::dvec3 places[3] = {{0, 0, 0}, {0, 0, -1400}, {200, 0, -700}};
                const int orders[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
                uint32_t ids[3] = {};
                for (const int i : orders[order]) ids[i] = r.add(ShipKind::Heavy, i == 1 ? 1 : 0, places[i], {}, i == 1);
                r.hands[ids[0]] = shooter(ids[1], true, true, true);
                r.hands[ids[2]] = shooter(ids[1], true, true, true);
                r.hands[ids[1]] = [&, me = ids[0]](const World& w, const Ship& s) {
                    ShipInput in = shooter(me, true, true, true)(w, s);
                    in.flare = missile_too && w.missiles.size() >= 2;
                    return in;
                };
                CHECK(r.until(5, [&] { return r.world.missiles.size() >= 2; }) > 0, "missiles");
                names_somebody(r.world, "before");
                r.events.clear();
                int gone = 0;
                for (int i = 0; i < 3; ++i)
                    if (who >> i & 1) world_find(r.world, ids[i])->hull = 0, ++gone;
                if (missile_too) r.world.missiles[0].left = 0;
                r.step();
                names_somebody(r.world, "in that step");
                CHECK(r.count(Event::What::ShipGone) == gone, "%d told of %d", r.count(Event::What::ShipGone), gone);
                for (int i = 0; i < 3; ++i) CHECK(r.count(Event::What::ShipGone, ids[i]) == (who >> i & 1), "ship %d", i);
                for (int i = 0; i < 1500; ++i) {
                    r.step();
                    if (i % 10 == 0 || i < 500) names_somebody(r.world, "later");
                }
            }
}

// A flare burns out while a missile follows it, and so does the missile's owner.
void burnt_out()
{
    Range r;
    const uint32_t you = r.add(ShipKind::Heavy, 1, {0, 0, -900});
    r.world.flares.push_back({r.world.next_id++, you, {0, 0, -900}, {}, 0.1f});
    r.world.missiles.push_back({r.world.next_id++, 0, 0, r.world.flares[0].id, {0, 0, 0}, {0, 0, -500}, 5});
    for (int i = 0; i < 60; ++i) r.step(), names_somebody(r.world, "a flare burns out");
    CHECK(r.world.flares.empty() && r.world.missiles.size() == 1 && r.world.missiles[0].target == 0, "it follows nobody");
}

}   // namespace

int main()
{
    mounts();
    laser();
    heat();
    gun();
    shields();
    how_long();
    aims();
    missiles();
    bursts();
    gone_together();
    burnt_out();
    return all_checked("weapons");
}
