#include "game/life/contact.h"

#include "game/journey.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <format>

using glm::dvec3;

namespace {

using Order = Craft::Order;
constexpr const char* kHidden[] = {"", "arms", "dust", "stolen parts"};

const char* one_of(Journey& j, std::initializer_list<const char*> all) { return all.begin()[chance_next(j.chance) % all.size()]; }

void moves(Journey& j, Owner whose, double by)
{
    const Standing before = j.contact.standing;
    standing_moves(j.contact.standing, whose, by);
    for (size_t i = 0; i < kOwners; ++i)
        if (const double much = j.contact.standing.of[i] - before.of[i]; std::abs(much) >= 0.5 && static_cast<Owner>(i) != Owner::Private) {
            // What comes in quick succession is one piece of news.
            const auto o = static_cast<Owner>(i);
            const double now = j.traffic.life->now;
            const auto old = std::ranges::find_if(j.contact.news, [&](const Contact::News& n) { return n.owner == o && now - n.at < 2; });
            if (old != j.contact.news.end()) old->by += much, old->at = now;
            else j.contact.news.push_back({o, much, now});
        }
}

void says(Journey& j, const std::string& who, std::string words) { j.contact.reply = Reply{who, std::move(words)}; }

Craft* craft_of_ship(Journey& j, uint32_t ship)
{
    const Craft* c = craft_of(j.traffic, ship);
    return c ? &*std::ranges::find(j.traffic.life->craft, c->id, &Craft::id) : nullptr;
}

// ---- Hits -------------------------------------------------------------------------------------------
// book-begin: hits
void hits(Journey& j, const std::vector<Event>& events)
{
    Contact& c = j.contact;
    const double now = j.traffic.life->now;
    for (const Event& e : events) {
        if (e.other != j.fight.player || e.ship == j.fight.player) continue;
        const bool hit = e.what == Event::What::HitShield || e.what == Event::What::HitHull, gone = e.what == Event::What::ShipGone;
        if (!hit && !gone) continue;
        const Craft* who = craft_of_ship(j, e.ship);
        if (!who) {
            if (gone && c.enemies.contains(e.ship) && std::ranges::find(c.hunters, e.ship) == c.hunters.end()) moves(j, Owner::Watch, 3);        // a raider less
            continue;
        }
        const auto seen = c.seen.find(who->id);
        if (seen != c.seen.end() && seen->second.caught) {          // whoever carries such things has nobody who complains
            if (gone) moves(j, Owner::Watch, 9), says(j, "Rook Control", std::format("We saw that. {} will not carry {} again. Good work.", who->name, kHidden[static_cast<size_t>(who->hides)]));
            continue;
        }
        c.last_hit = now;
        if (gone) {
            moves(j, who->owner, -35);
            says(j, "Rook Control", std::format("{} is gone, and you did it. That will not be forgotten.", who->name));
            continue;
        }
        // The first time it may have been a mistake.
        const auto [it, first] = c.struck.try_emplace(who->id, Contact::Struck{now, now, now, 1});
        Contact::Struck& s = it->second;
        if (first) says(j, who->name, one_of(j, {"Watch your fire, pilot!", "Hey! You are hitting us!", "Check your guns. That was us."}));
        else {
            if (now - s.last > 4) ++s.times, s.since = now;
            if (now - s.told > 3 && (s.times > 1 || now - s.since > 1.5)) {
                s.told = now;
                moves(j, who->owner, -7);
                says(j, who->name, one_of(j, {"We are under attack! The fighter is shooting at us!", "Kestrel, he is doing it on purpose!", "Cease fire! We are unarmed!"}));
            }
        }
        s.last = now;
    }
}
// book-end: hits

// ---- Holds --------------------------------------------------------------------------------------------
void flees_or_fights(Journey& j, Craft& who, const Ship& ship, std::vector<Event>& events)
{
    const Ship me = *world_find(j.fight.world, j.fight.player);
    const Order was = who.order;
    if (fight_enemies(j.fight) == 0 && chance_share(j.chance) < 0.35) {        // he has friends close by
        const dvec3 out = glm::normalize(glm::cross(ship.place - me.place, dvec3(0, 1, 0)) + dvec3(1e-3, 0.4, 0));
        for (const double side : {-1.0, 1.0}) raider_comes(j, ship.place + out * (900 * side) + dvec3(0, 120, 0), me.place, 0.45f, events);
        says(j, who.name, one_of(j, {"You should not have looked. Take him.", "Wrong hold, pilot. Boys, he has seen it.", "That stays between us. All of it."}));
        if (craft_at(*j.traffic.life, who, j.traffic.life->now).docked) return;
        craft_runs(*j.traffic.life, who.id, ship.speed);
        return;
    }
    craft_runs(*j.traffic.life, who.id, ship.speed);
    says(j, who.name, who.order == was ? one_of(j, {"That is not ours. I have no idea how it got there.", "You have seen nothing."}) : one_of(j, {"Damn it. Full burn, go, go!", "He has seen it. We are leaving.", "You will have to catch me first."}));
}

// book-begin: scan
void scan(Journey& j, const ContactHand& hand, std::vector<Event>& events)
{
    Contact& c = j.contact;
    const Ship* me = world_find(j.fight.world, j.fight.player);
    const Ship* it = world_find(j.fight.world, hand.target);
    Craft* who = it ? craft_of_ship(j, hand.target) : nullptr;
    const auto known = who ? c.seen.find(who->id) : c.seen.end();
    const bool possible = who && hand.scans && glm::distance(it->place, me->place) < kScanWithin && !(known != c.seen.end() && known->second.leaves == who->leaves);
    if (!possible || c.scans != who->id) {
        c.scans = possible ? who->id : 0, c.scanned = 0;
        return;
    }
    if ((c.scanned += kStep) < kScanTakes) return;
    c.scans = 0, c.scanned = 0;
    const bool caught = who->hides != Craft::Hides::Nothing;
    c.seen[who->id] = {who->leaves, hold_of(*who), caught};
    const int times = ++c.looks[who->id];
    if (caught) return flees_or_fights(j, *who, *it, events);
    // Nobody likes it. How much he says depends on whom he has before him.
    const Feels f = feels(c.standing[who->owner]);
    if (who->owner == Owner::Watch) {
        says(j, who->name, times == 1 ? one_of(j, {"Turn that scanner off, pilot. This is the Watch.", "Fighter, you are scanning a patrol. Once is a mistake."}) : "That was one time too many. It goes into your file.");
        if (times > 1) moves(j, Owner::Watch, -6);
    } else if (f >= Feels::Likes) says(j, who->name, one_of(j, {"Go ahead. We have nothing to hide from you.", "Look as long as you like, friend.", "All in order? Good."}));
    else {
        const bool people = who->trade == Trade::Ferry || who->trade == Trade::Liner || who->trade == Trade::Shuttle;
        says(j, who->name, f <= Feels::Dislikes ? one_of(j, {"Take your eyes off my hold.", "Scan somebody else. We know who you are."}) : people ? one_of(j, {"There are families aboard. Keep your distance.", "Passengers are asking what you want from us."})
                                                                                                                       : one_of(j, {"Are you done looking?", "That is private cargo, pilot.", "Is there a reason for this?", "Papers are in order. As always."}));
        if (f <= Feels::Dislikes || times > 1) moves(j, who->owner, -2);
    }
}
// book-end: scan

// ---- Weapons out ------------------------------------------------------------------------------------------
// book-begin: drawn
// In a fight nobody asks. Otherwise a station wants them put away before a ship comes in, the Watch wants them put away at all, and nobody likes to look into barrels.
void weapons_seen(Journey& j)
{
    Contact& c = j.contact;
    const double now = j.traffic.life->now;
    const Ship& me = *world_find(j.fight.world, j.fight.player);
    const bool peace = fight_enemies(j.fight) == 0 && j.raid.state != Raid::State::On && c.hunters.empty() && now - c.last_hit > 20;
    c.drawn = peace && me.armed > 0 ? c.drawn + kStep : 0;
    const auto passes = [&](double after) { return c.drawn >= after && c.drawn < after + kStep * 0.999; };
    if (j.docking.state == Docking::State::ByHand) {
        const std::string who = j.traffic.life->posts[j.docking.post].name + " Control";
        if (passes(0.4)) says(j, who, "Weapons in, or you lose that berth.");
        if (passes(7)) docking_ends(j), says(j, who, "The berth goes to somebody else. Come back without your weapons out.");
        return;
    }
    if (now - c.ordered > 40) c.ordered_by.clear();
    if (!c.ordered_by.empty() && c.drawn == 0) says(j, c.ordered_by, one_of(j, {"Thank you. Safe flight.", "Better. Carry on."})), c.ordered_by.clear();

    const Craft* before = nullptr;                  // his barrels
    double nearest = 700;
    const dvec3 aim = aim_of(me);
    for (const Ship& s : j.fight.world.ships) {
        if (s.side != kNobodys || c.drawn == 0) continue;
        const Craft* who = craft_of_ship(j, s.id);
        const dvec3 off = s.place - me.place;
        const double away = glm::length(off);
        if (!who || away > 2500) continue;
        if (who->owner == Owner::Watch) {
            if (c.drawn > 1.5 && away < 1300 && now - c.ordered > 120) c.ordered = now, c.ordered_by = who->name, says(j, who->name, one_of(j, {"Fighter, weapons away. This is no place for them.", "Aster Watch. Your weapons are out, pilot. Put them away."}));
            else if (who->name == c.ordered_by && now - c.ordered > 9) c.ordered_by.clear(), moves(j, Owner::Watch, -5), says(j, who->name, "You have been told. That goes into your file.");
        } else if (away < nearest && glm::dot(aim, off) > 0.985 * away) nearest = away, before = who;
    }
    const uint32_t id = before ? before->id : 0;
    c.stared = id && id == c.stares ? c.stared + kStep : 0, c.stares = id;
    if (!id || c.struck.contains(id)) return;
    const auto told = c.feared.find(id);
    if (told == c.feared.end() || now - told->second > 300) {
        if (c.stared > 1.2) c.feared[id] = now, says(j, before->name, one_of(j, {"Your weapons are out, and we are in front of them. Turn away.", "Point that somewhere else, pilot.", "Fighter, what do you want from us?"}));
    } else if (c.stared > 6 && c.stared < 6 + kStep * 1.5) {
        moves(j, before->owner, -3), says(j, before->name, one_of(j, {"He is still aiming at us. We are leaving.", "Kestrel, a fighter has his guns on us. We are running."}));
        craft_runs(*j.traffic.life, id, world_find(j.fight.world, j.traffic.near.at(id))->speed);
    }
}
// book-end: drawn

// ---- Talking ---------------------------------------------------------------------------------------------
std::string answers_craft(Journey& j, const Craft& c, int what)
{
    const Life& life = *j.traffic.life;
    const Feels f = feels(j.contact.standing[c.owner]);
    const std::string& to = life.posts[c.to].name;
    if (c.owner == Owner::Watch) {
        if (what == 1) {
            if (j.raid.state == Raid::State::On) return std::format("{} is under fire. If you can shoot, go.", j.raid.name);
            if (const auto& r = j.contact.last_raid; life.now - r.at < 900) return std::format("Raiders hit {} {:.0f} minutes ago. {} Keep your eyes open.", r.name, std::max(1.0, (life.now - r.at) / 60), r.lost ? "We lost it." : "It got away.");
            return one_of(j, {"Quiet so far. It never lasts.", "Nothing on the screens. Ask again in ten minutes."});
        }
        if (what == 2) {
            constexpr const char* kStands[] = {"You have the nerve to ask.", "Badly. One more thing and we come for you.", "You have papers, and no entries. Keep it like that.", "Well. People talk about you, and we hear mostly good things.", "If you call, we come. That is how you stand."};
            return kStands[static_cast<size_t>(f)];
        }
        // It was a mistake, he says.
        Contact& k = j.contact;
        if (life.now - k.last_hit < 45) return "You have only just stopped shooting. Try that again later.";
        if (life.now - k.sorry < 900) return "You have said that before.";
        k.sorry = life.now;
        moves(j, Owner::Watch, 10);
        return "Then see to it that it was the last one. We take it off your file.";
    }
    if (f == Feels::Hostile) return one_of(j, {"Stay away from us.", "We do not talk to you."});
    if (what == 1) {
        if (f == Feels::Dislikes) return "Away from you.";
        switch (c.order) {
        case Craft::Order::Waits: return life.posts[c.to].kind == Post::Kind::Field ? "Nowhere. We dig here." : std::format("We are at {} until we get something to carry.", to);
        case Craft::Order::Digs: return "Out to the rocks, and back with a full hold.";
        case Craft::Order::Runs: return "Leave us alone!";
        default: break;
        }
        const double left = std::max(0.0, c.arrives - life.now);
        return left > 90 ? std::format("{}. We will be there in {:.0f} minutes.", to, std::ceil(left / 60)) : std::format("{}, less than two minutes.", to);
    }
    if (what == 2) {
        // Whoever has something to hide says a little too much.
        if (c.hides != Craft::Hides::Nothing) return one_of(j, {"Nothing special. Why? Who wants to know?", "Just what is in the papers. No need to look.", "Food. Mostly food. We are in a hurry."});
        return f == Feels::Dislikes ? std::string("None of your business.") : std::format("{}.", hold_of(c));
    }
    if (j.raid.state == Raid::State::On) return std::format("They are on {} right now! Do something!", j.raid.name);
    if (const auto& r = j.contact.last_raid; life.now - r.at < 900) return std::format("They hit {}. {}", r.name, r.lost ? "Nobody got out." : "It came through, I heard.");
    return one_of(j, {"Not today, thank God.", "No. And I hope it stays like that.", "Not since we left the dock."});
}

std::string answers_post(Journey& j, const Post& p, int what)
{
    if (feels(j.contact.standing[p.owner]) == Feels::Hostile) return "We have nothing to say to you.";
    // Of all it needs, or makes, that of which there is least, or most.
    const bool needs = what == 1;
    size_t best = kWares;
    double least = 2;
    for (size_t w = 0; w < kWares; ++w) {
        if (p.most[w] <= 0 || (needs ? p.makes[w] >= 0 : p.makes[w] <= 0)) continue;
        const double full = p.has[w] / p.most[w];
        if ((needs ? full : 1 - full) < least) least = needs ? full : 1 - full, best = w;
    }
    if (what == 3) {
        if (p.works > 0.9) return "None. Everything runs.";
        return std::format("We work at {:.0f} percent. Too little comes in.", 100 * p.works);
    }
    if (best == kWares) return needs ? "Nothing at the moment." : "We make nothing here that you could carry.";
    std::string ware = kWareNames[best];
    ware[0] = static_cast<char>(ware[0] - 'a' + 'A');
    if (needs) return least < 0.25 ? std::format("{}, badly. {:.0f} tonnes are left.", ware, p.has[best]) : std::format("{}, always. We have {:.0f} tonnes, and that does not last.", ware, p.has[best]);
    return std::format("{}. {:.0f} tonnes are waiting for somebody.", ware, p.has[best]);
}

std::vector<std::string> post_choices(const Journey& j)
{
    if (j.docking.state != Docking::State::None) return {"Take me in, please.", "I do not need the berth any more.", "Out."};
    return {"Request docking.", "What do you need?", "What do you have to sell?", "Nothing. Out."};
}

void hangs_up(Contact& c) { c.talks = 0, c.talks_post = -1, c.choices.clear(); }

// Business with a station: a berth above all.
void talks_post(Journey& j, int answer)
{
    Contact& c = j.contact;
    const auto post = static_cast<uint32_t>(c.talks_post);
    const Post& p = j.traffic.life->posts[post];
    const std::string who = p.name + " Control";
    if (j.docking.state != Docking::State::None) {
        if (answer == 1) docking_automatic(j), says(j, who, one_of(j, {"We have you. Hands off the controls, please.", "Automatic approach. Sit back, pilot."}));
        if (answer == 2) docking_ends(j), says(j, who, "Understood. The berth goes to the next one.");
        return hangs_up(c);
    }
    if (answer == 4) return hangs_up(c);
    if (answer > 1) return says(j, who, answers_post(j, p, answer - 1));
    if (const std::string no = docking_asks(j, post); !no.empty()) return says(j, who, no);
    says(j, who, j.docking.dock < 0 ? "Granted. The guest pad is yours. Follow the lights, or let us take you in." : std::format("Granted. Berth {} is yours. Follow the lights, or let us take you in.", j.docking.dock + 1));
    c.choices = post_choices(j);
}

// book-begin: talk
void talk(Journey& j, const ContactHand& hand)
{
    Contact& c = j.contact;
    const Life& life = *j.traffic.life;
    const Ship* me = world_find(j.fight.world, j.fight.player);
    const dvec3 own = me->place - j.system.places[j.traffic.place].place;
    const Craft* who = craft_find(life, c.talks);
    const bool talked = !c.choices.empty();
    if (talked && ((c.talks && (!who || glm::distance(craft_at(life, *who, life.now).at, own) > kTalksWithin)) || (c.talks_post >= 0 && glm::distance(life.posts[static_cast<size_t>(c.talks_post)].at, own) > kStationHears * 1.2))) hangs_up(c);
    if (j.docking.state == Docking::State::Docked) return hangs_up(c);          // there he has the station's own screen (desk.h)
    if (hand.hails) {
        if (talked) return hangs_up(c);
        if (const Craft* to = hand.station ? nullptr : craft_of(j.traffic, hand.target)) {
            c.talks = to->id;
            const Feels f = feels(c.standing[to->owner]);
            if (to->owner == Owner::Watch) c.choices = {"Anything going on?", "How do I stand with you?"};
            else c.choices = {"Where are you headed?", "What are you carrying?", "Seen any raiders?"};
            if (to->owner == Owner::Watch && c.standing[Owner::Watch] < 0) c.choices.push_back("That was a mistake.");
            c.choices.push_back("Nothing. Safe flight.");
            says(j, to->name, to->owner == Owner::Watch ? (f <= Feels::Dislikes ? "Keep it short." : one_of(j, {"Aster Watch. Go ahead, fighter.", "We hear you, pilot."}))
                              : f == Feels::Hostile ? "What do you want from us?" : f == Feels::Dislikes ? "Oh. It is you." : f >= Feels::Likes ? one_of(j, {"Good to see you out here.", "Always, for you. What is it?"}) : one_of(j, {"This is {}. Go ahead.", "Reading you, fighter.", "Yes?"}));
            if (const size_t at = c.reply->words.find("{}"); at != std::string::npos) c.reply->words.replace(at, 2, to->name);
        } else if (hand.post >= 0 && static_cast<size_t>(hand.post) < life.posts.size()) {
            const Post& p = life.posts[static_cast<size_t>(hand.post)];
            c.talks_post = hand.post, c.choices = post_choices(j);
            says(j, p.name + " Control", feels(c.standing[p.owner]) == Feels::Hostile ? "Keep away from the station." : std::format("{} Control. We have you, fighter.", p.name));
        }
        return;
    }
    if (hand.answer < 1 || c.choices.empty() || static_cast<size_t>(hand.answer) > c.choices.size()) return;
    if (!c.talks) return talks_post(j, hand.answer);
    if (static_cast<size_t>(hand.answer) == c.choices.size()) return hangs_up(c);
    if (c.talks) says(j, who->name, answers_craft(j, *who, hand.answer));
}
// book-end: talk

// ---- The Watch comes -----------------------------------------------------------------------------------------
void hunt(Journey& j, std::vector<Event>& events)
{
    Contact& c = j.contact;
    std::erase_if(c.hunters, [&](uint32_t id) {
        if (world_find(j.fight.world, id)) return false;
        if (world_find(j.fight.world, j.fight.player)) moves(j, Owner::Watch, -4);
        return true;
    });
    if (feels(c.standing[Owner::Watch]) != Feels::Hostile || j.caught <= 0) return void(c.hunts = 0);
    if (!c.hunters.empty() || fight_enemies(j.fight) > 0 || j.drive.state == Drive::State::On || j.carried.tube >= 0) return;
    const double before = c.hunt_in;
    c.hunt_in -= kStep;
    if (before > 4 && c.hunt_in <= 4) says(j, "Rook Control", "Fighter, this is the Watch. Engines off and weapons cold, or we do it for you.");
    if (c.hunt_in > 0) return;
    const Ship me = *world_find(j.fight.world, j.fight.player);
    const auto watch = std::ranges::find(j.traffic.life->posts, Post::Kind::Watch, &Post::kind);
    const dvec3 home = watch == j.traffic.life->posts.end() ? dvec3(1, 0, 0) : j.system.places[j.traffic.place].place + watch->at - me.place, to = glm::normalize(home + dvec3(1e-3, 0, 0)), side = glm::normalize(glm::cross(to, dvec3(0, 1, 0)) + dvec3(1e-9, 0, 0));
    const int many = std::min(3 + c.hunts, 5);
    for (int i = 0; i < many; ++i) c.hunters.push_back(watch_comes(j, me.place + to * (1700.0 + 50 * i) + side * (80.0 * (i - many / 2)), me.place, 0.5f, events));
    ++c.hunts, c.hunt_in = 50;
}

}   // namespace

void contact_leaves(Journey& j)
{
    const std::string who = j.traffic.life->posts[j.docking.post].name + " Control";
    docking_ends(j), hangs_up(j.contact);
    says(j, who, one_of(j, {"You are free to go. Mind the traffic.", "Berth released. Safe flight.", "Clear to leave. Come back in one piece."}));
}

std::string hold_of(const Craft& c)
{
    const auto people = [&](uint32_t least, uint32_t more) { return std::format("{} passengers", least + (c.id * 2654435761u >> 16) % more); };
    std::string out;
    switch (c.trade) {
    case Trade::Shuttle: out = people(2, 11); break;
    case Trade::Ferry: out = people(38, 90); break;
    case Trade::Liner: out = people(210, 640); break;
    case Trade::Yacht: out = people(2, 5); break;
    case Trade::Patrol: case Trade::Frigate: out = "Weapons and crew"; break;
    default: out = c.tonnes > 0 && c.order == Craft::Order::Carries ? std::format("{:.0f} tonnes of {}", c.tonnes, kWareNames[static_cast<size_t>(c.ware)]) : "Empty";
    }
    if (c.hides != Craft::Hides::Nothing) out += std::format(", and {} tonnes of {} that no paper names", 2 + c.id % 7, kHidden[static_cast<size_t>(c.hides)]);
    return out;
}

void contact_step(Journey& j, ContactHand& hand, std::vector<Event>& events)
{
    Contact& c = j.contact;
    if (!j.traffic.life) return;
    const double now = j.traffic.life->now;
    if (const Ship* me = world_find(j.fight.world, j.fight.player); me && j.here == j.traffic.place) {
        if (j.said == AmbushSays::RaidSaved) moves(j, j.raid.owner, 10), moves(j, Owner::Watch, 3);
        if (j.said == AmbushSays::RaidSaved || j.said == AmbushSays::RaidLost) c.last_raid = {j.raid.name, now, j.said == AmbushSays::RaidLost};
        const std::vector<Event> happened = events;
        hits(j, happened);
        if (j.carried.tube < 0) scan(j, hand, events), weapons_seen(j);
        talk(j, hand);
        // He has just come to rest: a word about how he did it.
        if (j.docking.state == Docking::State::Docked && !c.welcomed) {
            const double how = docking_score(j.docking);
            const Post& p = j.traffic.life->posts[j.docking.post];
            says(j, p.name + " Control", j.docking.all <= 1 ? std::format("Welcome to {}. Tanks and racks are being filled.", p.name) : how > 0.82 ? "Like out of the book. Welcome, pilot." : how > 0.55 ? "Down in one piece. Welcome." : "We will have to paint the pad again. Welcome all the same.");
            if (how > 0.82 && now - c.landed > 600) moves(j, p.owner, 2);
            c.landed = now, hangs_up(c);
        }
        c.welcomed = j.docking.state == Docking::State::Docked;
        hunt(j, events);
    } else hangs_up(c), c.scans = 0, c.scanned = 0, c.hunters.clear();
    hand.hails = false, hand.answer = 0;
    standing_heals(c.standing, kStep);
    std::erase_if(c.news, [&](const Contact::News& n) { return now - n.at > 6; });
    std::erase_if(c.struck, [&](const auto& s) { return now - s.second.last > 180; });
    c.enemies.clear();
    for (const Ship& s : j.fight.world.ships) if (s.side == kTheirs && !s.rides) c.enemies.insert(s.id);
}

void contact_forgives(Contact& c)
{
    for (double& x : c.standing.of) x = std::max(x, -20.0);
    const Standing keeps = c.standing;
    c = {};
    c.standing = keeps;
}
