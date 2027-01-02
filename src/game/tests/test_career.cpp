// The first evening of a career: somebody wakes up at Tarn with a Gnat, 140 credits and a debt, and takes what the stations have to offer until he can pay for a Sparrow. He flies all of it, as the
// journey is flown, and needs time to read at each station. Said are the minutes, and how many jobs there were that he could really do; raiders are somebody else's business (test_ambush, check_fight).
//
//   test_career [seeds, 2] [words]       words: each of his ways
//   test_career fights [many, 120]       torn out of his first trips, from Kestrel on: how many of these fights he wins or leaves alive, in the Gnat and as the same pilot in a Sparrow
#include "check.h"
#include "game/journey.h"
#include "game/save.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string_view>

namespace {

Tuning g_tuning;
System g_system;
constexpr double kReads = 60, kLooks = 45;  // seconds at each station: what has he been paid, what is there to do, where is that; and on each way, for somebody who is no machine: to find the goal, to ask, to look round
constexpr double kSparrow = 6000;

struct Career {
    Journey j;
    std::vector<Event> events;
    double seconds = 0, flown = 0, struck = 0;
    int ways = 0, fewest = 99, late = 0;
    bool words = false;
    explicit Career(uint64_t seed) : j(journey_begin(seed, g_system, g_tuning, false, 0))
    {
        Night night;
        Saved read;
        const std::string wrong = save_read(save_text(career_begins(night)), read);
        CHECK(wrong.empty(), "%s", wrong.c_str());
        save_continues(read, j);
        journey_at(j, 0, place_things(g_system, 0, seed));
        j.raid.next = 1e9, j.caught = 0, j.wingman = 0, j.fight.pilots.clear();
        std::erase_if(j.fight.world.ships, [&](const Ship& s) { return s.id != j.fight.player; });
        step({}), docking_lies(j, post(read.berth.c_str())), step({});
    }
    const std::vector<Post>& posts() const { return j.traffic.life->posts; }
    uint32_t post(const char* name) const { return static_cast<uint32_t>(std::ranges::find(posts(), std::string(name), &Post::name) - posts().begin()); }
    Ship& me() { return *world_find(j.fight.world, j.fight.player); }
    void step(const ShipInput& in, bool pressed = false)
    {
        events.clear(), (void)journey_step(j, in, pressed, events), seconds += kStep;
        for (const Event& e : events) if (e.ship == j.fight.player && (e.what == Event::What::HitHull || e.what == Event::What::HitShield || e.what == Event::What::HitRock)) struck += static_cast<double>(e.strength);
    }
    // Out, across with the drive, and in again: the station flies the last part.
    bool flies_to(uint32_t to)
    {
        const double began = seconds;
        const glm::dvec3 out = j.docking.out;
        docking_ends(j);
        while (holds_ship(j.docking.state) && seconds - began < 60) step({});
        for (double waited = 0; waited < kLooks; waited += kStep) step({});
        const glm::dvec3 middle = j.system.places[0].place;
        double clears = 9;                          // seconds: straight on, away from the station, before he turns; and once more where he stands before a wall
        for (int i = 0; seconds - began < 400; ++i) {
            const double far = glm::distance(middle + posts()[to].at, me().place);
            if (i % 360 == 359 && j.drive.state == Drive::State::Off && glm::length(me().speed) < 25) clears = 9;
            clears -= kStep;
            const glm::dvec3 off = clears > 0 ? out : middle + posts()[to].at - me().place, way = glm::inverse(me().facing) * glm::normalize(off);
            const bool on = j.drive.state == Drive::State::On;
            if (!on && far < 2400 + posts()[to].keeps_away && docking_asks(j, to).empty()) {
                docking_automatic(j);
                break;
            }
            ShipInput in;
            const double hard = on ? 0.12 : 0.8;
            in.turn = {static_cast<float>(std::clamp(way.y * 3, -hard, hard)), static_cast<float>(std::clamp(-way.x * 3, -hard, hard)), 0};
            if (way.z > 0) in.turn.y = way.x > 0 ? -0.8f : 0.8f;
            in.thrust.z = 1, in.boost = !on && -way.z > 0.9;
            step(in, j.drive.state == Drive::State::Off && far > 3500 && clears <= 0 && -way.z > 0.995 && i % 120 == 0);
        }
        while (j.docking.state != Docking::State::Docked && seconds - began < 600) step({});
        flown += seconds - began, ++ways;
        return j.docking.state == Docking::State::Docked;
    }
    double kilometres(uint32_t from, uint32_t to) const { return glm::distance(posts()[from].at, posts()[to].at) / 1000; }
    // As he has learnt: a minute and a half for any way, and a little for its length.
    double takes(uint32_t from, uint32_t to) const { return 50 + kLooks + 2.5 * kilometres(from, to); }
    bool can_do(const Job& job, uint32_t here) const
    {
        const bool fights = job.kind == Job::Kind::Raiders || job.kind == Job::Kind::Nest || job.kind == Job::Kind::Corvette;
        return !fights && job_refused(j, job).empty() && job.until - j.traffic.life->now > takes(here, job.to) + 20;
    }
    // Takes what goes, and says where to next: where most is paid for each minute.
    uint32_t chooses()
    {
        const uint32_t here = j.docking.post;
        for (double waited = 0; waited < kReads; waited += kStep) step({});
        if (j.purse.fuel < 1) (void)fuel_filled(j, here);
        std::vector<Job> offers = jobs_at(j, here);
        fewest = std::min(fewest, static_cast<int>(j.purse.jobs.size()) + static_cast<int>(std::ranges::count_if(offers, [&](const Job& job) { return can_do(job, here) || (job.kind == Job::Kind::Raiders && job.count <= 3); })));
        const auto worth = [&](uint32_t to) {
            double all = 0;
            for (const Job& job : j.purse.jobs) if (job.to == to) all += job.pay;
            for (const Job& job : offers) if (job.to == to && can_do(job, here)) all += job.pay;
            return all / (takes(here, to) + kReads);
        };
        uint32_t best = here == 0 ? post("Wren") : 0;
        double most = 0;
        for (uint32_t i = 0; i < posts().size(); ++i) if (i != here && posts()[i].keeps_away > 0) if (const double w = worth(i); w > most) most = w, best = i;
        for (const bool there : {true, false}) for (const Job& job : offers) if ((job.to == best) == there && can_do(job, here) && (there || job.until - j.traffic.life->now > 2.5 * takes(here, job.to) + 100)) (void)job_taken(j, job);
        return best;
    }
    double evening()
    {
        while (j.purse.credits < kSparrow && seconds < 4 * 3600) {
            const uint32_t here = j.docking.post, to = chooses();
            const size_t had = j.purse.jobs.size();
            const double before = j.purse.credits;
            const bool there = flies_to(to);
            CHECK(there, "stuck on the way from %s to %s", posts()[here].name.c_str(), posts()[to].name.c_str());
            if (!there) return 1e9;
            if (words) std::printf("  %5.1f min  %-8s %-8s %zu jobs, %+5.0f: %5.0f credits, owes %4.0f\n", seconds / 60, posts()[here].name.c_str(), posts()[to].name.c_str(), had, j.purse.credits - before, j.purse.credits, j.purse.owes);
        }
        return seconds / 60;
    }
};

// His first trips away from Kestrel, on which raiders tear him out of his flight. A pilot of the game sits in his place, as good as `skill`, with the friend who always flies beside him.
double lives(ShipKind kind, float skill, int many, bool says)
{
    int alive = 0, goes_on = 0, by_rank[3] = {}, of_rank[3] = {};
    double seconds = 0;
    for (int seed = 1; seed <= many; ++seed) {
        Journey j = journey_begin(static_cast<uint64_t>(seed), g_system, g_tuning, true);
        save_continues(career_begins({}), j);
        if (kind != ShipKind::GnatOwn) j.purse.parked[0] = {.his = true, .arms = arms_built(kind)}, fighter_takes(j.purse, 0), fight_boards(j.fight, kind);
        std::erase_if(j.fight.pilots, [&](const Pilot& p) { return p.ship == j.fight.player; });       // whoever changes ships leaves his pilot behind
        fight_joins(j.fight, j.fight.player, skill, 0);
        j.holds_drive = true, j.caught = 1, j.drive.goal = 1;
        ambush_new_trip(j);
        Ship& me = *world_find(j.fight.world, j.fight.player);
        me.place += glm::dvec3(3e7, 1e7, 0), world_find(j.fight.world, j.wingman)->place = me.place + glm::dvec3(30, 0, 0);
        const auto rank = static_cast<size_t>(j.ambush.rank);
        std::vector<Event> events;
        ambush_falls_out(j, true, events);
        journey_at(j, j.system.places.size() - 1, place_things(j.system, j.system.places.size() - 1, static_cast<uint64_t>(seed)));
        bool over = false, lost = false;
        for (int step = 0; step < 120 * 240 && !over; ++step) {
            events.clear();
            (void)journey_step(j, {}, false, events);
            lost = !world_find(j.fight.world, j.fight.player), over = lost || j.said == AmbushSays::Clear, seconds += kStep;
        }
        alive += !lost, goes_on += !over, by_rank[rank] += !lost, ++of_rank[rank];
    }
    if (says) std::printf("%-8s skill %.1f: %3.0f %% of %d come home, %d of them still fight after four minutes; %.0f s on average; against beginners %d of %d, veterans %d of %d, aces %d of %d\n", kind == ShipKind::GnatOwn ? "Gnat" : "Sparrow",
        static_cast<double>(skill), 100.0 * alive / many, many, goes_on, seconds / many, by_rank[0], of_rank[0], by_rank[1], of_rank[1], by_rank[2], of_rank[2]);
    return static_cast<double>(alive) / many;
}

}   // namespace

int main(int many, char** args)
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    const bool all_fights = many > 1 && std::string_view(args[1]) == "fights";
    const int tries = all_fights && many > 2 ? std::max(10, std::atoi(args[2])) : 120;
    if (all_fights) {
        for (const float skill : {0.5f, 0.8f}) {
            (void)lives(ShipKind::Sparrow, skill, tries, true);
            const double home = lives(ShipKind::GnatOwn, skill, tries, true);
            CHECK(home > 0.72, "only %.0f %% come home", 100 * home);
        }
        return all_checked("the first raiders");
    }
    const int seeds = many > 1 ? std::max(1, std::atoi(args[1])) : 2;
    double all = 0;
    for (int seed = 1; seed <= seeds; ++seed) {
        Career c(static_cast<uint64_t>(seed) * 31);
        c.words = many > 2 && std::string_view(args[2]) == "words";
        const double took = c.evening();
        all += took;
        std::printf("seed %d: %.0f minutes, %d ways of %.0f s on average, struck %.3f; at the poorest station there were %d things to do\n", seed, took, c.ways, c.flown / std::max(c.ways, 1), c.struck, c.fewest);
        CHECK(c.fewest >= 3, "only %d things that he can do", c.fewest);
        CHECK(c.struck < 0.5, "he flies like a blind man: %.2f", c.struck);
    }
    std::printf("%.0f minutes on average until he can pay for a Sparrow\n", all / seeds);
    CHECK(all / seeds > 50 && all / seeds < 100, "an evening, no more and no less");
    return all_checked("the first evening");
}
