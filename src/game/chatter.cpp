#include "game/chatter.h"

#include "game/sim/ways.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <span>

namespace {

using std::string_view;

constexpr string_view kFirst[] = {"Two-Tooth", "Greasy", "Lucky", "Uncle", "Big", "Little", "Cousin", "Captain", "Mad", "Sweaty", "One-Eyed", "Doctor", "Old", "Polite", "Rusty", "Sad", "Nervous", "Loud", "Handsome", "Cheap"};
constexpr string_view kSecond[] = {"Merl", "Gristle", "Pim", "Olga", "Bolt", "Dennis", "Vex", "Marge", "Knuckles", "Tibor", "Fishhook", "Wanda", "Crumb", "Boris", "Spanner", "Hilde", "Skid", "Mustard", "Yolanda", "Gus", "Pickle", "Ferro"};
constexpr string_view kHome[] = {"Nest Control", "The cook", "Somebody in the bar", "Shrike's mother", "Lost and Found", "The night shift"};

// ---- The words -------------------------------------------------------------------------------------------
constexpr string_view kSpotted[] = {"Hey! We have a sign. It says KEEP OUT. It is not a big text.", "Visitor on the scope. Did anybody order anything?", "Unknown ship, you are trespassing on stolen property.", "Someone's at the door. Not it.", "If you are selling something, we steal here. We don't buy.",
    "Boss, there's a clean ship outside. It's making the place look bad.", "Everybody up! Pants optional, helmets mandatory!", "That's not Dennis. Dennis flies worse.", "You have reached the Shrike. Please hold while we shoot you."};
constexpr string_view kWaveOut[] = {"Coming out! Mind the thorns, mind the thorns!", "Who parked in front of my ship?!", "I left soup on for this.", "Finally. I was losing at cards.", "Fly casual. Then shoot.", "Last one to hit it cleans the airlock!", "Out of the way, out of the way, I can't brake!", "I call dibs on the engines.", "My turn! It's my turn, I wrote it on the list!", "Launch, launch! Somebody hold my drink!"};
constexpr string_view kAttacks[] = {"Hold still, this is expensive ammunition.", "Nice ship. I'll take it.", "Nothing personal. Well. A little.", "I've got a good feeling about this one!", "Say goodbye to your paint!", "Look at me! Nobody ever looks at me!", "You fly like my grandmother. She was arrested for it.", "Smile! You're my rent.", "Peekaboo.", "I practised this in the mirror.", "Is this thing loaded? Oh. OH.", "I'm behind you. I just wanted to say it.", "Your insurance won't cover this.", "Target in sight! I think. The windscreen's filthy."};
constexpr string_view kHurtsYou[] = {"Ha! Did you see that? Did anybody see that?", "Your shield's gone. Mine was a gift.", "That's going to leave a mark. On your whole everything.", "Knock knock.", "I hit something! I actually hit something!", "Ooh, sparks. Pretty.", "That one was for the soup.", "Want to surrender? I've never had one."};
constexpr string_view kLosesShield[] = {"Ow! That's a rental!", "Shield's gone! Why is it always my shield?", "Rude!", "Hey, hey, hey! Let's talk about this!", "I just cleaned that!", "All right, who sold me this shield? ... Oh. Me.", "It's fine. It's fine! The red light is probably normal.", "That was my good side!", "Somebody get this lunatic off me!"};
constexpr string_view kDies[] = {"Tell my wife I... actually, don't tell her where I w--", "I regret noth--", "Not the face! Not the f--", "Is it hot in here or is it j--", "I can fix this. I can fix thi--", "Does anybody smell burn--", "But I had a coup--", "Two days before retirem--", "Oh, that's what that button d--", "Worth i--", "Mum was ri--", "Pretty sure that's not the ejector se--", "You haven't seen the last of m--", "Dennis can have my s--", "Told you I'd never pay that lo--"};
constexpr string_view kLosesFriend[] = {"He owed me money!", "That was my ride home!", "Nooo! He had the snacks!", "More loot for me, then.", "Did he say anything? Did he say where the key is?", "You'll pay for that! In instalments!", "I never liked him. But still!", "Now who's going to do the dishes?", "Okay. Okay. This one can actually shoot.", "So can I have his bunk?"};
constexpr string_view kYouDie[] = {"And that's lunch.", "Somebody get a broom.", "Did you see my face when I did that? Someone should have filmed it.", "Finders keepers!", "Another one for the wall. Get the hammer.", "Aw. I was just getting warm."};
constexpr string_view kYouComeIn[] = {"It's INSIDE. It's inside the house!", "Wipe your feet!", "Hey! Members only!", "Who left the door open? WHO LEFT THE DOOR OPEN?", "It's in the tunnels! Cut it off at the bar!", "Careful in there, my hammock's in there!", "Nobody shoot near the tanks! NOBODY shoot near the tanks!"};
constexpr string_view kFollows[] = {"I know these tunnels. I was born in these tunnels. Long story.", "You can't hide, we live here!", "Come out! We have biscuits!", "Left. No, my left. The other left!", "Marco!", "I'll go round the back. You wait there.", "Lost? The exit's behind me. Pity.", "It went past the kitchen!"};
constexpr string_view kTurretGone[] = {"That turret had a name!", "Do you know what those cost? Neither do I, I stole it.", "I just oiled that one!", "There goes the security deposit.", "Fine. I'll shoot you by hand."};
constexpr string_view kDishGone[] = {"The dish! There goes the final match!", "Hello? Hello? ... Nobody can hear me. Typical.", "That was our only channel!", "Great. Now we really are on our own.", "It took me a week to point that thing!"};
constexpr string_view kReactorHit[] = {"Not the reactor! Shoot anything else! Shoot HIM!", "Get away from that! It says DANGER on it!", "Do you have ANY idea what's in that thing?", "Stop! We only have the one!", "That's holding up my bunk!"};
constexpr string_view kDark[] = {"Who turned off the lights?", "...did somebody forget to pay the bill?", "The turrets are dead! Everybody panic! In an orderly way!", "I can't see a thing. Is that my hand?", "The freezer! Think of the FREEZER!", "Okay, new plan: does anyone have a plan?"};
constexpr string_view kCalls[] = {"Shrike to anyone: we have a pest problem.", "I'm calling my brother. You'll be sorry. So will I, he's awful.", "Help wanted! Good pay! ... Some pay!", "Hello, is this the Tuesday gang? It's an emergency. Bring dip."};
constexpr string_view kHelpComes[] = {"The Tuesday gang is here! Where do we park?", "You called? This had better be good.", "Is this the party?", "Sorry we're late. Dennis was navigating."};
constexpr string_view kHunts[] = {"Fresh meat on the fast lane.", "Slow down, friend. You dropped your wallet. It's in my hand.", "There's one. Quiet now. ... I SAID QUIET NOW!", "Beep beep. Pull over.", "Somebody's in a hurry. Let's fix that."};
constexpr string_view kPulls[] = {"Got you! Stop wriggling!", "Hook's in! Pull! PULL!", "Come to uncle.", "It's like fishing, but with screaming!", "Don't fight it. My back can't take it."};
constexpr string_view kTornOut[] = {"Welcome to the middle of nowhere. Population: us.", "Thank you for flying with us. Please leave your valuables.", "End of the line! Everybody out!", "And now for the unpleasant part."};
constexpr string_view kGotAway[] = {"It got away. Nobody tell the boss.", "Come BACK!", "I had it. I had it! You bumped my arm!", "We'll get the next one. We say that every time."};
constexpr string_view kMissile[] = {"Special delivery!", "Catch!", "That one's got your name on it. I spelled it wrong.", "Missile away! I think that was the right button."};
constexpr string_view kHitsWall[] = {"That wall came out of nowhere!", "I meant to do that.", "Who put a rock there?", "Paint scratch! PAINT SCRATCH!"};
constexpr string_view kWaits[] = {"So... come here often?", "You know there's a reward on you? No? There is now.", "Anyone else hungry?", "I'd like to file a complaint about the lighting out here.", "If I win this I'm buying a boat. A real one. With water.", "My horoscope said to stay in today.", "We used to be a mining company, you know.", "This is still better than my old job."};
constexpr string_view kBeaten[] = {"Hello? Is it over? I'm only the cook.", "We surrender! There's just me and the cat left.", "Take what you want. Not the soup.", "This is the bar. You break it, you bought it. You broke it.", "Fine, you win. The shop is in the back. Mind the step."};
constexpr string_view kRobbed[] = {"The sign says NO REFUNDS. It doesn't say no robbery. We should fix that sign.", "Hey! We stole that fair and square!", "Oh, that's nice. Robbing honest robbers.", "At least leave the good missiles! ... They left the bad ones."};
constexpr string_view kTrap[] = {"Surprise! It was us the whole time!", "\"Help, help.\" Works every time.", "You stopped to help? Oh, that's adorable.", "Best actor again this year. Thank you, thank you."};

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

std::string chatter_name(uint32_t ship, uint64_t seed)
{
    uint64_t own = seed * 1000003 + ship * 7919;
    const string_view first = kFirst[chance_next(own) % std::size(kFirst)], second = kSecond[chance_next(own) % std::size(kSecond)];
    return std::string(first) + " " + std::string(second);
}

// book-begin: chatter
std::optional<Said> chatter_hears(Chatter& c, const Journey& j, const std::vector<Event>& events, double seconds)
{
    const World& w = j.fight.world;
    const Ship* me = world_find(w, j.fight.player);
    c.talks_for -= seconds;
    if (c.talks_for <= 0) c.quiet_for = c.talks_for > -seconds ? 0 : c.quiet_for + seconds, c.weight = -1;
    c.looks -= seconds;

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
        return s && s->side == kTheirs && flies(s->kind) ? s : nullptr;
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
        if (e.what == What::ShipGone && e.ship == j.fight.player) wants(Topic::YouDie, anybody());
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
    if (me && fight_enemies(j.fight) > 0) wants(Topic::Waits, anybody());
    if (best.topic == Topic::kCount) return {};

    // Each line of a topic once, in any order, before one of them comes again.
    const size_t which = static_cast<size_t>(best.topic), lines = kWords[which].size();
    uint64_t& used = c.used[which];
    if (static_cast<size_t>(std::popcount(used)) >= lines) used = 0;
    size_t skip = chance_next(c.chance) % (lines - static_cast<size_t>(std::popcount(used))), line = 0;
    for (;; ++line) if (!(used >> line & 1) && skip-- == 0) break;
    used |= uint64_t{1} << line;

    Said said;
    said.words = kWords[which][line], said.ship = best.ship, said.cut = best.topic == Topic::Dies;
    if (best.ship) said.who = chatter_name(best.ship, c.names), said.voice = best.ship * 2654435761u;
    else {
        const size_t home = best.topic == Topic::Beaten ? 1 : best.topic == Topic::Hunts || best.topic == Topic::Pulls || best.topic == Topic::TornOut || best.topic == Topic::GotAway ? 99 : chance_next(c.chance) % std::size(kHome);
        said.who = home == 99 ? "Unknown ship" : std::string(kHome[home]), said.voice = static_cast<uint32_t>(home) * 40503u + 7;
    }
    if (best.ship && std::ranges::find(c.met, best.ship) == c.met.end()) c.met.push_back(best.ship);
    c.last = best.ship, c.weight = most, c.talks_for = chatter_lasts(said.words), c.quiet_for = 0;
    return said;
}
// book-end: chatter
