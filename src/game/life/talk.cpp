#include "game/life/talk.h"

#include <algorithm>
#include <format>

namespace {

uint32_t voice_of(const std::string& name)
{
    uint32_t v = 2166136261u;
    for (const char c : name) v = (v ^ static_cast<uint8_t>(c)) * 16777619u;
    return v | 1u;
}

std::string load_of(const Craft& c) { return std::format("{:.0f} tonnes of {}", c.tonnes, kWareNames[static_cast<size_t>(c.ware)]); }

const std::string& where(const Life& life, const Craft& c) { return life.posts[c.to].name; }

}   // namespace

// book-begin: talk
std::optional<Said> traffic_says(Chatter& ch, const Journey& j)
{
    if (!j.traffic.life || j.here != j.traffic.place) return {};
    const Life& life = *j.traffic.life;
    const Ship* me = world_find(j.fight.world, j.fight.player);
    if (!me) return {};
    const glm::dvec3 own = me->place - j.system.places[j.traffic.place].place;
    // The answer to what was said last comes from whoever was spoken to.
    if (const Craft* c = craft_find(life, ch.asked)) {
        ch.asked = 0;
        const Post& p = life.posts[c->to];
        constexpr const char* kYes[] = {"{0}, {1}. Berth {2} is yours.", "{0}, take berth {2}.", "Copy, {0}. Berth {2}, mind the traffic.", "{0}, {1}. Berth {2}, you're next in."};
        return Said{.who = p.name + " Control", .words = std::vformat(kYes[chance_next(ch.chance) % std::size(kYes)], std::make_format_args(c->name, p.name, static_cast<const uint32_t&>(uint32_t{c->dock_to + 1}))), .voice = voice_of(p.name), .civil = true, .quiet = true};
    }
    // A patrol that passes close by sees him, too.
    if (life.now > ch.greeted + 240)
        for (const Craft& c : life.craft) {
            if (c.beat < 0 || c.slot != 0 || c.owner != Owner::Watch || glm::distance(craft_at(life, c, life.now).at, own) > 1100) continue;
            constexpr const char* kSee[] = {"Fighter, this is {0}, Aster Watch. We have you on our screens. Safe flight.", "{0}, Aster Watch, passing on your side. Keep your weapons cold.", "{0} to the fighter ahead. Lanes are open. Call if you see raiders."};
            ch.greeted = life.now;
            return Said{.who = c.name, .words = std::vformat(kSee[chance_next(ch.chance) % std::size(kSee)], std::make_format_args(c.name)), .voice = voice_of(c.name), .civil = true, .quiet = true};
        }
    struct Says {
        const Craft* craft;
        bool asks;
        std::string words;
    };
    std::vector<Says> all;
    for (const Craft& c : life.craft) {
        if (c.order == Craft::Order::Waits || c.leaves >= c.arrives || c.trade == Trade::Shuttle || c.beat >= 0) continue;
        const double gone = life.now - c.leaves, left = c.arrives - life.now;
        const Post &from = life.posts[c.from], &to = life.posts[c.to];
        if (gone < 0 || glm::distance(craft_at(life, c, life.now).at, own) > 6000) continue;
        const bool loaded = c.order == Craft::Order::Carries && c.tonnes > 0;
        if (left > 18 && left < 45 && to.kind != Post::Kind::Gate && to.kind != Post::Kind::Field)
            all.push_back({&c, true, loaded ? std::format("{} Control, {} with {}. Request a berth.", to.name, c.name, load_of(c)) : std::format("{} Control, {}, inbound. Request a berth.", to.name, c.name)});
        else if (gone < 14 && from.kind != Post::Kind::Gate && from.kind != Post::Kind::Field) {
            if (c.trade == Trade::Patrol) all.push_back({&c, false, std::format("{}, on patrol. Next stop is {}.", c.name, where(life, c))});
            else if (c.trade == Trade::Yacht) all.push_back({&c, false, std::format("{}, private, clear of {}. Bound for {}.", c.name, from.name, to.name)});
            else if (c.trade == Trade::Liner || c.trade == Trade::Ferry) all.push_back({&c, false, std::format("{} is clear of {}. All passengers aboard.", c.name, from.name)});
            else if (c.trade == Trade::Miner) all.push_back({&c, false, std::format("{}, heading out to the rocks.", c.name)});
            else if (loaded) all.push_back({&c, false, std::format("{}, clear of {}. {} for {}.", c.name, from.name, load_of(c), to.name)});
            else all.push_back({&c, false, std::format("{}, clear of {}. Running empty to {}.", c.name, from.name, to.name)});
        } else if (gone < 14 && from.kind == Post::Kind::Field && loaded) all.push_back({&c, false, std::format("{}, hold is full. {} for {}.", c.name, load_of(c), to.name)});
        else if (gone < 14 && from.kind == Post::Kind::Gate && loaded) all.push_back({&c, false, std::format("{}, out of the lane from {}. {} for {}.", c.name, from.name, load_of(c), to.name)});
    }
    if (all.empty()) return {};
    const Says& s = all[chance_next(ch.chance) % all.size()];
    if (s.asks) ch.asked = s.craft->id;
    return Said{.who = s.craft->name, .words = s.words, .voice = voice_of(s.craft->name), .civil = true, .quiet = true};
}
// book-end: talk

std::optional<Said> raid_says(Chatter& ch, const Journey& j)
{
    const std::string& name = j.raid.name;
    const auto one = [&](std::initializer_list<const char*> all) { return std::vformat(all.begin()[chance_next(ch.chance) % all.size()], std::make_format_args(name)); };
    switch (j.said) {
    case AmbushSays::RaidCalls: return Said{.who = name, .words = one({"Mayday, mayday. {0}, we are under fire. Three ships.", "This is {0}. Raiders on us. Anyone close, we need help.", "Mayday. {0}. They're shooting at the engines."}), .voice = voice_of(name), .civil = true};
    case AmbushSays::RaidPatrol: return Said{.who = "Rook Control", .words = one({"{0}, two of ours are with you now. Hold your course.", "Patrol on station. Hang on, {0}."}), .voice = voice_of("Rook"), .civil = true};
    case AmbushSays::RaidSaved: return Said{.who = name, .words = one({"{0} here. They're gone. Thank you.", "That was the last one. We owe you, pilot. {0} out.", "{0}. Hull is holding. Thank you, all of you."}), .voice = voice_of(name), .civil = true};
    case AmbushSays::RaidLost: return Said{.who = "Rook Control", .words = one({"We've lost {0}. All ships, keep clear.", "{0} is gone. No beacons."}), .voice = voice_of("Rook"), .civil = true};
    case AmbushSays::CorvetteThere: return Said{.who = "Caracara", .words = one({"One ship. They sent one ship. Turrets free.", "Contact ahead. All guns, that one.", "You should have stayed at the station."}), .voice = voice_of("Caracara"), .civil = false};
    case AmbushSays::CorvetteHelp: return Said{.who = "Rook Control", .words = one({"We see your fire. Two of ours are with you.", "Patrol here. Keep it busy, we take the turrets."}), .voice = voice_of("Rook"), .civil = true};
    case AmbushSays::CorvetteOspreys: return Said{.who = "Osprey", .words = one({"Osprey, coming in on your side. Stay clear of our guns.", "This is Osprey. Hold it there, we have the range."}), .voice = voice_of("Osprey"), .civil = true};
    case AmbushSays::CorvetteGone: return Said{.who = "Rook Control", .words = one({"It is breaking up. Good work, pilot.", "Confirmed. The corvette is gone."}), .voice = voice_of("Rook"), .civil = true};
    default: return {};
    }
}
