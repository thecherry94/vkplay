// Ships of 700 metres, and the heavy fighter that flies beside them: shots meet what one sees, what is mounted on them is where it should be, and they do not go at once.
#include "check.h"
#include "game/fight.h"
#include "game/sim/hull.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <cmath>

namespace {

Tuning g_tuning;
const HullShape& shape_of(ShipKind kind) { return *g_tuning.hulls.of[static_cast<size_t>(kind)]; }

void hulls()
{
    for (const ShipKind kind : {ShipKind::Meridian, ShipKind::Stranger}) {
        CHECK(giant(kind) && capital(kind) && flies(kind) && !puts_away(kind), "a giant is a large ship");
        const HullShape& hull = shape_of(kind);
        CHECK(hull_distance(hull, {0, 0, 100}) < -10 && hull_distance(hull, {0, 0, 420}) > 40 && hull_distance(hull, {0, 140, 0}) > 60, "solid in the middle, and nothing beside it");
        for (const HullMount& m : g_tuning.hulls.mounts[static_cast<size_t>(kind)])
            CHECK(std::abs(hull_distance(hull, glm::dvec3(m.place))) < 9, "a turret at %.0f %.0f %.0f is %.1f m from the hull", static_cast<double>(m.place.x), static_cast<double>(m.place.y), static_cast<double>(m.place.z), hull_distance(hull, glm::dvec3(m.place)));
    }
    // The black one has two prongs, with free space between them, in which its beam goes.
    CHECK(hull_distance(shape_of(ShipKind::Stranger), {0, 0, -260}) > 8 && hull_distance(shape_of(ShipKind::Stranger), {33, 2, -220}) < 0, "a jaw");
}

void hits()
{
    Fight fight = fight_in_peace(3, g_tuning, false, {0, 0, 900}, {1, 0, 0, 0});
    const uint32_t it = capital_add(fight.world, g_tuning, ShipKind::Meridian, kTheirs, {0, 0, 0}, glm::angleAxis(1.5707963, glm::dvec3(0, 1, 0)));
    CHECK(std::ranges::count_if(fight.world.ships, [&](const Ship& s) { return s.rides == it; }) == 8, "eight turrets");
    ShipInput in;
    in.armed = in.first = in.second = true;
    int hit = 0;
    for (int step = 0; step < 120 * 12; ++step) {
        std::vector<Event> events;
        fight_step(fight, in, events);
        for (const Event& e : events) hit += e.ship == it && (e.what == Event::What::HitShield || e.what == Event::What::HitHull);
    }
    const Ship& ship = *world_find(fight.world, it);
    CHECK(hit > 100 && ship.shield > 0.99f && ship.hull == 1, "a fighter hits her %d times, and that is nothing: %.4f", hit, static_cast<double>(ship.shield));
}

// One can fly between the prongs of the black one, and is stopped by its skin and not by something invisible beside it.
void touches()
{
    const auto flies = [&](const glm::dvec3& from, const glm::dvec3& way, double seconds) {
        World world;
        const uint32_t it = world_add(world, g_tuning, ShipKind::Stranger, kTheirs, {}).id, me = world_add(world, g_tuning, ShipKind::Harrier, kOurs, from, glm::quatLookAt(way, glm::dvec3(0, 0, 1))).id;
        (void)it;
        world_find(world, me)->speed = way * 60.0, world_find(world, me)->throttle = 60.0f / g_tuning.ships[static_cast<size_t>(ShipKind::Harrier)].speed;
        double deepest = 1e9;
        for (int i = 0; i < static_cast<int>(seconds / kStep); ++i) {
            std::vector<Event> events;
            world_step(world, {}, g_tuning, {}, events);
            for (Ship& s : world.ships) if (s.id == me) s.throttle = 60.0f / g_tuning.ships[static_cast<size_t>(ShipKind::Harrier)].speed;
            deepest = std::min(deepest, hull_distance(shape_of(ShipKind::Stranger), world_find(world, me)->place - world_find(world, it)->place));
        }
        return std::pair{world_find(world, me)->place, deepest};
    };
    const auto [through, beside] = flies({0, 200, -240}, {0, -1, 0}, 6);
    CHECK(through.y < -120 && std::abs(through.x) < 3, "down between the prongs: he comes to %.0f %.0f %.0f", through.x, through.y, through.z);
    const auto [stopped, close] = flies({0, 200, 120}, {0, -1, 0}, 6);
    CHECK(stopped.y > 30 && stopped.y < 60 && close > 5 && close < 14, "onto its back: he is stopped at %.0f, his middle %.1f m from its skin", stopped.y, close);
}

void breaks()
{
    Fight fight = fight_in_peace(3, g_tuning, false, {0, 0, 5000}, {1, 0, 0, 0});
    const uint32_t it = capital_add(fight.world, g_tuning, ShipKind::Meridian, kTheirs, {0, 0, 0}, {1, 0, 0, 0});
    world_find(fight.world, it)->hull = 0;
    int bursts = 0, steps = 0;
    for (; steps < 120 * 30 && world_find(fight.world, it); ++steps) {
        std::vector<Event> events;
        fight_step(fight, {}, events);
        for (const Event& e : events) bursts += e.what == Event::What::Explosion;
    }
    CHECK(std::abs(steps * kStep - 14) < 0.2 && bursts > 20, "she goes for %.1f s, with %d explosions", steps * kStep, bursts);
    double low = 1e9, high = -1e9;
    int pieces = 0;
    for (const Wreck& w : fight.world.wrecks) if (w.kind == ShipKind::Meridian) ++pieces, low = std::min(low, w.place.z), high = std::max(high, w.place.z);
    CHECK(pieces == kBigPieces && high - low > 480 && high - low < 620, "%d pieces from %.0f to %.0f", pieces, low, high);
    CHECK(std::ranges::none_of(fight.world.ships, [&](const Ship& s) { return s.rides == it; }), "her turrets are gone with her");
}

void harrier()
{
    Fight fight = fight_in_peace(3, g_tuning, false, {0, 0, 0}, {1, 0, 0, 0});
    fight_boards(fight, ShipKind::Harrier);
    const auto me = [&]() -> Ship& { return *world_find(fight.world, fight.player); };
    CHECK(me().kind == ShipKind::Harrier && me().arms.guns[1].size == 2 && me().arms.guns[1].fixed && me().arms.guns[0].size == 1 && me().arms.guns[2] == me().arms.guns[0], "one large, two of middle size");
    ShipInput in;
    in.turn.y = 1;
    double fastest = 0;
    for (int step = 0; step < 240; ++step) {
        std::vector<Event> events;
        fight_step(fight, in, events);
        fastest = std::max(fastest, glm::degrees(static_cast<double>(glm::length(me().spin))));
    }
    CHECK(fastest > 58 && fastest < 68, "it turns by %.0f degrees a second", fastest);
    // Its three guns shoot from three places.
    in = {}, in.armed = in.second = true;
    double low = 0;
    for (int step = 0; step < 360; ++step) {
        std::vector<Event> events;
        fight_step(fight, in, events);
        for (const Shot& s : fight.world.shots) low = std::min(low, (glm::inverse(me().facing) * (s.place - me().place)).y);
        if (!fight.world.shots.empty()) break;
    }
    CHECK(low < -1.5, "the cannon is below the nose: %.1f", low);
}

}   // namespace

int main()
{
    if (const std::string wrong = tuning_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "game/tuning.txt", g_tuning); !wrong.empty()) return std::printf("FAIL %s\n", wrong.c_str()), 1;
    if (const std::string wrong = hulls_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "game/hulls", g_tuning.hulls); !wrong.empty()) return std::printf("FAIL %s\n", wrong.c_str()), 1;
    hulls(), hits(), touches(), breaks(), harrier();
    return all_checked("giants");
}
