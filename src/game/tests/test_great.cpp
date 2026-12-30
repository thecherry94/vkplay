// The beam of a giant: everybody is told, nobody who keeps away is hurt, a large ship goes, and with its mouth it ends.
#include "check.h"
#include "game/fight.h"
#include "game/sim/great.h"

#include <algorithm>

namespace {

Tuning g_tuning;

struct Scene {
    Fight fight = fight_in_peace(3, g_tuning, false, {0, 0, 0}, {1, 0, 0, 0});
    uint32_t black = 0, mouth = 0, target = 0;
    GreatBeam beam;
    std::vector<Event> events;
    explicit Scene(ShipKind whom)
    {
        black = world_add(fight.world, g_tuning, ShipKind::Stranger, kTheirs, {0, 0, 3000}).id;
        Ship& m = world_add(fight.world, g_tuning, ShipKind::GreatMouth, kTheirs, {});
        m.rides = black, m.mount = {0, 0, -104}, m.shield = 0, mouth = m.id;
        riders_stow(fight.world, black);
        target = world_add(fight.world, g_tuning, whom, kOurs, {0, 0, -1500}, glm::angleAxis(1.3, glm::dvec3(0, 1, 0))).id;
        beam.mouth = mouth;
    }
    void run(double seconds)
    {
        for (int i = 0; i < static_cast<int>(seconds / kStep + 0.5); ++i) events.clear(), fight_step(fight, {}, events), great_step(beam, fight.world, g_tuning, events);
    }
    Ship& ship(uint32_t id) { return *world_find(fight.world, id); }
};

void burns()
{
    const GreatNumbers& n = g_tuning.great;
    for (const double aside : {8.0, 60.0}) {
        Scene s(ShipKind::Goshawk);
        s.ship(s.fight.player).place = {aside, 0, 400};
        CHECK(great_aims(s.beam, s.fight.world, s.target) && !great_aims(s.beam, s.fight.world, s.target), "it aims once");
        s.run(static_cast<double>(n.warns) - 0.1);
        CHECK(s.beam.state == GreatBeam::State::Warns && great_beside(s.beam, g_tuning, {}) > 1e200, "he is warned");
        s.run(0.3);
        CHECK(s.beam.state == GreatBeam::State::Glows && std::abs(great_beside(s.beam, g_tuning, s.ship(s.fight.player).place) - aside) < 3, "now one can see where it will be");
        CHECK(s.ship(s.target).hull == 1 && s.ship(s.fight.player).shield == 1, "nobody is hurt yet");
        s.run(static_cast<double>(n.glows) + static_cast<double>(n.burns));
        const Ship* he = world_find(s.fight.world, s.fight.player);
        CHECK(aside < 20 ? !he : he && he->shield == 1 && he->hull == 1, "%.0f m beside it: %s", aside, he ? "alive" : "gone");
        CHECK(!world_find(s.fight.world, s.target) && std::ranges::any_of(s.fight.world.wrecks, [](const Wreck& w) { return w.kind == ShipKind::Goshawk && w.cut > 0; }), "a corvette does not stand it: it is cut in two");
        CHECK(s.beam.state == GreatBeam::State::Rests && s.beam.length == 0 && s.beam.burnt == 1, "and it rests");
    }
}

void a_giant_stands_it()
{
    Scene s(ShipKind::Meridian);
    s.ship(s.target).shield = 0;
    (void)great_aims(s.beam, s.fight.world, s.target);
    double shortest = 1e9;
    for (int i = 0; i < 14; ++i) { s.run(1); if (s.beam.length > 0) shortest = std::min(shortest, s.beam.length); }
    CHECK(shortest > 4100 && shortest < 4400, "it ends in her side, after %.0f m", shortest);
    const double left = static_cast<double>(s.ship(s.target).hull);
    CHECK(left > 0.72 && left < 0.8, "one costs her a quarter: %.2f are left", left);
}

// Whoever breaks in it does not stop it any more: it shoots on, faster than an eye follows, and lasts until that has been seen.
void it_shoots_on()
{
    Scene s(ShipKind::Goshawk);
    (void)great_aims(s.beam, s.fight.world, s.target);
    s.run(static_cast<double>(g_tuning.great.warns + g_tuning.great.glows) + 0.1);
    const double first = s.beam.length;
    double broke = -1, ends = -1, longest = 0;
    for (double t = 0; t < 8; t += kStep) {
        s.run(kStep);
        const Ship* it = world_find(s.fight.world, s.target);
        if (broke < 0 && (!it || it->dying > 0 || it->hull <= 0)) broke = t;
        if (broke >= 0) longest = std::max(longest, s.beam.length);
        if (ends < 0 && s.beam.state == GreatBeam::State::Rests) ends = t;
    }
    std::printf("it ends after %.0f m in a corvette, which breaks after %.1f s; then it goes on for %.1f s, as far as %.0f km\n", first, broke, ends - broke, longest / 1000);
    CHECK(first < 5000 && broke > 0 && ends - broke > 1.5 && longest > 50000, "through it, and on");
}

void without_its_mouth()
{
    Scene s(ShipKind::Goshawk);
    (void)great_aims(s.beam, s.fight.world, s.target);
    s.run(static_cast<double>(g_tuning.great.warns) + 1);
    s.ship(s.mouth).hull = 0;
    s.run(20);
    CHECK(s.beam.state == GreatBeam::State::Broken && s.beam.burnt == 0 && s.ship(s.target).hull == 1, "it has never burnt");
    CHECK(!great_aims(s.beam, s.fight.world, s.target) && world_find(s.fight.world, s.black), "and never will, and the ship is still there");
}

}   // namespace

int main()
{
    if (const std::string wrong = tuning_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "game/tuning.txt", g_tuning); !wrong.empty()) return std::printf("FAIL %s\n", wrong.c_str()), 1;
    if (const std::string wrong = hulls_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "game/hulls", g_tuning.hulls); !wrong.empty()) return std::printf("FAIL %s\n", wrong.c_str()), 1;
    burns(), it_shoots_on(), a_giant_stands_it(), without_its_mouth();
    return all_checked("great");
}
