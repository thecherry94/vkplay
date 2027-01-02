#include "game/life/fitting.h"

#include "game/life/about.h"
#include "game/sim/tuning.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>

namespace {

constexpr int Purse::* kHas[kParts] = {&Purse::holds, &Purse::racks, &Purse::coils, &Purse::tanks, &Purse::jets};         // as kFittings
constexpr const char* kPlaces[kParts] = {"hold", "missile racks", "shield generator", "fuel tank", "engines"};       // as the list of the workshop calls them: whoever is told something has to find it there
enum Part : size_t { kHold, kRacks, kCoilsPart, kTank, kNozzles };

int whole(double x) { return static_cast<int>(std::lround(x)); }
std::string lower(std::string s) { return s[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[0]))), s; }

// Parts are as large as the ship: a Buzzard needs larger coils than a Sparrow. As large as its largest mount.
double part_size(const Arms& arms)
{
    uint8_t most = 0;
    for (const GunFit& g : arms.guns) if (g.gun != Gun::None) most = std::max(most, g.size);
    return kSizeCosts[most];
}
FitLoad takes(const TakesNumbers& n, double times) { return {whole(static_cast<double>(n.energy) * times), whole(static_cast<double>(n.tonnes) * times)}; }
// Of a place for weapons, whatever is in it: a pair counts once, as its price does.
FitLoad weapon_takes(const Tuning& t, const Arms& arms, size_t slot)
{
    if (slot > 1) return takes(t.fit.arms[2][arms.missile], 1);
    const GunFit& g = arms.guns[slot];
    return takes(built_in(arms, slot) ? t.fit.bow_gun : t.fit.arms[slot][arm_in(arms, slot)], kSizeCosts[g.size] * (g.fixed ? static_cast<double>(t.fit.fixed) : 1));
}
Arms with_arm(Arms arms, size_t slot, uint8_t which, bool fixed)
{
    if (built_in(arms, slot)) return arms;
    arm_put(arms, slot, which);
    if (slot < 2) arms.guns[slot].fixed = fixed;
    arms_pair(arms);
    return arms;
}
// Of everything that can be in a ship of that kind, without any part: the least that it can weigh.
int lightest(const Tuning& t, ShipKind kind)
{
    const Arms built = arms_built(kind);
    int all = 0;
    for (size_t slot = 0; slot < (has_racks(kind) ? 3u : 2u); ++slot) {
        int least = weapon_takes(t, built, slot).tonnes;
        for (uint8_t which = 0; which < kArmsOfEach; ++which) for (const bool fixed : {false, true}) least = std::min(least, weapon_takes(t, with_arm(built, slot, which, fixed), slot).tonnes);
        all += least;
    }
    return all;
}

}   // namespace

Outfit outfit_of(const Purse& p)
{
    Outfit out{.arms = p.arms, .racks = has_racks(kOwn[p.fighter].kind)};
    for (size_t i = 0; i < kParts; ++i) out.steps[i] = p.*kHas[i];
    return out;
}
Outfit outfit_built(ShipKind kind) { return {.arms = arms_built(kind), .racks = has_racks(kind)}; }
void outfit_put(Purse& p, const Outfit& o)
{
    p.arms = o.arms;
    for (size_t i = 0; i < kParts; ++i) p.*kHas[i] = o.steps[i];
    double& fuel = p.flies ? p.fuel_other : p.fuel;
    fuel = std::min(fuel, tank_of(p, p.fighter));
}

double steps_cost(size_t part, int from, int to)
{
    double all = 0;
    for (int i = from; i < to; ++i) all += kFittings[part].price[i];
    for (int i = to; i < from; ++i) all -= kTakenBack * kFittings[part].price[i];
    return all;
}
double outfit_costs(const Outfit& now, const Outfit& then)
{
    double all = 0;
    for (size_t slot = 0; slot < 3; ++slot)
        if (arm_in(now.arms, slot) != arm_in(then.arms, slot) || (slot < 2 && now.arms.guns[slot].fixed != then.arms.guns[slot].fixed)) all += arm_price(then.arms, slot) - kTakenBack * arm_price(now.arms, slot);
    for (size_t i = 0; i < kParts; ++i) all += steps_cost(i, now.steps[i], then.steps[i]);
    return all;
}

// book-begin: fitting
FitLoad load_of(const Tuning& t, const Outfit& o)
{
    FitLoad all;
    const auto add = [&](FitLoad l) { all.energy += l.energy, all.tonnes += l.tonnes; };
    for (size_t slot = 0; slot < (o.racks ? 3u : 2u); ++slot) add(weapon_takes(t, o.arms, slot));
    for (size_t i = 0; i < kParts; ++i) add(takes(t.fit.parts[i], part_size(o.arms) * o.steps[i]));
    return all;
}
FitLoad load_most(const Tuning& t, ShipKind kind)
{
    const ShipNumbers& n = t.ships[static_cast<size_t>(kind)];
    return n.reactor > 0 && n.carries > 0 ? FitLoad{whole(static_cast<double>(n.reactor)), whole(static_cast<double>(n.carries))} : FitLoad{};
}
bool has_limits(const Tuning& t, ShipKind kind) { return load_most(t, kind).energy > 0; }
bool load_fits(const Tuning& t, ShipKind kind, const Outfit& o)
{
    const FitLoad is = load_of(t, o), most = load_most(t, kind);
    return !has_limits(t, kind) || (is.energy <= most.energy && is.tonnes <= most.tonnes);
}
bool outfit_allowed(const Tuning& t, ShipKind kind, const Outfit& now, const Outfit& then)
{
    const FitLoad a = load_of(t, now), b = load_of(t, then);
    return load_fits(t, kind, then) || (b.energy <= a.energy && b.tonnes <= a.tonnes);
}

Fitted fitted_of(const Tuning& t, ShipKind kind, const Outfit& o)
{
    Fitted out{.coils = kCoils * static_cast<float>(o.steps[kCoilsPart])};
    if (!has_limits(t, kind)) return out;
    const FitLoad most = load_most(t, kind), is = load_of(t, o), built = load_of(t, outfit_built(kind));
    const auto share = [](int a, int b) { return static_cast<float>(a) / static_cast<float>(std::max(b, 1)); };
    // What is left over fills the store; as built it has some left as well, and fills it as it always did.
    const auto fills = [&](const FitLoad& l) { return 1 + t.fit.store * (1 - share(l.energy, most.energy)); };
    out.fills = std::max(fills(is) / fills(built), 0.3f);
    // Lighter or heavier than it was built: above its limit it goes on getting worse in the same proportion.
    out.agile = is.tonnes <= built.tonnes ? 1 + t.fit.light * share(built.tonnes - is.tonnes, built.tonnes - lightest(t, kind)) : std::max(1 - t.fit.heavy * share(is.tonnes - built.tonnes, most.tonnes - built.tonnes), 0.4f);
    return out;
}
// book-end: fitting

double hot_after(const Tuning& t, ShipKind kind, const Arms& arms)
{
    // As heat_for, shines_on and shoots in weapons.cpp have it, for a whole ship with even power. Whatever shines heats as long as its trigger is held, and nothing gets cooler meanwhile; a rail gun heats with each shot, the first at once.
    double a_second = 0, a_shot = 0, every = 1e9;
    for (const GunFit& g : arms.guns) {
        if (g.gun == Gun::None) continue;
        const double draws = std::pow(static_cast<double>(t.size.heat), g.size) * (g.fixed ? static_cast<double>(t.fixed.draws) : 1) / static_cast<double>(t.ships[static_cast<size_t>(kind)].heat_room);
        if (shines(g.gun)) a_second += draws / static_cast<double>(laser_numbers(t, g.gun).hot_after);
        else if (const GunNumbers& n = shell_numbers(t, g.gun); n.heat > 0) a_shot += draws * static_cast<double>(n.heat), every = static_cast<double>(n.every) * std::pow(static_cast<double>(t.size.slower), g.size);
    }
    if (a_second <= 0) return 1e9;                          // between two shots it gets cooler than one of them makes it
    for (int shots = 1; ; ++shots) {
        const double now = a_shot * shots, next = every * shots;
        if (now + a_second * (next - every) >= 1) return next - every;
        if (const double hot = (1 - now) / a_second; hot <= next) return hot;
    }
}

void purse_fits(const Purse& p, const Tuning& t, Ship& ship)
{
    ship.burst_more = burst_more(p), ship.arms = arms_of(p);
    ship.fitted = !p.flies && ship.kind == kOwn[p.fighter].kind ? fitted_of(t, ship.kind, outfit_of(p)) : Fitted{};
}

std::string fitting_lacks(const Tuning& t)
{
    std::string all;
    const auto lacks = [&](const std::string& what) { all += (all.empty() ? "" : ", ") + what; };
    for (const OwnShip& ship : kOwn) {
        const ShipNumbers& n = t.ships[static_cast<size_t>(ship.kind)];
        const std::string word = ship_word(static_cast<size_t>(ship.kind));
        if (!(n.reactor > 0)) lacks(word + ".reactor");
        if (!(n.carries > 0)) lacks(word + ".carries");
    }
    return all.empty() ? "" : std::format("tuning.txt lacks {}: without these numbers whoever has such a ship may put everything into it", all);
}

// ---- In words

std::string fit_refused(const Tuning& t, ShipKind kind, const Outfit& now, const Outfit& then)
{
    if (outfit_allowed(t, kind, now, then)) return {};
    const FitLoad most = load_most(t, kind), b = load_of(t, then);
    const int energy = b.energy - most.energy, tonnes = b.tonnes - most.tonnes;
    return energy > 0 && tonnes > 0 ? std::format("Needs {} more energy, {} t too heavy", energy, tonnes) : energy > 0 ? std::format("Needs {} more energy", energy) : std::format("{} t too heavy", tonnes);
}

// book-begin: fit-helps
std::vector<FitHelp> fit_helps(const Tuning& t, ShipKind kind, const Outfit& now, const Outfit& then)
{
    std::vector<FitHelp> out;
    const auto fits = [&](const Outfit& o) { return load_fits(t, kind, o); };
    const auto shorter = [&](size_t part, const Outfit& o) { Outfit x = o; return --x.steps[part], x; };
    // A step of something else. What gives the least back is missed the least.
    std::vector<size_t> parts;
    for (size_t i = 0; i < kParts; ++i) if (then.steps[i] > 0 && then.steps[i] <= now.steps[i]) parts.push_back(i);
    std::ranges::sort(parts, {}, [&](size_t i) { return kFittings[i].price[then.steps[i] - 1]; });
    for (const size_t i : parts) if (const Outfit x = shorter(i, then); out.empty() && fits(x)) out.push_back({std::format("one step less for the {}", kPlaces[i]), x});
    // Two of them, if one is not enough.
    for (size_t a = 0; a < parts.size() && out.empty(); ++a)
        for (size_t b = a + 1; b < parts.size() && out.empty(); ++b)
            if (const Outfit x = shorter(parts[b], shorter(parts[a], then)); fits(x)) out.push_back({std::format("one step less for the {} and the {}", kPlaces[parts[a]], kPlaces[parts[b]]), x});
    // Another weapon in this place, the dearest one that fits; or the same one in a mount that he aims himself.
    for (size_t slot = 0; slot < 3; ++slot) {
        if (arm_in(now.arms, slot) == arm_in(then.arms, slot)) continue;
        const bool fixed = slot < 2 && then.arms.guns[slot].fixed;
        if (slot < 2 && !fixed) if (Outfit x = then; x.arms = with_arm(x.arms, slot, arm_in(x.arms, slot), true), fits(x)) { out.push_back({std::format("aim the {} yourself", lower(arm_sold(x.arms, slot, arm_in(x.arms, slot)).name)), x}); break; }
        for (int which = kArmsOfEach - 1; which > 0; --which) {
            if (which == arm_in(now.arms, slot) || which == arm_in(then.arms, slot)) continue;
            if (Outfit x = then; x.arms = with_arm(x.arms, slot, static_cast<uint8_t>(which), fixed), fits(x)) { out.push_back({std::format("choose the {}", lower(arm_sold(x.arms, slot, static_cast<uint8_t>(which)).name)), x}); break; }
        }
    }
    // Or a smaller weapon in another place.
    for (size_t slot = 0; slot < 3 && out.size() < 2; ++slot) {
        if (arm_in(now.arms, slot) != arm_in(then.arms, slot) || built_in(now.arms, slot) || (slot == 2 && !now.racks)) continue;
        for (int which = kArmsOfEach - 1; which >= 0; --which) {
            if (which == arm_in(now.arms, slot)) continue;
            if (Outfit x = then; x.arms = with_arm(x.arms, slot, static_cast<uint8_t>(which), slot < 2 && x.arms.guns[slot].fixed), fits(x)) {
                out.push_back({std::format("swap the {} for the {}", lower(arm_sold(now.arms, slot, arm_in(now.arms, slot)).name), lower(arm_sold(x.arms, slot, static_cast<uint8_t>(which)).name)), x});
                break;
            }
        }
    }
    if (out.size() > 2) out.resize(2);
    return out;
}
// book-end: fit-helps

// ---- Ready-made

const ReadyMade& ready_made(Ready which)
{
    static const ReadyMade kAll[kReady] = {
        {"For a fight", "hits hard, recovers fast", "Weak only against Gnats, which are quicker than a lance."},
        {"For trade", "room, and a shield that lasts", "Not for hunting."},
        {"For long trips", "fuel, and a way out", "Not for hunting: burst away when somebody comes."},
    };
    return kAll[static_cast<size_t>(which)];
}

// book-begin: ready-made
// Wishes, the most important first. Each is fulfilled as far as there is still room for it: so it fits into any ship, also one that nobody has thought of here. They are few, and room may be left: whatever is not needed only makes it slower.
struct Wish { int slot, which; size_t part = 0; };          // slot below 0: one step of that part
static const std::vector<Wish>& wishes_for(Ready purpose)
{
    static const std::vector<Wish> kAll[kReady] = {
        {{0, 2}, {-1, 0, kCoilsPart}, {-1, 0, kCoilsPart}, {2, Arms::Swarm}},
        {{-1, 0, kHold}, {-1, 0, kHold}, {0, 1}, {-1, 0, kCoilsPart}, {-1, 0, kCoilsPart}},
        {{-1, 0, kTank}, {-1, 0, kTank}, {0, 1}, {-1, 0, kCoilsPart}, {-1, 0, kNozzles}, {-1, 0, kCoilsPart}},
    };
    return kAll[static_cast<size_t>(purpose)];
}
static Outfit with_wish(Outfit o, const Wish& w)
{
    if (w.slot < 0) o.steps[w.part] = std::min(o.steps[w.part] + 1, kMostSteps);
    else if (w.slot < 2 || o.racks) o.arms = with_arm(o.arms, static_cast<size_t>(w.slot), static_cast<uint8_t>(w.which), w.slot < 2 && o.arms.guns[static_cast<size_t>(w.slot)].fixed);
    return o;
}
Outfit ready_outfit(const Tuning& t, ShipKind kind, Ready purpose)
{
    Outfit out = outfit_built(kind);
    for (const Wish& w : wishes_for(purpose)) if (const Outfit x = with_wish(out, w); load_fits(t, kind, x)) out = x;
    return out;
}
// book-end: ready-made

std::string ready_begins(const Tuning& t, ShipKind kind, const Outfit& now, Ready purpose, double credits)
{
    const Outfit whole = ready_outfit(t, kind, purpose);
    for (const Wish& w : wishes_for(purpose)) {
        const Outfit x = with_wish(now, w);
        const double costs = outfit_costs(now, x);
        if (x == now || costs > credits || !outfit_allowed(t, kind, now, x) || (w.slot < 0 ? x.steps[w.part] > whole.steps[w.part] : arm_in(whole.arms, static_cast<size_t>(w.slot)) != w.which)) continue;
        return w.slot < 0 ? std::format("one step for the {}: {}", kPlaces[w.part], thousands(costs)) : std::format("the {}: {}", lower(arm_sold(x.arms, static_cast<size_t>(w.slot), static_cast<uint8_t>(w.which)).name), thousands(costs));
    }
    return {};
}

std::string outfit_words(const Outfit& o)
{
    std::string all;
    const auto add = [&](const std::string& what) { all += (all.empty() ? what : ", " + lower(what)); };
    for (size_t slot = 0; slot < (o.racks ? 3u : 2u); ++slot) add(arm_sold(o.arms, slot, arm_in(o.arms, slot)).name);
    for (size_t i = 0; i < kParts; ++i) if (o.steps[i] > 0) add(std::format("{} {}", kFittings[i].name, o.steps[i] > 1 ? "II" : "I"));
    return all;
}
