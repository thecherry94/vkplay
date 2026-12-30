// Money, a hold, jobs, and the screen of a station at which one gets all of it. Nothing is made out of nothing: what he buys is missing there.
#include "check.h"
#include "game/journey.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace {

Tuning g_tuning;
System g_system;

struct Visit {
    Journey j;
    std::vector<Event> events;
    explicit Visit(uint64_t seed) : j(journey_begin(seed, g_system, g_tuning, false, 0))
    {
        journey_at(j, 0, place_things(g_system, 0, seed));
        j.raid.next = 1e9, j.caught = 0, j.wingman = 0, j.fight.pilots.clear();
        std::erase_if(j.fight.world.ships, [&](const Ship& s) { return s.id != j.fight.player; });
    }
    Life& life() { return *j.traffic.life; }
    uint32_t post(const char* name) { return static_cast<uint32_t>(std::ranges::find(life().posts, name, &Post::name) - life().posts.begin()); }
    void step(int many = 1) { for (int i = 0; i < many; ++i) events.clear(), (void)journey_step(j, {}, false, events); }
    // He is there at once: how one gets there is another test (test_contact).
    void lands(uint32_t where)
    {
        docking_ends(j), step();
        const std::string no = docking_asks(j, where);
        CHECK(no.empty(), "%s", no.c_str());
        j.docking.state = Docking::State::Settles, j.docking.since = 10, j.docking.from = j.docking.way.back();
        step(2);
        CHECK(j.docking.state == Docking::State::Docked, "he is there");
    }
    void hand(DeskHand h) { j.desk_hand = h, step(); }
    DeskSeen page(Desk::Page p) { return hand({.page = static_cast<int>(p)}), desk_seen(j); }
    int row_of(const DeskSeen& s, std::string_view word)
    {
        for (size_t i = 0; i < s.rows.size(); ++i) if (s.rows[i].about.title.find(word) != std::string::npos) return static_cast<int>(i);
        return -1;
    }
};

void prices()
{
    Post p;
    p.makes[1] = -100, p.makes[3] = 100, p.most.fill(100);
    p.has[1] = 10, p.has[3] = 10;
    const double dear = price_he_gets(p, Ware::Ice, 0), few = price_he_pays(p, Ware::Fuel, 0);
    p.has[1] = 90, p.has[3] = 90;
    CHECK(dear > 1.3 * price_he_gets(p, Ware::Ice, 0) && few > 1.4 * price_he_pays(p, Ware::Fuel, 0), "what is scarce is dear");
    CHECK(price_he_pays(p, Ware::Ice, 0) == 0 && price_he_gets(p, Ware::Fuel, 0) == 0, "nobody sells what he waits for");
    CHECK(price_he_pays(p, Ware::Fuel, 100) < price_he_pays(p, Ware::Fuel, 0) && price_he_gets(p, Ware::Ice, 100) > price_he_gets(p, Ware::Ice, 0), "friends get better prices");
}

void market()
{
    Visit v(1);
    v.lands(v.post("Dipper"));
    DeskSeen m = v.page(Desk::Page::Market);
    const int plates = v.row_of(m, "Plates"), ore = v.row_of(m, "Ore");
    CHECK(m.title == "Dipper" && plates >= 0 && ore >= 0 && m.rows[static_cast<size_t>(plates)].more == "Buy" && m.rows[static_cast<size_t>(ore)].less == "Sell", "a smelter sells plates and wants ore");
    Post& p = v.life().posts[v.post("Dipper")];
    p.has[2] = 400;
    const double money = v.j.purse.credits;
    v.hand({.row = plates, .does = 1});
    CHECK(v.j.purse.hold[2] == 1 && v.j.purse.credits < money, "one tonne");
    v.hand({.row = plates, .does = 1, .all = true});
    const double held = v.j.purse.hold[2];
    std::printf("%.0f t of plates for %.0f credits: %s\n", held, money - v.j.purse.credits, v.j.desk.says.c_str());
    CHECK(held > 5 && held <= hold_room(v.j.purse) && v.j.purse.credits >= 0 && p.has[2] < 400 - held + 2, "as much as goes, and it is missing there: %.0f", p.has[2]);
    v.hand({.row = plates, .does = 1});
    CHECK(!v.j.desk.good && v.j.purse.hold[2] == held, "%s", v.j.desk.says.c_str());
    v.hand({.row = ore, .does = -1});
    CHECK(!v.j.desk.good && v.j.purse.hold[0] == 0, "he has no ore");
    // To where they are needed, and with a gain.
    Post& k = v.life().posts[v.post("Kestrel")];
    k.has[2] = 200;
    v.lands(v.post("Kestrel"));
    const double before = v.j.purse.credits, there = k.has[2];
    v.hand({.page = 0}), v.hand({.row = v.row_of(desk_seen(v.j), "Plates"), .does = -1, .all = true});
    std::printf("sold for %.0f: he had %.0f and has %.0f\n", v.j.purse.credits - before, money, v.j.purse.credits);
    CHECK(v.j.purse.hold[2] == 0 && v.j.purse.credits > money + 50 && k.has[2] > there + held - 3, "a gain, and it lies there now");
}

void jobs()
{
    // Offers are the same however often one looks, and all of them can be done.
    Visit v(2);
    std::set<int> kinds;
    size_t many = 0;
    for (uint32_t i = 0; i < v.life().posts.size(); ++i) {
        if (v.life().posts[i].keeps_away <= 0) continue;
        const std::vector<Job> a = jobs_at(v.j, i), b = jobs_at(v.j, i);
        CHECK(a.size() == b.size() && a.size() >= 2, "%zu offers", a.size());
        for (size_t k = 0; k < a.size(); ++k) {
            CHECK(a[k].text == b[k].text && a[k].pay > 50 && a[k].until > v.life().now + 150 && a[k].to < v.life().posts.size() && (a[k].count > 0 || a[k].kind == Job::Kind::Nest || a[k].kind == Job::Kind::Corvette || a[k].to != i), "%s", a[k].text.c_str());
            kinds.insert(static_cast<int>(a[k].kind)), ++many;
        }
    }
    // Each has a description that names where it goes, and says what is so.
    size_t shown = 0;
    for (uint32_t i = 0; i < v.life().posts.size(); ++i)
        if (v.life().posts[i].keeps_away > 0)
            for (const Job& job : jobs_at(v.j, i)) {
                const About a = job_about(v.j, job, false);
                CHECK(a.text.size() > 120 && a.text.size() < 480 && !a.kind.empty() && !a.by.empty() && a.facts.size() == 6 && a.text.find("  ") == std::string::npos && a.text.find("..") == std::string::npos, "%s: %zu letters, %zu facts", a.title.c_str(), a.text.size(), a.facts.size());
                CHECK(job.count > 0 || job.kind == Job::Kind::Nest || job.kind == Job::Kind::Corvette || a.text.find(v.life().posts[job.to].name) != std::string::npos, "%s", a.text.c_str());
                if (shown++ < 9) std::printf("  [%s] %s (%s)\n    %s\n", a.kind.c_str(), a.title.c_str(), a.by.c_str(), a.text.c_str());
            }
    CHECK(kinds.size() == 5, "%zu offers of %zu kinds", many, kinds.size());

    // A load for somebody else: it lies in the hold, cannot be sold, and is paid where it belongs.
    uint32_t from = UINT32_MAX;
    std::optional<Job> haul;
    for (uint32_t i = 0; i < v.life().posts.size() && !haul; ++i) if (v.life().posts[i].keeps_away > 0) for (const Job& job : jobs_at(v.j, i)) if (job.kind == Job::Kind::Haul) haul = job, from = i;
    CHECK(haul.has_value(), "somebody runs short of something");
    if (!haul) return;
    v.lands(from);
    const double had = v.life().posts[from].has[static_cast<size_t>(haul->ware)];
    v.hand({.page = static_cast<int>(Desk::Page::Jobs), .row = v.row_of(v.page(Desk::Page::Jobs), haul->text), .does = 1});
    CHECK(v.j.purse.jobs.size() == 1 && hold_used(v.j.purse) == haul->tonnes && v.life().posts[from].has[static_cast<size_t>(haul->ware)] < had - haul->tonnes + 1, "taken: %s", v.j.desk.says.c_str());
    v.hand({.does = 2});
    CHECK(v.j.purse.jobs.size() == 1 && v.j.desk.row == 0, "Enter once more gives nothing up");
    CHECK(v.row_of(v.page(Desk::Page::Market), "nothing") == -1 && v.j.purse.hold[static_cast<size_t>(haul->ware)] == 0, "it is not his");
    const double money = v.j.purse.credits;
    v.lands(haul->to);
    CHECK(v.j.purse.jobs.empty() && std::abs(v.j.purse.credits - money - haul->pay) < 1e-6 && !v.j.purse.news.empty(), "paid: %s", v.j.purse.news.empty() ? "" : v.j.purse.news.back().text.c_str());

    // A bounty: raiders that he shoots count, whoever else does not.
    v.lands(v.post("Kestrel"));
    Job bounty;
    for (const Job& job : jobs_at(v.j, v.post("Kestrel"))) if (job.kind == Job::Kind::Raiders) bounty = job;
    CHECK(job_taken(v.j, bounty).empty() && v.j.raid.next <= 45 && !job_taken(v.j, bounty).empty(), "once");
    v.j.contact.enemies = {900, 901, 902, 903, 904, 905};
    std::vector<Event> gone;
    for (uint32_t i = 0; i < static_cast<uint32_t>(bounty.count); ++i) gone.push_back({.what = Event::What::ShipGone, .ship = 900 + i, .other = i == 0 ? 77u : v.j.fight.player});
    purse_step(v.j, gone);
    CHECK(v.j.purse.jobs[0].done == bounty.count - 1, "%d of %d", v.j.purse.jobs[0].done, bounty.count);
    purse_step(v.j, {{.what = Event::What::ShipGone, .ship = 905, .other = v.j.fight.player}});
    const double poor = v.j.purse.credits;
    v.lands(v.post("Wren"));
    CHECK(v.j.purse.credits == poor + bounty.pay, "any station pays it");

    // Too late.
    Job late = jobs_at(v.j, v.post("Wren"))[0];
    late.until = v.life().now + 1, late.tonnes = 0, late.kind = Job::Kind::Passenger;
    CHECK(job_taken(v.j, late).empty(), "taken");
    v.step(200);
    CHECK(v.j.purse.jobs.empty(), "too late");
}

void cantina_and_yard()
{
    Visit v(3);
    v.lands(v.post("Kestrel"));
    DeskSeen c = v.page(Desk::Page::Cantina);
    CHECK(c.rows.size() == 3, "three guests");
    for (int i = 0; i < 3; ++i) v.hand({.row = i, .does = -1});
    c = desk_seen(v.j);
    const std::string trip = c.rows[0].about.text;
    v.hand({.row = 0, .does = -1});
    for (const DeskRow& r : c.rows) std::printf("  %s: %s [%s] [%s]\n", r.about.title.c_str(), r.about.text.c_str(), r.less.c_str(), r.more.c_str());
    CHECK(v.j.purse.credits < 1200 && trip.find("tonne") != std::string::npos, "the second round costs something");
    // What the loader says is so: that craft hides something.
    const std::string& tip = c.rows[1].about.text;
    Visit w(3);
    w.lands(w.post("Kestrel")), (void)w.page(Desk::Page::Cantina), w.hand({.row = 1, .does = -1});
    const std::string first = desk_seen(w.j).rows[1].about.text;
    if (const size_t at = first.find("look into "); at != std::string::npos) {
        const std::string name = first.substr(at + 10, first.find('.', at) - at - 10);
        const auto who = std::ranges::find(w.life().craft, name, &Craft::name);
        CHECK(who != w.life().craft.end() && std::ranges::any_of(w.life().craft, [&](const Craft& x) { return x.name == name && x.hides != Craft::Hides::Nothing; }), "%s hides something", name.c_str());
    } else CHECK(false, "a hint: %s, %s", first.c_str(), tip.c_str());

    // The one with his back to the wall: a patrol that comes close takes it, and does not forget.
    v.hand({.row = 2, .does = 1});
    CHECK(v.j.purse.jobs.size() == 1 && v.j.purse.jobs[0].kind == Job::Kind::Smuggle, "%s", v.j.desk.says.c_str());
    const double money = v.j.purse.credits, stood = v.j.contact.standing[Owner::Watch];
    v.hand({.page = static_cast<int>(Desk::Page::Leave), .does = 1});
    CHECK(v.j.docking.state == Docking::State::None, "out");
    bool warned = false;
    for (int i = 0; i < 120 * 8 && !v.j.purse.jobs.empty(); ++i) {
        for (const Craft& x : v.life().craft)
            if (x.trade == Trade::Frigate) {
                Ship& me = *world_find(v.j.fight.world, v.j.fight.player);
                me.place = g_system.places[0].place + craft_at(v.life(), x, v.life().now).at + glm::dvec3(0, 300, 0), me.speed = {};
                break;
            }
        v.step(), warned |= v.j.contact.reply && v.j.contact.reply->words.find("hold your course") != std::string::npos;
    }
    CHECK(warned && v.j.purse.jobs.empty() && v.j.purse.credits < money && v.j.contact.standing[Owner::Watch] < stood - 10, "caught");

    // The tank: Enter fills it and leaves, as far as his money goes, and what he takes is missing there.
    for (const double money : {5000.0, 60.0}) {
        Visit f(4);
        f.lands(f.post("Kestrel"));
        f.j.purse.fuel = 1, f.j.purse.credits = money;
        const DeskSeen seen = f.page(Desk::Page::Leave);
        const Post& p = f.life().posts[f.post("Kestrel")];
        const auto w = static_cast<size_t>(Ware::Fuel);
        const double there = p.has[w], price = fuel_price(p, f.j.contact.standing[p.owner]), should = std::min(3.0, money / price);
        CHECK(seen.rows.size() == 2 && seen.rows[0].more == "Fill and go" && seen.rows[1].more == "Leave", "two ways to leave");
        f.hand({.does = 2});
        CHECK(f.j.docking.state == Docking::State::None && std::abs(f.j.purse.fuel - 1 - should) < 0.01 && std::abs(f.j.purse.credits - (money - should * price)) < 0.5, "%.2f t in it, %.0f credits left", f.j.purse.fuel, f.j.purse.credits);
        CHECK(p.has[w] < there + 1 && p.has[w] > there - should - 1, "out of their store");
        CHECK(price * 4 > 120 && price * 4 < 600, "a whole tank costs %.0f credits", price * 4);
    }
    {
        Visit f(4);
        f.lands(f.post("Kestrel"));
        CHECK(f.page(Desk::Page::Leave).rows.size() == 1, "with a full tank nobody asks");
    }

    // The yard.
    Visit y(4);
    y.lands(y.post("Kestrel")), (void)y.page(Desk::Page::Yard);
    y.hand({.row = 0, .does = 1});
    CHECK(y.j.purse.holds == 0 && !y.j.desk.good, "too dear");
    y.j.purse.credits = 50000;
    for (int row = 0; row < 5; ++row) for (int i = 0; i < 3; ++i) y.hand({.row = row, .does = 1});
    CHECK(y.j.purse.holds == 2 && y.j.purse.racks == 2 && y.j.purse.coils == 2 && y.j.purse.tanks == 2 && y.j.purse.jets == 2 && burst_more(y.j.purse) == 3 && tank_room(y.j.purse) == 8 && hold_room(y.j.purse) == 28 && world_find(y.j.fight.world, y.j.fight.player)->missiles == 10, "twice each, and no more: %u missiles", world_find(y.j.fight.world, y.j.fight.player)->missiles);
    // Weapons: two rows further for each slot's second, and the old one is paid for.
    const DeskSeen arms = y.page(Desk::Page::Arms);
    CHECK(arms.rows.size() == 9 && arms.rows[0].his && !arms.rows[1].his && arms.rows[0].more.empty() && arms.rows[1].more == "Build in", "what is in his ship, and what is not");
    y.j.purse.credits = 50000;
    double before = y.j.purse.credits;
    y.hand({.row = 2, .does = 1});
    CHECK(y.j.purse.arms.laser == Arms::Lance && std::abs(before - y.j.purse.credits - (7800 - 0.7 * 1200)) < 1e-6, "a lance, %.0f credits", before - y.j.purse.credits);
    y.hand({.row = 8, .does = 1});
    CHECK(y.j.purse.arms.missile == Arms::Torpedo && world_find(y.j.fight.world, y.j.fight.player)->missiles == 4 && world_find(y.j.fight.world, y.j.fight.player)->arms == y.j.purse.arms, "two torpedoes and two racks");
    before = y.j.purse.credits;
    y.hand({.row = 2, .does = 1});
    CHECK(y.j.purse.credits == before && y.j.purse.arms.laser == Arms::Lance, "he has it already");
    y.hand({.row = 0, .does = 1});
    CHECK(y.j.purse.arms.laser == Arms::Beam && std::abs(y.j.purse.credits - before - (0.7 * 7800 - 1200)) < 1e-6, "back to the beam, and money for the lance");
    y.j.purse.credits = 100;
    y.hand({.row = 5, .does = 1});
    CHECK(y.j.purse.arms.gun == Arms::Autocannon && !y.j.desk.good, "too dear");
    y.j.purse.credits = 5000;
    y.j.purse.hold[1] = 5, purse_lost(y.j.purse);
    CHECK(y.j.purse.arms.missile == Arms::Torpedo, "the insurance pays for them");
    CHECK(hold_used(y.j.purse) == 0 && y.j.purse.credits > 300 && y.j.purse.holds == 2, "a new ship, and nothing in it");
}

}   // namespace

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    prices(), market(), jobs(), cantina_and_yard();
    return all_checked("trade");
}
