// The first night, many times: with nobody at the stick the Meridian is lost with all her people; with somebody who does what he is asked they get out. It always ends, and leaves nothing behind.
#include "check.h"
#include "game/journey.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace {

Tuning g_tuning;
System g_system;
constexpr const char* kBeats[] = {"patrol", "strays", "falls out", "first beam", "giants", "batteries", "mouth", "boats", "way home", "black"};

// Somebody who flies as he is told, no artist: to whatever he is to break, else he leaves it to `pilot`. He turns away from the beam's line.
ShipInput hand(const Journey& j, bool& away)
{
    ShipInput in;
    const World& w = j.fight.world;
    const Ship* me = world_find(w, j.fight.player);
    if (!me) return in;
    in.armed = true;
    const std::vector<uint32_t> goals = night_goals(j.night, w);
    const Ship* to = goals.empty() ? nullptr : world_find(w, goals[0]);
    if (!to) {
        double least = 1e300;
        for (const Ship& s : w.ships) if (s.side == kTheirs && flies(s.kind) && !capital(s.kind) && glm::distance(s.place, me->place) < least) least = glm::distance(s.place, me->place), to = &s;
    }
    if (!to) return in.thrust.z = 0.4f, in;
    const glm::dvec3 off = to->place - me->place;
    const double far = glm::length(off);
    if (far < 330) away = true;
    if (far > 1100) away = false;
    const glm::dvec3 way = glm::inverse(me->facing) * glm::normalize(away ? -off + glm::dvec3(0, 0.8, 0) * far : off);
    in.turn = {static_cast<float>(std::clamp(way.y * 3, -1.0, 1.0)), static_cast<float>(std::clamp(-way.x * 3, -1.0, 1.0)), 0};
    if (way.z > 0) in.turn.y = way.x > 0 ? -1.0f : 1.0f;
    in.thrust.z = 1, in.boost = far > 1600 && way.z < -0.9;
    in.aim = way.z < -0.92 ? glm::vec3(way) : glm::vec3(0, 0, -1);
    in.first = in.second = !away && far < 1300 && way.z < -0.97;
    return in;
}

struct Run { double all = 0, meridian = 0; bool saved = false, lost = false; int most = 0; uint8_t wound = 0; double beats[kNightBeats] = {}; };
Run night(uint64_t seed, bool flies_it, float skill)
{
    Journey j = journey_begin(seed, g_system, g_tuning, false, 0);
    const Ship before = *world_find(j.fight.world, j.fight.player);
    const size_t ships = j.fight.world.ships.size();
    const std::optional<size_t> here = j.here;
    night_begins(j, seed);
    // Between his tasks he fights like any pilot.
    const uint32_t me = j.fight.player;
    fight_joins(j.fight, me, skill, 0);
    Run r;
    bool away = false;
    std::vector<Event> events;
    if (!flies_it) std::erase_if(j.fight.pilots, [&](const Pilot& p) { return p.ship == me; });
    while (!j.night.ends && r.all < 1200) {
        events.clear();
        const bool task = !night_goals(j.night, j.fight.world).empty();
        const bool flown = std::ranges::any_of(j.fight.pilots, [&](const Pilot& p) { return p.ship == me; });
        if (flies_it && task && flown) std::erase_if(j.fight.pilots, [&](const Pilot& p) { return p.ship == me; });
        if (flies_it && !task && !flown && world_find(j.fight.world, me)) fight_joins(j.fight, me, skill, 0);
        r.beats[static_cast<int>(j.night.beat)] += kStep, r.all += kStep;
        (void)journey_step(j, flies_it ? hand(j, away) : ShipInput{}, false, events);
        const Ship* she = world_find(j.fight.world, j.night.meridian);
        if (std::getenv("NIGHT") && std::fmod(r.all, 5) < kStep) { const Ship* he = world_find(j.fight.world, me); std::printf("%5.0f %-10s her %.2f/%.2f beam %d %4.1f length %5.0f me %.2f/%.2f enemies %d friends %zu\n", r.all, kBeats[static_cast<int>(j.night.beat)], she ? static_cast<double>(she->shield) : -1, she ? static_cast<double>(she->hull) : -1, static_cast<int>(j.night.beam.state), j.night.beam.since, j.night.beam.length, he ? static_cast<double>(he->shield) : -1, he ? static_cast<double>(he->hull) : -1, fight_enemies(j.fight), j.fight.world.ships.size()); }
        if (she && she->dying <= 0) r.meridian = r.all;
        r.most = std::max(r.most, static_cast<int>(std::ranges::count_if(j.fight.world.ships, [](const Ship& s) { return flies(s.kind) && !capital(s.kind); })));
    }
    r.saved = j.night.saved, r.lost = j.night.lost, r.wound = j.night.wound;
    CHECK(j.night.ends, "it ends: after %.0f s in beat %s", r.all, kBeats[static_cast<int>(j.night.beat)]);
    night_leaves(j);
    const Ship* after = world_find(j.fight.world, j.fight.player);
    CHECK(!has_night(j.night) && !is_aside(j) && after && *after == before && j.fight.world.ships.size() == ships && j.here == here, "nothing is left of it");
    return r;
}

void many(bool flies_it, float skill, int runs)
{
    int saved = 0, lost = 0, most = 0, mouths = 0;
    double longest = 0, all = 0, she = 0, beats[kNightBeats] = {};
    for (int i = 0; i < runs; ++i) {
        const Run r = night(static_cast<uint64_t>(i) + 1, flies_it, skill);
        saved += r.saved, lost += r.lost, most = std::max(most, r.most), mouths += (r.wound & 4) != 0, longest = std::max(longest, r.all), all += r.all / runs, she += r.meridian / runs;
        for (int b = 0; b < kNightBeats; ++b) beats[b] += r.beats[b] / runs;
    }
    std::printf("%s: %d of %d nights her people get out, %d times he is shot down early, the mouth is broken %d times; %.0f s, at most %.0f; she lives for %.0f s; %d small ships at most\n   ", flies_it ? "with a pilot" : "with nobody", saved, runs, lost, mouths, all, longest, she, most);
    for (int b = 0; b < kNightBeats; ++b) std::printf(" %s %.0f", kBeats[b], beats[b]);
    std::printf("\n");
    CHECK(longest < kNightLongest && most <= kMostSmall + 1, "no longer than a quarter of an hour, and never too many");
    if (flies_it) CHECK(saved >= 0.6 * runs && lost <= 0.5 * runs, "it can be done");
    else CHECK(saved == 0 && she < 420, "without him it goes badly");
}

void from_each_beat()
{
    for (int b = 0; b < kNightBeats; ++b) {
        Journey j = journey_begin(3, g_system, g_tuning, false, 0);
        night_begins(j, 5, static_cast<Night::Beat>(b));
        std::vector<Event> events;
        for (int i = 0; i < 120 * 5; ++i) events.clear(), (void)journey_step(j, {}, false, events);
        CHECK(static_cast<int>(j.night.beat) >= b && world_find(j.fight.world, j.fight.player), "one can begin with '%s'", kBeats[b]);
        CHECK(save_of(j).place == 0, "whoever leaves now has never been there");
        if (const Ship* it = world_find(j.fight.world, j.night.stranger)) {
            const double far = glm::distance(it->place, world_find(j.fight.world, j.night.meridian) ? world_find(j.fight.world, j.night.meridian)->place : it->place);
            CHECK(far < 6000, "it is %.0f m from her", far);
        }
    }
}

}   // namespace

int main(int argc, char** argv)
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    const std::string_view part = argc > 1 ? argv[1] : "";
    if (part.empty() || part == "beats") from_each_beat();
    if (part.empty() || part == "nobody") many(false, 0, 6);
    if (part.empty() || part == "pilot") many(true, 0.7f, 16);
    return all_checked("night");
}
