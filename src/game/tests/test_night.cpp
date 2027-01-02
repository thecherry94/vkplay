// The first night, many times: with nobody at the stick the Meridian is lost with all her people; with somebody who does what he is asked they get out. It always ends, and leaves nothing behind.
#include "check.h"
#include "game/journey.h"
#include "game/story/night_words.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <set>

namespace {

Tuning g_tuning;
System g_system;
constexpr const char* kBeats[] = {"patrol", "strays", "falls out", "first beam", "giants", "shields", "mouth", "boats", "way home", "black"};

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
    if (flies_it) CHECK(saved >= 0.35 * runs && lost <= 0.65 * runs, "it can be done");         // 56 % of 64 nights are saved: with 16 of them, fewer than 6 happen once in fifty times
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

// The black one has weight: it sets off slowly, is never thrown about, goes a little too far and comes back, and in the end it stands and looks where it is to.
void it_has_weight()
{
    using glm::dvec3;
    Journey j = journey_begin(3, g_system, g_tuning, false, 0);
    night_begins(j, 5, Night::Beat::FallsOut);
    std::vector<Event> events;
    double past = 0, jerk = 0, turned = 0, fastest = 0;
    dvec3 before = {}, pushed = {};
    double left = 0;
    for (int i = 0; i < 120 * 60; ++i) {
        j.night.beat = Night::Beat::FallsOut, j.night.since = std::max(j.night.since, 1.0 * i * kStep);       // as if nothing else happened
        j.night.since = std::min(j.night.since, 19.0);
        events.clear(), (void)journey_step(j, {}, false, events);
        const Ship *it = world_find(j.fight.world, j.night.stranger), *she = world_find(j.fight.world, j.night.meridian);
        if (!it || !she) break;
        if (j.night.since < 6.4) for (const Event& e : events) if (const Ship* by = world_find(j.fight.world, e.ship); by && by->rides == it->id) CHECK(e.what != Event::What::Laser && e.what != Event::What::GunShot, "it shoots %.1f s after its storm has begun", j.night.since);
        const dvec3 at = it->place - she->place, speed = it->speed - she->speed;
        if (i < 120 * 8) { before = speed, left = glm::distance(at, dvec3(-560, 215, -2050)); continue; }
        const dvec3 now = (speed - before) / kStep;
        if (i > 120 * 8 + 1) jerk = std::max(jerk, glm::distance(now, pushed) / kStep);
        pushed = now, before = speed;
        fastest = std::max(fastest, glm::length(speed)), turned = std::max(turned, static_cast<double>(glm::length(it->spin)));
        past = std::max(past, -(at.z + 2050)), left = glm::distance(at, dvec3(-560, 215, -2050));
        if (i == 120 * 60 - 1) CHECK(left < 3 && glm::dot(nose_of(*it), glm::normalize(she->place - it->place)) > 0.9999, "in the end it stands there: %.1f m off", left);
    }
    std::printf("the black one: at most %.0f m/s and %.1f degrees a second, %.0f m too far, its push changes by at most %.0f m/s^2 in a second\n", fastest, glm::degrees(turned), past, jerk);
    CHECK(past > 8 && past < 120 && fastest > 40 && fastest < 130 && glm::degrees(turned) < 14, "heavy, and not on rails");
}

// What is said: something in every beat, short, never twice, and never two at once.
void words()
{
    std::set<std::string> all;
    for (size_t i = 0; i < night_lines(); ++i) CHECK(std::strlen(night_line(i).words) <= 90 && all.insert(night_line(i).words).second, "'%s'", night_line(i).words);
    Journey j = journey_begin(3, g_system, g_tuning, false, 0);
    night_begins(j, 5);
    NightRadio radio;
    std::array<int, kNightBeats> said = {};
    double talks = 0;
    int warnings = 0;
    std::set<std::string> heard;
    for (int step = 0; step < 120 * 900 && !j.night.ends; ++step) {
        std::vector<Event> events;
        (void)journey_step(j, {}, false, events);
        talks -= kStep;
        if (const auto s = night_says(radio, j.night, j.fight.world, kStep)) {
            const bool warns = j.night.beam.state == GreatBeam::State::Warns;
            warnings += warns;
            CHECK(warns || talks <= 0, "'%s' is said into another one", s->words.c_str());
            CHECK(warns || heard.insert(s->words).second, "'%s' is said twice", s->words.c_str());
            talks = chatter_lasts(s->words), ++said[static_cast<size_t>(j.night.beat)];
        }
    }
    for (int b = 0; b + 1 < kNightBeats; ++b) CHECK(said[static_cast<size_t>(b)] >= (b == 6 ? 0 : 1), "nothing is said in '%s'", kBeats[b]);
    CHECK(warnings >= j.night.beam.burnt - 1, "%d warnings for %d beams", warnings, j.night.beam.burnt);
}

// Months later: what is kept can be read again, he lies at Tarn, owes, and there is work.
void afterwards()
{
    Night n;
    n.wound = 5, n.saved = true;
    const Saved s = career_begins(n);
    Saved read;
    const std::string wrong = save_read(save_text(s), read);
    CHECK(wrong.empty() && read.owes == kFirstDebt && read.night == (1 | 5 << 1 | 16) && read.berth == "Tarn", "%s", wrong.c_str());
    Journey j = journey_begin(3, g_system, g_tuning, false, 0);
    save_continues(read, j);
    journey_at(j, 0, place_things(g_system, 0, 3));
    const auto step = [&] { std::vector<Event> events; (void)journey_step(j, {}, false, events); };
    step();
    const auto& posts = j.traffic.life->posts;
    docking_lies(j, static_cast<uint32_t>(std::ranges::find(posts, read.berth, &Post::name) - posts.begin()));
    for (int i = 0; i < 240; ++i) step();
    CHECK(j.docking.state == Docking::State::Docked && j.traffic.life->posts[j.docking.post].name == "Tarn", "he lies at Tarn");
    if (j.docking.state != Docking::State::Docked) return;
    CHECK(flown_kind(j.purse) == ShipKind::GnatOwn && !owns(j.purse, 0) && world_find(j.fight.world, j.fight.player)->kind == ShipKind::GnatOwn, "in a Gnat, and he owns nothing else");
    const std::vector<Job> jobs = jobs_at(j, j.docking.post);
    CHECK(jobs.size() >= 3 && std::ranges::all_of(jobs, [&](const Job& job) { return job.tonnes <= hold_room(j.purse); }), "%zu jobs, and all of them go into his hold", jobs.size());
    const auto first = std::ranges::find(jobs, std::string("Odell"), &Job::who);
    CHECK(first != jobs.end() && job_taken(j, *first).empty(), "somebody has work");
    CHECK(j.purse.owes == kFirstDebt && j.purse.credits == 140 && !j.purse.corvette, "poor, and in debt");
}

}   // namespace

int main(int argc, char** argv)
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    const std::string_view part = argc > 1 ? argv[1] : "";
    if (part.empty() || part == "beats") it_has_weight(), from_each_beat(), words(), afterwards();
    if (part.empty() || part == "nobody") many(false, 0, 6);
    if (part.empty() || part == "pilot") many(true, 0.7f, 16);
    return all_checked("night");
}
