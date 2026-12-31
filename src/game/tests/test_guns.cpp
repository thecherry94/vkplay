// Guns with sizes, fixed ones and those that aim for themselves, groups, the store that feeds them, and flares that throw them off.
#include "game/fight.h"
#include "game/sim/weapons.h"
#include "game/tests/check.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace {

Tuning g_tuning;
constexpr ShipKind kLarge = ShipKind::Caracara;         // takes everything and stays

struct Range {
    World world;
    RockGrid rocks{std::vector<Rock>{}};
    std::vector<Event> events;
    uint32_t me = 0, foe = 0;
    ShipInput input;
    ShipInput his;

    Range(const Arms& arms, double away, ShipKind kind = kLarge, ShipKind mine = ShipKind::Fighter)
    {
        Ship& s = world_add(world, g_tuning, mine, 0, {}, {1, 0, 0, 0});
        s.arms = arms, s.armed = 1, me = s.id;
        foe = world_add(world, g_tuning, kind, 1, {0, 0, -away}, {1, 0, 0, 0}).id;
        input.armed = true;
    }
    Ship& ship(uint32_t id) { return *world_find(world, id); }
    void run(double seconds)
    {
        for (int i = 0; i < static_cast<int>(std::lround(seconds / kStep)); ++i) {
            const Command both[] = {{me, input}, {foe, his}};
            world_step(world, rocks, g_tuning, both, events);
        }
    }
    int count(Event::What what) const { return static_cast<int>(std::ranges::count(events, what, &Event::what)); }
    double lost()
    {
        const ShipNumbers& n = g_tuning.ships[static_cast<size_t>(ship(foe).kind)];
        return (1 - static_cast<double>(ship(foe).shield)) * static_cast<double>(n.shield) + (1 - static_cast<double>(ship(foe).hull)) * static_cast<double>(n.hull);
    }
    // Of its shots, how far their way is from this one, in degrees.
    double off(const glm::dvec3& way) const
    {
        double most = 0;
        for (const Shot& s : world.shots) most = std::max(most, glm::degrees(std::acos(std::clamp(glm::dot(glm::normalize(s.speed), way), -1.0, 1.0))));
        return most;
    }
};
Arms only(GunFit fit) { Arms a; a.guns = {fit}; return a; }

void sizes()
{
    // A step up is half as much again in the same time, in fewer and heavier shots. The time between two shots is a whole number of steps, which makes a few per cent.
    const auto gives = [](Gun gun, uint8_t size, double seconds) {
        Range r(only({gun, size, false, kOnFirst}), 400);
        r.ship(r.me).guns[0].aim = {0, 0, -1};
        r.input.first = true;
        for (int i = 0; i < static_cast<int>(seconds / kStep); ++i) r.ship(r.me).store = 1, r.ship(r.me).heat = 0, r.run(kStep);
        r.input.first = false, r.run(1);
        return std::pair{r.lost(), r.count(Event::What::GunShot)};
    };
    const auto [small, many] = gives(Gun::Autocannon, 0, 10);
    const auto [large, few] = gives(Gun::Autocannon, 2, 10);
    CHECK(std::abs(large / small - 2.25) < 0.15, "%.2f times as much from a large one", large / small);
    CHECK(std::abs(static_cast<double>(many) / few - 1.69) < 0.11, "%d shots against %d", many, few);
    const auto [pulses, a] = gives(Gun::Pulse, 0, 12);
    const auto [heavy, b] = gives(Gun::Pulse, 1, 12);
    CHECK(std::abs(heavy / pulses - 1.5) < 0.08, "%.2f times as much from a middling one that shines in hits", heavy / pulses);
    (void)a, (void)b;
}

void groups()
{
    Arms arms;
    arms.guns[0].groups = group_bit(0, 0) | group_bit(1, 1);
    arms.guns[1].groups = group_bit(1, 1);
    const auto says = [&](int set, bool first, bool second) {
        Range r(arms, 500);
        r.input.set = static_cast<uint8_t>(set), r.input.first = first, r.input.second = second;
        r.run(0.5);
        return std::pair{r.count(Event::What::Laser) > 0, r.count(Event::What::GunShot) > 0};
    };
    CHECK((says(0, true, false) == std::pair{true, false}), "the first set, left: the laser");
    CHECK((says(0, false, true) == std::pair{false, false}), "right: nothing");
    CHECK((says(1, false, true) == std::pair{true, true}), "the second set, right: both");
    CHECK((says(2, true, true) == std::pair{false, false}), "nothing is in the third");
    CHECK((says(200, true, true) == std::pair{false, false}), "a set that there is not is the last one");
}

void fixed()
{
    // The pointer is 15 degrees aside. The fixed one does not care.
    const float a = glm::radians(15.0f);
    for (const bool is : {false, true}) {
        Range r(only({Gun::Autocannon, 0, is, kOnFirst}), 3000);
        r.input.first = true, r.input.aim = {std::sin(a), 0, -std::cos(a)};
        r.run(0.6);
        CHECK(!r.world.shots.empty() && std::abs(r.off({0, 0, -1}) - (is ? static_cast<double>(g_tuning.fixed.helps) : 15.0)) < 0.1, "%.1f degrees from the nose", r.off({0, 0, -1}));
    }
    // What a shot does, and what it takes.
    const auto shot = [](bool is, bool dazzled) {
        Range r(only({Gun::Autocannon, 0, is, kOnFirst}), 600);
        g_tuning.ships[static_cast<size_t>(ShipKind::Fighter)].store_back = 0;
        if (dazzled) r.ship(r.me).dazzled = 100;
        r.input.first = true, r.run(5), r.input.first = false;
        const double store = 1 - static_cast<double>(r.ship(r.me).store);
        r.run(1);
        return std::pair{r.lost(), store};
    };
    const float back = g_tuning.ships[static_cast<size_t>(ShipKind::Fighter)].store_back;
    const auto [soft, takes] = shot(false, false);
    const auto [hard, less] = shot(true, false);
    CHECK(std::abs(hard / soft - static_cast<double>(g_tuning.fixed.points)) < 0.01 && std::abs(less / takes - static_cast<double>(g_tuning.fixed.draws)) < 0.01, "%.3f times the points for %.3f of the energy", hard / soft, less / takes);
    g_tuning.ships[static_cast<size_t>(ShipKind::Fighter)].store_back = back;
}

void flares()
{
    // He is no longer than a light raider, 700 metres away. Once he throws a flare, what aims for itself misses him, for as long as it says; what is fixed does not.
    for (const bool is : {false, true}) {
        Range r(only({Gun::Autocannon, 0, is, kOnFirst}), 700, ShipKind::Light);
        const auto hits = [&](double seconds) {
            r.events.clear();
            for (int i = 0; i < static_cast<int>(seconds / kStep); ++i) r.ship(r.foe).hull = r.ship(r.foe).shield = 1, r.ship(r.me).store = 1, r.run(kStep);
            return r.count(Event::What::HitShield) + r.count(Event::What::HitHull);
        };
        r.input.first = true;
        hits(1.5);
        const int before = hits(3);
        r.his.flare = true, r.run(kStep), r.his.flare = false;
        CHECK(r.ship(r.me).dazzled > 0, "he looks at him");
        hits(0.9);                                       // what was on its way
        const int during = hits(static_cast<double>(g_tuning.dazzle.lasts) - 1);
        CHECK(before >= 20 && (is ? during >= 0.8 * before * (static_cast<double>(g_tuning.dazzle.lasts) - 1) / 3 : during <= 0.25 * before), "%d hits before, %d after the flare", before, during);
        hits(1.2);
        CHECK(r.ship(r.me).dazzled == 0 && hits(3) >= 20, "it passes");
    }
    // Whoever looks elsewhere sees nothing of it.
    Range r({}, 700, ShipKind::Light);
    r.input.aim = {0, 1, 0}, r.ship(r.me).facing = glm::angleAxis(1.5, glm::dvec3(0, 1, 0));
    r.his.flare = true, r.run(kStep);
    CHECK(r.ship(r.me).dazzled == 0, "somebody who looks away");
}

// Raiders know that as well, if they are experienced: under fire and without a shield they throw one. Beginners do not think of it.
void raiders_throw_them()
{
    for (const float skill : {0.6f, 0.92f}) {
        int thrown = 0;
        for (uint64_t seed = 1; seed <= 12; ++seed) {
            Fight fight = fight_in_peace(seed, g_tuning, false, {}, {1, 0, 0, 0});
            const uint32_t id = world_add(fight.world, g_tuning, ShipKind::Light, kTheirs, {0, 0, -600}, glm::angleAxis(3.1, glm::dvec3(0, 1, 0))).id;
            fight_joins(fight, id, skill, 0);
            for (int step = 0; step < 120 * 4; ++step) {
                Ship& him = *world_find(fight.world, id);
                him.shield = 0, him.hull = 0.6f, him.unhurt = 0;           // shot at all the time
                std::vector<Event> events;
                fight_step(fight, {}, events);
            }
            thrown += world_find(fight.world, id)->flares < static_cast<uint32_t>(g_tuning.ships[static_cast<size_t>(ShipKind::Light)].flares);
        }
        CHECK(skill > 0.7f ? thrown >= 10 : thrown == 0, "%d of 12 throw a flare with skill %.2f", thrown, static_cast<double>(skill));
    }
}

// A fixed gun meets whoever stands almost before the nose, also when he flies across and the lasers, which need no lead, are fired together with it. A little farther aside it helps nobody.
void snaps()
{
    for (const double off : {1.0, 6.0}) {
        Arms arms = only({Gun::Autocannon, 2, true, kOnFirst});
        arms.guns[1] = {Gun::Beam, 0, false, kOnFirst};
        Range r(arms, 700, ShipKind::Light);
        r.input.first = true;
        int shots = 0;
        double worst = 0;
        for (int i = 0; i < 360; ++i) {
            // He flies across at 90 m/s; the nose is kept that many degrees from where a shot would meet him.
            Ship &me = r.ship(r.me), &foe = r.ship(r.foe);
            foe.speed = me.facing * glm::dvec3(90, 0, 0), foe.place = me.place + glm::dvec3(90 * i * kStep - 135, 0, -700), foe.hull = foe.shield = 1, me.store = 1, me.speed = {};
            const glm::dvec3 lead = lead_place(me, foe, static_cast<double>(g_tuning.gun.speed)) - me.place;
            me.facing = glm::quatLookAt(glm::normalize(glm::angleAxis(glm::radians(off), glm::dvec3(0, 1, 0)) * glm::normalize(lead)), glm::dvec3(0, 1, 0)), me.spin = {};
            r.input.aim = aim_at(me, foe.place);
            r.events.clear(), r.run(kStep);
            for (const Event& e : r.events) shots += e.what == Event::What::GunShot;
            if (r.count(Event::What::GunShot) > 0) {        // how close it will come to him, if both go on like this
                const Shot& shot = r.world.shots.back();
                const glm::dvec3 p = shot.place - r.ship(r.foe).place, v = shot.speed - r.ship(r.foe).speed;
                worst = std::max(worst, glm::length(p - v * (glm::dot(p, v) / glm::dot(v, v))));
            }
        }
        CHECK(shots > 5, "%d shots", shots);
        CHECK(off < 3 ? worst < 5 : worst > 30, "%.0f degrees aside: the worst shell passes his middle at %.1f m", off, worst);
        const bool snapped = fixed_snap(r.world, r.ship(r.me), 0, g_tuning) > 0;
        CHECK(snapped == (off < 3), "%.0f degrees aside: %s", off, snapped ? "it snaps" : "it does not");
    }
}

void large_ones_follow_slowly()
{
    Arms arms;
    arms.guns = {GunFit{Gun::Autocannon, 0, false, kOnFirst}, GunFit{Gun::Autocannon, 1, false, kOnFirst}, GunFit{Gun::Autocannon, 3, false, kOnFirst}};
    Range r(arms, 3000);
    const float a = glm::radians(20.0f);
    r.input.aim = {std::sin(a), 0, -std::cos(a)};
    const auto angle = [&](size_t i) { return glm::degrees(std::acos(std::clamp(-r.ship(r.me).guns[i].aim.z, -1.0f, 1.0f))); };
    r.run(0.1);
    CHECK(std::abs(angle(0) - 20) < 0.1f && std::abs(angle(1) - 0.1f * g_tuning.size.follows) < 0.5f && std::abs(angle(2) - 0.025f * g_tuning.size.follows) < 0.3f, "%.1f, %.1f and %.1f degrees after a tenth of a second", angle(0), angle(1), angle(2));
    r.run(1);
    CHECK(std::abs(angle(1) - 20) < 0.1f && std::abs(angle(2) - 20) < 0.1f, "both are there");
}

void store()
{
    const ShipNumbers n = g_tuning.ships[static_cast<size_t>(ShipKind::Fighter)];
    Range r({}, 1000);
    r.ship(r.me).store = 0.5f;
    r.run(1);
    CHECK(std::abs(r.ship(r.me).store - 0.5f - n.store_back / n.store) < 0.001f, "%.3f after a second", r.ship(r.me).store);
    r.ship(r.me).store = 0.2f, r.ship(r.me).power = {1, 4, 1};
    r.run(1);
    CHECK(r.ship(r.me).store - 0.2f > 1.6f * n.store_back / n.store, "faster with power");
    // Empty: a beam goes out, and comes back only when there is some again. It does not flicker.
    Range beam(only({Gun::Beam, 0, false, kOnFirst}), 1000);
    beam.input.first = true, beam.ship(beam.me).store = 0.02f;
    int changes = 0;
    bool was = true;
    for (int i = 0; i < 4 * 120; ++i) {
        const int before = beam.count(Event::What::Laser);
        beam.ship(beam.me).heat = 0, beam.run(kStep);
        const bool on = beam.count(Event::What::Laser) > before;
        changes += on != was, was = on;
    }
    CHECK(changes >= 1 && changes <= 6, "it changed %d times in four seconds", changes);
    // The shield takes nothing from it, and nothing from the shield.
    Range both({}, 1000);
    both.ship(both.me).shield = 0.4f, both.ship(both.me).unhurt = 100;
    both.run(1);
    CHECK(both.ship(both.me).store == 1 && both.ship(both.me).shield > 0.45f, "%s", "two stores");
    // A pilot who holds both buttons of what he begins with: some seconds, then it is empty.
    Range all({}, 1000, kLarge, ShipKind::Sparrow);
    all.input.first = all.input.second = true;
    double t = 0;
    for (; t < 60 && all.ship(all.me).store > 0.02f; t += kStep) all.ship(all.me).heat = 0, all.run(kStep);
    CHECK(t > 8 && t < 25, "empty after %.1f s", t);
}

void made()
{
    // Half as good: half the points, and it stands half as much.
    const auto lost = [](float mine, float its) {
        Range r(only({Gun::Autocannon, 0, false, kOnFirst}), 400);
        r.ship(r.me).made = mine, r.ship(r.foe).made = its;
        r.input.first = true, r.run(2);
        return r.lost();
    };
    const double whole = lost(1, 1);
    CHECK(std::abs(lost(0.5f, 1) / whole - 0.5) < 0.01 && std::abs(lost(1, 0.5f) / whole - 2) < 0.02, "%.2f and %.2f", lost(0.5f, 1) / whole, lost(1, 0.5f) / whole);
    // From ahead a Bulwark takes a third, from behind all of it.
    const auto bow = [](bool behind) {
        Range r(only({Gun::Autocannon, 0, false, kOnFirst}), 500, ShipKind::Bulwark);
        if (!behind) r.ship(r.foe).facing = glm::angleAxis(3.14159265358979, glm::dvec3(0, 1, 0));
        r.input.first = true, r.run(1.5);
        return r.lost();
    };
    CHECK(std::abs(bow(false) / bow(true) - static_cast<double>(g_tuning.bow.takes)) < 0.05, "%.2f of it from ahead", bow(false) / bow(true));
}

void words()
{
    std::array<std::vector<GunMount>, kPartShips> out;
    CHECK(guns_read("fighter 0 0 0 S light # one\n\nfighter 1 -2 3.5 H any\n", out).empty() && out[0].size() == 2 && out[0][1].size == 3 && out[0][1].light && out[0][1].shells && !out[0][0].shells, "two lines");
    for (const char* bad : {"fighter 0 0 0 S\n", "fighter 0 0 0 X light\n", "fighter 0 0 0 S water\n", "nobody 0 0 0 S light\n", "fighter 0 0 nan S light\n", "fighter 0 0 0 S light more\n", "fighter 9e9 0 0 S light\n"})
        CHECK(!guns_read(bad, out).empty() && out[0].size() == 2, "%s", bad);
    std::string many;
    for (size_t i = 0; i <= kMostGuns; ++i) many += "fighter 0 0 0 S any\n";
    CHECK(!guns_read(many, out).empty(), "too many");
    // The lamps on a hull, likewise.
    std::array<std::vector<HullLamp>, kPartShips> lamps;
    CHECK(!lamps_read("fighter 1 2 3  0 0 -2 60 5 5 4\n", lamps).empty(), "a direction twice as long as it may be");
    CHECK(lamps_read("# two\nfighter 1 2 3  0 0 -1.1 60 5 5 4\nfighter 0 1 0 0 0 0 0 1 1 1\n", lamps).empty() && lamps[0].size() == 2 && lamps[0][0].ahead == glm::vec3(0, 0, -1) && lamps[0][1].cone == 0, "two lamps");
    for (const char* bad : {"fighter 1 2 3 0 0 -1 60 5 5", "fighter 1 2 3 0 0 -1 60 5 5 4 1", "nobody 1 2 3 0 0 -1 60 5 5 4", "fighter 1 2 3 0 0 -1 0 5 5 4", "fighter 1 2 3 0 0 0 60 5 5 4", "fighter 1 2 3 0 0 -1 95 5 5 4", "fighter 1 2 3 0 0 -1 60 -5 5 4", "fighter 1 2 nan 0 0 -1 60 5 5 4"})
        CHECK(!lamps_read(bad, lamps).empty() && lamps[0].size() == 2, "%s", bad);
    std::string row;
    for (size_t i = 0; i <= kMostHullLamps; ++i) row += "fighter 1 2 3 0 0 -1 60 5 5 4\n";
    CHECK(!lamps_read(row, lamps).empty(), "too many lamps");
    for (const ShipKind kind : {ShipKind::Fighter, ShipKind::Sparrow}) CHECK(g_tuning.hulls.guns[static_cast<size_t>(kind)].size() == 2, "each has two mounts");
}

// The gun of a Shrike: it glows first, goes off whatever the finger does meanwhile, throws whoever it hits off his way, and nobody bursts with it.
void bow_gun()
{
    const Arms arms = arms_built(ShipKind::Shrike);
    const GunNumbers& n = g_tuning.bow_gun;
    CHECK(built_in(arms, 1) && paired(arms) && arms.guns[1].size == 2, "it is a part of the ship");
    Range r(arms, 500, ShipKind::Light, ShipKind::Shrike);
    r.input.second = true, r.run(2 * kStep), r.input.second = false;
    CHECK(r.ship(r.me).guns[1].charge > 0 && r.count(Event::What::GunShot) == 0 && r.ship(r.me).store < 1, "it glows");
    r.run(static_cast<double>(n.charge) - 4 * kStep);
    CHECK(r.count(Event::What::GunShot) == 0, "still");
    r.input.burst = true;
    r.run(6 * kStep);
    CHECK(r.count(Event::What::GunShot) == 1 && r.ship(r.me).burst == 0 && r.count(Event::What::Burst) == 1, "by itself, and no burst with it");
    CHECK(glm::length(r.ship(r.me).speed) > 1, "it pushes its own ship back");
    r.run(0.45);
    const Ship& hit = r.ship(r.foe);
    std::printf("the bow gun costs a Skua %.0f points, and throws it off with %.0f m/s and %.0f degrees a second\n", r.lost(), glm::length(hit.speed), static_cast<double>(glm::degrees(glm::length(hit.spin))));
    CHECK(r.lost() > 60 && glm::length(hit.speed) > 15 && hit.reels > 0, "that one has felt it");
    r.input.burst = false, r.input.second = true;
    r.run(static_cast<double>(n.steady) + 0.2);
    r.input.second = false, r.run(0.1), r.input.burst = true, r.input.thrust = {1, 0, 0}, r.run(0.1);        // aside: somebody is ahead
    CHECK(r.ship(r.me).steady == 0 && r.ship(r.me).burst > 0, "and later it bursts again");
    // Held, it goes on by itself; what is large does not care.
    Range large(arms, 500, kLarge, ShipKind::Shrike);
    large.input.second = true, large.run(10);
    const int shots = large.count(Event::What::GunShot);
    CHECK(shots >= 3 && shots <= 4 && glm::length(large.ship(large.foe).speed) < 1, "%d shots in ten seconds", shots);
    // Put away, it does not go off.
    Range in(arms, 500, ShipKind::Light, ShipKind::Shrike);
    in.input.second = true, in.run(0.2), in.input.armed = false, in.run(2);
    CHECK(in.count(Event::What::GunShot) == 0 && in.ship(in.me).guns[1].charge == 0, "not in the hull");
    // Whatever somebody chooses for it, the gun stays.
    CHECK(arms_like(ShipKind::Shrike, arms_with(Gun::Rail)).guns[1].gun == Gun::Bow && !built_in(arms_like(ShipKind::Harrier, arms_with(Gun::Rail)), 1), "it cannot be exchanged");
}

}   // namespace

int main()
{
    if (const std::string wrong = tuning_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "game/tuning.txt", g_tuning); !wrong.empty()) return std::printf("FAIL %s\n", wrong.c_str()), 1;
    if (const std::string wrong = hulls_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "game/hulls", g_tuning.hulls); !wrong.empty()) return std::printf("FAIL %s\n", wrong.c_str()), 1;
    sizes(), groups(), fixed(), flares(), raiders_throw_them(), snaps(), large_ones_follow_slowly(), store(), made(), words(), bow_gun();
    return all_checked("guns");
}
