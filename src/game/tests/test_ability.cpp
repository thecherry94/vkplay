// What only one kind of ship can do: that it does it, what it costs, and that nobody else can.
#include "game/fight.h"
#include "game/sim/ability.h"
#include "game/sim/burst.h"
#include "game/sim/weapons.h"
#include "game/tests/check.h"
#include "game/tests/numbers.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

const Tuning g_tuning = committed_tuning();
const RockGrid g_nothing;

struct Alone {                          // ours, and somebody 600 metres ahead who looks at him and does nothing by himself
    World world;
    std::vector<Event> events;
    explicit Alone(ShipKind kind)
    {
        world_add(world, g_tuning, kind, kOurs, {}).armed = 1;
        world_add(world, g_tuning, ShipKind::Light, kTheirs, {0, 0, -600}, glm::angleAxis(3.14159265358979, glm::dvec3(0, 1, 0))).armed = 1;
    }
    Ship& us() { return world.ships[0]; }
    Ship& them() { return world.ships[1]; }
    void run(double seconds, const ShipInput& in, const ShipInput& theirs = {})
    {
        const Command commands[] = {{1, in}, {2, theirs}};
        for (int i = 0; i < static_cast<int>(std::lround(seconds / kStep)); ++i) world_step(world, g_nothing, g_tuning, commands, events);
    }
    int count(Event::What what, float strength) const { return static_cast<int>(std::ranges::count_if(events, [&](const Event& e) { return e.what == what && e.ship == 1 && e.strength == strength; })); }
};
const ShipInput kPressed = {.ability = true};

void dark()
{
    Alone a(ShipKind::Sparrow);
    a.run(1, {.thrust = {0, 0, 1}});
    a.world.missiles.push_back({a.world.next_id++, 2, kTheirs, 1, {160, 0, -500}, {0, 0, 200}, 9, false, Arms::Seekers});
    const double fast = glm::length(a.us().speed);
    CHECK(aimed_at(a.world, a.them()) == 1, "they see him");
    a.run(kStep, kPressed);
    CHECK(hidden(a.us()) && a.world.missiles[0].target == 0 && aimed_at(a.world, a.them()) == 0, "and now they do not, and the missile has lost him");
    a.run(1, {.thrust = {0, 0, 1}, .boost = true, .first = true, .ability = true});
    CHECK(std::abs(glm::length(a.us().speed) - fast) < 1e-6 && a.count(Event::What::Laser, 0) == 0, "no engines and no guns: he drifts on");
    CHECK(a.us().shield == 1 && shield_up(a.us()) == 0, "his shield is open, but not gone");
    a.run(3.2, {});
    CHECK(!hidden(a.us()) && shield_up(a.us()) == 1 && aimed_at(a.world, a.them()) == 1, "after four seconds he is there again");
    // One press, one time; and not again before its time.
    a.run(1, kPressed);
    CHECK(a.count(Event::What::AbilityUsed, 1) == 1 && a.count(Event::What::AbilityUsed, 0) == 1 && !hidden(a.us()), "not yet: %.2f ready", static_cast<double>(ability_ready(a.us(), g_tuning)));
    a.run(static_cast<double>(g_tuning.dark.again), {});
    CHECK(ability_ready(a.us(), g_tuning) == 1, "ready");
    a.run(kStep, kPressed);
    CHECK(hidden(a.us()), "once more");
}

void open_shield()
{
    // The same burst of fire, once into the shield and once while it is open.
    float hull[2] = {}, shield[2] = {};
    for (const int uses_it : {0, 1}) {
        Alone a(ShipKind::Harrier);
        a.run(kStep, {.ability = uses_it == 1});
        a.run(0.8, {}, {.first = true, .armed = true});
        hull[uses_it] = a.us().hull, shield[uses_it] = a.us().shield;
    }
    std::printf("0.8 s of a laser: shield %.2f, hull %.2f; while it is open shield %.2f, hull %.2f\n", static_cast<double>(shield[0]), static_cast<double>(hull[0]), static_cast<double>(shield[1]), static_cast<double>(hull[1]));
    CHECK(shield[0] < 1 && hull[0] == 1, "a shield takes it");
    CHECK(shield[1] == 1 && hull[1] < 1, "an open one does not");
}

void snap_turn()
{
    const auto degrees = [](const ShipInput& first, double seconds) {
        Alone a(ShipKind::Harrier);
        a.run(2, {.thrust = {0, 0, 1}});
        const glm::dvec3 was = nose_of(a.us()), way = glm::normalize(a.us().speed);
        const double fast = glm::length(a.us().speed);
        ShipInput in = first;
        in.turn = {0, 1, 0};
        a.run(seconds, in);
        CHECK(!first.ability || (glm::distance(glm::normalize(a.us().speed), way) < 1e-6 && std::abs(glm::length(a.us().speed) - fast) < 1e-6), "it drifts on as it flew");
        return glm::degrees(std::acos(std::clamp(glm::dot(was, nose_of(a.us())), -1.0, 1.0)));
    };
    const double slow = degrees({}, 0.7), quick = degrees(kPressed, 0.7);
    std::printf("in 0.7 s the nose of a Harrier turns %.0f degrees, and %.0f with its snap turn\n", slow, quick);
    CHECK(slow < 45 && quick > 140 && quick < 190, "round it comes");
}

void nobody_else()
{
    for (int k = 0; k < static_cast<int>(kShipKinds); ++k) {
        const auto kind = static_cast<ShipKind>(k);
        if (!flies(kind) || kind == ShipKind::Sparrow || kind == ShipKind::Harrier || kind == ShipKind::Shrike || kind == ShipKind::Gyrfalcon || kind == ShipKind::Buzzard || kind == ShipKind::GnatOwn || giant(kind)) continue;
        Alone a(kind);
        a.run(0.2, kPressed);
        CHECK(a.us().ability == 0 && a.us().open == 0 && a.count(Event::What::AbilityUsed, 1) == 0, "kind %d", k);
    }
}

// Who still falls out of fast flight does not shoot, and nobody can choose him.
void on_the_way()
{
    Alone a(ShipKind::Sparrow);
    a.us().comes = 1;
    a.run(0.9, {.first = true, .second = true, .missile = true, .armed = true});
    CHECK(std::ranges::none_of(a.events, [](const Event& e) { return e.ship == 1 && (e.what == Event::What::Laser || e.what == Event::What::GunShot || e.what == Event::What::MissileAway); }) && aimed_at(a.world, a.them()) == 0, "not yet");
    a.run(0.5, {.first = true, .armed = true});
    CHECK(std::ranges::any_of(a.events, [](const Event& e) { return e.ship == 1 && e.what == Event::What::Laser; }) && aimed_at(a.world, a.them()) == 1, "now he does");
}

// A Shrike shuts its bow: the same fire from ahead does a third, from behind all of it, and meanwhile it neither boosts nor bursts.
void thick_bow()
{
    const auto lost = [](bool shut, bool behind) {
        Alone a(ShipKind::Shrike);
        if (behind) a.us().facing = glm::angleAxis(3.14159265358979, glm::dvec3(0, 1, 0));
        a.run(kStep, {.ability = shut});
        a.run(1.5, {}, {.first = true, .armed = true});
        return 1 - a.us().shield;
    };
    const float open = lost(false, false), shut = lost(true, false), behind = lost(true, true);
    std::printf("1.5 s of a laser: %.3f of its shield, %.3f with the bow shut, %.3f then from behind\n", static_cast<double>(open), static_cast<double>(shut), static_cast<double>(behind));
    CHECK(open > 0.01f && std::abs(shut / open - g_tuning.plates_take) < 0.02f && std::abs(behind / open - 1) < 0.02f, "a third from ahead, all from behind");
    Alone a(ShipKind::Shrike);
    CHECK(bow_shut(a.us(), g_tuning) == 0, "open");
    a.run(1, {.ability = true});
    CHECK(bow_shut(a.us(), g_tuning) == 1 && shield_up(a.us()) == 1, "shut, and its shield stands");
    a.run(0.5, {.boost = true, .burst = true, .ability = true});
    const float ahead = g_tuning.ships[static_cast<size_t>(ShipKind::Shrike)].speed;
    CHECK(a.count(Event::What::Burst, static_cast<float>(BurstSays::Steady)) == 1 && a.us().burst == 0 && glm::length(a.us().speed) < static_cast<double>(ahead), "no burst, no boost");
    a.run(3, {});
    a.run(0.5, {.thrust = {1, 0, 0}, .burst = true});         // aside: somebody is ahead
    CHECK(bow_shut(a.us(), g_tuning) == 0 && a.us().burst > 0, "and afterwards it can again");
}

// A Gyrfalcon dives: far faster than it can boost, harder guns, an open shield, and it hardly turns.
void dive()
{
    Alone a(ShipKind::Gyrfalcon);
    a.them().place = {0, 0, -9000};
    a.run(6, {.thrust = {0, 0, 1}, .boost = true});
    const double boosts = glm::length(a.us().speed);
    a.run(1.5, {.thrust = {0, 0, 1}, .ability = true});
    CHECK(glm::length(a.us().speed) > 1.4 * boosts && shield_up(a.us()) == 0 && a.us().shield == 1, "%.0f m/s after %.0f", glm::length(a.us().speed), boosts);
    a.run(0.3, {.turn = {0, 1, 0}, .ability = true});
    const float slow = a.us().spin.y;
    a.run(8, {});
    CHECK(shield_up(a.us()) == 1 && glm::length(a.us().speed) < boosts, "and then it is as before");
    a.run(0.3, {.turn = {0, 1, 0}});
    CHECK(a.us().spin.y > 1.8f * slow, "it turns again");
    float lost[2] = {};
    for (const int dives : {0, 1}) {
        Alone b(ShipKind::Gyrfalcon);
        b.run(0.2, {.ability = dives == 1});
        b.run(0.5, {.first = true, .ability = dives == 1, .armed = true});
        lost[dives] = 1 - b.them().shield;
    }
    CHECK(lost[0] > 0 && std::abs(lost[1] / lost[0] - g_tuning.dive_hits) < 0.05f, "%.3f and %.3f", static_cast<double>(lost[0]), static_cast<double>(lost[1]));
}

// The engine of a Gnat gives all it has for a second and a half, straight ahead, and coughs for six: he gets away farther than by boosting all the time, and cannot do much about where.
void kick()
{
    const float boost = g_tuning.ships[static_cast<size_t>(ShipKind::GnatOwn)].boost;
    double far[2] = {}, off[2] = {};
    for (const int kicks : {0, 1}) {
        Alone a(ShipKind::GnatOwn);
        a.them().place = {0, 0, -90000};
        a.run(3, {.thrust = {0, 0, 1}, .boost = true});
        const glm::dvec3 from = a.us().place;
        a.run(1.4, {.turn = {0, 1, 0}, .boost = true, .ability = kicks == 1});
        if (kicks) CHECK(glm::length(a.us().speed) > 1.9 * static_cast<double>(boost) && uses(a.us(), Ability::Kick) && !coughs(a.us()) && shield_up(a.us()) == 1, "%.0f m/s, and his shield stands", glm::length(a.us().speed));
        off[kicks] = glm::degrees(std::acos(std::clamp(glm::dot(nose_of(a.us()), glm::dvec3(0, 0, -1)), -1.0, 1.0)));
        a.us().facing = {1, 0, 0, 0}, a.us().spin = {};
        a.run(6, {.boost = true});
        far[kicks] = glm::distance(a.us().place, from);
    }
    std::printf("a kick: %.0f m in 7.4 s, %.0f by boosting; in 1.4 s the nose turns %.0f degrees, otherwise %.0f\n", far[1], far[0], off[1], off[0]);
    CHECK(far[1] > 1.2 * far[0] && off[1] < 0.35 * off[0], "away from there, and only straight ahead");
    Alone a(ShipKind::GnatOwn);
    a.them().place = {0, 0, -90000};
    a.run(1.7, kPressed);
    a.events.clear();
    a.run(0.2, {.boost = true, .burst = true});
    CHECK(coughs(a.us()) && !a.us().boosts && a.us().burst == 0 && a.us().kick == 0 && ability_ready(a.us(), g_tuning) < 0.3f, "it coughs: no boost, no burst");
    a.run(0.2, {.ability = true});
    CHECK(a.count(Event::What::AbilityUsed, 0) == 1 && !uses(a.us(), Ability::Kick), "and not again yet");
    a.run(5.7, {});
    a.run(0.5, {.boost = true});
    CHECK(!coughs(a.us()) && a.us().boosts && ability_ready(a.us(), g_tuning) == 1, "after six seconds it runs as before");
}

// A Buzzard throws splinters to all sides: missiles that come close end there, whoever is as small as a Gnat too, others are scratched. It takes a third of what its guns shoot with, and without that there is none.
void splinters()
{
    Alone a(ShipKind::Buzzard);
    a.them().place = {0, 0, -100};
    const uint32_t gnat = world_add(a.world, g_tuning, ShipKind::Gnat, kTheirs, {-70, 0, 60}).id, far = world_add(a.world, g_tuning, ShipKind::Gnat, kTheirs, {-900, 0, 0}).id;
    const uint32_t nobodys = world_add(a.world, g_tuning, ShipKind::Shuttle, kNobodys, {60, 0, 60}).id;
    const auto missile = [&](uint8_t side, glm::dvec3 at) { a.world.missiles.push_back({a.world.next_id++, side == kOurs ? 1u : 2u, side, 0, at, -200.0 * glm::normalize(at), 9, false, Arms::Seekers}); };       // all of them come closer
    missile(kTheirs, {150, 40, 0}), missile(kTheirs, {0, -60, 120}), missile(kTheirs, {0, 1200, 0}), missile(kOurs, {-40, 40, 0});
    a.run(0.7, kPressed);
    CHECK(a.world.missiles.size() == 2 && std::ranges::count_if(a.world.missiles, [](const Missile& m) { return m.side == kTheirs; }) == 1, "%zu missiles are left: one of ours, and one that was far away", a.world.missiles.size());
    const Ship* they = world_find(a.world, 2);
    CHECK(!world_find(a.world, gnat) && world_find(a.world, far) && they && they->shield < 0.9f && they->shield > 0.4f, "a Gnat beside it is gone, a Skua is scratched: %.2f", they ? static_cast<double>(they->shield) : -1.0);
    CHECK(world_find(a.world, nobodys) && world_find(a.world, nobodys)->shield == 1 && world_find(a.world, nobodys)->hull == 1, "nobody else is hurt");
    CHECK(a.us().shield == 1 && shield_up(a.us()) == 1 && a.us().store < 0.80f && a.count(Event::What::AbilityUsed, 1) == 1, "its own shield stands, and the store is emptier: %.2f", static_cast<double>(a.us().store));
    // The wave passes everybody once.
    const float after = they->shield;
    a.run(0.2, {});
    CHECK(world_find(a.world, 2)->shield >= after, "once");
    Alone dry(ShipKind::Buzzard);
    dry.us().store = 0.2f;
    dry.run(kStep, kPressed);
    CHECK(dry.count(Event::What::AbilityUsed, 0) == 1 && dry.us().ability == 0 && dry.us().ability_wait == 0 && std::abs(dry.us().store - 0.2f) < 0.01f, "with an empty store nothing happens, and nothing is lost");
}

// In a fight: whoever has attacked him looks for him, and nobody attacks him while he is dark.
void raiders_lose_him()
{
    int before = 0, dark = 0, after = 0;
    for (uint64_t seed = 1; seed <= 6; ++seed) {
        Fight f = fight_begin(seed, g_tuning, false, {}, 0.5f, ShipKind::Sparrow);
        std::erase_if(f.world.ships, [&](const Ship& s) { return s.id != f.player; }), f.pilots.clear();
        for (int i = 0; i < 3; ++i) {
            const Ship& s = world_add(f.world, g_tuning, ShipKind::Light, kTheirs, world_find(f.world, f.player)->place + glm::dvec3(200 * i - 200, 0, -900), glm::angleAxis(3.14159265358979, glm::dvec3(0, 1, 0)));
            fight_joins(f, s.id, 0.6f, 0);
        }
        std::vector<Event> events;
        const auto run = [&](double seconds, bool presses) { for (int i = 0; i < static_cast<int>(seconds / kStep); ++i) events.clear(), world_find(f.world, f.player)->hull = 1, fight_step(f, {.ability = presses && i == 0}, events); };
        const auto attack = [&] { return static_cast<int>(std::ranges::count_if(f.pilots, [&](const Pilot& p) { return attacks(p) && p.whom == f.player; })); };
        run(3, false), before += attack();
        run(1, true), dark += attack();
        run(9, false), after += attack();
    }
    std::printf("attackers in six fights: %d before, %d while he is dark, %d afterwards\n", before, dark, after);
    CHECK(before >= 6 && dark == 0 && after >= 4, "they lose him, and find him again");
}

}   // namespace

int main()
{
    dark(), open_shield(), snap_turn(), nobody_else(), on_the_way(), thick_bow(), dive(), kick(), splinters(), raiders_lose_him();
    return all_checked("what each ship can do");
}
