#include "game/life/workshop.h"

#include "game/journey.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <utility>

namespace {

// Which of kFittings belongs to a place that is no hatch.
constexpr size_t kFittingOf[kBays] = {0, 0, 0, 4, 2, 1, 3, 0, 0, 0, 0};
constexpr int kShips = static_cast<int>(Bay::Ships), kPractice = static_cast<int>(Bay::Practice), kTriggers = static_cast<int>(Bay::Triggers);
const Fitting& fitting_of(int bay) { return kFittings[kFittingOf[bay]]; }

constexpr size_t kInRows[kOwnShips] = {kFirstShip, 0, 1, 2, 3, 4};           // what one begins with stands on top
bool listed(const Purse& p, size_t which) { return kOwn[which].price > 0 || owns(p, which); }
int ship_rows(const Purse& p) { int all = 1; for (size_t i = 0; i < kOwnShips; ++i) all += listed(p, i); return all; }
constexpr bool is_gun(int bay) { return bay >= 0 && bay < 2; }
int offers_of(int bay, const Purse& purse) { return is_hatch(bay) ? built_in(purse.arms, static_cast<size_t>(bay)) ? 1 : kArmsOfEach : bay == kTriggers ? 2 * kGunSets : bay == kPractice ? practice_many(purse) : bay == kShips ? ship_rows(purse) : 2; }
constexpr int kThePetrel = static_cast<int>(kOwnShips);     // in place of a number in kOwn
int row_of(const Purse& p, size_t which)
{
    int row = 0;
    while (ship_in_row(p, row) != which) ++row;
    return row;
}
struct Choice { uint8_t which = 0; bool fixed = false; bool operator==(const Choice&) const = default; };
Choice own_of(const Arms& a, int slot) { return {arm_in(a, static_cast<size_t>(slot)), is_gun(slot) && a.guns[static_cast<size_t>(slot)].fixed}; }
// Which choice a row stands for. What is built in has one row, and that is his.
Choice choice_of(const Arms& own, int slot, int offer, bool by_hand) { return built_in(own, static_cast<size_t>(slot)) ? own_of(own, slot) : Choice{static_cast<uint8_t>(offer), is_gun(slot) && by_hand}; }
void put(Arms& a, int slot, Choice c)
{
    if (built_in(a, static_cast<size_t>(slot))) return;
    arm_put(a, static_cast<size_t>(slot), c.which);
    if (is_gun(slot)) a.guns[static_cast<size_t>(slot)].fixed = c.fixed;
    arms_pair(a);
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
    return w.bay == slot && w.inside ? choice_of(j.purse.arms, slot, w.offer, w.by_hand) : own_of(j.purse.arms, slot);
}

// What a weapon gives, so that three of them can be compared: names, words and lengths.
struct Measure { const char* name; std::string value; double much; int good = 1; };        // much: 0 if it cannot be compared; good: -1 if less of it is better
std::vector<Measure> measures(const Tuning& t, int slot, Choice choice, const Purse& purse)
{
    Ship s;
    s.kind = kOwn[purse.fighter].kind, s.arms = purse.arms;
    put(s.arms, slot, choice);
    const uint8_t which = choice.which;
    const ShipNumbers& ship = t.ships[static_cast<size_t>(s.kind)];
    const double strong = (is_gun(slot) && paired(s.arms, static_cast<size_t>(slot)) ? 2 : 1) * (is_gun(slot) ? static_cast<double>(gun_strength(t, s.arms.guns[static_cast<size_t>(slot)])) : 1), draws = choice.fixed ? static_cast<double>(t.fixed.draws) : 1;
    const double rarer = is_gun(slot) ? std::pow(static_cast<double>(t.size.slower), s.arms.guns[static_cast<size_t>(slot)].size) : 1;      // a large gun shoots less often, and so much harder
    std::vector<Measure> out;
    if (slot == 0) {
        const LaserNumbers& n = light_of(t, s);
        const double whole = static_cast<double>(n.lasts) > 0 ? std::max(static_cast<double>(n.every), static_cast<double>(n.charge + n.lasts)) : 1, lit = static_cast<double>(n.lasts) > 0 ? static_cast<double>(n.lasts) : 1;
        const double each = static_cast<double>(ship.laser * n.strength) * lit * strong, second = each / whole;
        out = {{"Damage a second", std::format("{:.0f}", second), second}, {"In one hit", n.lasts > 0 ? std::format("{:.0f}", rarer * each / (paired(s.arms) ? 2 : 1)) : "steady", n.lasts > 0 ? rarer * each : 0},
               {"On shields", std::format("{:.0f} %", 100 * static_cast<double>(n.on_shield)), static_cast<double>(n.on_shield)}, {"On hulls", std::format("{:.0f} %", 100 * static_cast<double>(n.on_hull)), static_cast<double>(n.on_hull)},
               {"Range", thousands(n.range) + " m", static_cast<double>(n.range)}, {"Until it is hot", std::format("{:.0f} s", static_cast<double>(n.hot_after) / draws), static_cast<double>(n.hot_after) / draws},
               {"Energy a second", std::format("{:.0f}", static_cast<double>(n.energy) * draws / whole), static_cast<double>(n.energy) * draws / whole, -1}};
    } else if (slot == 1) {
        const GunNumbers& n = shells_of(t, s);
        const double each = static_cast<double>(ship.gun * n.strength * n.pieces) * strong, second = each / static_cast<double>(n.every);
        out = {{"Damage a second", std::format("{:.0f}", second), second}, {"In one shot", std::format("{:.0f}", rarer * each / (paired(s.arms, 1) ? 2 : 1)), rarer * each}, {"On shields", std::format("{:.0f} %", 100 * static_cast<double>(n.on_shield)), static_cast<double>(n.on_shield)},
               {"On hulls", std::format("{:.0f} %", 100 * static_cast<double>(n.on_hull)), static_cast<double>(n.on_hull)}, {"On engines, turrets", std::format("{:.0f} %", 100 * static_cast<double>(n.on_parts)), static_cast<double>(n.on_parts)},
               {"Speed of a shot", thousands(n.speed) + " m/s", static_cast<double>(n.speed)}, {"Range", thousands(gun_reach(n)) + " m", gun_reach(n)}};
    } else {
        const MissileNumbers& n = missile_of(t, s);
        const double each = static_cast<double>((which == Arms::Seekers ? n.fighter_points : n.points) * n.salvo), many = missiles_full(t, s, purse.racks), turns = static_cast<double>(which == Arms::Seekers ? n.fighter_turning : n.turning);
        out = {{"Damage of a salvo", std::format("{:.0f}", each), each}, {"Salvos on board", std::format("{:.0f}", many), many}, {"Time to lock", std::format("{:.1f} s", n.lock), static_cast<double>(n.lock), -1},
               {"Speed", std::format("{:.0f} m/s", n.speed), static_cast<double>(n.speed)}, {"Turns", std::format("{:.0f}° / s", turns), turns}, {"Fooled by flares", std::format("{:.0f} %", 100 * static_cast<double>(n.fighter_fooled)), static_cast<double>(n.fighter_fooled), -1}};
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

bool has_bay(const Purse& p, int bay) { return has_racks(kOwn[p.fighter].kind) || (bay != static_cast<int>(Bay::Missiles) && bay != static_cast<int>(Bay::Racks)); }
size_t ship_in_row(const Purse& p, int row)
{
    for (const size_t which : kInRows) if (listed(p, which) && row-- == 0) return which;
    return kOwnShips;
}

bool workshop_here(const Journey& j) { return j.docking.state == Docking::State::Docked && j.docking.dock == Docking::kPad; }

// book-begin: exchange
void workshop_step(Journey& j, WorkshopHand& hand)
{
    Workshop& w = j.workshop;
    WorkshopHand wants = std::exchange(hand, {});
    if (wants.bay >= 0 && !has_bay(j.purse, wants.bay)) wants.bay = -1;
    if (!workshop_here(j)) return void(w = {});
    w.since += kStep, w.said = std::max(0.0, w.said - kStep);
    const size_t row = w.bay == kShips && w.inside ? ship_in_row(j.purse, w.offer) : kOwnShips;
    w.ship = kOwn[row < kOwnShips ? row : j.purse.fighter].kind;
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
        if (wants.opens) w = {.card = w.card, .shown = j.purse.arms}, goes(Workshop::State::Sinks);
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
    if (wants.leaves || (wants.backs && room_of(w.bay) == ShopRoom::Home)) {
        w.inside = false, w.bay = kBays;                    // everything goes in before the lift moves
        return goes(Workshop::State::Rises);
    }
    const auto looks_into = [&] {
        const bool hatch = is_hatch(w.bay);
        const Choice own = hatch ? own_of(j.purse.arms, w.bay) : Choice{};
        w.inside = true, w.by_hand = own.fixed, w.offer = hatch ? built_in(j.purse.arms, static_cast<size_t>(w.bay)) ? 0 : own.which : w.bay == kShips ? row_of(j.purse, j.purse.fighter) : w.bay == kPractice || w.bay == kTriggers ? 0 : std::min(j.purse.*(fitting_of(w.bay).has), 1);
    };
    // Ships and training have one list each: there nobody has to choose a place first.
    const auto goes_to = [&](int bay) {
        w.bay = bay, w.inside = false;
        if (room_of(bay) == ShopRoom::Ships || room_of(bay) == ShopRoom::Training) looks_into();
    };
    if (wants.bay >= 0 && wants.bay < kBays) {
        if (w.bay == wants.bay && !w.inside) looks_into();
        else if (w.bay != wants.bay || room_of(w.bay) == ShopRoom::Fit) goes_to(wants.bay);
    } else if (room_of(w.bay) == ShopRoom::Home) {
        constexpr int kRooms[] = {static_cast<int>(Bay::Laser), kShips, kPractice};
        if (wants.card >= 0 && wants.card < 3) w.card = wants.card;
        else w.card = ((w.card + wants.moves) % 3 + 3) % 3;
        if (wants.enters || wants.takes || wants.card >= 0) goes_to(kRooms[w.card]);
        return;
    }
    if (wants.backs) {
        if (w.inside && room_of(w.bay) == ShopRoom::Fit) w.inside = false;
        else w.bay = kBays, w.inside = false;
        return;
    }
    if (wants.moves != 0) {
        if (w.inside) w.offer = std::clamp(w.offer + wants.moves, 0, offers_of(w.bay, j.purse) - 1);
        else {
            const int many = static_cast<int>(std::size(kFitted)), at = static_cast<int>(std::ranges::find(kFitted, static_cast<Bay>(w.bay)) - std::begin(kFitted));
            int to = ((at + wants.moves) % many + many) % many;
            while (!has_bay(j.purse, static_cast<int>(kFitted[to]))) to = ((to + (wants.moves > 0 ? 1 : -1)) % many + many) % many;
            w.bay = static_cast<int>(kFitted[to]);
        }
    }
    if (wants.turns && is_gun(w.bay) && !built_in(j.purse.arms, static_cast<size_t>(w.bay))) {
        if (!w.inside) looks_into();
        w.by_hand = !w.by_hand;
        return;
    }
    if (wants.enters && !w.inside) return looks_into();
    if (wants.offer >= 0 && wants.offer < offers_of(w.bay, j.purse)) {
        if (!w.inside) looks_into();
        w.offer = wants.offer;
    }
    if (!wants.takes) return;
    if (!w.inside) return looks_into();
    // book-end: exchange

    Purse& p = j.purse;
    if (w.bay == kTriggers) {                               // left, right, both, nothing, and again
        const int set = w.offer / 2;
        uint8_t& groups = p.arms.guns[static_cast<size_t>(w.offer % 2)].groups;
        const int now = groups >> (2 * set) & 3, next = now == 1 ? 2 : now == 2 ? 3 : now == 3 ? 0 : 1;
        groups = static_cast<uint8_t>((groups & ~(3 << (2 * set))) | next << (2 * set)), arms_pair(p.arms);
        const bool fires = std::ranges::any_of(p.arms.guns, [&](const GunFit& g) { return g.gun != Gun::None && (g.groups >> (2 * set) & 3); });
        says(fires ? std::format("Set {}, {}: {}.", set + 1, w.offer % 2 ? "gun" : "laser", fired_by(groups, set)) : std::format("Set {} fires nothing now.", set + 1), fires);
        if (Ship* me = world_find(j.fight.world, j.fight.player)) me->arms = p.arms;
        return;
    }
    if (is_hatch(w.bay)) {
        const auto slot = static_cast<size_t>(w.bay);
        const Choice c = choice_of(p.arms, w.bay, w.offer, w.by_hand);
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
        if (const size_t which = ship_in_row(p, w.offer); which < kOwnShips) {
            const OwnShip& ship = kOwn[which];
            if (which == p.fighter) return says("You are in it.", true);
            if (!owns(p, which)) {
                if (p.credits < ship.price) return says(std::format("You need {} more.", thousands(ship.price - p.credits)), false);
                p.credits -= ship.price, p.parked[which] = {.his = true, .arms = arms_built(ship.kind)};
                return says(std::format("The {} is yours.", ship.name), true);
            }
            if (const std::string no = docking_takes(j, which); !no.empty()) return says(no, false);
            w.shown = p.arms, w.out = {}, w.exchanges = 0;
            return says(std::format("You fly the {} now. The other one stays here.", ship.name), true);
        }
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

// How much more or less that is than his own, for people: "53 % more", "3 times as much".
std::string against(double own, double then)
{
    if (!(own > 0) || !(then > 0)) return {};
    const double times = then / own;
    if (std::abs(times - 1) < 0.02) return "the same";
    if (times >= 2) return times < 9.5 ? std::format("{:.1f} times", times) : std::format("{:.0f} times", times);
    return std::format("{:.0f} % {}", 100 * std::abs(times - 1), times > 1 ? "more" : "less");
}

static float share_of(double own, double then) { return own > 0 && then > 0 ? static_cast<float>(std::min(std::abs(then / own - 1), 1.0)) : 0.0f; }
static std::string lacks(double credits) { return std::format("You need {} more", thousands(std::ceil(credits))); }
static std::string yours(std::string name) { return name[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(name[0]))), "your " + name; }

// The names of his ships, or that there are others.
std::string ships_of(const Purse& p)
{
    std::string all;
    int many = 0;
    for (const size_t i : kInRows) if (owns(p, i)) all += (many++ ? ", " : "") + std::string(kOwn[i].name);
    if (p.corvette) all += ", Petrel", ++many;
    return many > 1 ? all : "buy a second one";
}

WorkshopSeen workshop_seen(const Journey& j)
{
    WorkshopSeen seen;
    const Workshop& w = j.workshop;
    const Purse& p = j.purse;
    if (room_of(w.bay) == ShopRoom::Home) {
        seen.cards = {{"Workshop", "weapons, upgrades"}, {"Your ships", ships_of(p)}, {"Training", "free, no risk"}};
        return seen;
    }
    seen.ship = kOwn[p.fighter].name;
    if (room_of(w.bay) == ShopRoom::Fit) {
        const ShipNumbers& n = j.fight.tuning.ships[static_cast<size_t>(kOwn[p.fighter].kind)];
        seen.whole = {{"Shield", thousands(static_cast<double>(n.shield)), ""}, {"Hull", thousands(static_cast<double>(n.hull)), ""}, {"Turns", std::format("{:.0f}°", n.turning), "a second"}, {"Top speed", thousands(static_cast<double>(n.boost)), "m/s"}};
        for (const Bay b : kFitted) {
            const int bay = static_cast<int>(b);
            if (!has_bay(p, bay)) continue;
            WorkshopRow row{.title = kBayNames[bay], .group = b == Bay::Laser ? "Weapons" : b == Bay::Engines ? "Upgrades" : b == Bay::Triggers ? "Controls" : "", .bay = bay};
            if (is_hatch(bay)) row.sub = arm_sold(p.arms, static_cast<size_t>(bay), arm_in(p.arms, static_cast<size_t>(bay))).name + std::string(is_gun(bay) && paired(p.arms, static_cast<size_t>(bay)) ? ", left and right" : "");
            if (is_gun(bay)) row.size = p.arms.guns[static_cast<size_t>(bay)].size + 1;
            else if (b == Bay::Triggers) row.sub = "which button fires what";
            else row.level = p.*(fitting_of(bay).has), row.of = 2;
            seen.places.push_back(std::move(row));
        }
    }
    if (is_hatch(w.bay)) {
        const auto slot = static_cast<size_t>(w.bay);
        const Choice own = own_of(p.arms, w.bay), looks = wanted(j, w.bay);
        seen.aims = is_gun(w.bay) && !built_in(p.arms, slot), seen.by_hand = looks.fixed;
        for (int offer = 0; offer < offers_of(w.bay, p); ++offer) {
            const Choice c = choice_of(p.arms, w.bay, offer, looks.fixed);
            const double costs = arm_costs(p, slot, c.which, c.fixed);
            const bool his = c == own;
            seen.offers.push_back({.title = arm_sold(p.arms, slot, c.which).name, .sub = arm_sold(p.arms, slot, c.which).how, .value = built_in(p.arms, slot) ? "built in" : his ? "yours" : std::abs(costs) < 1 ? "free" : (costs < 0 ? "+" : "") + thousands(std::abs(costs)), .his = his, .dear = p.credits < costs});
        }
        const ArmForSale& arm = arm_sold(p.arms, slot, looks.which);
        seen.kind = "Weapon", seen.title = arm.name, seen.text = arm.does, seen.how = arm.how;
        const WorkshopRow& row = seen.offers[built_in(p.arms, slot) ? 0 : looks.which];
        if (!(looks == own) && !row.dear) seen.button = row.value == "free" ? "Swap it" : row.value[0] == '+' ? std::format("Swap, get {}", row.value.substr(1)) : std::format("Buy for {}", row.value);
        else if (w.inside) seen.needs = looks == own ? "In your ship" : lacks(arm_costs(p, slot, looks.which, looks.fixed) - p.credits);
        if (!(looks == own)) seen.than = yours(arm_sold(p.arms, slot, own.which).name);
        const std::vector<Measure> now = measures(j.fight.tuning, w.bay, own, p), then = measures(j.fight.tuning, w.bay, looks, p);
        for (size_t i = 0; i < now.size(); ++i) {
            const double a = now[i].much, b = then[i].much;
            WorkshopBar bar{now[i].name, then[i].value};
            if (!(looks == own)) bar.says = against(a, b), bar.by = share_of(a, b), bar.better = std::abs(b / std::max(a, 1e-9) - 1) < 0.02 || a <= 0 || b <= 0 ? 0 : (b > a) == (now[i].good > 0) ? 1 : -1;
            seen.bars.push_back(std::move(bar));
        }
        return seen;
    }
    if (w.bay == kTriggers) {
        for (int set = 0; set < kGunSets; ++set)
            for (size_t slot = 0; slot < 2; ++slot)
                seen.offers.push_back({.title = arm_sold(p.arms, slot, arm_in(p.arms, slot)).name, .value = fired_by(p.arms.guns[slot].groups, set), .group = slot == 0 ? std::format("Set {}", set + 1) : "", .buttons = static_cast<uint8_t>(p.arms.guns[slot].groups >> (2 * set) & 3)});
        seen.kind = "Controls", seen.title = "Triggers", seen.how = "U takes the next set while you fly.";
        seen.text = "Which mouse button fires which weapon. With three sets you can switch in a fight: both together, or each by itself. Weapons that fire together empty the store together.";
        seen.button = w.inside ? "Change it" : "";
        return seen;
    }
    if (w.bay == kShips) {
        const auto now = static_cast<int>(p.fighter);
        const int looks = w.inside ? static_cast<int>(ship_in_row(p, w.offer)) : now;
        for (const size_t i : kInRows) {
            if (!listed(p, i)) continue;
            const bool his = owns(p, i);
            seen.offers.push_back({.title = kOwn[i].name, .sub = i == p.fighter ? "you fly it" : his ? "it waits here" : kOwn[i].ability[0] ? std::format("B: {}", kOwn[i].does) : "", .value = his ? "yours" : thousands(kOwn[i].price), .his = his, .dear = !his && p.credits < kOwn[i].price, .group = seen.offers.empty() ? "Fighters" : ""});
        }
        seen.offers.push_back({.title = "Petrel", .sub = p.corvette ? "at the quay" : std::format("{} now, the rest from your jobs", thousands(kCorvetteDown)), .value = p.corvette ? "yours" : thousands(kCorvetteCosts), .his = p.corvette, .dear = !p.corvette && p.credits < kCorvetteDown, .group = "Corvette"});
        const bool hers = looks == kThePetrel;
        const OwnShip& ship = kOwn[hers ? 0 : static_cast<size_t>(looks)];
        if (hers) {
            seen.kind = "Corvette", seen.title = "Petrel", seen.how = "A small warship: slow to turn, hard to kill.";
            seen.text = p.owes > 0 && p.corvette ? std::format("150 metres long. Six turrets shoot at whatever you target, and you fire one long gun in the bow. You still owe {} for her; a quarter of what a job pays goes there.", thousands(p.owes))
                                                 : "150 metres long. Six turrets shoot at whatever you target, and you fire one long gun in the bow. Too large for harbours and caves. A quarter of what each job pays goes off the rest of her price.";
            if (w.inside) seen.button = p.corvette ? "Go aboard" : p.credits >= kCorvetteDown ? std::format("Buy, {} now", thousands(kCorvetteDown)) : "";
            if (w.inside && seen.button.empty()) seen.needs = lacks(kCorvetteDown - p.credits);
        } else {
            const auto which = static_cast<size_t>(looks);
            seen.kind = ship.what, seen.title = ship.name, seen.how = ship.how, seen.text = ship.text, seen.ability = ship.does, seen.does = ship.ability;
            if (w.inside && looks != now) seen.button = owns(p, which) ? "Fly this one" : p.credits >= ship.price ? std::format("Buy for {}", thousands(ship.price)) : "";
            if (w.inside && !owns(p, which) && p.credits < ship.price) seen.needs = lacks(ship.price - p.credits), seen.advice = "You can try it in Training first.";
            if (w.inside && looks == now) seen.needs = "You fly this one";
        }
        // Against the one that he flies.
        if (looks != now) seen.than = std::format("your {}", kOwn[p.fighter].name);
        const auto numbers = [&](int which) -> const ShipNumbers& { return j.fight.tuning.ships[static_cast<size_t>(which == kThePetrel ? ShipKind::Petrel : kOwn[static_cast<size_t>(which)].kind)]; };
        const ShipNumbers &a = numbers(now), &b = numbers(looks);
        const auto bar = [&](const char* name, const char* unit, double own, double its) {
            WorkshopBar one{name, thousands(its) + unit};
            if (looks != now) one.says = against(own, its), one.by = share_of(own, its), one.better = std::abs(its / std::max(own, 1e-9) - 1) < 0.02 ? 0 : its > own ? 1 : -1;
            seen.bars.push_back(std::move(one));
        };
        const auto strikes = [&](int which) {               // both weapons together, points a second
            const auto i = static_cast<size_t>(which);
            Purse q = p;
            if (i != p.fighter && !owns(q, i)) q.parked[i].arms = arms_built(kOwn[i].kind);
            fighter_takes(q, i);
            double all = 0;
            for (const int slot : {0, 1}) all += measures(j.fight.tuning, slot, own_of(q.arms, slot), q)[0].much;
            return all;
        };
        if (!hers) bar("Damage a second", "", strikes(now), strikes(looks));
        bar("Shield", "", static_cast<double>(a.shield), static_cast<double>(b.shield)), bar("Hull", "", static_cast<double>(a.hull), static_cast<double>(b.hull));
        bar("Turns", "° / s", static_cast<double>(a.turning), static_cast<double>(b.turning)), bar("Speed", " m/s", static_cast<double>(a.boost), static_cast<double>(b.boost));
        bar("Hold", " t", hold_room(p), hers ? kCorvetteHold : hold_of(p, static_cast<size_t>(looks)));
        return seen;
    }
    if (w.bay == kPractice) {
        for (int which = 0; which < practice_many(p); ++which) seen.offers.push_back({.title = practice_foes(which).name, .sub = practice_foes(which).who, .group = which == 0 ? "Fights" : which == kTheNight ? "Story" : which == kTheNight + 1 ? "Try another ship" : which == kTheNight + 6 ? "In your Petrel" : "", .level = practice_foes(which).hard, .of = practice_foes(which).hard > 0 ? 5 : 0});
        const PracticeFoes& foes = practice_foes(w.inside ? w.offer : 0);
        seen.kind = capital(foes.in) ? "In your Petrel" : foes.in != ShipKind::Fighter ? "Try another ship" : "Against raiders", seen.title = w.inside ? foes.name : kBayNames[kPractice], seen.how = "It costs nothing, and nothing can be lost.";
        seen.text = std::format("{}. You fight {}.", foes.who, capital(foes.in) ? std::string("with your Petrel") : foes.in != ShipKind::Fighter ? std::format("in a {}, whether you own one or not", foes.name) : "with the ship that stands here");
        if (w.inside) seen.button = "Fight";
        if (w.inside && w.offer == kTheNight) {
            seen.kind = "Story", seen.how = "What everybody here still talks about.";
            seen.text = "You were with the Watch then, on patrol beside the Meridian. It takes about ten minutes, and nothing in your present life changes by it.";
            seen.button = "Remember it";
            seen.bars.push_back({"Your ship", "Harrier"});
            return seen;
        }
        const char* kGood[] = {"beginners", "experienced", "the best there are"};
        const ShipNumbers& mine = j.fight.tuning.ships[static_cast<size_t>(foes.in != ShipKind::Fighter ? foes.in : flown_kind(p))];
        double theirs = 0;
        for (const ShipKind k : foes.ships) theirs += static_cast<double>(j.fight.tuning.ships[static_cast<size_t>(k)].shield + j.fight.tuning.ships[static_cast<size_t>(k)].hull);
        seen.bars = {{"Pilots", kGood[static_cast<size_t>(foes.rank)]}, {"Your shield and hull", thousands(static_cast<double>(mine.shield + mine.hull))}, {"All of theirs", thousands(theirs)}};
        return seen;
    }
    const Fitting& f = fitting_of(w.bay);
    const int has = p.*(f.has);
    for (int level = 0; level < 2; ++level)
        seen.offers.push_back({.title = std::format("{} {}", f.name, level == 0 ? "I" : "II"), .sub = level < has ? "built in" : effect_of(p, w.bay, level + 1), .value = level < has ? "" : thousands(f.price[level]), .his = level < has, .dear = p.credits < f.price[level]});
    seen.kind = "Upgrade", seen.title = f.name, seen.text = f.does, seen.how = effect_of(p, w.bay, w.inside ? w.offer + 1 : has);
    if (w.inside && w.offer == has && !seen.offers[static_cast<size_t>(w.offer)].dear) seen.button = std::format("Buy for {}", thousands(f.price[has]));
    else if (w.inside) seen.needs = w.offer < has ? "In your ship" : w.offer > has ? "Step I has to be in first" : lacks(f.price[has] - p.credits);
    // What it changes, in numbers: now, and with the step he looks at.
    const auto much = [&](int level) -> double {
        Purse q = p;
        q.*(f.has) = level;
        const ShipNumbers& ship = j.fight.tuning.ships[static_cast<size_t>(kOwn[p.fighter].kind)];
        switch (static_cast<Bay>(w.bay)) {
        case Bay::Engines: return static_cast<double>(ship.burst) * static_cast<double>(burst_more(q));
        case Bay::Shields: return 100 * (1 + 0.5 * level);
        case Bay::Racks: { Ship s; s.kind = kOwn[p.fighter].kind, s.arms = p.arms; return missiles_full(j.fight.tuning, s, level); }
        case Bay::Tank: return tank_room(q);
        default: return hold_room(q);
        }
    };
    const char* names[] = {"Speed of a burst", "Shield recovers at", "Missiles", "Fuel", "Room for goods"};
    const char* units[] = {" m/s", " %", "", " t", " t"};
    const int looks = w.inside ? w.offer + 1 : has, at = w.bay - static_cast<int>(Bay::Engines);
    WorkshopBar bar{names[at], thousands(much(looks)) + units[at]};
    if (looks != has) bar.says = against(much(has), much(looks)), bar.by = share_of(much(has), much(looks)), bar.better = looks > has ? 1 : -1, seen.than = "what you have";
    seen.bars.push_back(std::move(bar));
    return seen;
}
