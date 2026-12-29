#include "game/chatter.h"

#include "game/life/talk.h"

#include "game/sim/ways.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <span>

namespace {

using std::string_view;

constexpr string_view kNames[] = {"Rask", "Dolan", "Vey", "Harker", "Moro", "Brandt", "Tanner", "Ketch", "Osei", "Varga", "Lund", "Reyes", "Kolt", "Sorin", "Maddox", "Ivers", "Quade", "Tamsin", "Orlov", "Bexley", "Crane", "Dufour", "Falk", "Grell", "Hask", "Juno", "Kerrig", "Lasko", "Menck", "Nadir", "Pryce", "Radek", "Stroud", "Teague", "Ulrik", "Voss", "Weller", "Yates", "Zoric", "Aldane", "Corrin"};
constexpr string_view kHome = "Shrike Control";

// ---- The words -------------------------------------------------------------------------------------------
// People who live by robbing others, and whom somebody shoots at: short, rough, tired. No jokes (Philipp, 2026-12-29: "No millenial quirky chungus style humor please").
constexpr string_view kSpotted[] = {"Contact. One fighter, unmarked.", "Unknown ship, turn around. Last warning.", "We have company. All pilots to your ships.", "You're a long way from anyone who'd miss you.", "Someone found us. Make sure they don't leave.", "That's no freighter. Guns up.", "Ship on approach: there's nothing here for you.", "Proximity alert, north side. Wake everyone."};
constexpr string_view kWaveOut[] = {"Clear of the rock. Going in.", "I see them. Forming up.", "Launching. Watch the thorns.", "On my way out. Keep them busy.", "Two minutes of sleep. Two.", "Weapons hot.", "Out of the tunnel. Where are they?", "Let's get this over with.", "Moving up. Stay off my line.", "Engines are cold. Give me a second."};
constexpr string_view kAttacks[] = {"You're mine.", "Hold still.", "Wrong rock, friend.", "Got a clean line.", "Nobody comes out here by accident.", "Who sent you?", "You should have kept flying.", "Closing in.", "That ship will strip down nicely.", "On your six.", "Last chance to run.", "Shooting.", "You're alone out here. You know that?", "Stay on them. Don't let up."};
constexpr string_view kHurtsYou[] = {"Shield's down. Finish it.", "They're open. Hit them now.", "That got through.", "Bleeding air yet?", "Got you.", "One more pass and they're done.", "Their shield's gone. All guns.", "Feel that?"};
constexpr string_view kLosesShield[] = {"Shield's gone.", "I'm hit, I'm hit.", "Damn it. Get them off me.", "Taking fire. Somebody help me here.", "I need cover, now.", "They can shoot. Careful.", "Hull's exposed. Breaking off.", "Get this bastard off my tail."};
constexpr string_view kDies[] = {"I'm losing it, I'm los--", "No, no, n--", "Engine's gone, I can't--", "Fire in the cabin. Fire in th--", "Tell my brother--", "Not like th--", "I can't hold h--", "Eject isn't--", "You'll pay for--", "Mayday, may--", "Damn y--", "Pull up, pull--", "It's breaking ap--"};
constexpr string_view kLosesFriend[] = {"We lost one.", "They got him. Bastard got him.", "That's one of ours down.", "You'll pay for that.", "He's gone. Close the gap.", "Stop flying alone. That's how you die.", "I knew him nine years.", "No survivors on that one.", "Damn it. Who's left?", "Forget the ship. I want the pilot dead."};
constexpr string_view kYouDie[] = {"Target destroyed. Back inside.", "That's done. Check the wreck.", "They should have turned around.", "Strip what's left.", "Clear. Back to your posts.", "Another one for the thorns."};
constexpr string_view kYouComeIn[] = {"They're in the tunnels.", "They're inside. All ships, back in.", "Contact in the caves. Seal it off.", "Fly in here and you don't fly out.", "They're heading for the hall.", "Inside the rock? You're dead."};
constexpr string_view kFollows[] = {"I know every turn in here. You don't.", "There's no way out down there.", "Keep running. It only gets narrower.", "I've got their exhaust. Following.", "Cut them off at the hall.", "Watch the walls. Stay on them.", "I can hear your engines.", "They're close. Slow down."};
constexpr string_view kTurretGone[] = {"We lost a turret.", "Turret down. Cover that side.", "They're taking out the guns.", "Gun's dead. Do it yourselves."};
constexpr string_view kDishGone[] = {"The dish is gone. We're cut off.", "No signal. Nobody's coming.", "They took out the dish. We're on our own.", "Long range is dead."};
constexpr string_view kReactorHit[] = {"They're shooting at the reactor. Stop them.", "Get them away from the core.", "If that goes, we all go dark.", "Reactor's taking hits. Everyone back in, now."};
constexpr string_view kDark[] = {"Power's gone. All turrets are down.", "Lights are out. I can't see the walls.", "We lost the core. We lost everything.", "Switch to batteries. Keep fighting.", "That was the reactor. Damn it."};
constexpr string_view kCalls[] = {"Shrike to all ships in range: we're under attack.", "Requesting support. We'll pay double.", "Any ship, this is Shrike. We need guns here.", "Send everyone you have. Now."};
constexpr string_view kHelpComes[] = {"Shrike, we're here. Where's the target?", "Dropping in. Point us at them.", "You're paying for this fuel.", "We got your call. One ship? Seriously?"};
constexpr string_view kHunts[] = {"Got one in the fast lane. Moving in.", "Lone ship. Easy work.", "Stay behind them. Wait for it.", "They haven't seen us yet."};
constexpr string_view kPulls[] = {"Hooked. Pull them out.", "Hold them. Hold them.", "You're not going anywhere.", "Don't fight it. You'll tear your ship apart."};
constexpr string_view kTornOut[] = {"End of the line. Cut your engines.", "Drop your cargo and you might live.", "Nobody's coming out here for you.", "Surround them."};
constexpr string_view kGotAway[] = {"Lost them.", "They're gone. Damn it.", "Let them go. There'll be others.", "Who let go? Who the hell let go?"};
constexpr string_view kMissile[] = {"Missile away.", "Locked. Firing.", "Dodge this.", "Good tone. It's off."};
constexpr string_view kHitsWall[] = {"Scraped the wall. I'm fine.", "Too tight in here.", "Damn rock.", "Lost some plating. Still flying."};
constexpr string_view kWaits[] = {"Don't let them breathe.", "There's a price on ships like yours.", "You fight well. It won't matter.", "How much are they paying you?", "Somebody finish this.", "We were miners once. Then the company left.", "Keep the pressure on.", "You picked a bad place to be brave."};
constexpr string_view kBeaten[] = {"That's everyone. There's nobody left to fight you.", "Take what you want and go.", "We're done. Don't shoot.", "No more pilots. The stores are in the back. Just leave us air."};
constexpr string_view kRobbed[] = {"Enjoy it. We'll remember your ship.", "Take it. You'll see us again.", "We bled for that cargo.", "You're no better than us."};
constexpr string_view kTrap[] = {"No distress. Just us.", "You stopped to help. That was your mistake.", "Works every time.", "Nobody here needs saving. Except you."};

constexpr std::span<const string_view> kWords[] = {kSpotted, kWaveOut, kAttacks, kHurtsYou, kLosesShield, kDies, kLosesFriend, kYouDie, kYouComeIn, kFollows, kTurretGone, kDishGone, kReactorHit, kDark, kCalls, kHelpComes, kHunts, kPulls, kTornOut, kGotAway, kMissile, kHitsWall, kWaits, kBeaten, kRobbed, kTrap};
static_assert(std::size(kWords) == static_cast<size_t>(Topic::kCount));

// How heavy a topic is: what is heavier interrupts, and waits less long after the last one; and how often it is worth a word at all.
struct Worth {
    int weight;
    double pause, often;
};
constexpr Worth worth_of(Topic t)
{
    switch (t) {
    case Topic::Dark: case Topic::YouDie: case Topic::DishGone: case Topic::Beaten: case Topic::Robbed: case Topic::Trap: return {4, 0, 1};
    case Topic::Spotted: case Topic::YouComeIn: case Topic::Calls: case Topic::HelpComes: case Topic::Pulls: case Topic::TornOut: case Topic::GotAway: case Topic::Hunts: return {3, 0.3, 1};
    case Topic::Dies: return {3, 0.2, 0.75};
    case Topic::ReactorHit: return {2, 1, 1};
    case Topic::WaveOut: return {2, 1, 0.9};
    case Topic::LosesFriend: case Topic::TurretGone: return {2, 2, 0.5};
    case Topic::LosesShield: return {1, 3, 0.5};
    case Topic::HurtsYou: return {1, 3, 0.8};
    case Topic::Follows: return {1, 7, 1};
    case Topic::Attacks: return {1, 6, 0.6};
    case Topic::Missile: return {1, 4, 0.5};
    case Topic::HitsWall: return {1, 2, 0.8};
    default: return {0, 14, 1};
    }
}

}   // namespace

size_t chatter_lines(Topic topic) { return kWords[static_cast<size_t>(topic)].size(); }
std::string_view chatter_line(Topic topic, size_t which) { return kWords[static_cast<size_t>(topic)][which]; }
double chatter_lasts(std::string_view words) { return std::clamp(1.3 + 0.058 * static_cast<double>(words.size()), 1.8, 6.0); }

std::string chatter_name(size_t which, uint64_t seed)
{
    uint64_t own = seed;
    return std::string(kNames[(chance_next(own) + which * 7) % std::size(kNames)]);       // 41 names, each once before any comes again
}

// book-begin: chatter
std::optional<Said> chatter_hears(Chatter& c, const Journey& j, const std::vector<Event>& events, double seconds)
{
    const World& w = j.fight.world;
    const Ship* me = world_find(w, j.fight.player);
    c.talks_for -= seconds;
    if (c.talks_for <= 0) c.quiet_for = c.talks_for > -seconds ? 0 : c.quiet_for + seconds, c.weight = -1;
    c.looks -= seconds;

    if (std::optional<Said> said = raid_says(c, j)) return c.last = 0, c.asked = 0, c.weight = 3, c.talks_for = chatter_lasts(said->words), c.quiet_for = 0, said;
    // Of all that has just happened the heaviest thing gets a word.
    struct Wish {
        Topic topic = Topic::kCount;
        uint32_t ship = 0;
    } best;
    int most = -1;
    const auto wants = [&](Topic t, uint32_t ship) {
        const Worth& of = worth_of(t);
        if (of.weight <= most || (c.talks_for > 0 ? of.weight <= c.weight : c.quiet_for < of.pause) || chance_share(c.chance) > of.often) return;
        most = of.weight, best = {t, ship};
    };
    const auto raider = [&](uint32_t id) {
        const Ship* s = world_find(w, id);
        return s && s->side == kTheirs && flies(s->kind) && s->kind != ShipKind::Fighter ? s : nullptr;       // a fighter: the Watch, and no raider
    };
    // Somebody who is still there, rather not the one who has just spoken.
    const auto anybody = [&]() -> uint32_t {
        uint32_t found = 0, seen = 0;
        for (const Ship& s : w.ships)
            if (raider(s.id) && (s.id != c.last || !found) && (found == c.last || chance_share(c.chance) * ++seen < 1)) found = s.id;
        return found;
    };

    for (const Event& e : events) {
        using What = Event::What;
        if (e.what == What::ShipGone && e.ship == j.fight.player && (j.nest.there || anybody())) wants(Topic::YouDie, anybody());
        else if (e.what == What::ShipGone && e.strength < 40 && j.fight.player != e.ship && std::ranges::find(c.met, e.ship) != c.met.end()) wants(Topic::Dies, e.ship);     // whoever has spoken before gets last words
        else if (e.what == What::ShipGone && anybody() && e.other == j.fight.player) wants(Topic::LosesFriend, anybody());
        if (e.what == What::ShieldDown && e.ship == j.fight.player && raider(e.other)) wants(Topic::HurtsYou, e.other);
        if (e.what == What::ShieldDown && raider(e.ship)) wants(Topic::LosesShield, e.ship);
        if (e.what == What::MissileAway && raider(e.ship) && e.other == j.fight.player) wants(Topic::Missile, e.ship);
        if (e.what == What::HitRock && e.strength > 0.03f && raider(e.ship)) wants(Topic::HitsWall, e.ship);
        if (e.what == What::HitHull && e.ship == j.nest.reactor && e.ship && !c.reactor_hurt) c.reactor_hurt = true, wants(Topic::ReactorHit, anybody());
    }
    switch (j.said) {
    case AmbushSays::Hunted: wants(Topic::Hunts, 0); break;
    case AmbushSays::Pulls: wants(Topic::Pulls, 0); break;
    case AmbushSays::TornOut: wants(Topic::TornOut, 0); break;
    case AmbushSays::GotAway: wants(Topic::GotAway, 0); break;
    case AmbushSays::Trap: wants(Topic::Trap, anybody()); break;
    case AmbushSays::NestSees: c.reactor_hurt = false, wants(Topic::Spotted, 0); break;
    case AmbushSays::NestDark: wants(Topic::Dark, anybody()); break;
    case AmbushSays::NestCut: wants(Topic::DishGone, 0); break;
    case AmbushSays::NestCalls: wants(Topic::Calls, 0); break;
    case AmbushSays::NestHelp: wants(Topic::HelpComes, anybody()); break;
    case AmbushSays::NestEmpty: wants(Topic::Beaten, 0); break;
    case AmbushSays::Salvaged: if (j.nest.there) wants(Topic::Robbed, 0); break;
    default: break;
    }
    if (me && j.nest.there) {
        size_t turrets = 0;
        for (const uint32_t t : j.nest.turrets) turrets += world_find(w, t) != nullptr;
        if (turrets < c.turrets) wants(Topic::TurretGone, anybody());
        c.turrets = turrets;
        if (c.looks <= 0 && j.fight.grid.station) {
            c.looks = 0.5;
            const bool inside = way_inside(*j.fight.grid.station, me->place);
            if (inside && !c.inside && j.nest.state == Nest::State::Alarm) wants(Topic::YouComeIn, anybody());
            c.inside = inside;
        }
    } else c.turrets = 0, c.inside = false;
    for (const Pilot& p : j.fight.pilots) {
        if (p.whom != j.fight.player || !raider(p.ship)) continue;
        const bool met = std::ranges::find(c.met, p.ship) != c.met.end();
        if (!met && j.nest.there) wants(Topic::WaveOut, p.ship);
        if (p.round && p.inside) wants(Topic::Follows, p.ship);
        else if (attacks(p) && p.has_shot) wants(Topic::Attacks, p.ship);
    }
    if (me && fight_enemies(j.fight) > 0) if (const uint32_t who = anybody()) wants(Topic::Waits, who);
    if (best.topic == Topic::kCount) {
        // Nobody fights: then one hears those who work here. An answer comes at once, anything else after a while.
        if (c.talks_for > 0 || fight_enemies(j.fight) > 0 || c.quiet_for < (c.asked ? 0.7 : c.next_talk)) return {};
        std::optional<Said> said = traffic_says(c, j);
        if (said) c.weight = 0, c.talks_for = chatter_lasts(said->words), c.quiet_for = 0, c.next_talk = chance_in(c.chance, 14, 34);
        return said;
    }

    // Each line of a topic once, in any order, before one of them comes again.
    const size_t which = static_cast<size_t>(best.topic), lines = kWords[which].size();
    uint64_t& used = c.used[which];
    if (static_cast<size_t>(std::popcount(used)) >= lines) used = 0;
    size_t skip = chance_next(c.chance) % (lines - static_cast<size_t>(std::popcount(used))), line = 0;
    for (;; ++line) if (!(used >> line & 1) && skip-- == 0) break;
    used |= uint64_t{1} << line;

    Said said;
    said.words = kWords[which][line], said.ship = best.ship, said.cut = best.topic == Topic::Dies, said.quiet = most <= 0;
    if (best.ship && std::ranges::find(c.met, best.ship) == c.met.end()) c.met.push_back(best.ship);
    if (best.ship) said.who = chatter_name(static_cast<size_t>(std::ranges::find(c.met, best.ship) - c.met.begin()), c.names), said.voice = best.ship * 2654435761u;
    else {
        const bool far = best.topic == Topic::Hunts || best.topic == Topic::Pulls || best.topic == Topic::TornOut || best.topic == Topic::GotAway;
        said.who = far ? "Unknown ship" : std::string(kHome), said.voice = far ? 40503u : 80007u;
    }
    c.last = best.ship, c.weight = most, c.talks_for = chatter_lasts(said.words), c.quiet_for = 0;
    return said;
}
// book-end: chatter
