#include "game/life/about.h"

#include "game/journey.h"
#include "game/life/market.h"

#include <algorithm>
#include <format>

namespace {

using Kind = Post::Kind;

// What it means there when that runs out.
std::string without(Kind k, Ware w)
{
    switch (w) {
    case Ware::Ore: return "Without ore the furnaces go cold, and heating them again takes days.";
    case Ware::Ice: return k == Kind::Farm ? "Without ice there is no water, and the fields dry up within a week." : "Ice is what they split into fuel, and without it their tower stands still.";
    case Ware::Plates: return k == Kind::Port ? "Every hull that is mended here needs plates, and the yard is waiting." : "Half of what stands there is held together by plates that should have been changed last year.";
    case Ware::Fuel: return k == Kind::Smelter ? "A furnace eats fuel by the tonne, and theirs has to burn day and night." : k == Kind::Watch ? "Patrols that have no fuel stay at home, and raiders know that." : "Ships are waiting at the pumps already.";
    case Ware::Food: return k == Kind::Habitat ? "Thousands of people live there, and nothing grows on board." : "The crews there are on dry rations already.";
    case Ware::kCount: break;
    case Ware::Parts: return k == Kind::Farm ? "Pumps, seals and lamps wear out faster there than anybody can mend them." : k == Kind::Power ? "Its mirrors have to follow the sun, and every one of them has motors that wear out." : "Pumps, seals, bearings: whatever turns wears out in the end.";
    }
    return {};
}
const char* is(Ware w)
{
    switch (w) {
    case Ware::Ore: return "Raw rock with metal in it, as the diggers bring it. Heavy and cheap. The smelter always needs more of it.";
    case Ware::Ice: return "Clean ice from the ring, cut into blocks. It becomes water on the farms and fuel at the depot.";
    case Ware::Plates: return "Rolled metal for hulls and walls, straight from the smelter. The port builds parts from it and mends ships with it.";
    case Ware::Fuel: return "Hydrogen and oxygen in sealed cells, or charged at the power station. Everything that flies or melts needs it.";
    case Ware::Food: return "Grain, greens and algae, pressed and frozen. It keeps for months.";
    case Ware::kCount: break;
    case Ware::Parts: return "Pumps, bearings, valves and boards, made at the port. Dear to buy, dearer where something has just broken.";
    }
    return "";
}
std::string percent(double share) { return std::format("{:.0f} percent", 100 * share); }

}   // namespace

const char* post_is(Post::Kind k)
{
    switch (k) {
    case Kind::Port: return "port";
    case Kind::Habitat: return "habitat";
    case Kind::Smelter: return "smelter";
    case Kind::Farm: return "farm";
    case Kind::Depot: return "fuel depot";
    case Kind::Store: return "warehouse";
    case Kind::Watch: return "base of the Watch";
    case Kind::Power: return "power station";
    case Kind::Shabby: return "post nobody has registered";
    default: return "station";
    }
}

const char* post_in_short(Post::Kind k) { return k == Kind::Watch ? "the Watch" : k == Kind::Shabby ? "not registered" : post_is(k); }
const char* post_sign(const Post& p)
{
    switch (p.kind) {
    case Kind::Port: return "kestrel";
    case Kind::Habitat: return "habitat";
    case Kind::Smelter: return "smelter";
    case Kind::Farm: return "farm";
    case Kind::Depot: return "tank";
    case Kind::Store: return "store";
    case Kind::Watch: return "watch";
    case Kind::Power: return "power";
    default: return "unlisted";
    }
}

std::string minutes(double seconds)
{
    if (seconds < 90) return std::format("{:.0f} s", std::max(0.0, seconds));
    const int m = static_cast<int>(seconds / 60);
    return m < 60 ? std::format("{} min", m) : m % 60 ? std::format("{} h {} min", m / 60, m % 60) : std::format("{} h", m / 60);
}
std::string thousands(double number)
{
    std::string out = std::format("{:.0f}", number);
    for (int i = static_cast<int>(out.size()) - 3; i > (out[0] == '-' ? 1 : 0); i -= 3) out.insert(static_cast<size_t>(i), ",");
    return out;
}

// book-begin: about
Danger job_danger(const Job& job)
{
    switch (job.kind) {
    case Job::Kind::Raiders: return {"medium", 2};
    case Job::Kind::Nest: return {"high", 3};
    case Job::Kind::Corvette: return {"very high", 4};
    case Job::Kind::Smuggle: return {"the Watch", 2};
    default: return {"low", 1};
    }
}

About job_about(const Journey& j, const Job& job, bool his)
{
    const Life& life = *j.traffic.life;
    const Post &from = life.posts[job.from], &to = life.posts[job.to];
    const double km = glm::distance(from.at, to.at) / 1000, left = job.until - life.now;
    const std::string owner = kOwnerNames[static_cast<size_t>(to.owner)];
    About a;
    a.title = job.text;
    const auto fact = [&](std::string what, std::string much) { a.facts.push_back({std::move(what), std::move(much)}); };
    fact("Pay", thousands(job.pay) + " credits"), fact("Time left", minutes(left));
    switch (job.kind) {
    case Job::Kind::Haul: {
        const auto w = static_cast<size_t>(job.ware);
        const double full = to.most[w] > 0 ? to.has[w] / to.most[w] : 0;
        a.kind = "DELIVERY", a.sign = "hold", a.by = std::format("{} Control, for {}{}", from.name, to.owner == Owner::Port ? "" : "the ", owner);
        a.text = std::format("{}, the {}, {} {}: {} of its stores are left. {} ", to.name, post_is(to.kind), full < 0.2 ? "is almost out of" : full < 0.45 ? "is running short of" : "is using up its", kWareNames[w], percent(full), without(to.kind, job.ware));
        a.text += his ? std::format("The {:.0f} tonnes are in your hold and belong to them. They are unloaded as soon as you dock at {}.", job.tonnes, to.name) : std::format("Take {:.0f} tonnes from our stores to them. The load goes into your hold at once and costs you nothing; it is unloaded as soon as you dock there.", job.tonnes);
        fact("Cargo", his ? std::format("{:.0f} t, on board", job.tonnes) : std::format("{:.0f} t, {:.0f} t free", job.tonnes, hold_room(j.purse) - hold_used(j.purse)));
        fact("Distance", std::format("{:.0f} km", km)), fact("Danger", job_danger(job).word), fact("Standing", owner + " +2");
        break;
    }
    case Job::Kind::Passenger:
        a.kind = "PASSENGER", a.sign = "person", a.by = job.who;
        a.text = std::format("{} {}. {}", job.who, job.why, his ? std::format("Your passenger sits behind you and leaves the ship when you dock at {}.", to.name) : std::format("{}, and no ferry leaves for {}, the {}, in time. A passenger takes no room in the hold, and is paid for on arrival. If the ship is lost, so is the pay.", is_small(flown_kind(j.purse)) ? "You have one folding seat, which pays less than a real one" : "There is a seat behind yours", to.name, post_is(to.kind)));
        fact("To", to.name), fact("Distance", std::format("{:.0f} km", km)), fact("Danger", job_danger(job).word), fact("Standing", owner + " +2");
        break;
    case Job::Kind::Parcel:
        a.kind = "PARCEL", a.sign = "hold", a.by = job.who;
        a.text = std::format("For {}, the {}: {}. {}", to.name, post_is(to.kind), job.why, his ? "It lies behind your seat, and somebody fetches it when you dock there." : "It goes behind your seat and takes no room in the hold. It is paid for when you dock there.");
        fact("To", to.name), fact("Distance", std::format("{:.0f} km", km)), fact("Danger", job_danger(job).word), fact("Standing", owner + " +2");
        break;
    case Job::Kind::Raiders: {
        a.kind = "BOUNTY", a.sign = "raider", a.by = "The Aster Watch";
        const auto& r = j.contact.last_raid;
        a.text = life.now - r.at < 3600 && !r.name.empty() ? std::format("Raiders fell upon {} {} ago, and {}. ", r.name, minutes(life.now - r.at), r.lost ? "nobody came home" : "it came through with holes in it") : std::string("Raiders have been seen around the freight routes again. ");
        a.text += std::format("The Watch pays for {} of them, wherever you meet {}. It counts only those that you shoot down yourself. When freighters call for help, a mark leads you there. The money is paid by itself when you dock, at any station.", job.count, job.count == 1 ? "it" : "them");
        fact("Shot down", std::format("{} of {}", job.done, job.count)), fact("Paid", "at any station where you dock"), fact("Danger", job_danger(job).word), fact("Standing", "Aster Watch +5");
        break;
    }
    case Job::Kind::Nest:
        a.kind = "BOUNTY", a.sign = "nest", a.by = "The Aster Watch";
        a.text = std::format("This is where they come from: a rock full of caves, far from here. {} There are turrets at the mouths and pilots inside. Their generator feeds the turrets, and their dish calls for help: break both first and the rest is easier. The job is done when nobody is left there who can fly.", job.done ? "It is done, and your money is waiting." : "The Watch has too few ships to go there itself.");
        fact("Where", job.text.substr(job.text.rfind(' ') + 1)), fact("Paid", "at any station where you dock"), fact("Danger", job_danger(job).word), fact("Standing", "Aster Watch +15");
        break;
    case Job::Kind::Corvette:
        a.kind = "BOUNTY", a.sign = "corvette", a.by = "The Aster Watch";
        a.text = "A warship of 150 metres, taken from a yard that no longer exists. Six turrets, two shield generators, and raiders who fly with it. Its shield covers the turrets; once that is down, shoot them off one by one, or go for its engines from behind. Your drive shows where it is. Two of ours will join you when the shooting starts.";
        fact("Where", "marked for your drive"), fact("Paid", "at any station where you dock"), fact("Danger", job_danger(job).word), fact("Standing", "Aster Watch +15");
        break;
    case Job::Kind::Smuggle:
        a.kind = "NO PAPERS", a.sign = "smuggled", a.by = job.who;
        a.text = std::format("{:.0f} tonnes in plain boxes, to {}. Nobody has told you what is in them, and you have not asked. Stay away from every patrol: within 750 metres they look into your hold, and then the boxes are gone, and 600 credits with them.", job.tonnes, to.name);
        fact("Cargo", std::format("{:.0f} t", job.tonnes)), fact("Distance", std::format("{:.0f} km", km)), fact("Danger", job_danger(job).word), fact("Standing", "none, if all goes well");
        break;
    }
    return a;
}

About ware_about(const Journey& j, uint32_t post, Ware ware)
{
    const Post& p = j.traffic.life->posts[post];
    const auto w = static_cast<size_t>(ware);
    About a;
    a.sign = kWareNames[w], a.title = kWareNames[w], a.title[0] = static_cast<char>(a.title[0] - 'a' + 'A');
    a.text = is(ware);
    if (p.makes[w] < 0 && p.has[w] < 0.3 * p.most[w]) a.text += std::format(" They are down to {} here, and pay for it.", percent(p.has[w] / p.most[w]));
    if (p.makes[w] > 0 && p.has[w] < 20) a.text += " There is hardly any left just now: what is made here is on its way within minutes.";
    // Where it comes from.
    if (p.makes[w] > 0) {
        const Ware from = ware == Ware::Parts ? Ware::Plates : ware == Ware::Plates ? Ware::Ore : Ware::Ice;
        a.by = p.kind == Kind::Shabby ? "Nobody here says where they come from" : p.makes[static_cast<size_t>(from)] < 0 ? std::format("Made here, from {}", kWareNames[static_cast<size_t>(from)]) : "Made here";
    } else if (const std::vector<Elsewhere> all = who_makes(j, post, ware); !all.empty()) {
        a.by = "Made at ";
        for (size_t i = 0; i < std::min<size_t>(all.size(), 3); ++i) a.by += (i ? ", " : "") + j.traffic.life->posts[all[i].post].name;
    } else a.by = ware == Ware::Ore || ware == Ware::Ice ? "Miners bring it from the rocks" : "It comes through the lanes";
    return a;
}
// book-end: about
