#include "game/life/purse.h"

#include "game/journey.h"

#include <algorithm>
#include <format>
#include <utility>

using glm::dvec3;

namespace {

constexpr double kWorth[kWares] = {34, 28, 95, 74, 62, 240};       // credits for a tonne, by Ware, where the stores are half full
constexpr double kOffersLast = 420;                                // seconds until a station has other jobs

void tells(Journey& j, std::string text, bool good) { j.purse.news.push_back({std::move(text), good, j.traffic.life->now}); }

constexpr const char* kFirst[] = {"Ines", "Tobias", "Mara", "Joren", "Selma", "Oskar", "Petra", "Anton", "Livia", "Henrik", "Dana", "Viktor", "Ruta", "Emil", "Noor", "Kasper"};
constexpr const char* kLast[] = {"Falk", "Lindqvist", "Okoro", "Brandt", "Hale", "Novak", "Reis", "Tamm", "Aldana", "Voss", "Kerr", "Sato"};
std::string somebody(uint64_t& chance) { return std::format("{} {}", kFirst[chance_next(chance) % std::size(kFirst)], kLast[chance_next(chance) % std::size(kLast)]); }

bool stands_still(const Post& p) { return p.keeps_away > 0; }

}   // namespace

const OwnShip kOwn[kOwnShips] = {
    {ShipKind::Sparrow, "Sparrow", "Light fighter", "Quick and small. Do not stay in front of anybody.", "Built to fight, and old. It carries missiles and twelve tonnes, and its shield and hull stand half again as much as those of a Gnat. It fits into every cave.",
     "Go dark", "For 4 seconds missiles and raiders lose you. Engines and shield are off meanwhile.", 6000, 12, 8, 4},
    {ShipKind::Harrier, "Harrier", "Medium fighter", "Point the nose first, then shoot everything at once.", "What the Watch flies. Two larger lasers on its shoulders, a heavy gun in its belly, and twice the shield and hull of a Sparrow. It turns slower.",
     "Snap turn", "The nose comes round at once while you drift on. Your shield is off for 2 seconds.", 22000, 16, 8, 5},
    {ShipKind::Gyrfalcon, "Gyrfalcon", "Fast hunter", "Come from far away, hit once, and be gone.", "Faster than anything else you can buy. Two guns fold out of its chest, two small lasers out of its back. It turns like a Harrier, and it cannot take many hits.",
     "Dive", "For 3 seconds you are much faster and your guns hit half again as hard. You hardly turn, and your shield is off.", 30000, 14, 6, 6},
    {ShipKind::Shrike, "Shrike", "Heavy fighter", "Line up, press once, and hold the nose still.", "Two armoured prongs with the cockpit between them, and a heavy gun below it. A hit throws a fighter off its course, and a second one often ends it. Slow, and it turns half as fast as a Sparrow.",
     "Armoured bow", "For 4 seconds plates close before the bow. Hits from ahead do a third. No burst and no boost meanwhile.", 36000, 20, 10, 6},
    {ShipKind::Buzzard, "Buzzard", "Flying tank", "Let them come, and shoot in all directions.", "The thickest shield and hull you can fly alone. A large laser on each engine, and on the roof a large gun that turns with your pointer. They empty the store faster than it fills, so choose what you fire. It cannot run from anybody.",
     "Splinters", "A wave of splinters to all sides stops every missile within 220 metres and tears small ships apart. It takes a third of your weapons' energy.", 42000, 24, 12, 7},
    // Nobody sells it: a career begins with it (career_begins in story/night.cpp).
    {ShipKind::GnatOwn, "Gnat", "Small fighter", "Stay close, keep turning, and do not get hit.", "Your first ship. You sit beside its one engine. One laser and one gun, no missiles, and two tonnes of room. It has been mended more than once, and it turns faster than anything that is for sale.",
     "Kick", "For 1.5 seconds the engine gives twice its boost, straight ahead. Then it coughs for 6 seconds: no boost, no burst, and you slide on.", 0, 2, 1, 3},
};
ShipKind flown_kind(const Purse& p) { return p.flies ? ShipKind::Petrel : kOwn[p.fighter].kind; }
double hold_of(const Purse& p, size_t which) { return kOwn[which].hold + kOwn[which].hold_more * (which == p.fighter ? p.holds : p.parked[which].holds); }
double tank_of(const Purse& p, size_t which) { return kOwn[which].tank + 2 * (which == p.fighter ? p.tanks : p.parked[which].tanks); }
void fighter_takes(Purse& p, size_t which)
{
    if (which == p.fighter) return;
    double& fuel = p.flies ? p.fuel_other : p.fuel;         // of the fighter, wherever he sits
    p.parked[p.fighter] = {true, p.arms, p.holds, p.racks, p.coils, p.tanks, p.jets, fuel};
    const Parked& to = p.parked[which];
    p.fighter = which, p.arms = to.arms, p.holds = to.holds, p.racks = to.racks, p.coils = to.coils, p.tanks = to.tanks, p.jets = to.jets;
    fuel = std::min(to.fuel, tank_of(p, which));
}
Arms arms_of(const Purse& p)
{
    if (!p.flies) return p.arms;
    Arms hers{.missile = Arms::Swarm};
    hers.guns[1].gun = Gun::Rail;
    return hers;
}
double owes_paid(Purse& p, double credits)
{
    const double pays = std::clamp(credits, 0.0, std::max(0.0, std::min(p.credits, p.owes)));
    p.credits -= pays, p.owes -= pays;
    if (p.owes < 0.5) p.owes = 0;
    return pays;
}
float burst_more(const Purse& p) { return p.flies || p.jets <= 0 ? 1.0f : p.jets == 1 ? 1.8f : 3.0f; }

const Fitting kFittings[5] = {
    {"Larger hold", "Two flat containers under the wings. Room for more goods, and the ship flies as before.", &Purse::holds, {2600, 6800}},
    {"Missile racks", "One more rail on each side, for two more missiles. Every station fills them up for free.", &Purse::racks, {1900, 4800}},
    {"Shield coils", "Heavier coils around the generator. After a hit your shield comes back faster.", &Purse::coils, {3200, 8200}},
    {"Larger tank", "A second tank behind the seat. You fly two or three long trips more before you have to fill up.", &Purse::tanks, {1500, 3900}},
    {"Burst nozzles", "Wider nozzles behind the engines. A burst throws you ahead harder, and farther.", &Purse::jets, {2800, 9500}},
};

const char* const kArmSlots[3] = {"Laser", "Gun", "Missiles"};
const ArmForSale kArmsForSale[3][kArmsOfEach] = {
    {{"Beam laser", "It burns as long as you hold it, and it is hot after four seconds. Good against shields, weak against what lies under them.", "Stay on him.", 1200},
     {"Pulse laser", "Short pulses, four a second. It gives a quarter less than a beam, hardly gets hot and reaches 2,300 metres instead of 1,500.", "Long fights, and many at once.", 3400},
     {"Lance", "Hold the trigger for a second, then one huge hit. A third of it goes through any shield. After three hits it has to cool down.", "Aim first, then hold your breath.", 7800}},
    {{"Autocannon", "Eight shots a second that need a moment to get there. Steady work against a hull.", "Aim ahead of him.", 1000},
     {"Scatter gun", "Fourteen pieces with each shot. At 200 metres nearly all of them hit a fighter, at 600 a few do, and at 900 they are gone.", "Get close, closer than you like.", 3900},
     {"Rail gun", "One bolt every two seconds, too fast to dodge. It breaks engines, guns and turrets. Weak against shields, and it runs hot.", "Pick a part and wait for it.", 8600}},
    {{"Seekers", "One lock, one missile. They follow a good part of all flares.", "When he has just used his flares.", 900},
     {"Swarm", "One lock, four small ones that come from four sides. Hard to outturn, and few of them fall for a flare. Four salvos on board.", "Against the quick ones.", 4200},
     {"Torpedoes", "Two of them, slow and heavy. Any fighter outruns one. A corvette cannot, and one hit takes a quarter of its hull.", "Bring it close to something large.", 9200}},
};
static const ArmForSale kBowGun = {"Heavy gun", "It lies in the hull below the cockpit and cannot be swapped. One shell every three seconds. It glows for a moment, goes off by itself, and throws whoever it hits off his course.", "Press once, and hold the nose still while it glows.", 0};
const ArmForSale& arm_sold(const Arms& a, size_t slot, uint8_t which) { return built_in(a, slot) ? kBowGun : kArmsForSale[slot][which]; }
uint8_t arm_in(const Arms& a, size_t slot)
{
    if (slot > 1) return a.missile;
    const auto gun = static_cast<uint8_t>(a.guns[slot].gun);
    return static_cast<uint8_t>(slot == 0 ? std::min<uint8_t>(gun, 2) : std::clamp<uint8_t>(gun, 3, 5) - 3);
}
void arm_put(Arms& a, size_t slot, uint8_t which)
{
    if (built_in(a, slot)) return;
    if (slot > 1) a.missile = which;
    else a.guns[slot].gun = static_cast<Gun>(which + (slot == 0 ? 0 : 3)), arms_pair(a);
}
static double mount_costs(const Arms& a, size_t slot, bool fixed) { return slot < 2 ? kSizeCosts[a.guns[slot].size] * (fixed ? kFixedCosts : 1) : 1; }
double arm_price(const Arms& a, size_t slot) { return built_in(a, slot) ? 0 : kArmsForSale[slot][arm_in(a, slot)].price * mount_costs(a, slot, slot < 2 && a.guns[slot].fixed); }
double arm_costs(const Purse& p, size_t slot, uint8_t which, bool fixed) { return built_in(p.arms, slot) ? 0 : kArmsForSale[slot][which].price * mount_costs(p.arms, slot, fixed) - kTakenBack * arm_price(p.arms, slot); }

double hold_room(const Purse& p) { return p.flies ? kCorvetteHold : hold_of(p, p.fighter); }
double hold_used(const Purse& p)
{
    double all = 0;
    for (const double t : p.hold) all += t;
    for (const Job& j : p.jobs) all += j.tonnes;
    return all;
}

// book-begin: prices
double price_middle(const Post& p, Ware ware)
{
    const auto w = static_cast<size_t>(ware);
    if (p.most[w] <= 0) return 0;
    // Whoever makes it sells below its worth even when little is left, and whoever needs it pays more even when he has some: else no way would ever be worth flying, since what is made is always on its way already.
    const double full = std::clamp(p.has[w] / p.most[w], 0.0, 1.0);
    return kWorth[w] * (p.makes[w] > 0 ? 1.00 - 0.45 * full : 1.70 - 0.60 * full);
}
double price_he_pays(const Post& p, Ware ware, double standing)
{
    // Only what they make themselves: nobody sells what he waits for.
    return p.makes[static_cast<size_t>(ware)] > 0 ? price_middle(p, ware) * (1.05 - 0.0006 * std::clamp(standing, -50.0, 100.0)) : 0;
}
double price_he_gets(const Post& p, Ware ware, double standing) { return p.makes[static_cast<size_t>(ware)] < 0 ? price_middle(p, ware) * (0.95 + 0.0006 * std::clamp(standing, -50.0, 100.0)) : 0; }

double buys(Journey& j, uint32_t post, Ware ware, double tonnes)
{
    Post& p = j.traffic.life->posts[post];
    const auto w = static_cast<size_t>(ware);
    double all = 0;
    // Tonne by tonne: each one makes the next one dearer.
    while (all + 1 <= tonnes + 1e-9) {
        const double price = price_he_pays(p, ware, j.contact.standing[p.owner]);
        if (price <= 0 || p.has[w] < 1 || j.purse.credits < price || hold_used(j.purse) + 1 > hold_room(j.purse) + 1e-9) break;
        j.purse.credits -= price, p.has[w] -= 1, j.purse.hold[w] += 1, all += 1;
    }
    return all;
}
double sells(Journey& j, uint32_t post, Ware ware, double tonnes)
{
    Post& p = j.traffic.life->posts[post];
    const auto w = static_cast<size_t>(ware);
    double all = 0;
    while (all + 1 <= tonnes + 1e-9) {
        const double price = price_he_gets(p, ware, j.contact.standing[p.owner]);
        if (price <= 0 || j.purse.hold[w] < 1 || p.has[w] + 1 > p.most[w]) break;
        j.purse.credits += price, p.has[w] += 1, j.purse.hold[w] -= 1, all += 1;
    }
    if (all >= 5) standing_moves(j.contact.standing, p.owner, 0.1 * all);       // whoever brings something is welcome
    return all;
}
// book-end: prices

// book-begin: jobs
std::vector<Job> jobs_at(const Journey& j, uint32_t post)
{
    const Life& life = *j.traffic.life;
    const Post& here = life.posts[post];
    const auto turn = static_cast<uint64_t>(std::max(0.0, life.now) / kOffersLast);
    uint64_t chance = (post + 1) * 0x9E3779B97F4A7C15ull ^ (turn + 3) * 0xD1B54A32D192ED03ull;
    std::vector<Job> all;
    const auto kilometres = [&](uint32_t to) { return glm::distance(here.at, life.posts[to].at) / 1000; };
    std::vector<uint32_t> others;
    for (uint32_t i = 0; i < life.posts.size(); ++i) if (i != post && stands_still(life.posts[i])) others.push_back(i);
    if (others.empty()) return all;
    const auto until = [&](double seconds) { return (static_cast<double>(turn) + 1) * kOffersLast + seconds; };

    // Something they have here, for whoever is shortest of it.
    std::optional<std::pair<uint32_t, Ware>> needs;
    double least = 0.75;
    for (const uint32_t i : others)
        for (size_t w = 0; w < kWares; ++w) {
            if (here.makes[w] <= 0 || here.has[w] < 30 || life.posts[i].makes[w] >= 0) continue;
            if (const double full = life.posts[i].has[w] / life.posts[i].most[w]; full < least) least = full, needs = {i, static_cast<Ware>(w)};
        }
    if (needs) {
        const auto [to, ware] = *needs;
        // Never more than goes into his ship: a Gnat gets the small lots.
        const double tonnes = std::min(5 + static_cast<double>(chance_next(chance) % 6), std::floor(hold_room(j.purse)));
        all.push_back({.kind = Job::Kind::Haul, .from = post, .to = to, .ware = ware, .tonnes = tonnes, .pay = std::round(tonnes * (18 + 0.35 * kWorth[static_cast<size_t>(ware)] * (1.4 - least)) + 22 * kilometres(to) * std::min(1.0, tonnes / kFullLot)), .until = until(600), .who = here.name + " Control",
                       .text = std::format("{:.0f} t of {} to {}", tonnes, kWareNames[static_cast<size_t>(ware)], life.posts[to].name), .why = std::format("they are running short there: {:.0f} percent is left", 100 * least)});
    }
    // Somebody who has work and asks no questions.
    const double some = std::min(4.0, std::floor(hold_room(j.purse)));
    if (here.kind == Post::Kind::Shabby)
        if (const auto heron = std::ranges::find_if(life.posts, [](const Post& p) { return p.kind == Post::Kind::Store; }); heron != life.posts.end())
            all.push_back({.kind = Job::Kind::Haul, .from = post, .to = static_cast<uint32_t>(heron - life.posts.begin()), .ware = Ware::Parts, .tonnes = some, .pay = 160 * some, .until = until(3600), .who = "Odell", .text = std::format("{:.0f} t of parts to {}", some, heron->name), .why = "there are no papers for them, and that is why it pays"});
    const bool small = is_small(flown_kind(j.purse));
    // Somebody who has to be somewhere.
    for (int i = 0; i < 2; ++i) {
        const uint32_t to = others[chance_next(chance) % others.size()];
        const bool hurry = chance_share(chance) < 0.5;
        const std::string who = somebody(chance);
        constexpr const char* kWhy[] = {"starts a new shift there", "has missed the ferry", "visits family", "has to see a doctor there", "inspects the locks", "carries papers that must not be sent"};
        all.push_back({.kind = Job::Kind::Passenger, .from = post, .to = to, .pay = std::round((small ? kFoldingSeat : 1) * ((hurry ? 260 : 150) + (hurry ? 34 : 20) * kilometres(to))), .until = until(hurry ? 200 : 700), .who = who, .text = std::format("{} to {}", who, life.posts[to].name), .why = std::string(kWhy[chance_next(chance) % std::size(kWhy)]) + (hurry ? ", and has no time" : "")});
    }
    if (here.owner == Owner::Watch || here.kind == Post::Kind::Port) {
        const int thrown = static_cast<int>(chance_next(chance) % 3), count = small ? 1 + thrown % 2 : 3 + thrown;
        all.push_back({.kind = Job::Kind::Raiders, .from = post, .to = post, .pay = 290.0 * count, .until = until(1800), .count = count, .who = "Rook Control", .text = std::format("Bounty for {} raider{}", count, count == 1 ? "" : "s"), .why = "they are after the freighters again. Any station pays"});
        const auto nest = std::ranges::find_if(j.system.places, [](const Place& p) { return p.raiders && !p.gone; });
        if (nest != j.system.places.end()) all.push_back({.kind = Job::Kind::Nest, .from = post, .to = post, .pay = 6500, .until = until(7200), .who = "Rook Control", .text = std::format("The raiders' nest at {}", nest->name), .why = "leave nobody there who can fly. Any station pays"});
        if (life.now >= j.purse.corvette_from) all.push_back({.kind = Job::Kind::Corvette, .from = post, .to = post, .pay = 9000, .until = until(5400), .who = "Rook Control", .text = "The raiders' corvette", .why = "it has been seen out there again. Any station pays"});
    }
    // Nobody sends a freighter for that.
    if (small)
        for (int i = 0; i < 2; ++i) {
            constexpr const char* kWhat[] = {"Spare parts", "Medicine", "Letters", "A sealed box", "Seeds", "Instruments"};
            constexpr const char* kWhy[] = {"a machine stands still there", "it is needed tonight", "nobody else flies there today", "the next freighter leaves tomorrow"};
            const uint32_t to = others[chance_next(chance) % others.size()];
            const std::string what = kWhat[chance_next(chance) % std::size(kWhat)];
            all.push_back({.kind = Job::Kind::Parcel, .from = post, .to = to, .pay = std::round(25 + 3 * kilometres(to)), .until = until(900), .who = here.name + " Control", .text = std::format("{} to {}", what, life.posts[to].name), .why = kWhy[chance_next(chance) % std::size(kWhy)]});
        }
    return all;
}

std::string job_refused(const Journey& j, const Job& job)
{
    if (std::ranges::any_of(j.purse.jobs, [&](const Job& o) { return o.text == job.text; })) return "It is yours already";
    if (j.purse.jobs.size() >= kMostJobs) return "Four jobs already";
    if (hold_used(j.purse) + job.tonnes > hold_room(j.purse) + 1e-9) return "No room for it";
    if (job.kind == Job::Kind::Passenger && is_small(flown_kind(j.purse)) && std::ranges::find(j.purse.jobs, Job::Kind::Passenger, &Job::kind) != j.purse.jobs.end()) return "Your one seat is taken";
    if (job.kind == Job::Kind::Haul && j.traffic.life->posts[job.from].has[static_cast<size_t>(job.ware)] < job.tonnes) return "Somebody was faster";
    return {};
}
std::string job_taken(Journey& j, const Job& job)
{
    if (const std::string no = job_refused(j, job); !no.empty()) return no;
    if (job.kind == Job::Kind::Haul) j.traffic.life->posts[job.from].has[static_cast<size_t>(job.ware)] -= job.tonnes;
    // Whoever is paid for raiders finds some.
    if (job.kind == Job::Kind::Raiders) j.raid.next = std::min(j.raid.next, 45.0);
    j.purse.jobs.push_back(job);
    return {};
}

void job_dropped(Journey& j, size_t which)
{
    if (which >= j.purse.jobs.size()) return;
    const Job job = j.purse.jobs[which];
    j.purse.jobs.erase(j.purse.jobs.begin() + static_cast<ptrdiff_t>(which));
    if (job.kind == Job::Kind::Haul) standing_moves(j.contact.standing, j.traffic.life->posts[job.from].owner, -3);
    tells(j, "Given up: " + job.text, false);
}

void purse_lands(Journey& j, uint32_t post)
{
    Life& life = *j.traffic.life;
    j.purse.paid.clear();
    std::erase_if(j.purse.jobs, [&](const Job& job) {
        const bool bounty = job.kind == Job::Kind::Raiders || job.kind == Job::Kind::Nest || job.kind == Job::Kind::Corvette;
        if (bounty ? job.done < std::max(job.count, 1) : job.to != post) return false;
        // Bounties are paid at every station: the Watch has accounts everywhere.
        j.purse.credits += job.pay;
        if (job.kind == Job::Kind::Haul) life.posts[post].has[static_cast<size_t>(job.ware)] += job.tonnes;
        if (job.kind != Job::Kind::Smuggle) standing_moves(j.contact.standing, bounty ? Owner::Watch : life.posts[post].owner, job.kind == Job::Kind::Nest || job.kind == Job::Kind::Corvette ? 15 : bounty ? 5 : 2);
        j.purse.paid.push_back({job.text, job.pay});
        if (const double off = owes_paid(j.purse, kOwesShare * job.pay); off > 0) j.purse.paid.push_back({j.purse.owes > 0 ? std::format("Paid off {}, {:.0f} are left", j.purse.corvette ? "for the Petrel" : "to those who picked you up", j.purse.owes) : std::string(j.purse.corvette ? "Paid off for the Petrel: it is all yours" : "Paid off: you owe nobody anything"), -off});
        tells(j, std::format("{:.0f} credits: {}", job.pay, job.text), true);
        return true;
    });
}
// book-end: jobs

// book-begin: fuel
double tank_room(const Purse& p) { return p.flies ? kCorvetteTank : tank_of(p, p.fighter); }

void fuel_step(Journey& j)
{
    Purse& p = j.purse;
    Drive& d = j.drive;
    if (d.state == Drive::State::On) {
        if (!d.cruise && !p.burns) p.fuel -= kBurnsToBegin;
        p.burns = !d.cruise;
        p.fuel -= (d.cruise ? kBurnsCruise : kBurnsWhole) * kStep;
    } else p.burns = false;
    // Whoever has set off arrives as fast as he began: it gets weaker only for the next time.
    if (p.fuel < 0) p.fuel = 0;
    if (d.state != Drive::State::On || p.fuel > 0) d.weak = p.fuel <= 0;
}

double fuel_price(const Post& post, double standing)
{
    const double middle = post.most[static_cast<size_t>(Ware::Fuel)] > 0 ? price_middle(post, Ware::Fuel) : 1.8 * kWorth[static_cast<size_t>(Ware::Fuel)];      // brought there for the few who ask
    return middle * (1.05 - 0.0006 * std::clamp(standing, -50.0, 100.0));
}

double fuel_would_fill(const Journey& j, uint32_t post)
{
    const Post& p = j.traffic.life->posts[post];
    const auto w = static_cast<size_t>(Ware::Fuel);
    const double there = p.most[w] > 0 ? p.has[w] : 1e9;
    return std::max(0.0, std::min({tank_room(j.purse) - j.purse.fuel, there, j.purse.credits / fuel_price(p, j.contact.standing[p.owner])}));
}

double fuel_filled(Journey& j, uint32_t post)
{
    Post& p = j.traffic.life->posts[post];
    const double tonnes = fuel_would_fill(j, post);
    j.purse.credits = std::max(0.0, j.purse.credits - tonnes * fuel_price(p, j.contact.standing[p.owner])), j.purse.fuel += tonnes;
    if (const auto w = static_cast<size_t>(Ware::Fuel); p.most[w] > 0) p.has[w] -= tonnes;
    return tonnes;
}
// book-end: fuel

void purse_step(Journey& j, const std::vector<Event>& events)
{
    if (!j.traffic.life) return;
    Purse& p = j.purse;
    const double now = j.traffic.life->now;
    for (const Event& e : events)
        if (e.what == Event::What::ShipGone && e.other == j.fight.player && j.contact.enemies.contains(e.ship) && std::ranges::find(j.contact.hunters, e.ship) == j.contact.hunters.end())
            for (Job& job : p.jobs)
                if (job.kind == Job::Kind::Raiders && job.done < job.count && ++job.done == job.count) tells(j, "All shot down. Dock at any station: the money comes by itself.", true);
    if (j.said == AmbushSays::NestEmpty) for (Job& job : p.jobs) if (job.kind == Job::Kind::Nest && !job.done) job.done = 1, tells(j, "The nest is empty. Dock at any station: the money comes by itself.", true);
    if (j.said == AmbushSays::CorvetteGone) p.corvette_from = now + kCorvetteRests, tells(j, "The corvette is gone. Dock at any station: the money comes by itself.", true);
    std::erase_if(p.jobs, [&](const Job& job) {
        if (now < job.until || job.done >= std::max(job.count, 1)) return false;
        return tells(j, "Too late: " + job.text, false), true;
    });
    std::erase_if(p.news, [&](const Purse::News& n) { return now - n.at > 7; });

    Ship* me = world_find(j.fight.world, j.fight.player);
    if (!me) return;
    if (!p.flies && p.coils > 0 && me->shield > 0 && me->shield < 1 && me->unhurt > 3) me->shield = std::min(1.0f, me->shield + 0.06f * static_cast<float>(p.coils * kStep));
    // A patrol that comes close looks into his hold, if there is something in it that no paper names.
    const auto hot = std::ranges::find(p.jobs, Job::Kind::Smuggle, &Job::kind);
    if (hot == p.jobs.end() || j.here != j.traffic.place || holds_ship(j.docking.state) || j.carried.tube >= 0) return void(p.watched = 0);
    const dvec3 own = me->place - j.system.places[j.traffic.place].place;
    const Craft* sees = nullptr;
    for (const Craft& c : j.traffic.life->craft)
        if (c.owner == Owner::Watch && !craft_at(*j.traffic.life, c, now).docked && glm::distance(craft_at(*j.traffic.life, c, now).at, own) < 750) sees = &c;
    if (!sees) return void(p.watched = std::max(0.0, p.watched - kStep));
    if (p.watched == 0) j.contact.reply = Reply{sees->name, "Hold your course. We take a look at your hold."};
    if ((p.watched += kStep) < 5) return;
    p.watched = 0;
    const double fine = std::min(p.credits, 600.0);
    p.credits -= fine, standing_moves(j.contact.standing, Owner::Watch, -14);
    j.contact.reply = Reply{sees->name, std::format("And what is this? We keep it, and {:.0f} credits. Next time we keep the ship.", fine)};
    p.jobs.erase(hot);
}

void purse_lost(Purse& p)
{
    if (std::exchange(p.flies, false)) p.owes += kCorvetteBack, p.fuel_other = kCorvetteTank;       // the yard drags it home; he wakes up in his fighter
    p.hold = {}, p.jobs.clear(), p.watched = 0, p.fuel = tank_room(p), p.burns = false;
    // A new ship is insured, mostly: he pays a share of its price, or owes what he does not have.
    const double fee = kBackShare * kOwn[p.fighter].price, pays = std::clamp(p.credits - 300, 0.0, fee);
    p.credits = std::max(300.0, p.credits - fee);
    if (p.fighter > 0) p.owes += fee - pays;
}
