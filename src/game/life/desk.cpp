#include "game/life/desk.h"

#include "game/sim/weapons.h"
#include "game/journey.h"

#include <algorithm>
#include <format>
#include <utility>

namespace {

std::string capital(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 'a' + 'A'); return s; }

// ---- Trade ----------------------------------------------------------------------------------------------
// The wares in the order of the page: what they sell, what they buy, and the rest, which one sees as well, since it is wanted elsewhere.
std::vector<Ware> wares_in_order(const Post& p)
{
    std::vector<Ware> out;
    for (const Deal deal : {Deal::Buy, Deal::Sell, Deal::None}) for (size_t w = 0; w < kWares; ++w) if (deal_at(p, static_cast<Ware>(w)) == deal) out.push_back(static_cast<Ware>(w));
    return out;
}
// Where the hand lies first: on what he has brought for them, else on what they sell.
int first_ware(const Journey& j)
{
    const Post& p = j.traffic.life->posts[j.docking.post];
    const std::vector<Ware> all = wares_in_order(p);
    const auto his = std::ranges::find_if(all, [&](Ware w) { return deal_at(p, w) == Deal::Sell && j.purse.hold[static_cast<size_t>(w)] >= 1; });
    return his == all.end() ? 0 : static_cast<int>(his - all.begin());
}
int tonnes_chosen(const Journey& j, Ware ware, const Most& most) { return j.desk.tonnes > 0 ? std::min(j.desk.tonnes, most.tonnes) : usual_tonnes(j, j.docking.post, ware); }

std::string tonnes(double t) { return std::format("{:.0f} t", t); }

// book-begin: deal
// What comes of it, if he buys here and sells there, or the other way round. All three sums are made with the prices of now, tonne by tonne.
void trade_sums(const Journey& j, DeskRow& row)
{
    WareSeen& s = *row.ware;
    const uint32_t here = j.docking.post;
    const std::vector<Post>& posts = j.traffic.life->posts;
    const std::vector<Elsewhere> wants = who_wants(j, here, s.ware), makes = who_makes(j, here, s.ware);
    const auto best_for = [&](double n) {           // who gives most for so many: not always who pays best for the first one, if there is little room left
        return std::ranges::max_element(wants, {}, [&](const Elsewhere& e) { return they_pay(j, e.post, s.ware, n); });
    };
    const auto gains = [&](double costs, double brings, const std::string& where) {
        const double gain = std::round(brings) - std::round(costs);
        row.comes = Sum{gain < 0 ? "You would lose" : "You gain", gain}, row.comes_short = gain < 0 ? "credits less " + where : "credits more " + where;
    };
    // A station with little room left pays for less than he brings, and that has to be said.
    const auto pays = [&](const Elsewhere& e, double n, const char* so) { return e.goes < n ? std::format("{} pays for {}", posts[e.post].name, tonnes(e.goes)) : posts[e.post].name + so; };
    const uint32_t none = UINT32_MAX;
    uint32_t best = none;
    s.wanted = s.aboard >= 1 || s.deal == Deal::Buy || makes.empty();
    if (s.wanted && !wants.empty()) {
        const double n = s.tonnes > 0 ? s.tonnes : s.aboard >= 1 ? s.aboard : 1;
        const auto to = best_for(n);
        const std::string& name = posts[to->post].name;
        const double there = they_pay(j, to->post, s.ware, n);
        best = to->post;
        if (s.deal == Deal::Buy && s.tonnes > 0) {
            const double costs = they_ask(j, here, s.ware, n);
            row.sums = {{"You pay now", costs}, {pays(*to, n, " pays you"), there}}, gains(costs, there, "at " + name);
        } else if (s.deal == Deal::Sell && s.tonnes > 0) row.sums = {{pays(*to, n, " would pay"), there}}, row.comes = Sum{"You get now", they_pay(j, here, s.ware, n)}, row.comes_short = "credits for " + tonnes(n);
        else if (s.aboard >= 1) row.comes = Sum{pays(*to, n, " pays you"), there}, row.comes_short = std::format("credits at {} for {}", name, tonnes(std::min(n, to->goes)));
    }
    // He has none of it, and it comes from somewhere else: what a full hold of it would bring.
    if (!s.wanted) {
        best = makes[0].post;
        const uint32_t to = s.deal == Deal::Sell ? here : wants.empty() ? none : wants[0].post;
        const double n = std::floor(std::min({s.room - hold_used(j.purse), makes[0].goes, to == none ? 0 : posts[to].most[static_cast<size_t>(s.ware)] - posts[to].has[static_cast<size_t>(s.ware)]}) + 1e-9);
        if (to != none && n >= 1) {
            const double costs = they_ask(j, best, s.ware, n), brings = they_pay(j, to, s.ware, n);
            row.sums = {{std::format("{} at {}", tonnes(n), posts[best].name), costs}, {to == here ? "You get here" : posts[to].name + " pays you", brings}};
            gains(costs, brings, std::format("with {} from {}", tonnes(n), posts[best].name));
            if (row.comes->credits >= 0) row.comes->says = "You would gain";
        }
    }
    const std::vector<Elsewhere>& shown = s.wanted ? wants : makes;
    for (const Elsewhere& e : shown) {
        if (s.places.size() == 3) break;
        const Post& p = posts[e.post];
        s.places.push_back({.name = p.name, .what = post_in_short(p.kind), .sign = post_sign(p), .metres = e.metres, .price = e.price, .gain = s.price <= 0 ? 0 : s.wanted ? std::round(e.price) - std::round(s.price) : std::round(s.price) - std::round(e.price), .best = e.post == best});
    }
    // The best one is shown in any case.
    if (best != none && std::ranges::none_of(s.places, &WareSeen::Place::best) && !s.places.empty()) {
        const Elsewhere& e = *std::ranges::find(shown, best, &Elsewhere::post);
        const Post& p = posts[best];
        s.places.back() = {.name = p.name, .what = post_in_short(p.kind), .sign = post_sign(p), .metres = e.metres, .price = e.price, .gain = s.price <= 0 ? 0 : std::round(e.price) - std::round(s.price), .best = true};
    }
}
// book-end: deal

std::string stops_at(Most::Why why)
{
    switch (why) {
    case Most::Why::HoldFull: return "then your hold is full";
    case Most::Why::Money: return "then your money is gone";
    case Most::Why::SoldOut: return "then they have no more";
    case Most::Why::StoresFull: return "then their store is full";
    default: return {};
    }
}
std::string why_not(Most::Why why)
{
    switch (why) {
    case Most::Why::HoldFull: return "Your hold is full";
    case Most::Why::Money: return "Too dear for you";
    case Most::Why::SoldOut: return "Sold out";
    case Most::Why::NoneAboard: return "None on board";
    case Most::Why::StoresFull: return "Their store is full";
    default: return "Not traded here";
    }
}

std::vector<DeskRow> market(const Journey& j)
{
    const uint32_t here = j.docking.post;
    const Post& p = j.traffic.life->posts[here];
    std::vector<DeskRow> rows;
    for (const Ware ware : wares_in_order(p)) {
        const auto w = static_cast<size_t>(ware);
        const double standing = j.contact.standing[p.owner];
        const Most most = most_that_goes(j, here, ware);
        const Deal deal = deal_at(p, ware);
        const bool chosen = static_cast<int>(rows.size()) == j.desk.row;
        DeskRow row{.about = ware_about(j, here, ware), .ware = WareSeen{.ware = ware, .deal = deal, .price = deal == Deal::Buy ? price_he_pays(p, ware, standing) : price_he_gets(p, ware, standing), .has = p.has[w], .most = p.most[w], .aboard = j.purse.hold[w], .goes = most.tonnes, .stops = stops_at(most.why), .room = hold_room(j.purse), .taken = hold_used(j.purse) - j.purse.hold[w], .places = {}}, .his = j.purse.hold[w] >= 1};
        if (rows.empty() || rows.back().ware->deal != deal) row.group = deal == Deal::Buy ? p.name + " sells" : deal == Deal::Sell ? p.name + " buys" : "Not traded here";
        row.ware->tonnes = chosen ? tonnes_chosen(j, ware, most) : most.tonnes;
        if (most.tonnes > 0) row.more = std::format("{} {} t", deal == Deal::Buy ? "Buy" : "Sell", row.ware->tonnes);
        else row.no = why_not(most.why);
        if (chosen) trade_sums(j, row);
        rows.push_back(std::move(row));
    }
    return rows;
}

// ---- Jobs -----------------------------------------------------------------------------------------------
// What is offered here, without what he has taken already.
std::vector<Job> jobs_open(const Journey& j)
{
    std::vector<Job> open = jobs_at(j, j.docking.post);
    std::erase_if(open, [&](const Job& job) { return std::ranges::any_of(j.purse.jobs, [&](const Job& o) { return o.text == job.text; }); });
    return open;
}
JobSeen job_seen(const Journey& j, const Job& job)
{
    const std::vector<Post>& posts = j.traffic.life->posts;
    const bool bounty = job.kind == Job::Kind::Raiders || job.kind == Job::Kind::Nest || job.kind == Job::Kind::Corvette;
    JobSeen s{.what = job.kind == Job::Kind::Haul ? "Delivery" : job.kind == Job::Kind::Passenger ? "Passenger" : job.kind == Job::Kind::Smuggle ? "No papers" : job.kind == Job::Kind::Parcel ? "Parcel" : "Bounty", .danger = job_danger(job), .seconds = job.until - j.traffic.life->now};
    if (!bounty) s.metres = glm::distance(posts[j.docking.post].at, posts[job.to].at);
    if (job.count > 0) s.done = std::format("{} of {}", job.done, job.count);
    return s;
}
DeskRow job_row(const Journey& j, const Job& job, bool his)
{
    const bool bounty = job.kind == Job::Kind::Raiders || job.kind == Job::Kind::Nest || job.kind == Job::Kind::Corvette, done = bounty && job.done >= std::max(job.count, 1);
    DeskRow row{.value = thousands(job.pay), .about = job_about(j, job, his), .job = job_seen(j, job), .comes = Sum{"You earn", job.pay}, .his = his};
    // What stands in the columns of the list is not said twice.
    std::erase_if(row.about.facts, [](const auto& f) { return f.first == "Pay" || f.first == "Time left" || f.first == "Distance" || f.first == "Danger" || f.first == "Shot down"; });
    if (row.about.title.starts_with(row.about.by)) row.about.by.clear();
    if (!bounty) row.place = j.traffic.life->posts[job.to].name;
    row.comes_short = bounty ? "credits at any station" : "credits when you dock at " + row.place;
    if (his) row.less = "Give up", row.no = done ? "Done" : "It is yours";
    else if (row.no = job_refused(j, job); row.no.empty()) row.more = "Accept";
    return row;
}

// ---- The cantina ----------------------------------------------------------------------------------------
// Three guests an evening. Each knows something, and all of it is so.
struct Guest {
    std::string who, what;              // what: "a hauler's mate"
    std::vector<std::string> tells;
    std::optional<Job> offers;
};
// book-begin: guests
std::vector<Guest> guests(const Journey& j)
{
    const Life& life = *j.traffic.life;
    const uint32_t here = j.docking.post;
    uint64_t chance = (here + 7) * 0x9E3779B97F4A7C15ull ^ (static_cast<uint64_t>(std::max(0.0, j.desk.since) / 60) * 977 + 13);
    std::vector<Guest> all;
    constexpr const char* kNames[] = {"Old Marten", "Sigga", "Bray", "Hollander", "Mirka", "Two-Finger Joss", "Pernille", "Dragan", "Auntie Vee", "Lomax", "Rask's cousin", "Teodor"};
    const auto name = [&](size_t i) { return std::string(kNames[(chance_next(chance) % 4) * 3 + i]); };

    // One who drives cargo knows what pays.
    Guest mate{.who = name(0), .what = "hauls for the guild", .tells = {}, .offers = {}};
    struct Trip { uint32_t from, to; Ware ware; double wins; };
    std::vector<Trip> trips;
    for (uint32_t a = 0; a < life.posts.size(); ++a)
        for (uint32_t b = 0; b < life.posts.size(); ++b)
            for (size_t w = 0; w < kWares; ++w) {
                const Post &from = life.posts[a], &to = life.posts[b];
                if (a == b || from.keeps_away <= 0 || to.keeps_away <= 0 || from.has[w] < 20) continue;
                const double pays = price_he_pays(from, static_cast<Ware>(w), 0), gets = price_he_gets(to, static_cast<Ware>(w), 0);
                if (pays > 0 && gets > pays) trips.push_back({a, b, static_cast<Ware>(w), gets - pays});
            }
    std::ranges::sort(trips, std::greater(), &Trip::wins);
    if (!trips.empty()) {
        const Trip& t = trips[0];
        mate.tells.push_back(std::format("{} from {} to {}. That is {:.0f} on every tonne tonight. Tomorrow everybody knows.", capital(kWareNames[static_cast<size_t>(t.ware)]), life.posts[t.from].name, life.posts[t.to].name, t.wins));
        for (const Trip& o : trips) if (o.ware != t.ware) { mate.tells.push_back(std::format("Or {} to {}, if you do not like crowds. {:.0f} a tonne.", kWareNames[static_cast<size_t>(o.ware)], life.posts[o.to].name, o.wins)); break; }
    }
    mate.tells.push_back("Large holds make lazy pilots. But rich ones.");
    all.push_back(std::move(mate));

    // One who hears things: whom one should look at.
    Guest ear{.who = name(1), .what = "loads and unloads, and has eyes", .tells = {}, .offers = {}};
    for (const Craft& c : life.craft)
        if (c.hides != Craft::Hides::Nothing && c.beat < 0 && c.arrives > life.now + 60 && ear.tells.empty())
            ear.tells.push_back(std::format("If I wore a badge I would look into {}. On the way to {}, and in no mood to talk.", c.name, life.posts[c.to].name));
    if (const auto& r = j.contact.last_raid; life.now - r.at < 1500) ear.tells.push_back(r.lost ? std::format("{} did not come home. I knew the cook.", r.name) : std::format("{} came in with holes like a sieve. All alive.", r.name));
    const auto worst = std::ranges::min_element(life.posts, {}, [](const Post& p) { return p.keeps_away > 0 ? p.works : 2; });
    if (worst != life.posts.end() && worst->works < 0.85) ear.tells.push_back(std::format("They have sent people home at {}. Too little comes in.", worst->name));
    ear.tells.push_back("That is all for tonight. Ask me when the next shift is through.");
    all.push_back(std::move(ear));

    // And one whom one should not know. He asks only those whom the Watch does not love too much.
    std::vector<uint32_t> others;
    for (uint32_t i = 0; i < life.posts.size(); ++i) if (i != here && life.posts[i].keeps_away > 0 && life.posts[i].owner != Owner::Watch) others.push_back(i);
    Guest dark{.who = name(2), .what = "back to the wall, eyes on the door", .tells = {}, .offers = {}};
    if (feels(j.contact.standing[Owner::Watch]) >= Feels::Likes || others.empty()) dark.tells = {"You drink with the Watch. Then drink with the Watch."};
    else {
        const uint32_t to = others[chance_next(chance) % others.size()];
        const double tonnes = std::min(2 + static_cast<double>(chance_next(chance) % 3), std::floor(hold_room(j.purse))), km = glm::distance(life.posts[here].at, life.posts[to].at) / 1000;
        dark.tells = {std::format("{:.0f} tonnes, to {}. No papers, no questions. Stay 750 metres away from every patrol, and you never met me.", tonnes, life.posts[to].name)};
        dark.offers = Job{.kind = Job::Kind::Smuggle, .from = here, .to = to, .tonnes = tonnes, .pay = std::round((is_small(flown_kind(j.purse)) ? kFoldingSeat : 1) * (520 + 260 * tonnes + 40 * km)), .until = j.desk.since + 1500, .who = dark.who, .text = std::format("{:.0f} t of something to {}", tonnes, life.posts[to].name), .why = "no papers. Let no patrol come closer than 750 metres"};
    }
    all.push_back(std::move(dark));
    return all;
}
// book-end: guests

constexpr double kDrink = 10;           // credits
constexpr double kPaysOff = 5000;       // credits, each time he pays some of what he owes

}   // namespace

DeskSeen desk_seen(const Journey& j)
{
    DeskSeen out;
    if (j.docking.state != Docking::State::Docked || !j.traffic.life) return out;
    const Life& life = *j.traffic.life;
    const Post& p = life.posts[j.docking.post];
    const std::string owner = kOwnerNames[static_cast<size_t>(p.owner)], how = kFeelsWords[static_cast<size_t>(feels(j.contact.standing[p.owner]))];
    out.title = p.name, out.what = post_is(p.kind), out.sub = p.kind == Post::Kind::Port ? how : std::format("{}, {}", owner, how), out.sign = post_sign(p);
    if (j.desk.home) {
        const auto jobs = jobs_open(j).size();
        const auto people = guests(j).size();
        const double used = hold_used(j.purse), room = hold_room(j.purse);
        const auto many = [](long n, const char* one, const char* more) { return n == 0 ? std::format("no {}", more) : std::format("{} {}", n, n == 1 ? one : more); };
        out.cards = {{"Jobs", many(static_cast<long>(jobs), "offer", "offers")}, {"Trade", used < 0.5 ? "your hold is empty" : std::format("{:.0f} of {:.0f} t loaded", used, room)}, {"Bar", many(static_cast<long>(people), "guest", "guests")},
                     {"Hangar", j.purse.flies ? "change ships" : !workshop_here(j) ? "no workshop here" : load_fits(j.fight.tuning, kOwn[j.purse.fighter].kind, outfit_of(j.purse)) ? "workshop, training" : "too much in your ship"}, {"Take off", std::format("fuel {:.0f} %", 100 * j.purse.fuel / tank_room(j.purse))}};
        return out;
    }
    switch (j.desk.page) {
    case Desk::Page::Market: out.rows = market(j); break;
    case Desk::Page::Jobs:
        for (const Job& job : j.purse.jobs) out.rows.push_back(job_row(j, job, true));
        if (!out.rows.empty()) out.rows[0].group = "You have promised";
        for (const Job& job : jobs_open(j)) {
            out.rows.push_back(job_row(j, job, false));
            if (out.rows.size() == j.purse.jobs.size() + 1) out.rows.back().group = p.name + " offers";
        }
        break;
    case Desk::Page::Cantina: {
        const std::vector<Guest> all = guests(j);
        for (size_t i = 0; i < all.size(); ++i) {
            const auto heard = static_cast<size_t>(j.desk.heard[i]);
            const bool waits = all[i].offers && heard > 0, more = heard < all[i].tells.size();
            DeskRow row{.sub = all[i].what, .about = {.kind = "GUEST", .title = all[i].who, .by = all[i].what, .text = heard == 0 ? "A free chair at the table, and somebody who looks up when you come closer." : "\"" + all[i].tells[std::min(heard, all[i].tells.size()) - 1] + "\"", .facts = {}, .sign = "person"}};
            if (waits) {
                row.place = life.posts[all[i].offers->to].name, row.comes = Sum{"You earn", all[i].offers->pay}, row.comes_short = "credits when you dock at " + row.place;
                row.about.facts = job_about(j, *all[i].offers, false).facts;
                std::erase_if(row.about.facts, [](const auto& f) { return f.first == "Pay"; });
                if (row.no = job_refused(j, *all[i].offers); row.no.empty()) row.more = "Agree";
            } else if (!more) row.no = "No more tonight";
            else if (row.more = heard == 0 ? "Sit down" : "Buy a drink"; heard > 0) row.about.facts = {{"A drink", std::format("{:.0f} credits", kDrink)}};
            out.rows.push_back(std::move(row));
        }
        if (!out.rows.empty()) out.rows[0].group = "Tonight";
        break;
    }
    case Desk::Page::Workshop: {
        const bool here = workshop_here(j);
        if (j.purse.flies) {
            const bool quay = j.docking.dock == Docking::kQuay;
            out.rows.push_back({.sub = quay ? "on the pad in the harbour" : "it lies at Kestrel", .about = {.kind = "FIGHTER", .title = quay ? "Over to your fighter" : "Your fighter is at Kestrel", .by = kOwn[j.purse.fighter].name,
                .text = "A boat takes you over, the crew of the Petrel gets an evening in the harbour, and what is in the hold comes along if there is room for it.", .facts = {{"In your hold", std::format("{:.0f} t", hold_used(j.purse))}, {std::format("Room in the {}", kOwn[j.purse.fighter].name), std::format("{:.0f} t", hold_of(j.purse, j.purse.fighter))}}, .sign = "ship"}, .ship = kOwn[j.purse.fighter].name, .more = quay ? "Go aboard" : "", .no = quay ? "" : "Not from here"});
        }
        if (j.purse.owes > 0) {
            const double pays = std::min({kPaysOff, j.purse.owes, j.purse.credits});
            out.rows.push_back({.sub = j.purse.corvette ? "what you owe for the Petrel" : "what you owe", .value = thousands(j.purse.owes), .about = {.kind = "DEBT", .title = "Pay some of it back", .by = "Kestrel shipyard", .text = "A quarter of what a job pays goes there by itself. Whoever wants to be rid of it sooner pays here.", .facts = {{"You have", thousands(j.purse.credits) + " credits"}}, .sign = "credits"},
                                .comes = Sum{"You owe", j.purse.owes}, .comes_short = "credits still to pay", .more = pays >= 1 ? std::format("Pay {}", thousands(pays)) : "", .no = pays >= 1 ? "" : "You have no money"});
        }
        if (!out.rows.empty()) out.rows[0].group = "In the hangar";
        if (j.purse.flies) break;
        DeskRow row{.group = out.rows.empty() ? "In the hangar" : "", .sub = here ? "a hall below your pad" : "Kestrel has one", .about = {.kind = "WORKSHOP", .title = here ? "Down to the workshop" : "No workshop here", .by = p.name + (here ? " workshop" : " Control"),
            .text = here ? "The pad goes down with your ship on it. Below there are clamps, light and people with tools. Weapons in all three hatches, engines, shields, tank and hold: you see each on your ship before you pay for it."
                         : "They mend what is broken and fill your racks, for nothing. For anything that was not in your ship before you need a hall with a lift, and the only one around here is below the pads of Kestrel.", .facts = {}, .sign = "fitting"}};
        for (size_t slot = 0; slot < 3; ++slot) row.about.facts.push_back({kArmSlots[slot], kArmsForSale[slot][arm_in(j.purse.arms, slot)].name});
        (here ? row.more : row.no) = here ? "Go down" : "Only at Kestrel";
        out.rows.push_back(std::move(row));
        break;
    }
    case Desk::Page::Leave: {
        const Ship* me = world_find(j.fight.world, j.fight.player);
        const double fuel = j.purse.fuel, tank = tank_room(j.purse);
        DeskRow row{.sub = "your ship is ready", .about = {.kind = "SHIP", .title = "Take off", .by = p.name + " Control", .text = j.docking.large ? "Hull and shield are mended, all turrets are manned, the racks are full. We cast off sideways: give her a few seconds before you ask her for anything." : has_racks(flown_kind(j.purse)) ? "Hull and shield are mended, missiles and flares are as many as the racks hold. The pad has turned you round: the way out is right ahead, and the berth is given up when you leave." : "Hull and shield are mended, and there are new flares. The pad has turned you round: the way out is right ahead, and the berth is given up when you leave.", .facts = {}, .sign = "leave"},
                    .tank = Filled{"Fuel", "t", fuel, fuel, tank}, .ship = j.purse.flies ? "Petrel" : kOwn[j.purse.fighter].name, .more = "Take off"};
        auto& facts = row.about.facts;
        if (j.drive.goal && *j.drive.goal < j.system.places.size()) facts.push_back({std::format("Danger on the way to {}", j.system.places[*j.drive.goal].name), kDangerWords[danger_of_way(j)]});
        if (me && has_racks(me->kind)) facts.push_back({"Missiles and flares", std::format("{} and {}", me->missiles, me->flares)});
        else if (me) facts.push_back({"Flares", std::format("{}", me->flares)});
        facts.push_back({"In your hold", std::format("{:.0f} of {:.0f} t", hold_used(j.purse), hold_room(j.purse))});
        for (const Owner o : {Owner::Port, Owner::Guild, Owner::Watch}) facts.push_back({std::format("{} is", kOwnerNames[static_cast<size_t>(o)]), kFeelsWords[static_cast<size_t>(feels(j.contact.standing[o]))]});
        // Filling up is one more key at most: Enter fills the tank and leaves.
        if (const double tonnes = fuel_would_fill(j, j.docking.post), price = fuel_price(p, j.contact.standing[p.owner]); tonnes > 0.05) {
            DeskRow fill = row;
            fill.sub = std::format("{:.1f} t of fuel", tonnes), fill.value = thousands(tonnes * price), fill.more = "Fill and go", fill.about.title = "Fill the tank, and go", fill.about.sign = "fuel";
            fill.about.text = std::format("A hose, a valve, two minutes. {} asks {:.0f} credits for a tonne today{}. Only your own drive burns it: the highway and the lanes are free.", p.name, price, price > 1.35 * 74 ? ", which is a lot" : price < 0.8 * 74 ? ", which is little" : "");
            fill.tank->with = fuel + tonnes, fill.comes = Sum{"You pay", tonnes * price}, fill.comes_short = std::format("credits for {:.1f} t of fuel", tonnes);
            out.rows.push_back(std::move(fill)), row.sub = "without filling up";
        }
        out.rows.push_back(std::move(row)), out.rows[0].group = "Before you go";
        break;
    }
    case Desk::Page::kCount: break;
    }
    return out;
}

bool desk_step(Journey& j, DeskHand& hand)
{
    Desk& d = j.desk;
    const DeskHand wants = std::exchange(hand, {});
    if (j.docking.state != Docking::State::Docked || !j.traffic.life) return d.post = UINT32_MAX, false;
    if (d.post != j.docking.post) d = {.post = j.docking.post, .since = j.traffic.life->now};
    const auto opens = [&](Desk::Page page) {
        d.card = static_cast<int>(std::ranges::find(kCards, page) - std::begin(kCards));
        if (d.home || page != d.page) d.row = page == Desk::Page::Market ? first_ware(j) : 0, d.tonnes = 0, d.says.clear();
        d.page = page, d.home = false;
    };
    if (wants.page >= 0 && wants.page < static_cast<int>(Desk::Page::kCount)) opens(static_cast<Desk::Page>(wants.page));
    else if (d.home) {
        constexpr int kMany = static_cast<int>(std::size(kCards));
        d.card = wants.card >= 0 && wants.card < kMany ? wants.card : ((d.card + wants.moves) % kMany + kMany) % kMany;
        if (wants.does == 0 && wants.card < 0) return false;
        // The hangar is the hall below his pad: he is there at once.
        if (kCards[d.card] == Desk::Page::Workshop && workshop_here(j) && !j.purse.flies) j.workshop_hand.opens = true;
        else opens(kCards[d.card]);
        return false;
    } else if (wants.backs) return d.home = true, d.says.clear(), false;
    const DeskSeen seen = desk_seen(j);
    const int rows = static_cast<int>(seen.rows.size()), before = d.row;
    if (wants.row >= 0 && wants.row < rows) d.row = wants.row;
    d.row = std::clamp(d.row + wants.moves, 0, std::max(rows - 1, 0));
    if (d.row != before) d.tonnes = 0, d.says.clear();
    if (rows == 0) return false;
    const DeskRow& row = seen.rows[static_cast<size_t>(d.row)];
    const auto says = [&](std::string words, bool good) { d.says = std::move(words), d.good = good; };
    if (d.page == Desk::Page::Market) {
        const uint32_t here = j.docking.post;
        const Ware ware = row.ware->ware;
        const Most most = most_that_goes(j, here, ware);
        int n = tonnes_chosen(j, ware, most);
        if (wants.tonnes > 0) n = wants.tonnes;
        if (wants.amount != 0) n = !wants.all ? n + wants.amount : wants.amount > 0 ? most.tonnes : 1;
        if (wants.tonnes > 0 || wants.amount != 0) n = std::clamp(n, 1, std::max(most.tonnes, 1)), d.tonnes = n, d.says.clear();
        if (wants.does == 0) return false;
        if (most.tonnes == 0) return says(why_not(most.why) + ".", false), false;
        if (wants.all) n = most.tonnes;
        const double had = j.purse.credits;
        const double got = row.ware->deal == Deal::Buy ? buys(j, here, ware, n) : sells(j, here, ware, n);
        says(std::format("{:.0f} t of {} {} for {}", got, kWareNames[static_cast<size_t>(ware)], row.ware->deal == Deal::Buy ? "bought" : "sold", thousands(std::abs(j.purse.credits - had))), true), d.tonnes = 0;
        return false;
    }
    if (wants.does == 0) return false;
    const bool more = wants.does != -1;             // Enter, pressed once more, must not give up what he has just taken
    if ((more ? row.more : row.less).empty()) return more && !row.no.empty() && !row.his ? says(row.no + ".", false), false : false;
    switch (d.page) {
    case Desk::Page::Market: break;
    case Desk::Page::Jobs: {
        const auto mine = j.purse.jobs.size();
        if (static_cast<size_t>(d.row) < mine) job_dropped(j, static_cast<size_t>(d.row)), says("Somebody else will do it.", false);
        else {
            const std::string no = job_taken(j, jobs_open(j)[static_cast<size_t>(d.row) - mine]);
            says(no.empty() ? "It is yours. Good flight." : no, no.empty());
            if (no.empty()) d.row = static_cast<int>(mine);
        }
        break;
    }
    case Desk::Page::Cantina: {
        const Guest g = guests(j)[static_cast<size_t>(d.row)];
        int& heard = d.heard[static_cast<size_t>(d.row)];
        if (g.offers && heard > 0) {
            const std::string no = job_taken(j, *g.offers);
            says(no.empty() ? "A nod. The cart is already on its way to your ship." : no, no.empty());
        } else if (heard > 0 && j.purse.credits < kDrink) says("You cannot even pay for a drink.", false);
        else j.purse.credits -= heard > 0 ? kDrink : 0, ++heard, d.says.clear();
        break;
    }
    case Desk::Page::Workshop:
        if (row.more == "Go down") j.workshop_hand.opens = true;
        else if (row.more == "Go aboard") {
            const std::string no = docking_boards(j, false);
            if (!no.empty()) says(no, false);
            else d.row = 0, says(std::format("Back in the {}.", kOwn[j.purse.fighter].name), true);
        } else if (const double paid = owes_paid(j.purse, kPaysOff); paid > 0) says(j.purse.owes > 0 ? std::format("{} paid, {} to go.", thousands(paid), thousands(j.purse.owes)) : j.purse.corvette ? "Paid. She is all yours." : "Paid. You owe nobody.", true);
        break;
    case Desk::Page::Leave:
        if (row.more == "Fill and go") (void)fuel_filled(j, j.docking.post);
        return true;
    case Desk::Page::kCount: break;
    }
    return false;
}
