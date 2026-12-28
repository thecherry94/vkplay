// Caught on the way: the struggle by hands of several kinds, what follows if it is lost, and the fights after it.
#include "check.h"
#include "game/journey.h"
#include "game/sim/flight.h"

#include <cmath>
#include <deque>

namespace {

Tuning g_tuning;
System g_system;

ShipInput towards(const Ship& ship, const glm::dvec3& way, double strong = 6)
{
    const glm::dvec3 to = glm::inverse(ship.facing) * glm::normalize(way);
    ShipInput in;
    in.turn = {static_cast<float>(std::clamp(to.y * strong, -1.0, 1.0)), static_cast<float>(std::clamp(-to.x * strong, -1.0, 1.0)), 0};
    if (to.z > 0) in.turn.y = to.x > 0 ? -1.0f : 1.0f;
    return in;
}

// A hand that sees everything a little late and steers at what it saw. late < 0: it does nothing.
struct Struggle {
    bool free = false;
    double seconds = 0;
};
Struggle struggle(uint64_t seed, double late, double strong)
{
    Ship ship;
    Pull pull = pull_begin(ship, seed);
    std::deque<glm::dvec3> seen;
    for (int i = 0; i < 120 * 60; ++i) {
        seen.push_back(glm::inverse(ship.facing) * pull.to);
        if (seen.size() > static_cast<size_t>(std::max(late, 0.0) * 120) + 1) seen.pop_front();
        ShipInput in;
        if (late >= 0) in.turn = {static_cast<float>(std::clamp(seen.front().y * strong, -1.0, 1.0)), static_cast<float>(std::clamp(-seen.front().x * strong, -1.0, 1.0)), 0};
        in.turn *= 0.5f;                // as in the drive
        flight_step(ship, in, g_tuning.ships[0]);
        if (const PullEnds ends = pull_step(pull, ship); ends != PullEnds::NotYet) return {ends == PullEnds::Free, pull.since};
    }
    return {false, 1e9};
}

void hands()
{
    const auto tries = [](double late, double strong) {
        int free = 0;
        double all = 0, longest = 0;
        for (uint64_t seed = 1; seed <= 300; ++seed) {
            const Struggle s = struggle(seed * 7919, late, strong);
            free += s.free, all += s.seconds, longest = std::max(longest, s.seconds);
        }
        std::printf("a hand that is %.2f s late and steers by %.1f: free in %d of 300, %.1f s on average, %.1f at most\n", late, strong, free, all / 300, longest);
        CHECK(longest < 40, "somebody hangs between them for %f s", longest);
        return free;
    };
    // 2.2: whoever only points at the ring. 3: whoever has noticed that one has to pull harder than that.
    const int none = tries(-1, 0), points = tries(0.30, 2.2), pulls = tries(0.30, 3), slow = tries(0.50, 2.2);
    CHECK(none == 0, "whoever does nothing gets away");
    CHECK(points > 135 && points < 260 && pulls > 270 && slow < 60, "skill does not count");
}

void begins_the_same_again()
{
    Ship a, b;
    Pull p = pull_begin(a, 5), q = pull_begin(b, 5);
    for (int i = 0; i < 300; ++i) (void)pull_step(p, a), (void)pull_step(q, b);
    CHECK(p == q && a == b, "the same chance is another struggle");
}

// A trip on which raiders come for certain. What the pilot does in the pull: nothing, struggle, or let go.
enum class Does { Nothing, Struggles, LetsGo };
void trip(Does does)
{
    Journey j = journey_begin(3, g_system, g_tuning, false);
    j.caught = 1;
    j.drive.goal = 1;
    std::vector<Event> events;
    bool hunted = false, pulled = false, clear = false, away = false, torn = false, dropped = false;
    double at = 0, tumbled = 0, shield = 1, fastest_spin = 0;
    int arrivals = 0;
    glm::dquat last = {1, 0, 0, 0};
    for (int step = 0; step < 120 * 90; ++step) {
        const Ship* me = world_find(j.fight.world, j.fight.player);
        if (!me) break;
        if (const auto wants = journey_wants(j); wants != j.here) journey_at(j, wants, wants ? place_things(j.system, *wants, 1) : RockGrid{});
        me = world_find(j.fight.world, j.fight.player);
        const glm::dvec3 off = g_system.places[1].place - me->place;
        const bool pulls = j.ambush.state == Ambush::State::Pulls;
        ShipInput in = towards(*me, pulls && does == Does::Struggles ? j.ambush.pull.to : off);
        if (pulls && does != Does::Struggles) in = {};
        in.boost = j.drive.state == Drive::State::Off && !torn && !dropped;
        const bool ahead = glm::dot(nose_of(*me), glm::normalize(off)) > 0.99, off_now = j.drive.state == Drive::State::Off;
        const bool pressed = (off_now && ahead && !torn && !dropped && step % 60 == 0) || (pulls && does == Does::LetsGo && j.ambush.since > 1);
        shield = static_cast<double>(me->shield);
        const size_t before = events.size();
        (void)journey_step(j, in, pressed, events);
        for (size_t i = before; i < events.size(); ++i) arrivals += events[i].what == Event::What::Arrival;
        me = world_find(j.fight.world, j.fight.player);
        if (!me) break;
        if (j.said == AmbushSays::Hunted) hunted = true, at = j.drive.on_for;
        if (j.said == AmbushSays::Pulls) pulled = hunted;
        if (j.said == AmbushSays::GotAway) away = true;
        if (j.said == AmbushSays::DroppedOut) dropped = true;
        if (j.said == AmbushSays::Clear) clear = true;
        if (j.said == AmbushSays::TornOut) {
            torn = true;
            CHECK(j.drive.state == Drive::State::Off && std::abs(glm::length(me->speed) - kComesOutWith) < 1e-6, "out of it, and thrown on");
            CHECK(static_cast<double>(me->shield) < shield - 0.3 && me->hull > 0.2f, "it costs something, but not the ship");
        } else if (torn && tumble_answers(j.ambush.tumble) < 1) {
            tumbled += kStep;
            fastest_spin = std::max(fastest_spin, static_cast<double>(glm::angle(glm::normalize(glm::inverse(last) * me->facing))) / kStep);
            CHECK(!(tumble_answers(j.ambush.tumble) < 0.1) || arrivals == 0 || j.ambush.since > 1.5, "nobody shoots at somebody who cannot steer");
        }
        last = me->facing;
        CHECK(std::isfinite(glm::length(me->place)), "it is somewhere");
        if ((torn || dropped) && j.ambush.since > 8) break;
        if (away && j.drive.state == Drive::State::Off) break;
    }
    CHECK(pulled && at >= kNotBefore, "warned, then pulled, and not at once: %f", at);
    if (does == Does::Struggles) CHECK(away && !torn && !dropped && arrivals == 0, "whoever struggles gets away and arrives");
    if (does == Does::Nothing) CHECK(torn && !away && arrivals >= 2 && tumbled > 2.5 && fastest_spin > 5, "torn out: %d raiders, %f s of tumbling, %f rad/s", arrivals, tumbled, fastest_spin);
    if (does == Does::LetsGo) CHECK(dropped && !torn && arrivals >= 2 && tumbled == 0, "let go on purpose: no tumbling, but they come");
    if (does != Does::Struggles) CHECK(j.rubble && !j.fight.grid.rocks.empty(), "something lies about there");
    (void)clear;
}

void how_often()
{
    Journey j = journey_begin(3, g_system, g_tuning, false);
    int caught = 0, twice = 0;
    bool last = false;
    for (int i = 0; i < 3000; ++i) {
        ambush_new_trip(j);
        const bool now = j.ambush.caught_at < 1e8;
        caught += now, twice += now && last, last = now;
    }
    CHECK(caught > 600 && caught <= 1000 && twice == 0, "%d of 3000 trips, %d twice in a row", caught, twice);
}

// Fights after having been torn out, a pilot in the player's place.
void fights()
{
    int won = 0, all = 0, runs = 0;
    double seconds = 0;
    for (uint64_t seed = 1; seed <= 60; ++seed) {
        Journey j = journey_begin(seed, g_system, g_tuning, true);
        ambush_new_trip(j);
        Ship& me = *world_find(j.fight.world, j.fight.player);
        me.place += glm::dvec3(3e7, 1e7, 0), world_find(j.fight.world, j.wingman)->place = me.place + glm::dvec3(30, 0, 0);
        std::vector<Event> events;
        ambush_falls_out(j, true, events);
        journey_at(j, j.system.places.size() - 1, place_things(j.system, j.system.places.size() - 1, seed));
        bool over = false;
        for (int step = 0; step < 120 * 240 && !over; ++step) {
            events.clear();
            (void)journey_step(j, {}, false, events);
            const bool alive = world_find(j.fight.world, j.fight.player) != nullptr;
            over = !alive || j.said == AmbushSays::Clear;
            won += over && alive, seconds += kStep;
        }
        ++all, runs += !over;
    }
    std::printf("%d of %d fights after an ambush are won, %d go on after four minutes, %.0f s on average\n", won, all, runs, seconds / all);
    CHECK(won > 0.55 * all && won < 0.95 * all && runs < 0.1 * all, "too hard, too easy, or endless");
}

}   // namespace

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    hands();
    begins_the_same_again();
    trip(Does::Struggles);
    trip(Does::Nothing);
    trip(Does::LetsGo);
    how_often();
    fights();
    return all_checked("ambush");
}
