// What raiders say: something for everything that happens, not too much of it, nothing twice too soon, and everything can be drawn.
#include "check.h"
#include "game/chatter.h"

#include <algorithm>
#include <map>
#include <set>

int main()
{
    Tuning tuning;
    System system;
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;

    std::set<std::string_view> all;
    for (size_t t = 0; t < static_cast<size_t>(Topic::kCount); ++t)
        for (size_t i = 0; i < chatter_lines(static_cast<Topic>(t)); ++i) {
            const std::string_view line = chatter_line(static_cast<Topic>(t), i);
            CHECK(all.insert(line).second && line.size() < 90 && line.size() > 3, "'%.*s'", static_cast<int>(line.size()), line.data());
            CHECK(std::ranges::all_of(line, [](char c) { return c >= 32 && c < 127; }), "letters that the font has: '%.*s'", static_cast<int>(line.size()), line.data());
            CHECK(static_cast<Topic>(t) != Topic::Dies || line.ends_with("--"), "last words are cut off");
        }

    // Whole visits to the nest, flown by a pilot.
    std::map<std::string, int> said;
    double talked = 0, lasted = 0;
    int lines = 0, soon = 0, cut_short = 0;
    size_t names = 0, voices = 0;
    for (uint64_t seed = 1; seed <= 12; ++seed) {
        Journey j = journey_begin(seed, system, tuning, true, 3);
        journey_at(j, 3, place_things(system, 3, seed));
        Chatter c{.chance = seed, .names = seed};
        std::vector<Event> events;
        std::vector<std::string> before;
        std::map<uint32_t, std::pair<std::string, uint32_t>> who;
        double until = 0;
        for (int picture = 0; picture < 60 * 240 && j.nest.state != Nest::State::Empty && world_find(j.fight.world, j.fight.player); ++picture) {
            events.clear();
            AmbushSays says = AmbushSays::Nothing;
            for (int step = 0; step < 2; ++step) {
                (void)journey_step(j, {}, false, events);
                if (j.said != AmbushSays::Nothing) says = j.said;
            }
            j.said = says;
            lasted += 1 / 60.0;
            const auto s = chatter_hears(c, j, events, 1 / 60.0);
            if (!s) continue;
            ++lines, ++said[s->words], talked += chatter_lasts(s->words);
            cut_short += picture / 60.0 < until - 0.05, until = picture / 60.0 + chatter_lasts(s->words);
            soon += std::ranges::find(before, s->words) != before.end(), before.push_back(s->words);
            if (s->ship) {
                const auto [known, fresh] = who.try_emplace(s->ship, s->who, s->voice);
                CHECK(fresh || (known->second.first == s->who && known->second.second == s->voice), "one ship, one name, one voice");
            }
        }
        std::set<std::string> different;
        std::set<uint32_t> sound;
        for (const auto& [ship, is] : who) different.insert(is.first), sound.insert(is.second);
        names += different.size(), voices += who.size();
    }
    std::printf("%zu lines in all; %d were said in %.0f s, %zu different ones; somebody talks %.0f %% of the time, %d were interrupted, %d came twice in a visit\n", all.size(), lines, lasted, said.size(), 100 * talked / lasted, cut_short, soon);
    CHECK(all.size() > 150 && said.size() > 70 && talked / lasted > 0.2 && talked / lasted < 0.6 && cut_short < lines / 4 && soon <= lines / 25, "enough, and not too much");
    CHECK(names * 10 > voices * 9, "%zu names for %zu ships", names, voices);
    return all_checked("chatter");
}
