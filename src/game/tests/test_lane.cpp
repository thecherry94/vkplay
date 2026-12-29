// The fast lane: a ride from ring to ring, by a hand, both ways; leaving it; and raiders who break it.
#include "check.h"
#include "game/journey.h"

#include <algorithm>
#include <cmath>

namespace {

Tuning g_tuning;
System g_system;

void ways(size_t lane)
{
    for (const bool back : {false, true}) {
        const Track t = track_of(g_system, lane, back);
        CHECK(lane_way(t, 0) == 0 && std::abs(lane_way(t, kLaneTakes) - t.length) < 1 && std::abs(lane_way(t, kLaneTakes / 2) - t.length / 2) < 1, "from end to end");
        double fastest = 0;
        for (double s = 0; s < kLaneTakes; s += 0.01) {
            const double measured = (lane_way(t, s + 1e-4) - lane_way(t, s)) / 1e-4;
            fastest = std::max(fastest, measured);
            CHECK(measured > 0 && std::abs(measured / lane_speed(t, s) - 1) < 2e-2, "at %f s it is %f m/s and says %f", s, measured, lane_speed(t, s));
        }
        CHECK(std::abs(lane_speed(t, 0) - kLaneEntry) < 1e-6 && std::abs(lane_speed(t, kLaneTakes) - kLaneEntry) < 1e-6, "slow at both ends");
        std::printf("%.0f km in %.0f s, at most %.0f km/s\n", t.length / 1000, kLaneTakes, fastest / 1000);
        const Track other = track_of(g_system, lane, !back);
        CHECK(std::abs(glm::distance(t.begin, other.end) - kTracksApart) < 1 && t.from == other.to, "two tracks side by side");
        // Nothing lies in them, and the places are not in their way.
        for (const size_t place : {t.from, t.to}) {
            const RockGrid grid = place_things(g_system, place, 1);
            const glm::dvec3 from = place == t.from ? t.begin - t.ahead * 2000.0 : t.end + t.ahead * 2000.0, to = place == t.from ? t.ahead : -t.ahead;
            CHECK(ray_to_rock(grid, from, to, 14000, 90) >= 14000, "something lies in the lane at place %zu", place);
        }
    }
    const Track t = track_of(g_system, lane, false);
    const glm::dvec3 up = glm::normalize(glm::cross(t.ahead, glm::dvec3(1, 0, 0)));
    const auto enters = [&](double aside, double from, double to) { return lane_entered(g_system, t.begin + t.ahead * from + up * aside, t.begin + t.ahead * to + up * aside).has_value(); };
    CHECK(enters(0, -1, 1) && enters(50, -1, 1) && !enters(120, -1, 1) && !enters(0, 1, -1) && !enters(0, 5, 8), "only through the first ring, and forwards");
}

enum class Does { Rides, Leaves, Breaks };
void ride(Does does, bool back)
{
    Journey j = journey_begin(5, g_system, g_tuning, false, back ? 1 : 0);
    j.caught = does == Does::Breaks ? 1 : 0;
    const Track t = track_of(g_system, 0, back);
    std::vector<Event> events;
    Ship& me = *world_find(j.fight.world, j.fight.player);
    me.place = t.begin - t.ahead * 700.0 + glm::dvec3(0, 25, 0), me.facing = glm::quatLookAt(t.ahead, glm::dvec3(0, 1, 0)), me.speed = t.ahead * 150.0;
    bool in = false, over = false;
    double seconds = 0, wing = 0;
    for (int step = 0; step < 120 * 60 && !over; ++step) {
        if (const auto wants = journey_wants(j); wants != j.here) journey_at(j, wants, wants ? place_things(j.system, *wants, 1) : RockGrid{});
        ShipInput input;
        input.thrust.z = 1, input.turn = {0.2f, 0.5f, 0};
        if (!in) input.turn = {};
        events.clear();
        (void)journey_step(j, input, does == Does::Leaves && seconds > 8, events);
        if (in) seconds += kStep;
        const Ship* s = world_find(j.fight.world, j.fight.player);
        CHECK(s != nullptr, "the ship");
        if (!s) return;
        if (j.said == AmbushSays::LaneTakes) in = true;
        if (in && j.ride.track && seconds > 3) {
            if (const Ship* w = world_find(j.fight.world, j.wingman)) wing = std::max(wing, glm::distance(w->place, s->place));
            const glm::dvec3 off = s->place - t.begin;
            CHECK(glm::length(off - glm::dot(off, t.ahead) * t.ahead) < kRingRadius - 20, "through the wall of the lane");
        }
        if (j.said == AmbushSays::LaneEnds) {
            over = true;
            CHECK(does == Does::Rides && std::abs(seconds - kLaneTakes) < 0.1 && glm::distance(s->place, t.end) < 250 && std::abs(glm::length(s->speed) - kLaneEntry) < 2, "it ends at the other end");
            CHECK(j.main_goal == t.to, "and there one wanted to go");
        }
        if (j.said == AmbushSays::LaneLeft) {
            over = true;
            CHECK(does == Does::Leaves && seconds < 9, "left by the key");
        }
        if (j.said == AmbushSays::LaneBroken) {
            over = true;
            CHECK(does == Does::Breaks && seconds > 8 && seconds < 16, "broken after %f s", seconds);
            CHECK(std::ranges::count(j.fight.world.ships, kOurs, &Ship::side) == 4, "a patrol is there");
            for (int i = 0; i < 120 * 4; ++i) (void)journey_step(j, {}, false, events);
            CHECK(std::ranges::count(j.fight.world.ships, kTheirs, &Ship::side) >= 3, "and so are they");
        }
    }
    CHECK(in && over && wing < 80, "a ride: in %d, over %d, the wingman %f m away", in, over, wing);
}

// A film cannot be looked at by a test, but a jump is a number: between two pictures nothing moves, turns or gets faster at once. In at 180 m/s, 45 metres beside the middle and not quite straight.
void no_jumps()
{
    for (const bool back : {false, true}) {
        Journey j = journey_begin(5, g_system, g_tuning, false, back ? 1 : 0);
        j.caught = 0;
        const Track t = track_of(g_system, 0, back);
        const glm::dvec3 up = glm::normalize(glm::cross(t.ahead, glm::dvec3(1, 0, 0)));
        Ship& me = *world_find(j.fight.world, j.fight.player);
        const glm::dvec3 towards = glm::normalize(t.ahead + 0.12 * up);
        me.place = t.begin - towards * 400.0 + up * 45.0, me.facing = glm::quatLookAt(towards, glm::dvec3(0, 1, 0)), me.speed = towards * 180.0, me.throttle = 1;
        std::vector<Event> events;
        glm::dvec3 place = me.place, speed = me.speed;
        glm::dquat facing = me.facing;
        double jumps = 0, faster = 0, turns = 0, rings = 0, nearest_new = 1e9, was[kRings] = {}, went[kRings] = {};
        bool rode = false, ends = false;
        int after = 0;
        for (int step = 0; step < 120 * 45 && after < 240; ++step) {
            const bool in = j.ride.track.has_value();
            (void)journey_step(j, {}, false, events);
            const Ship& s = *world_find(j.fight.world, j.fight.player);
            const bool now_in = j.ride.track.has_value();
            const double fast = std::max(glm::length(speed), glm::length(s.speed));
            // Away from where it should be, by both speeds; as a share of what it may gain in a step.
            jumps = std::max(jumps, glm::distance(s.place, place + 0.5 * (speed + s.speed) * kStep) / (1 + 0.002 * fast * kStep));
            faster = std::max(faster, glm::distance(s.speed, speed) / std::max(fast, 180.0));
            turns = std::max(turns, static_cast<double>(glm::degrees(glm::angle(glm::normalize(glm::inverse(facing) * s.facing)))));
            for (int i = 0; i < kRings; ++i) {
                const double z = now_in ? ring_seen(j.ride, j.ride.since, i) : ring_place(t, i) - glm::dot(s.place - t.begin, t.ahead);
                // It may go fast, but not all at once: how much it goes differs little from one step to the next.
                if (step > 1 && std::abs(z) < 6000 && std::abs(was[i]) < 6000) rings = std::max(rings, std::abs((z - was[i]) - went[i]));
                went[i] = z - was[i];
                if (step > 0 && std::abs(z) < 6000 && std::abs(was[i]) >= 6000) nearest_new = std::min(nearest_new, std::abs(z));
                was[i] = z;
            }
            rode |= now_in, ends |= in && !now_in, after += ends;
            place = s.place, speed = s.speed, facing = s.facing;
        }
        std::printf("in and out: %.2f m beside its way, %.1f %% faster in a step, %.2f degrees; rings change their way by %.1f m from step to step, and none appears closer than %.0f m\n", jumps, 100 * faster, turns, rings, nearest_new);
        CHECK(rode && ends, "a ride");
        CHECK(jumps < 0.1 && faster < 0.035 && turns < 1.2, "the ship jumps");
        CHECK(rings < 9 && nearest_new > 5800, "a ring jumps");
    }
}

// Those fights, a middling pilot in the player's place.
void fights()
{
    int won = 0, runs = 0;
    double seconds = 0;
    constexpr int kFights = 100;             // 95 of 100 are won: with 40 of them it happened one time in eight that none was lost
    for (uint64_t seed = 1; seed <= kFights; ++seed) {
        Journey j = journey_begin(seed, g_system, g_tuning, true);
        ambush_new_trip(j);
        for (Ship& s : j.fight.world.ships) s.place += glm::dvec3(3e7, 1e7, 0);
        std::vector<Event> events;
        ambush_falls_out(j, true, events), patrol_joins(j), j.ambush.raiders = seed % 2 ? 5 : 6;
        journey_at(j, j.system.places.size() - 1, place_things(j.system, j.system.places.size() - 1, seed));
        bool over = false;
        for (int step = 0; step < 120 * 240 && !over; ++step, seconds += kStep) {
            events.clear();
            (void)journey_step(j, {}, false, events);
            const bool alive = world_find(j.fight.world, j.fight.player) != nullptr;
            over = !alive || j.said == AmbushSays::Clear, won += over && alive;
        }
        runs += !over;
    }
    std::printf("with a patrol: %d of %d fights are won, %d go on after four minutes, %.0f s on average\n", won, kFights, runs, seconds / kFights);
    CHECK(won > 0.45 * kFights && won < kFights && runs < 0.25 * kFights, "too hard, too easy, or endless");
}

// Out in the middle, and in again: Philipp, 2026-12-29: "Once you get ripped out of a jump lane it is basically impossible to find back."
void back_into_it(bool broken)
{
    Journey j = journey_begin(5, g_system, g_tuning, false, 0);
    j.caught = broken ? 1 : 0;
    const Track t = track_of(g_system, 0, false);
    std::vector<Event> events;
    Ship& start = *world_find(j.fight.world, j.fight.player);
    start.place = t.begin - t.ahead * 700.0, start.facing = glm::quatLookAt(t.ahead, glm::dvec3(0, 1, 0)), start.speed = t.ahead * 150.0;
    int stage = 0;
    double out_for = 0, far = 0, seconds = 0;
    for (int step = 0; step < 120 * 260 && stage < 4; ++step) {
        if (const auto wants = journey_wants(j); wants != j.here) journey_at(j, wants, wants ? place_things(j.system, *wants, 1) : RockGrid{});
        Ship* me = world_find(j.fight.world, j.fight.player);
        CHECK(me != nullptr, "he lives");
        if (!me) return;
        ShipInput input;
        input.thrust.z = 1;
        if (stage == 1) {
            out_for += kStep;
            CHECK(j.node.has_value(), "a ring is shown");
            if (!j.node) return;
            const glm::dvec3 off = j.node->begin - me->place;
            far = std::max(far, glm::length(off));
            const double along = glm::dot(off, t.ahead);
            CHECK(glm::length(off - along * t.ahead) < 6000 && glm::length(off) < 1.5 * kNodeEach, "the nearest one: %.0f m away", glm::length(off));
            // By a hand: at a place before the ring, and then through it.
            const glm::dvec3 way = along > 0.6 * glm::length(off) ? off + t.ahead * 100.0 : off - t.ahead * 1200.0, to = glm::inverse(me->facing) * glm::normalize(way);
            input.turn = {static_cast<float>(std::clamp(to.y * 3, -0.8, 0.8)), static_cast<float>(std::clamp(-to.x * 3, -0.8, 0.8)), 0};
            if (to.z > 0) input.turn.y = to.x > 0 ? -0.8f : 0.8f;
            if (broken) {               // and somebody else has dealt with the raiders
                for (Ship& s : j.fight.world.ships) if (s.side == kTheirs) s.hull = 0;
                me->hull = 1;
            }
        }
        if (stage == 2) seconds += kStep;
        events.clear();
        (void)journey_step(j, input, !broken && stage == 0 && j.ride.track && j.ride.since > 9, events);
        if (stage == 0 && (j.said == AmbushSays::LaneLeft || j.said == AmbushSays::LaneBroken)) stage = 1;
        else if (stage == 1 && j.said == AmbushSays::LaneTakes) stage = 2;
        else if (stage == 2 && j.said == AmbushSays::LaneEnds) stage = 4;
        else if (stage == 2 && j.said == AmbushSays::LaneBroken) stage = 5;
    }
    std::printf("%s: out for %.0f s, the ring at most %.0f m away, and %.0f s later at the end\n", broken ? "torn out" : "left", out_for, far, seconds);
    CHECK(stage == 4 && !j.node && glm::distance(world_find(j.fight.world, j.fight.player)->place, t.end) < 1500, "he gets to where he wanted to go, stage %d", stage);
}

}   // namespace

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    CHECK(!g_system.lanes.empty(), "no lanes");
    for (size_t lane = 0; lane < g_system.lanes.size(); ++lane) ways(lane);
    for (const bool back : {false, true}) ride(Does::Rides, back), ride(Does::Leaves, back), ride(Does::Breaks, back);
    no_jumps();
    fights();
    back_into_it(false), back_into_it(true);
    return all_checked("lane");
}
