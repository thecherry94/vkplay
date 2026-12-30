#include "game/life/workshop.h"

#include "game/journey.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace {

// Which of kFittings belongs to a place that is no hatch.
constexpr size_t kFittingOf[kBays] = {0, 0, 0, 4, 2, 1, 3, 0, 0, 0};
constexpr int kShips = static_cast<int>(Bay::Ships), kPractice = static_cast<int>(Bay::Practice);
const Fitting& fitting_of(int bay) { return kFittings[kFittingOf[bay]]; }

// A hatch for guns: each gun as one that aims for itself and as one that does not, then a row for each set of groups, which says what fires it.
constexpr int kGunRows = 2 * kArmsOfEach;
constexpr bool is_gun(int bay) { return bay >= 0 && bay < 2; }
int offers_of(int bay, const Purse& purse) { return is_gun(bay) ? kGunRows + kGunSets : is_hatch(bay) ? kArmsOfEach : bay == kPractice ? practice_many(purse) : 2; }
struct Choice { uint8_t which = 0; bool fixed = false; bool operator==(const Choice&) const = default; };
Choice own_of(const Arms& a, int slot) { return {arm_in(a, static_cast<size_t>(slot)), is_gun(slot) && a.guns[static_cast<size_t>(slot)].fixed}; }
Choice choice_of(int slot, int offer) { return is_gun(slot) ? Choice{static_cast<uint8_t>(offer / 2), offer % 2 == 1} : Choice{static_cast<uint8_t>(offer), false}; }
int offer_of(int slot, Choice c) { return is_gun(slot) ? 2 * c.which + (c.fixed ? 1 : 0) : c.which; }
void put(Arms& a, int slot, Choice c)
{
    arm_put(a, static_cast<size_t>(slot), c.which);
    if (is_gun(slot)) a.guns[static_cast<size_t>(slot)].fixed = c.fixed;
}
const char* fired_by(uint8_t groups, int set)
{
    const bool first = groups & group_bit(set, 0), second = groups & group_bit(set, 1);
    return first && second ? "both buttons" : first ? "left button" : second ? "right button" : "nothing";
}
// Which weapon this hatch is to show: the one he looks at, else his own.
Choice wanted(const Journey& j, int slot)
{
    const Workshop& w = j.workshop;
    return w.bay == slot && w.inside && !(is_gun(slot) && w.offer >= kGunRows) ? choice_of(slot, w.offer) : own_of(j.purse.arms, slot);
}

// What a weapon gives, so that three of them can be compared: names, words and lengths.
struct Measure { const char* name; std::string value; double much; };
std::vector<Measure> measures(const Tuning& t, int slot, Choice choice, const Purse& purse)
{
    Ship s;
    put(s.arms, slot, choice);
    const uint8_t which = choice.which;
    const ShipNumbers& ship = t.ships[static_cast<size_t>(ShipKind::Sparrow)];
    const double strong = is_gun(slot) ? static_cast<double>(gun_strength(t, s.arms.guns[static_cast<size_t>(slot)])) : 1, draws = choice.fixed ? static_cast<double>(t.fixed.draws) : 1;
    std::vector<Measure> out;
    if (slot == 0) {
        const LaserNumbers& n = light_of(t, s);
        const double whole = static_cast<double>(n.lasts) > 0 ? std::max(static_cast<double>(n.every), static_cast<double>(n.charge + n.lasts)) : 1, lit = static_cast<double>(n.lasts) > 0 ? static_cast<double>(n.lasts) : 1;
        const double each = static_cast<double>(ship.laser * n.strength) * lit * strong, second = each / whole;
        out = {{"Damage a second", std::format("{:.0f}", second), second}, {"In one hit", n.charge > 0 ? std::format("{:.0f}", each) : n.lasts > 0 ? std::format("{:.0f}", each) : "steady", n.lasts > 0 ? each : 0},
               {"On shields", std::format("{:.0f} %", 100 * static_cast<double>(n.on_shield)), static_cast<double>(n.on_shield)}, {"On hulls", std::format("{:.0f} %", 100 * static_cast<double>(n.on_hull)), static_cast<double>(n.on_hull)},
               {"Range", std::format("{:.0f} m", n.range), static_cast<double>(n.range)}, {"Until it is hot", std::format("{:.0f} s", static_cast<double>(n.hot_after) / draws), static_cast<double>(n.hot_after) / draws},
               {"Energy a second", std::format("{:.0f}", static_cast<double>(n.energy) * draws / whole), static_cast<double>(n.energy) * draws / whole}};
    } else if (slot == 1) {
        const GunNumbers& n = shells_of(t, s);
        const double each = static_cast<double>(ship.gun * n.strength * n.pieces) * strong, second = each / static_cast<double>(n.every);
        out = {{"Damage a second", std::format("{:.0f}", second), second}, {"In one shot", std::format("{:.0f}", each), each}, {"On shields", std::format("{:.0f} %", 100 * static_cast<double>(n.on_shield)), static_cast<double>(n.on_shield)},
               {"On hulls", std::format("{:.0f} %", 100 * static_cast<double>(n.on_hull)), static_cast<double>(n.on_hull)}, {"On engines, turrets", std::format("{:.0f} %", 100 * static_cast<double>(n.on_parts)), static_cast<double>(n.on_parts)},
               {"Speed of a shot", std::format("{:.0f} m/s", n.speed), std::sqrt(static_cast<double>(n.speed))}, {"Range", std::format("{:.0f} m", gun_reach(n)), std::sqrt(gun_reach(n))}};
    } else {
        const MissileNumbers& n = missile_of(t, s);
        const double each = static_cast<double>((which == Arms::Seekers ? n.fighter_points : n.points) * n.salvo), many = missiles_full(t, s, purse.racks), turns = static_cast<double>(which == Arms::Seekers ? n.fighter_turning : n.turning);
        out = {{"Damage of a salvo", std::format("{:.0f}", each), std::sqrt(each)}, {"Salvos on board", std::format("{:.0f}", many), many}, {"Time to lock", std::format("{:.1f} s", n.lock), 1 / static_cast<double>(n.lock)},
               {"Speed", std::format("{:.0f} m/s", n.speed), static_cast<double>(n.speed)}, {"Turns", std::format("{:.0f}° / s", turns), turns}, {"Fooled by flares", std::format("{:.0f} %", 100 * static_cast<double>(n.fighter_fooled)), static_cast<double>(n.fighter_fooled)}};
    }
    return out;
}

std::string effect_of(const Purse& p, int bay, int level)
{
    Purse q = p;
    q.*(fitting_of(bay).has) = level;
    switch (static_cast<Bay>(bay)) {
    case Bay::Engines: return level == 0 ? std::string("bursts as built") : std::format("bursts {:.1f} times as fast", burst_more(q));
    case Bay::Shields: return std::string(level == 0 ? "coils as built" : level == 1 ? "comes back half as fast again" : "comes back twice as fast");
    case Bay::Racks: return level == 0 ? std::string("racks as built") : std::format("{} seekers or {} salvo{} more", 2 * level, level, level > 1 ? "s" : "");
    case Bay::Tank: return std::format("{:.0f} t of fuel", tank_room(q));
    case Bay::Hold: return std::format("{:.0f} t of goods", hold_room(q));
    default: return {};
    }
}

}   // namespace

bool workshop_here(const Journey& j) { return j.docking.state == Docking::State::Docked && j.docking.dock == Docking::kPad; }

// book-begin: exchange
void workshop_step(Journey& j, WorkshopHand& hand)
{
    Workshop& w = j.workshop;
    const WorkshopHand wants = std::exchange(hand, {});
    if (!workshop_here(j)) return void(w = {});
    w.since += kStep, w.said = std::max(0.0, w.said - kStep);
    const auto goes = [&](Workshop::State to) { w.state = to, w.since = 0; };
    const auto says = [&](std::string words, bool good) { w.says = std::move(words), w.good = good, w.said = 4; };

    // Each hatch goes its own way: out if it is looked at and holds what is wanted, else in; and only when it is closed something else is put into it.
    bool changes = false;
    for (int slot = 0; slot < 3; ++slot) {
        float& out = w.out[static_cast<size_t>(slot)];
        const Choice holds = own_of(w.shown, slot), to = wanted(j, slot);
        const bool opens = w.state == Workshop::State::There && w.since > kComesDown && w.bay == slot && holds == to && !(w.exchanges > 0);
        out = std::clamp(out + static_cast<float>((opens ? kStep : -kStep) / kFolds), 0.0f, 1.0f);
        if (out > 0 || holds == to) continue;
        changes = true;
        if (w.exchanges <= 0) w.exchanges = kExchanges;
        else if ((w.exchanges -= kStep) <= 0) put(w.shown, slot, to), w.exchanges = 0;
    }
    if (!changes) w.exchanges = 0;                          // he has changed his mind while it was closed

    switch (w.state) {
    case Workshop::State::Away:
        if (wants.opens) w = {.shown = j.purse.arms}, goes(Workshop::State::Sinks);
        return;
    case Workshop::State::Sinks:
        if (w.since >= kSinks) goes(Workshop::State::There);
        return;
    case Workshop::State::Rises:
        if (w.since < kSinks) return;
        if (w.practice >= 0) return practice_begins(j, w.practice);
        if (std::exchange(w.boards, false) && docking_boards(j, true).empty()) w = {.since = 0};       // it gets light at the quay
        else goes(Workshop::State::Away);
        return;
    case Workshop::State::There: break;
    }
    if (w.since < kComesDown) return;
    if (wants.leaves || (wants.backs && !w.inside)) {
        w.inside = false, w.bay = kBays;                    // everything goes in before the lift moves
        return goes(Workshop::State::Rises);
    }
    const auto looks_into = [&] { w.inside = true, w.offer = is_hatch(w.bay) ? offer_of(w.bay, own_of(j.purse.arms, w.bay)) : w.bay == kShips ? 1 : w.bay == kPractice ? 0 : std::min(j.purse.*(fitting_of(w.bay).has), 1); };
    if (wants.bay >= 0 && wants.bay < kBays) {
        if (w.bay == wants.bay && !w.inside) looks_into();
        else w.bay = wants.bay, w.inside = false;
    }
    if (wants.backs) w.inside = false;
    if (wants.moves != 0) {
        if (w.inside) w.offer = std::clamp(w.offer + wants.moves, 0, offers_of(w.bay, j.purse) - 1);
        else w.bay = (w.bay + wants.moves % kBays + kBays) % kBays;
    }
    if (wants.enters && !w.inside) return looks_into();
    if (w.inside && wants.offer >= 0 && wants.offer < offers_of(w.bay, j.purse)) w.offer = wants.offer;
    if (!wants.takes) return;
    if (!w.inside) return looks_into();
    // book-end: exchange

    Purse& p = j.purse;
    if (is_hatch(w.bay)) {
        const auto slot = static_cast<size_t>(w.bay);
        if (is_gun(w.bay) && w.offer >= kGunRows) {              // left, right, both, nothing, and again
            uint8_t& groups = p.arms.guns[slot].groups;
            const int set = w.offer - kGunRows, now = groups >> (2 * set) & 3, next = now == 1 ? 2 : now == 2 ? 3 : now == 3 ? 0 : 1;
            groups = static_cast<uint8_t>((groups & ~(3 << (2 * set))) | next << (2 * set));
            const auto fires = [&](int of) { return std::ranges::any_of(p.arms.guns, [&](const GunFit& g) { return g.gun != Gun::None && (g.groups >> (2 * of) & 3); }); };
            says(next == 0 && !fires(set) ? std::format("Set {} fires nothing now.", set + 1) : std::format("Set {}: {}.", set + 1, fired_by(groups, set)), next != 0 || fires(set));
            if (Ship* me = world_find(j.fight.world, j.fight.player)) me->arms = p.arms;
            return;
        }
        const Choice c = choice_of(w.bay, w.offer);
        const uint8_t which = c.which;
        const double costs = arm_costs(p, slot, which, c.fixed);
        if (own_of(p.arms, w.bay) == c) return says("That one is in your ship.", true);
        if (p.credits < costs) return says("You cannot pay for that.", false);
        p.credits -= costs, put(p.arms, w.bay, c);
        says(std::format("{}: yours, and tested.", kArmsForSale[slot][which].name), true);
    } else if (w.bay == kPractice) {
        w.practice = w.offer, w.inside = false, w.bay = kBays;
        return goes(Workshop::State::Rises);
    } else if (w.bay == kShips) {
        if (w.offer == 0) return says("You are in it.", true);
        if (!p.corvette) {
            if (p.credits < kCorvetteDown) return says(std::format("They want {} at once.", thousands(kCorvetteDown)), false);
            p.credits -= kCorvetteDown, p.corvette = true, p.owes += kCorvetteCosts - kCorvetteDown, p.fuel_other = kCorvetteTank;
            return says("The Petrel is yours. She lies at the quay.", true);
        }
        if (hold_used(p) > kCorvetteHold) return says("Your hold is too full.", false);
        w.boards = true, w.inside = false, w.bay = kBays;
        return goes(Workshop::State::Rises);
    } else {
        const Fitting& f = fitting_of(w.bay);
        int& has = p.*(f.has);
        if (w.offer < has) return says("That is built in already.", true);
        if (w.offer > has) return says("One after the other: the first has to be in before the second.", false);
        if (p.credits < f.price[has]) return says("You cannot pay for that.", false);
        p.credits -= f.price[has], ++has;
        says(std::format("{}: built in.", f.name), true);
    }
    if (Ship* me = world_find(j.fight.world, j.fight.player)) me->arms = p.arms, me->missiles = missiles_full(j.fight.tuning, *me, p.racks), me->lock = 0;
}

glm::dvec3 workshop_place(const Workshop& w, const glm::dvec3& up)
{
    switch (w.state) {
    case Workshop::State::Away: return {};
    case Workshop::State::Sinks: return -7.0 * glm::smoothstep(0.0, kSinks, w.since) * up;
    case Workshop::State::There: return (-kBelow + 5.5 * (1 - glm::smoothstep(0.1, kComesDown, w.since))) * up;
    case Workshop::State::Rises: return (-kBelow + 5.5 * glm::smoothstep(0.35, kSinks + 0.3, w.since)) * up;
    }
    return {};
}
float workshop_dark(const Workshop& w)
{
    switch (w.state) {
    case Workshop::State::Away: return static_cast<float>(1 - glm::smoothstep(0.0, 0.8, w.since));
    case Workshop::State::Sinks: return static_cast<float>(glm::smoothstep(0.8, kSinks - 0.1, w.since));
    case Workshop::State::There: return static_cast<float>(1 - glm::smoothstep(0.1, 1.2, w.since));
    case Workshop::State::Rises: return static_cast<float>(glm::smoothstep(0.9, kSinks - 0.1, w.since));
    }
    return 0;
}

WorkshopSeen workshop_seen(const Journey& j)
{
    WorkshopSeen seen;
    const Workshop& w = j.workshop;
    const Purse& p = j.purse;
    for (int bay = 0; bay < kBays; ++bay) {
        if (bay == kShips) {
            seen.places.push_back({.title = kBayNames[bay], .sub = p.corvette ? "your corvette lies at the quay" : "a corvette is for sale", .value = p.owes > 0 ? "-" + thousands(p.owes) : ""});
            continue;
        }
        if (bay == kPractice) {
            seen.places.push_back({.title = kBayNames[bay], .sub = "your ship as it is, for nothing"});
            continue;
        }
        const bool hatch = is_hatch(bay);
        seen.places.push_back({.title = kBayNames[bay], .sub = hatch ? std::string(kArmsForSale[bay][arm_in(p.arms, static_cast<size_t>(bay))].name) + (own_of(p.arms, bay).fixed ? ", fixed" : "") : effect_of(p, bay, p.*(fitting_of(bay).has)), .value = hatch ? "" : std::format("{} of 2", p.*(fitting_of(bay).has))});
    }
    if (w.bay < 0 || w.bay >= kBays) return seen;
    if (is_hatch(w.bay)) {
        const auto slot = static_cast<size_t>(w.bay);
        const Choice own = own_of(p.arms, w.bay), looks = wanted(j, w.bay);
        const bool groups = is_gun(w.bay) && w.inside && w.offer >= kGunRows;
        for (int offer = 0; offer < (is_gun(w.bay) ? kGunRows : kArmsOfEach); ++offer) {
            const Choice c = choice_of(w.bay, offer);
            const double costs = arm_costs(p, slot, c.which, c.fixed);
            const bool his = c == own;
            const char* how = !is_gun(w.bay) ? kArmsForSale[slot][c.which].how : c.fixed ? "fixed: stronger, but you aim" : "gimballed: aims for you";
            seen.offers.push_back({.title = kArmsForSale[slot][c.which].name, .sub = his ? "in your ship" : how, .value = his ? "" : std::abs(costs) < 1 ? "free" : (costs < 0 ? "+" : "") + thousands(std::abs(costs)), .his = his, .dear = p.credits < costs});
        }
        for (int set = 0; is_gun(w.bay) && set < kGunSets; ++set) seen.offers.push_back({.title = std::format("Set {}", set + 1), .sub = "fired by", .value = fired_by(p.arms.guns[slot].groups, set)});
        if (groups) {
            seen.kind = "TRIGGERS", seen.title = std::format("Set {}", w.offer - kGunRows + 1), seen.how = "U takes the next set while you fly.";
            seen.text = "Which button fires this gun as long as you have this set in hand. Guns that fire together empty the store together.";
            seen.button = "Change it";
            return seen;
        }
        const ArmForSale& arm = kArmsForSale[slot][looks.which];
        seen.kind = "WEAPON", seen.title = arm.name, seen.text = arm.does, seen.how = arm.how;
        if (!(looks == own)) seen.button = seen.offers[static_cast<size_t>(offer_of(w.bay, looks))].dear ? "" : "Build it in";
        const std::vector<Measure> now = measures(j.fight.tuning, w.bay, own, p), then = measures(j.fight.tuning, w.bay, looks, p);
        for (size_t i = 0; i < now.size(); ++i) {
            double most = 1e-9;
            for (int offer = 0; offer < (is_gun(w.bay) ? kGunRows : kArmsOfEach); ++offer) most = std::max(most, measures(j.fight.tuning, w.bay, choice_of(w.bay, offer), p)[i].much);
            seen.bars.push_back({now[i].name, then[i].value, static_cast<float>(now[i].much / most), static_cast<float>(then[i].much / most)});
        }
        return seen;
    }
    if (w.bay == kShips) {
        const bool hers = !w.inside || w.offer == 1;
        seen.offers.push_back({.title = "Sparrow", .sub = "your fighter, up there on the pad", .his = true});
        seen.offers.push_back({.title = "Petrel", .sub = p.corvette ? "yours, at the quay" : std::format("{} now, the rest from your jobs", thousands(kCorvetteDown)), .value = p.corvette ? "" : thousands(kCorvetteCosts), .his = p.corvette, .dear = !p.corvette && p.credits < kCorvetteDown});
        seen.kind = hers ? "CORVETTE" : "FIGHTER", seen.title = hers ? "Petrel" : "Sparrow", seen.how = hers ? "Lay her so that all guns see him." : "You are the gun.";
        seen.text = !hers ? "Quick, small, and at home in every harbour and every cave."
                  : p.owes > 0 ? std::format("A hundred and fifty metres, six turrets, one long gun in the bow. You still owe {} for her; a quarter of what a job pays goes there.", thousands(p.owes))
                               : "A hundred and fifty metres. Six turrets with people in them, who take whom you choose, and one long gun in the bow. She fits into no harbour and through no cave. A quarter of what a job pays goes off the rest of her price.";
        if (w.inside && hers) seen.button = p.corvette ? "Go aboard" : p.credits >= kCorvetteDown ? "Buy her" : "";
        const ShipNumbers &a = j.fight.tuning.ships[static_cast<size_t>(ShipKind::Sparrow)], &b = j.fight.tuning.ships[static_cast<size_t>(ShipKind::Petrel)];
        const auto bar = [&](const char* name, const char* unit, double tern, double petrel) { seen.bars.push_back({name, thousands(hers ? petrel : tern) + unit, static_cast<float>(std::sqrt(tern / std::max(tern, petrel))), static_cast<float>(std::sqrt((hers ? petrel : tern) / std::max(tern, petrel)))}); };
        bar("Shield", "", static_cast<double>(a.shield), static_cast<double>(b.shield)), bar("Hull", "", static_cast<double>(a.hull), static_cast<double>(b.hull));
        bar("Turns", "° / s", static_cast<double>(a.turning), static_cast<double>(b.turning)), bar("Speed", " m/s", static_cast<double>(a.boost), static_cast<double>(b.boost));
        bar("Burst", " m/s", static_cast<double>(a.burst * burst_more(p)), static_cast<double>(b.burst)), bar("Hold", " t", hold_room(p), kCorvetteHold), bar("Fuel", " t", tank_room(p), kCorvetteTank);
        return seen;
    }
    if (w.bay == kPractice) {
        for (int which = 0; which < practice_many(p); ++which) seen.offers.push_back({.title = practice_foes(which).name, .sub = practice_foes(which).who});
        const PracticeFoes& foes = practice_foes(w.inside ? w.offer : 0);
        seen.kind = "PRACTICE", seen.title = w.inside ? foes.name : kBayNames[kPractice], seen.how = "Nothing in it is real, but the way they fly.";
        seen.text = "Out among the rocks, with the ship as it stands here, against raiders of your choice. It costs nothing, nothing is lost, and no time passes.";
        if (w.inside) seen.button = "Fight";
        if (w.inside && w.offer == kTheNight) {
            seen.kind = "THE FIRST NIGHT", seen.how = "What everybody here still talks about.";
            seen.text = "You were with the Watch then, on patrol beside the Meridian. It takes about ten minutes, and nothing in your present life changes by it.";
            seen.button = "Remember it";
            seen.bars.push_back({"Your ship", "Harrier", 0, 1});
            return seen;
        }
        const char* kGood[] = {"beginners", "experienced", "the best there are"};
        const ShipNumbers& mine = j.fight.tuning.ships[static_cast<size_t>(ShipKind::Sparrow)];
        double theirs = 0;
        for (const ShipKind k : foes.ships) theirs += static_cast<double>(j.fight.tuning.ships[static_cast<size_t>(k)].shield + j.fight.tuning.ships[static_cast<size_t>(k)].hull);
        const double own = static_cast<double>(mine.shield + mine.hull), most = std::max(theirs, own);
        seen.bars.push_back({"Pilots", kGood[static_cast<size_t>(foes.rank)], 0, kFliesBy[static_cast<size_t>(foes.rank)]});
        seen.bars.push_back({"Shields and hulls", thousands(theirs), static_cast<float>(own / most), static_cast<float>(theirs / most)});
        return seen;
    }
    const Fitting& f = fitting_of(w.bay);
    const int has = p.*(f.has);
    for (int level = 0; level < 2; ++level)
        seen.offers.push_back({.title = std::format("{} {}", f.name, level == 0 ? "I" : "II"), .sub = level < has ? "built in" : effect_of(p, w.bay, level + 1), .value = level < has ? "" : thousands(f.price[level]), .his = level < has, .dear = p.credits < f.price[level]});
    seen.kind = "SUBSYSTEM", seen.title = f.name, seen.text = f.does, seen.how = effect_of(p, w.bay, w.inside ? std::max(has, w.offer + 1) : has);
    if (w.inside && w.offer == has && !seen.offers[static_cast<size_t>(w.offer)].dear) seen.button = "Build it in";
    seen.bars.push_back({"Built in", std::format("{} of 2", w.inside ? std::max(has, w.offer + 1) : has), static_cast<float>(has) / 2, static_cast<float>(w.inside ? std::max(has, w.offer + 1) : has) / 2});
    return seen;
}
