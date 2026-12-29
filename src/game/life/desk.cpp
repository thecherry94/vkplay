#include "game/life/desk.h"

#include "game/journey.h"

#include <algorithm>
#include <format>
#include <utility>

namespace {

std::string capital(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 'a' + 'A'); return s; }
std::string time_left(double seconds) { return seconds > 90 ? std::format("{:.0f} min", std::floor(seconds / 60)) : std::format("{:.0f} s", std::max(0.0, seconds)); }

struct Offer {
    Ware ware;
    double pays, gets;
};
std::vector<Offer> offers(const Journey& j)
{
    const Post& p = j.traffic.life->posts[j.docking.post];
    std::vector<Offer> all;
    for (size_t w = 0; w < kWares; ++w) {
        const auto ware = static_cast<Ware>(w);
        const Offer o = {ware, price_he_pays(p, ware, j.contact.standing[p.owner]), price_he_gets(p, ware, j.contact.standing[p.owner])};
        if (o.pays > 0 || o.gets > 0 || j.purse.hold[w] >= 1) all.push_back(o);
    }
    return all;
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
        const double tonnes = 2 + static_cast<double>(chance_next(chance) % 3), km = glm::distance(life.posts[here].at, life.posts[to].at) / 1000;
        dark.tells = {std::format("{:.0f} tonnes, to {}. No papers, no questions. Stay 750 metres away from every patrol, and you never met me.", tonnes, life.posts[to].name)};
        dark.offers = Job{.kind = Job::Kind::Smuggle, .from = here, .to = to, .tonnes = tonnes, .pay = std::round(520 + 260 * tonnes + 40 * km), .until = j.desk.since + 1500, .who = dark.who, .text = std::format("{:.0f} t of something to {}", tonnes, life.posts[to].name), .why = "no papers. Let no patrol come closer than 750 metres"};
    }
    all.push_back(std::move(dark));
    return all;
}
// book-end: guests

}   // namespace

DeskSeen desk_seen(const Journey& j)
{
    DeskSeen out;
    if (j.docking.state != Docking::State::Docked || !j.traffic.life) return out;
    const Life& life = *j.traffic.life;
    const Post& p = life.posts[j.docking.post];
    out.title = p.name;
    switch (j.desk.page) {
    case Desk::Page::Market:
        out.heads = {"", "here", "yours", "price"};
        for (const Offer& o : offers(j)) {
            const auto w = static_cast<size_t>(o.ware);
            out.rows.push_back({.cells = {capital(kWareNames[w]), p.most[w] > 0 ? std::format("{:.0f} t", p.has[w]) : "-", std::format("{:.0f} t", j.purse.hold[w]), o.pays > 0 ? std::format("{:.0f}", o.pays) : o.gets > 0 ? std::format("{:.0f}", o.gets) : "nobody buys it"},
                                .below = o.pays > 0 ? "they make it here" : o.gets > 0 ? "they need it" : "", .less = o.gets > 0 ? "sell" : "", .more = o.pays > 0 ? "buy" : ""});
        }
        break;
    case Desk::Page::Jobs:
        out.heads = {"", "time", "pay"};
        for (const Job& job : j.purse.jobs)
            out.rows.push_back({.cells = {job.text, time_left(job.until - life.now), std::format("{:.0f}", job.pay)}, .below = job.count > 0 ? std::format("yours: {} of {}", job.done, job.count) : job.done ? "yours: done" : "yours: " + job.why, .less = "", .more = "give up"});
        for (const Job& job : jobs_at(j, j.docking.post))
            if (std::ranges::none_of(j.purse.jobs, [&](const Job& o) { return o.text == job.text; })) out.rows.push_back({.cells = {job.text, time_left(job.until - life.now), std::format("{:.0f}", job.pay)}, .below = job.why, .less = "", .more = "take"});
        break;
    case Desk::Page::Cantina: {
        const std::vector<Guest> all = guests(j);
        for (size_t i = 0; i < all.size(); ++i) {
            const auto heard = static_cast<size_t>(j.desk.heard[i]);
            const bool waits = all[i].offers && heard > 0;
            out.rows.push_back({.cells = {all[i].who}, .below = heard == 0 ? all[i].what : "\"" + all[i].tells[std::min(heard, all[i].tells.size()) - 1] + "\"", .less = heard < all[i].tells.size() ? heard == 0 ? "listen" : "a drink, 10" : "", .more = waits ? std::format("agree, {:.0f}", all[i].offers->pay) : ""});
        }
        break;
    }
    case Desk::Page::Yard:
        out.heads = {"", "built in", "price"};
        for (const Fitting& f : kFittings) {
            const int has = j.purse.*(f.has);
            out.rows.push_back({.cells = {f.name, std::format("{} of 2", has), has < 2 ? std::format("{:.0f}", f.price[has]) : "-"}, .below = f.does, .less = "", .more = has < 2 ? "build in" : ""});
        }
        break;
    case Desk::Page::Leave: out.rows.push_back({.cells = {"Back out there"}, .below = "hull, missiles and flares are as new", .less = "", .more = "leave"}); break;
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
    if (wants.page >= 0 && wants.page < static_cast<int>(Desk::Page::kCount) && wants.page != static_cast<int>(d.page)) d.page = static_cast<Desk::Page>(wants.page), d.row = 0, d.says.clear();
    const DeskSeen seen = desk_seen(j);
    const int rows = static_cast<int>(seen.rows.size());
    if (wants.row >= 0 && wants.row < rows) d.row = wants.row;
    d.row = std::clamp(d.row + wants.moves, 0, std::max(rows - 1, 0));
    if (wants.does == 0 || rows == 0) return false;
    const DeskRow& row = seen.rows[static_cast<size_t>(d.row)];
    const bool more = wants.does == 1 || (wants.does == 2 && !row.more.empty());
    if ((more ? row.more : row.less).empty()) return false;
    const auto says = [&](std::string words, bool good) { d.says = std::move(words), d.good = good; };
    switch (d.page) {
    case Desk::Page::Market: {
        const Offer o = offers(j)[static_cast<size_t>(d.row)];
        const double before = j.purse.credits, wish = wants.all ? 1000 : 1, got = more ? buys(j, j.docking.post, o.ware, wish) : sells(j, j.docking.post, o.ware, wish);
        const char* ware = kWareNames[static_cast<size_t>(o.ware)];
        if (got > 0) says(std::format("{:.0f} t of {} for {:.0f}", got, ware, std::abs(j.purse.credits - before)), true);
        else if (more) says(hold_used(j.purse) + 1 > hold_room(j.purse) + 1e-9 ? "Your hold is full." : j.purse.credits < o.pays ? "You cannot pay for that." : "There is none left.", false);
        else says(j.purse.hold[static_cast<size_t>(o.ware)] < 1 ? "You have none of it." : "Their stores are full.", false);
        break;
    }
    case Desk::Page::Jobs: {
        const auto mine = j.purse.jobs.size();
        if (static_cast<size_t>(d.row) < mine) job_dropped(j, static_cast<size_t>(d.row)), says("Somebody else will do it.", false);
        else {
            std::vector<Job> open = jobs_at(j, j.docking.post);
            std::erase_if(open, [&](const Job& job) { return std::ranges::any_of(j.purse.jobs, [&](const Job& o) { return o.text == job.text; }); });
            const std::string no = job_taken(j, open[static_cast<size_t>(d.row) - mine]);
            says(no.empty() ? "It is yours. Good flight." : no, no.empty());
        }
        break;
    }
    case Desk::Page::Cantina: {
        const Guest g = guests(j)[static_cast<size_t>(d.row)];
        int& heard = d.heard[static_cast<size_t>(d.row)];
        if (more && g.offers) {
            const std::string no = job_taken(j, *g.offers);
            says(no.empty() ? "A nod. The cart is already on its way to your ship." : no, no.empty());
        } else if (heard > 0 && j.purse.credits < 10) says("You cannot even pay for a drink.", false);
        else j.purse.credits -= heard > 0 ? 10 : 0, ++heard, d.says.clear();
        break;
    }
    case Desk::Page::Yard: {
        const Fitting& f = kFittings[d.row];
        int& has = j.purse.*(f.has);
        if (j.purse.credits < f.price[has]) says("You cannot pay for that.", false);
        else j.purse.credits -= f.price[has], ++has, says(std::string(f.name) + ": built in while you wait.", true);
        if (Ship* me = world_find(j.fight.world, j.fight.player)) me->missiles = static_cast<uint32_t>(j.fight.tuning.ships[static_cast<size_t>(me->kind)].missiles) + 2u * static_cast<uint32_t>(j.purse.racks);
        break;
    }
    case Desk::Page::Leave: return true;
    case Desk::Page::kCount: break;
    }
    return false;
}
