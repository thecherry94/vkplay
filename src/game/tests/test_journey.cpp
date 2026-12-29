// From Kestrel to the mine and back, with a wingman, by the rules alone.
#include "check.h"
#include "game/journey.h"

#include <cmath>

namespace {

Tuning g_tuning;
System g_system;

ShipInput towards(const Ship& ship, const glm::dvec3& way)
{
    const glm::dvec3 to = glm::inverse(ship.facing) * glm::normalize(way);
    ShipInput in;
    in.turn = {static_cast<float>(std::clamp(to.y * 6, -1.0, 1.0)), static_cast<float>(std::clamp(-to.x * 6, -1.0, 1.0)), 0};
    if (to.z > 0) in.turn.y = to.x > 0 ? -1.0f : 1.0f;
    return in;
}

void there_and_back()
{
    Journey j = journey_begin(3, g_system, g_tuning, false);
    j.caught = 0;
    std::vector<Event> events;
    double worst_wing = 0;
    size_t goal = 1;
    int trips = 0, changes = 0;
    const auto me = [&]() -> const Ship& { return *world_find(j.fight.world, j.fight.player); };
    for (int step = 0; step < 400 * 120 && trips < 2; ++step) {
        if (const auto wants = journey_wants(j); wants != j.here) journey_at(j, wants, wants ? place_things(j.system, *wants, 1) : RockGrid{}), ++changes;
        j.drive.goal = goal;
        const glm::dvec3 off = g_system.places[goal].place - me().place;
        ShipInput in = towards(me(), off);
        in.boost = j.drive.state != Drive::State::On && glm::length(off) > 1e6;
        const bool ahead = glm::dot(nose_of(me()), glm::normalize(off)) > 0.99;
        const DriveSays says = journey_step(j, in, j.drive.state == Drive::State::Off && ahead && glm::length(off) > 1e6 && step % 60 == 0, events);
        CHECK(std::isfinite(glm::length(me().place)), "it is somewhere");
        if (const Ship* wing = world_find(j.fight.world, j.wingman); wing && j.drive.on_for > 5) worst_wing = std::max(worst_wing, glm::distance(wing->place, me().place));
        if (says == DriveSays::Arrives) ++trips, goal = 1 - goal;
    }
    std::printf("%d trips in %.0f s, the wingman at most %.0f m away on the way; what stands around changed %d times\n", trips, static_cast<double>(j.fight.world.step) * kStep, worst_wing, changes);
    CHECK(trips == 2 && j.here == size_t{0} && j.fight.grid.station, "there and back, and the station is there");
    CHECK(j.wingman != 0 && worst_wing < 60, "not alone");
    CHECK(changes >= 4 && changes <= 5, "each place comes and goes once");
}

void repairs()
{
    Journey j = journey_begin(3, g_system, g_tuning, false);
    std::vector<Event> events;
    Ship& me = *world_find(j.fight.world, j.fight.player);
    me.hull = 0.2f, me.missiles = 0, me.unhurt = 100;
    for (int i = 0; i < 240; ++i) (void)journey_step(j, {}, false, events);
    CHECK(world_find(j.fight.world, j.fight.player)->hull == 0.2f, "nobody repairs anything three kilometres away");
    world_find(j.fight.world, j.fight.player)->place = g_system.places[0].place + glm::dvec3(0, 900, 0);
    for (int i = 0; i < 120 * 10; ++i) (void)journey_step(j, {}, false, events);
    CHECK(world_find(j.fight.world, j.fight.player)->hull == 1 && world_find(j.fight.world, j.fight.player)->missiles == 6, "beside a station all of it comes back");
}

void things()
{
    const RockGrid a = place_things(g_system, 1, 1), b = place_things(g_system, 1, 1);
    CHECK(a.rocks == b.rocks && a.rocks.size() > 500, "a place is always the same: %zu rocks", a.rocks.size());
    for (const Rock& r : a.rocks) CHECK(glm::distance(r.place, g_system.places[1].place) > 1150, "room in its middle");
    CHECK(a.station && a.station->shape && a.station->place == g_system.places[1].place && a.station->file == "mine", "the mine stands there");
    const RockGrid yard = place_things(g_system, 2, 7);
    CHECK(yard.rocks.empty() && yard.station && yard.station->shape && yard.station->file == "shipyard", "nobody leaves rocks where ships are built");
    const size_t field = place_things(g_system, 0, 1).rocks.size();
    CHECK(field > 4800 && field < 5000, "Kestrel has the field it had, but for the lane and the highway: %zu", field);
}

}   // namespace

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    there_and_back();
    repairs();
    things();
    return all_checked("journey");
}
