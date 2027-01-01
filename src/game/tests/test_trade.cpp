// Money, a hold, jobs, and the screen of a station at which one gets all of it. Nothing is made out of nothing: what he buys is missing there.
#include "check.h"
#include "game/journey.h"

#include <algorithm>
#include <cmath>
#include <format>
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
    // First he is asked where he wants to go. Each card leads to its page, and from there the same way back.
    CHECK(v.j.desk.home && desk_seen(v.j).cards.size() == std::size(kCards) && desk_seen(v.j).rows.empty(), "cards, and nothing else");
    for (int card = 0; card < static_cast<int>(std::size(kCards)); ++card) {
        if (kCards[card] == Desk::Page::Workshop && workshop_here(v.j)) continue;       // that is the hall below him (test_workshop)
        v.hand({.card = card});
        CHECK(!v.j.desk.home && v.j.desk.page == kCards[card] && !desk_seen(v.j).rows.empty() && desk_seen(v.j).cards.empty(), "card %d", card);
        v.hand({.backs = true});
        CHECK(v.j.desk.home && v.j.desk.card == card, "and back to it");
    }
    DeskSeen m = v.page(Desk::Page::Market);
    const int plates = v.row_of(m, "Plates"), ore = v.row_of(m, "Ore");
    CHECK(m.title == "Dipper" && plates >= 0 && ore >= 0 && m.rows[static_cast<size_t>(plates)].ware->deal == Deal::Buy && m.rows[static_cast<size_t>(ore)].ware->deal == Deal::Sell, "a smelter sells plates and wants ore");
    Post& p = v.life().posts[v.post("Dipper")];
    p.has[2] = 400;
    const double money = v.j.purse.credits;
    v.hand({.row = plates, .does = 1, .tonnes = 1});
    CHECK(v.j.purse.hold[2] == 1 && v.j.purse.credits < money, "one tonne");
    v.hand({.row = plates, .tonnes = 2}), v.hand({.row = plates, .does = 1, .all = true});
    const double held = v.j.purse.hold[2];
    std::printf("%.0f t of plates for %.0f credits: %s\n", held, money - v.j.purse.credits, v.j.desk.says.c_str());
    CHECK(held > 5 && held <= hold_room(v.j.purse) && v.j.purse.credits >= 0 && p.has[2] < 400 - held + 2, "as much as goes, and it is missing there: %.0f", p.has[2]);
    v.hand({.row = plates, .does = 1});
    CHECK(!v.j.desk.good && v.j.purse.hold[2] == held, "%s", v.j.desk.says.c_str());
    v.hand({.row = ore, .does = 2});
    CHECK(!v.j.desk.good && v.j.purse.hold[0] == 0, "he has no ore");
    // To where they are needed, and with a gain.
    Post& k = v.life().posts[v.post("Kestrel")];
    k.has[2] = 200;
    v.lands(v.post("Kestrel"));
    const double before = v.j.purse.credits, there = k.has[2];
    v.hand({.page = 0}), v.hand({.row = v.row_of(desk_seen(v.j), "Plates"), .does = 2});
    std::printf("sold for %.0f: he had %.0f and has %.0f\n", v.j.purse.credits - before, money, v.j.purse.credits);
    CHECK(v.j.purse.hold[2] == 0 && v.j.purse.credits > money + 50 && k.has[2] > there + held - 3, "a gain, and it lies there now");
}

size_t w_of(const WareSeen& s) { return static_cast<size_t>(s.ware); }
// How much: as many as go, or fewer, one by one or at once; the page never says a number that buying and selling does not make true.
void amounts()
{
    Visit v(4);
    v.lands(v.post("Kestrel"));
    Post& k = v.life().posts[v.post("Kestrel")];
    const auto parts = static_cast<size_t>(Ware::Parts);
    v.j.purse.credits = 12480, k.has[parts] = 152;
    Post& w = v.life().posts[v.post("Wren")];
    w.has[parts] = w.most[parts] - 40;
    DeskSeen m = v.page(Desk::Page::Market);
    CHECK(m.rows.size() == kWares && m.rows[0].about.title == "Parts" && m.rows[0].group == "Kestrel sells" && m.rows[1].group == "Kestrel buys" && m.rows[4].group == "Not traded here" && m.rows[2].group.empty(), "six wares in three groups");
    const auto seen = [&] { m = desk_seen(v.j); return *m.rows[static_cast<size_t>(v.j.desk.row)].ware; };
    const int room = static_cast<int>(hold_room(v.j.purse));
    WareSeen s = seen();
    CHECK(s.tonnes == room && s.goes == room && s.stops == "then your hold is full" && m.rows[0].more == std::format("Buy {} t", room), "as many as go: %d, %s", s.tonnes, m.rows[0].more.c_str());
    // Prices of all others, seen from here. Each of them is asked itself.
    CHECK(s.wanted && s.places.size() == 3 && s.places[0].price >= s.places[1].price && s.places[1].price >= s.places[2].price && std::ranges::count(s.places, true, &WareSeen::Place::best) == 1, "three places, the best price first");
    for (const WareSeen::Place& p : s.places) {
        const Post& o = v.life().posts[v.post(p.name.c_str())];
        CHECK(o.makes[parts] < 0 && p.price == price_he_gets(o, Ware::Parts, v.j.contact.standing[o.owner]) && std::abs(p.metres - glm::distance(o.at, k.at)) < 1 && p.gain == std::round(p.price) - std::round(s.price), "%s pays %.0f", p.name.c_str(), p.price);
    }
    // Where little room is left nobody is offered more than he gets rid of there: what he has on board counts as well.
    const Goods had = w.has;
    for (Post& o : v.life().posts) if (o.name != "Wren" && o.makes[parts] < 0) o.has[parts] = o.most[parts];
    w.has[parts] = w.most[parts] - 7.5, v.j.purse.hold[parts] = 2, s = seen();
    CHECK(s.tonnes == 5 && s.goes == room - 2 && s.places[0].name == "Wren", "5 of %d: %d", s.goes, s.tonnes);
    v.hand({.amount = 1, .all = true}), s = seen();
    CHECK(s.tonnes == room - 2 && m.rows[0].sums[1].says == "Wren pays for 7 t", "but he may: %s", m.rows[0].sums[1].says.c_str());
    w.has = had, v.j.purse.hold[parts] = 0, v.j.desk.tonnes = 0;
    // A, D, Shift, and the pointer.
    v.hand({.amount = -1}), v.hand({.amount = -1}); CHECK(seen().tonnes == room - 2, "two fewer");
    v.hand({.amount = 1}); CHECK(seen().tonnes == room - 1, "one more");
    v.hand({.amount = -1, .all = true}); CHECK(seen().tonnes == 1, "as few as goes");
    v.hand({.amount = -1}); CHECK(seen().tonnes == 1, "and never none");
    v.hand({.amount = 1, .all = true}); CHECK(seen().tonnes == room, "and all of it");
    v.hand({.tonnes = 500}); CHECK(seen().tonnes == room, "never more than go");
    v.hand({.tonnes = 5}), s = seen();
    CHECK(s.tonnes == 5 && m.rows[0].more == "Buy 5 t", "%s", m.rows[0].more.c_str());
    v.hand({.moves = 1}), v.hand({.moves = -1}); CHECK(seen().tonnes == room, "another ware, and it is forgotten");
    v.hand({.tonnes = 5}), s = seen();
    const std::vector<Sum> sums = m.rows[0].sums;
    const Sum comes = *m.rows[0].comes;
    const double money = v.j.purse.credits;
    const std::string best = std::ranges::find(s.places, true, &WareSeen::Place::best)->name;
    v.hand({.does = 2});
    CHECK(sums.size() == 2 && v.j.purse.hold[parts] == 5 && std::abs(money - v.j.purse.credits - sums[0].credits) < 1e-6, "he pays what stood there: %.2f", sums[0].credits);
    const double before = v.j.purse.credits;
    CHECK(sells(v.j, v.post(best.c_str()), Ware::Parts, 5) == 5 && std::abs(v.j.purse.credits - before - sums[1].credits) < 1e-6, "%s pays what stood there: %.2f", best.c_str(), sums[1].credits);
    CHECK(comes.says == "You gain" && std::abs(comes.credits - (sums[1].credits - sums[0].credits)) <= 1, "and the gain is the difference: %.0f", comes.credits);
    // What stops him.
    v.j.purse.credits = 3.5 * they_ask(v.j, v.post("Kestrel"), Ware::Parts, 1), s = seen();
    CHECK(s.goes == 3 && s.stops == "then your money is gone", "%d, %s", s.goes, s.stops.c_str());
    v.j.purse.credits = 1e5, k.has[parts] = 4.5, s = seen();
    CHECK(s.goes == 4 && s.stops == "then they have no more", "%d, %s", s.goes, s.stops.c_str());
    v.j.purse.hold[parts] = room, s = seen();
    CHECK(s.goes == 0 && m.rows[0].more.empty() && m.rows[0].no == "Your hold is full" && m.rows[0].comes && m.rows[0].comes->says.ends_with("pays you"), "then it says what he has is worth");
    v.hand({.does = 2}); CHECK(!v.j.desk.good && v.j.desk.says == "Your hold is full.", "%s", v.j.desk.says.c_str());
    // He sells: what he has lies under his hand when he opens the page, and a full store takes no more.
    v.j.purse.hold = {}, v.j.purse.hold[static_cast<size_t>(Ware::Food)] = 6;
    k.has[static_cast<size_t>(Ware::Food)] = k.most[static_cast<size_t>(Ware::Food)] - 2.5;
    v.hand({.backs = true}), m = v.page(Desk::Page::Market), s = seen();
    CHECK(s.ware == Ware::Food && s.tonnes == 2 && s.stops == "then their store is full" && m.rows[static_cast<size_t>(v.j.desk.row)].more == "Sell 2 t", "%d of %s", s.tonnes, kWareNames[static_cast<size_t>(s.ware)]);
    // He has nothing that they want: where it comes from, and what it would bring.
    v.j.purse.hold = {}, k.has[static_cast<size_t>(Ware::Plates)] = 300, v.life().posts[v.post("Dipper")].has[static_cast<size_t>(Ware::Plates)] = 900;
    v.hand({.row = v.row_of(desk_seen(v.j), "Plates")}), s = seen();
    const DeskRow& plates = m.rows[static_cast<size_t>(v.j.desk.row)];
    CHECK(!s.wanted && !s.places.empty() && s.places[0].name == "Dipper" && plates.no == "None on board" && plates.comes && plates.comes->says == "You would gain" && plates.sums.size() == 2 && plates.sums[0].credits > 0, "from %s", s.places.empty() ? "nowhere" : s.places[0].name.c_str());
    // Every ware at every station, with an empty hold and with a full one: nothing is missing, and no sum is nonsense.
    for (uint32_t i = 0; i < v.life().posts.size(); ++i) {
        if (v.life().posts[i].keeps_away <= 0) continue;
        v.j.docking.post = i;
        for (const bool full : {false, true})
            for (size_t w = 0; w < kWares; ++w) {
                v.j.purse.hold = {}, v.j.purse.hold[w] = full ? room : 0, v.j.desk = {.home = false, .row = static_cast<int>(w), .post = i};
                const DeskRow row = desk_seen(v.j).rows[w];
                const WareSeen& x = *row.ware;
                CHECK(row.more.empty() != row.no.empty() && !row.about.by.empty() && row.about.text.size() < 260, "%s at %s", row.about.title.c_str(), v.life().posts[i].name.c_str());
                const bool lonely = std::ranges::none_of(v.life().posts, [&](const Post& o) { return o.keeps_away > 0 && o.name != v.life().posts[i].name && o.makes[w_of(x)] != 0; });
                CHECK(x.places.empty() == lonely && x.tonnes >= 0 && x.tonnes <= x.goes && x.goes <= x.room && x.price >= 0, "%s at %s: %d of %d", row.about.title.c_str(), v.life().posts[i].name.c_str(), x.tonnes, x.goes);
                CHECK(x.price > 0 || x.deal == Deal::None, "traded for nothing");
                if (row.comes && row.sums.size() == 2) CHECK(std::abs(row.comes->credits - (row.sums[1].credits - row.sums[0].credits)) <= 1 && row.comes_short.starts_with(row.comes->credits < 0 ? "credits less" : "credits more"), "%s", row.comes_short.c_str());
            }
    }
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
    {
        const DeskSeen s = desk_seen(v.j);
        CHECK(s.rows[0].his && s.rows[0].group == "You have promised" && s.rows[0].less == "Give up" && s.rows[0].more.empty() && s.rows[1].group.ends_with(" offers") && s.rows[1].job && s.rows[0].comes && s.rows[0].comes->credits == haul->pay, "his own first, then what is offered");
        v.j.purse.hold[0] = hold_room(v.j.purse);
        Job heavy = *haul;
        heavy.text = "another", heavy.tonnes = 1;
        CHECK(job_refused(v.j, heavy) == "No room for it" && !job_taken(v.j, heavy).empty() && v.j.purse.jobs.size() == 1, "and that is known before one asks");
        v.j.purse.hold[0] = 0;
    }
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
    for (int i = 0; i < 3; ++i) v.hand({.row = i, .does = 1});
    c = desk_seen(v.j);
    const std::string trip = c.rows[0].about.text;
    v.hand({.row = 0, .does = 2});
    for (const DeskRow& r : c.rows) std::printf("  %s: %s [%s] [%s]\n", r.about.title.c_str(), r.about.text.c_str(), r.more.c_str(), r.no.c_str());
    CHECK(v.j.purse.credits < 1200 && trip.find("tonne") != std::string::npos, "the second round costs something");
    // What the loader says is so: that craft hides something.
    const std::string& tip = c.rows[1].about.text;
    Visit w(3);
    w.lands(w.post("Kestrel")), (void)w.page(Desk::Page::Cantina), w.hand({.row = 1, .does = 1});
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
        v.step(), warned |= v.j.contact.reply && v.j.contact.reply->words.find("Hold your course") != std::string::npos;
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
        CHECK(seen.rows.size() == 2 && seen.rows[0].more == "Fill and go" && seen.rows[1].more == "Take off", "two ways to leave");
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

    // The workshop is somewhere else (test_workshop); from here one only goes there.
    Visit y(4);
    y.lands(y.post("Dipper"));
    CHECK(y.page(Desk::Page::Workshop).rows.size() == 1 && y.page(Desk::Page::Workshop).rows[0].more.empty(), "none at a small station");
    y.hand({.does = 1});
    y.step(3);
    CHECK(!in_workshop(y.j.workshop), "and nobody goes there");
    y.lands(y.post("Kestrel")), (void)y.page(Desk::Page::Workshop);
    y.hand({.does = 1});
    y.step(3);
    CHECK(in_workshop(y.j.workshop), "down");
    y.j.purse.credits = 5000, y.j.purse.holds = 2, y.j.purse.arms.missile = Arms::Torpedo;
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
    prices(), market(), amounts(), jobs(), cantina_and_yard();
    return all_checked("trade");
}
