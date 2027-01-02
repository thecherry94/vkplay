// What is written of a pilot comes back as it was; what is damaged is noticed, kept, and never taken for true.
//
//   test_save <file>     reads a pilot as the game would, says what is his now, and changes nothing: for a copy of a real one, before a version is installed that knows more than he does
#include "check.h"
#include "game/journey.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>

namespace {

Tuning g_tuning;
System g_system;
const std::filesystem::path kFile = "save_test/pilot.txt";

Journey somebody(uint64_t seed, size_t at = 0)
{
    Journey j = journey_begin(seed, g_system, g_tuning, false, at);
    j.caught = 0, j.raid.next = 1e9;
    journey_at(j, at, place_things(g_system, at, seed));
    return j;
}
void step(Journey& j, int many = 1) { std::vector<Event> e; for (int i = 0; i < many; ++i) e.clear(), (void)journey_step(j, {}, false, e); }
uint32_t post(const Journey& j, const char* name) { return static_cast<uint32_t>(std::ranges::find(j.traffic.life->posts, name, &Post::name) - j.traffic.life->posts.begin()); }

Journey rich()
{
    Journey j = somebody(1);
    j.purse.credits = 4321.5, j.purse.holds = 1, j.purse.racks = 2, j.purse.jets = 1, j.purse.arms = arms_with(Gun::Lance, arms_with(Gun::Rail, {.missile = Arms::Swarm})), world_find(j.fight.world, j.fight.player)->power = {3.5f, 0.5f, 2}, j.purse.hold[2] = 7;
    j.contact.standing[Owner::Guild] = 33.25, j.contact.standing[Owner::Watch] = -41;
    j.traffic.life->posts[post(j, "Dipper")].has[0] = 77;
    for (const Job& job : jobs_at(j, 0)) if (job.kind == Job::Kind::Passenger || job.kind == Job::Kind::Raiders) (void)job_taken(j, job);
    j.purse.jobs.back().done = 1;
    CHECK(docking_asks(j, 0).empty(), "a berth");
    j.docking.state = Docking::State::Docked, step(j);
    return j;
}

void comes_back()
{
    const Journey a = rich();
    const std::string text = save_text(save_of(a));
    std::printf("%zu bytes\n%s\n", text.size(), text.substr(0, 700).c_str());
    Saved s;
    CHECK(save_read(text, s).empty() && s.berth == "Kestrel" && s.place == 0 && save_text(s) == text, "read and written again it is the same");
    Journey b = somebody(99);
    save_continues(s, b);
    CHECK(b.purse.credits == 4321.5 && b.purse.holds == 1 && b.purse.racks == 2 && b.purse.jets == 1 && b.purse.arms == arms_with(Gun::Lance, arms_with(Gun::Rail, {.missile = Arms::Swarm})) && world_find(b.fight.world, b.fight.player)->power == Powers({3.5f, 0.5f, 2}) && b.purse.hold[2] == 7 && b.contact.standing[Owner::Guild] == 33.25 && b.contact.standing[Owner::Watch] == -41, "his things");
    CHECK(std::abs(b.traffic.life->posts[post(b, "Dipper")].has[0] - a.traffic.life->posts[post(a, "Dipper")].has[0]) < 0.01, "their stores");
    CHECK(b.purse.jobs.size() == a.purse.jobs.size() && !b.waits, "%zu promises", b.purse.jobs.size());
    for (size_t i = 0; i < std::min(b.purse.jobs.size(), a.purse.jobs.size()); ++i) {
        const Job &x = a.purse.jobs[i], &y = b.purse.jobs[i];
        CHECK(x.text == y.text && x.why == y.why && x.who == y.who && x.kind == y.kind && x.to == y.to && x.count == y.count && x.done == y.done && x.pay == y.pay && std::abs((x.until - a.traffic.life->now) - (y.until - b.traffic.life->now)) < 1, "%s", y.text.c_str());
    }
    step(b, 600);
    CHECK(b.purse.jobs.size() == a.purse.jobs.size(), "and they hold");

    // He goes on at the mine, where there are no such stations: they wait for him, also when he stops again before he has been there.
    Journey c = somebody(5, 1);
    CHECK(!c.traffic.life, "nobody lives there");
    save_continues(s, c);
    const Saved again = save_of(c);
    CHECK(c.waits && again.jobs.size() == s.jobs.size() && again.stores.size() == s.stores.size() && again.place == 1 && again.credits == 4321.5, "nothing is forgotten on the way");
    journey_at(c, 0, place_things(g_system, 0, 5));
    CHECK(!c.waits && c.purse.jobs.size() == s.jobs.size() && std::abs(c.traffic.life->posts[post(c, "Dipper")].has[0] - s.stores[0].tonnes) >= 0, "and there it is");

    // Whoever stops when his ship is lost has not saved it by that.
    Journey d = rich();
    std::erase_if(d.fight.world.ships, [&](const Ship& x) { return x.id == d.fight.player; });
    const Saved lost = save_of(d);
    CHECK(lost.hold[2] == 0 && lost.jobs.empty() && lost.berth.empty() && std::abs(lost.credits - (4321.5 - kBackShare * kOwn[0].price)) < 0.01 && lost.holds == 1, "lost is lost");
}

// Somebody from before guns had sizes: all that he has paid for weapons comes back, once.
void older()
{
    std::string text = save_text(save_of(rich()));
    const size_t at = text.find("\nguns ") + 1;
    text.replace(at, text.find('\n', at) - at, "arms 1 1 1");
    Saved s;
    CHECK(save_read(text, s).empty() && s.paid_back == 3400 + 3900 + 4200 && s.arms == Arms(), "%.0f credits", s.paid_back);
    Journey j = somebody(7);
    save_continues(s, j);
    CHECK(j.purse.credits == 4321.5 + 11500 && j.purse.arms == Arms() && j.purse.holds == 1 && !j.purse.jobs.empty(), "%.1f", j.purse.credits);
    Saved again;
    CHECK(save_read(save_text(save_of(j)), again).empty() && again.paid_back == 0 && again.credits == j.purse.credits, "only once");
    CHECK(!save_read(std::string(text).replace(text.find("arms 1"), 6, "arms 9"), again).empty(), "a weapon that there never was");
}

// Until 2027 everybody had a Sparrow and no file said so. Whoever comes from then keeps it, whatever he flies; only whoever has begun in a Gnat has none, until he buys one.
void whose_sparrow()
{
    const auto back = [](const std::string& text) {
        Saved s;
        const std::string wrong = save_read(text, s);
        CHECK(wrong.empty(), "%s", wrong.c_str());
        Journey j = somebody(11);
        save_continues(s, j);
        return j;
    };
    // As one was written on the first of January 2027: in the Sparrow, with a Petrel that is not paid for yet.
    const Journey old = back("pilot 1\n# Written by the game. It is only a text; whoever changes it cheats nobody but himself.\nguns 0 0 21 0 0 42 1\ncredits 972.41\nholds 0\nracks 0\ncoils 0\ntanks 0\njets 0\npower 2 2 2\nfuel 3.959\nstanding 59.60 47.60 69.20 89.00 0.00\nat 0 \npetrel 1 0 39000.00 12.000\nnight 31\nmet 2\nend\n");
    CHECK(owns(old.purse, 0) && !owns(old.purse, kFirstShip) && old.purse.corvette && flown_kind(old.purse) == ShipKind::Sparrow && world_find(old.fight.world, old.fight.player)->kind == ShipKind::Sparrow, "he sits in his Sparrow");
    // And somebody from then who flew a Harrier: the Sparrow waits for him, without a word about it.
    const Journey other = back("pilot 1\nguns 0 0 21 0 0 42 1\nfighter Harrier\ncredits 100\nholds 0\nracks 0\ncoils 0\ntanks 0\njets 0\npower 2 2 2\nfuel 4\nstanding 0 0 0 0 0\nat 0 \nend\n");
    CHECK(owns(other.purse, 0) && owns(other.purse, 1) && other.purse.fighter == 1, "and his Sparrow waits");

    Night n;
    const std::string text = save_text(career_begins(n));
    CHECK(text.find("\nfighter Gnat\n") != std::string::npos && text.find("\nwithout Sparrow\n") != std::string::npos, "%s", text.c_str());
    Journey j = back(text);
    CHECK(!owns(j.purse, 0) && owns(j.purse, kFirstShip) && world_find(j.fight.world, j.fight.player)->kind == ShipKind::GnatOwn && world_find(j.fight.world, j.fight.player)->missiles == 0 && hold_room(j.purse) == 2, "a Gnat, and nothing else");
    CHECK(save_text(save_of(j)).find("without Sparrow") != std::string::npos, "and the next evening as well");
    j.purse.parked[0] = {.his = true, .arms = arms_built(ShipKind::Sparrow)};
    const std::string bought = save_text(save_of(j));
    CHECK(bought.find("without") == std::string::npos && bought.find("\nship Sparrow ") != std::string::npos && owns(back(bought).purse, 0) && owns(back(bought).purse, kFirstShip), "until he has bought one");
    Saved s;
    CHECK(!save_read(std::string(text).replace(text.find("without Sparrow"), 15, "without Kestrel"), s).empty(), "without what?");
}

// A pilot from the last evening before ships had limits, as the game wrote him then, with everything that could be bought in every ship. He keeps all of it, flies on, is told, and can sell it again.
void before_limits()
{
    const std::string text = "pilot 1\n# Written by the game. It is only a text; whoever changes it cheats nobody but himself.\nguns 2 0 21 2 1 42 2\nfighter Harrier\n"
                             "ship Sparrow 2 2 2 2 2 8.000 2 0 21 2 0 42 2\nship Gyrfalcon 2 2 2 2 2 10.000 2 1 21 2 1 42 2\nship Shrike 2 2 2 2 2 10.000 2 0 63 0 1 42 2\nship Buzzard 2 2 2 2 2 11.000 2 0 21 2 0 42 2\n"
                             "credits 123456.78\nholds 2\nracks 2\ncoils 2\ntanks 2\njets 2\npower 2 2 2\nfuel 9.000\nstanding 57.60 45.60 69.60 83.00 0.00\nat 0 Kestrel\npetrel 1 0 0.00 12.000\nnight 31\nmet 7\nhold ore 20.000\nstore Kestrel plates 502.50\nend\n";
    Saved s;
    const std::string wrong = save_read(text, s);
    CHECK(wrong.empty(), "%s", wrong.c_str());
    Journey j = somebody(7);
    save_continues(s, j);
    const Purse& p = j.purse;
    CHECK(p.credits == 123456.78 && p.fighter == 1 && p.corvette && p.hold[0] == 20 && p.fuel == 9 && hold_room(p) == 32, "his money and his goods: %.2f", p.credits);
    size_t over = 0;
    for (size_t i = 0; i < kOwnShips; ++i) {
        if (i == kFirstShip) continue;              // nobody had one of those then
        Purse q = p;
        fighter_takes(q, i);
        const Outfit o = outfit_of(q);
        CHECK(owns(p, i) && o.steps == (std::array<int, kParts>{2, 2, 2, 2, 2}) && arm_in(o.arms, 0) == 2 && (built_in(o.arms, 1) || arm_in(o.arms, 1) == 2) && o.arms.missile == Arms::Torpedo, "%s: %s", kOwn[i].name, outfit_words(o).c_str());
        over += !load_fits(g_tuning, kOwn[i].kind, o);
        const Fitted f = fitted_of(g_tuning, kOwn[i].kind, o);
        CHECK(f.agile > 0.6f && f.agile < 1 && f.fills > 0.7f && f.fills < 1, "%s flies on, slower: %.2f, %.2f", kOwn[i].name, static_cast<double>(f.agile), static_cast<double>(f.fills));
    }
    CHECK(over == kOwnShips - 1 && !owns(p, kFirstShip), "all of them are above a limit");
    step(j);
    const Ship& me = *world_find(j.fight.world, j.fight.player);
    CHECK(me.kind == ShipKind::Harrier && me.arms == p.arms && me.fitted == fitted_of(g_tuning, ShipKind::Harrier, outfit_of(p)) && me.burst_more == 3, "and so he flies");
    // He is told where he has his ship worked on, and already at the station's door.
    docking_lies(j, 0), step(j, 200);
    CHECK(desk_seen(j).cards.size() == 5 && desk_seen(j).cards[3].second == "too much in your ship", "'%s'", desk_seen(j).cards.size() == 5 ? desk_seen(j).cards[3].second.c_str() : "no cards");
    j.workshop_hand.opens = true, step(j, 600), j.workshop_hand.takes = true, step(j, 10);
    CHECK(workshop_seen(j).warns.find("It is all yours and it still flies") != std::string::npos, "'%s'", workshop_seen(j).warns.c_str());
    // And the evening after that all of it is still there.
    Saved again;
    CHECK(save_read(save_text(save_of(j)), again).empty() && again.arms == s.arms && again.holds == 2 && again.racks == 2 && again.coils == 2 && again.tanks == 2 && again.jets == 2 && again.credits == s.credits && again.fighter == 1, "nothing is lost over night");
    for (size_t i = 0; i < kOwnShips; ++i) if (i != 1 && i != kFirstShip) CHECK(again.parked[i].his && again.parked[i].coils == 2 && again.parked[i].jets == 2 && arm_in(again.parked[i].arms, 0) == 2, "%s", kOwn[i].name);
}

void damaged()
{
    const std::string good = save_text(save_of(rich()));
    Saved s;
    // Every beginning of it is noticed as such: the end is missing.
    for (size_t n = 0; n + 5 < good.size(); n += 7) CHECK(!save_read(std::string_view(good).substr(0, n), s).empty(), "only %zu bytes", n);
    for (const char* bad : {"", "pilot 2\nend\n", "pilot 1\ncredits nan\nend\n", "pilot 1\ncredits -5\nend\n", "pilot 1\ncredits 1e99\nend\n", "pilot 1\nholds 7\nend\n", "pilot 1\nhold gold 3\nend\n", "pilot 1\nhold ore 500\nend\n", "pilot 1\nstanding 1 2\nend\n", "pilot 1\nat 5000\nend\n",
                            "pilot 1\njob haul A B ore 1 1 1 0 0 | x\nend\n", "pilot 1\nstore Dipper ore inf\nend\n"})
        CHECK(!save_read(bad, s).empty(), "%s", bad);
    CHECK(save_read("pilot 1\nsomething new 5\ncredits 3\nend\n", s).empty() && s.credits == 3, "what a later version writes does no harm");
    // Any byte may be wrong: it is read or refused, and what is read is within its limits.
    uint64_t chance = 5;
    int read = 0;
    for (int i = 0; i < 20000; ++i) {
        std::string t = good;
        for (int k = 0; k < 3; ++k) t[chance_next(chance) % t.size()] = static_cast<char>(chance_next(chance));
        Saved x;
        if (!save_read(t, x).empty()) continue;
        ++read;
        CHECK(x.credits >= 0 && x.credits <= 1e9 && x.holds >= 0 && x.holds <= 2 && x.jobs.size() <= kMostJobs && std::isfinite(x.standing[Owner::Watch]), "within limits");
        if (i % 50 == 0) { Journey j = somebody(3); save_continues(x, j), step(j, 3); }
    }
    std::printf("%d of 20000 damaged ones could be read\n", read);
}

void files()
{
    std::filesystem::remove_all("save_test");
    Saved s, t;
    std::string says;
    CHECK(!save_load(kFile, t, says) && says.empty(), "there is none yet");
    s.credits = 100;
    CHECK(save_write(kFile, s).empty() && save_load(kFile, t, says) && t.credits == 100, "one");
    s.credits = 200;
    CHECK(save_write(kFile, s).empty() && save_load(kFile, t, says) && t.credits == 200 && says.empty(), "another one");
    std::ofstream(kFile) << "pilot 1\ncredits";
    CHECK(save_load(kFile, t, says) && t.credits == 100 && !says.empty() && std::filesystem::exists("save_test/pilot.txt.damaged"), "damaged: %s", says.c_str());
    s.credits = 300;
    CHECK(save_write(kFile, s).empty() && save_load(kFile, t, says) && t.credits == 300 && std::filesystem::exists("save_test/pilot.txt.before"), "and it goes on");
    CHECK(!save_write("/proc/nowhere/pilot.txt", s).empty(), "it says when it cannot");
    std::filesystem::remove_all("save_test");
}

}   // namespace

// What somebody has, before and after an evening that he has not flown.
int whose(const char* file)
{
    std::ifstream in(file, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), {});
    Saved s;
    if (const std::string wrong = save_read(text, s); !wrong.empty()) return std::printf("%s: %s\n", file, wrong.c_str()), 1;
    std::string first;
    for (const int evening : {1, 2}) {
        Journey j = somebody(5);
        save_continues(s, j);
        const Purse& p = j.purse;
        std::string has = std::format("{:.2f} credits, owes {:.2f}, {} jobs, sits in {}; his:", p.credits, p.owes, p.jobs.size(), p.flies ? "the Petrel" : kOwn[p.fighter].name);
        for (size_t i = 0; i < kOwnShips; ++i) if (owns(p, i)) has += std::format(" {} ({})", kOwn[i].name, load_fits(g_tuning, kOwn[i].kind, [&] { Purse q = p; fighter_takes(q, i); return outfit_of(q); }()) ? "within its limits" : "above a limit");
        if (p.corvette) has += " Petrel";
        std::printf("%s\n", has.c_str());
        CHECK(first.empty() || has == first, "the next evening it is something else");
        first = has;
        const std::string wrong = save_read(save_text(save_of(j)), s);
        CHECK(evening > 0 && wrong.empty(), "%s", wrong.c_str());
    }
    return all_checked("his");
}

int main(int many, char** args)
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (many > 1) return whose(args[1]);
    comes_back(), older(), whose_sparrow(), before_limits(), damaged(), files();
    return all_checked("save");
}
