// Energy, weight and heat: every ship leaves room for two wishes and not for four, nobody gets stuck, nobody makes money, what is ready-made always fits, and as it was built a ship flies as if there were no such rules.
#include "check.h"
#include "game/journey.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>
#include <set>

namespace {

Tuning g_tuning;
System g_system;

const ShipNumbers& numbers(ShipKind kind) { return g_tuning.ships[static_cast<size_t>(kind)]; }

// Everything that can be in a ship of this kind.
void each_outfit(ShipKind kind, const std::function<void(const Outfit&)>& does)
{
    const Arms built = arms_built(kind);
    for (int l = 0; l < 6; ++l) for (int g = 0; g < (built_in(built, 1) ? 1 : 6); ++g) for (uint8_t m = 0; m < (has_racks(kind) ? 3 : 1); ++m) for (int steps = 0; steps < 243; ++steps) {
        if (!has_racks(kind) && steps / 3 % 3 > 0) continue;          // no hatch for missiles, and no racks to make longer
        Outfit o = outfit_built(kind);
        arm_put(o.arms, 0, static_cast<uint8_t>(l / 2)), o.arms.guns[0].fixed = l % 2;
        if (!built_in(built, 1)) arm_put(o.arms, 1, static_cast<uint8_t>(g / 2)), o.arms.guns[1].fixed = g % 2;
        o.arms.missile = m, arms_pair(o.arms);
        for (int i = 0, s = steps; i < static_cast<int>(kParts); ++i, s /= 3) o.steps[static_cast<size_t>(i)] = s % 3;
        does(o);
    }
}
constexpr size_t kOfRacks = 1;                 // of kFittings
// One thing in another place than before: whatever a hand can do in the workshop with one button.
std::vector<Outfit> each_change(const Outfit& o)
{
    std::vector<Outfit> out;
    for (size_t slot = 0; slot < 3; ++slot) for (uint8_t which = 0; which < kArmsOfEach; ++which) for (const bool fixed : {false, true}) {
        if (built_in(o.arms, slot) || (slot == 2 && (fixed || !o.racks))) continue;
        Outfit x = o;
        arm_put(x.arms, slot, which);
        if (slot < 2) x.arms.guns[slot].fixed = fixed;
        if (arms_pair(x.arms); !(x == o)) out.push_back(x);
    }
    for (size_t i = 0; i < kParts; ++i) for (int s = 0; s <= kMostSteps; ++s) if (s != o.steps[i] && (o.racks || i != kOfRacks)) out.push_back(o), out.back().steps[i] = s;
    return out;
}

void room()
{
    CHECK(fitting_lacks(g_tuning).empty(), "%s", fitting_lacks(g_tuning).c_str());
    Tuning lacks = g_tuning;
    lacks.ships[static_cast<size_t>(ShipKind::Harrier)].reactor = 0, lacks.ships[static_cast<size_t>(ShipKind::Buzzard)].carries = 0;
    CHECK(fitting_lacks(lacks).find("harrier.reactor") != std::string::npos && fitting_lacks(lacks).find("buzzard.carries") != std::string::npos && fitting_lacks(lacks).find("sparrow") == std::string::npos, "'%s'", fitting_lacks(lacks).c_str());
    CHECK(!has_limits(lacks, ShipKind::Harrier) && fitted_of(lacks, ShipKind::Harrier, outfit_built(ShipKind::Harrier)) == Fitted{}, "and such a ship flies as before");
    for (const OwnShip& ship : kOwn) {
        const FitLoad most = load_most(g_tuning, ship.kind), built = load_of(g_tuning, outfit_built(ship.kind));
        Outfit all = outfit_built(ship.kind);
        arm_put(all.arms, 0, 2), arm_put(all.arms, 1, 2), all.arms.missile = Arms::Torpedo, all.steps = {2, all.racks ? 2 : 0, 2, 2, 2};
        const FitLoad full = load_of(g_tuning, all);
        const double e = 1.0 * built.energy / most.energy, t = 1.0 * built.tonnes / most.tonnes, ee = 1.0 * full.energy / most.energy, tt = 1.0 * full.tonnes / most.tonnes;
        // A wish is the best of something: a weapon, or both steps of a part.
        std::vector<std::function<void(Outfit&)>> wishes = {[](Outfit& o) { arm_put(o.arms, 0, 2); }};
        if (all.racks) wishes.push_back([](Outfit& o) { o.arms.missile = Arms::Torpedo; });
        if (!built_in(all.arms, 1)) wishes.push_back([](Outfit& o) { arm_put(o.arms, 1, 2); });
        for (size_t i = 0; i < kParts; ++i) if (all.racks || i != kOfRacks) wishes.push_back([i](Outfit& o) { o.steps[i] = 2; });
        int pairs = 0, fit = 0, fours = 0, four = 0;
        for (unsigned set = 0; set < 1u << wishes.size(); ++set) {
            Outfit o = outfit_built(ship.kind);
            for (size_t i = 0; i < wishes.size(); ++i) if (set >> i & 1) wishes[i](o);
            const bool fits = load_fits(g_tuning, ship.kind, o);
            if (std::popcount(set) == 2) ++pairs, fit += fits;
            if (std::popcount(set) == 4) ++fours, four += fits;
        }
        std::printf("%-9s energy %2d of %2d, weight %2d of %2d t; all of it %.2f and %.2f times what there is; two wishes fit %d of %d times, four %d of %d\n", ship.name, built.energy, most.energy, built.tonnes, most.tonnes, ee, tt, fit, pairs, four, fours);
        CHECK(e > 0.55 && e < 0.72 && t > 0.55 && t < 0.72, "%s: as built about two thirds, %.2f and %.2f", ship.name, e, t);
        CHECK((ee + tt) / 2 > 1.25 && ee > 1.1 && tt > 1.3, "%s: nobody can have everything, %.2f and %.2f", ship.name, ee, tt);
        CHECK(fit == pairs, "%s: any two wishes fit, %d of %d", ship.name, fit, pairs);
        CHECK(four * 6 <= fours, "%s: but hardly ever four, %d of %d", ship.name, four, fours);
    }
}

// As built: the same numbers, bit for bit, whatever they are.
void as_built()
{
    for (const OwnShip& own : kOwn) {
        CHECK(fitted_of(g_tuning, own.kind, outfit_built(own.kind)) == Fitted{}, "%s", own.name);
        Ship ship;
        ship.kind = own.kind;
        ShipNumbers a = numbers(own.kind), b = a;
        powered(a, ship), ship.fitted = fitted_of(g_tuning, own.kind, outfit_built(own.kind)), powered(b, ship);
        CHECK(a == b && a.turning == numbers(own.kind).turning && a.full_after == numbers(own.kind).full_after, "%s", own.name);
        // Which buttons fire what has nothing to do with it.
        Outfit o = outfit_built(own.kind);
        o.arms.guns[0].groups = 63, arms_pair(o.arms);
        CHECK(fitted_of(g_tuning, own.kind, o) == Fitted{}, "%s", own.name);
    }
    // A raider, a friend, and his corvette have no such thing, whatever he owns.
    Purse p;
    p.corvette = p.flies = true, p.coils = 2, p.racks = 2;
    Ship petrel;
    petrel.kind = ShipKind::Petrel;
    purse_fits(p, g_tuning, petrel);
    CHECK(petrel.fitted == Fitted{}, "the corvette");
}

// From everything that can be in a ship, also what no longer fits, and without a credit: out it goes again, until all of it is as built; and money is never made.
void nobody_is_stuck()
{
    for (const OwnShip& own : kOwn) {
        const Outfit built = outfit_built(own.kind);
        const auto worth = [&](const Outfit& o) { double all = 0; for (size_t s = 0; s < 3; ++s) all += kTakenBack * arm_price(o.arms, s); for (size_t i = 0; i < kParts; ++i) all += kTakenBack * steps_cost(i, 0, o.steps[i]); return all; };
        size_t many = 0, over = 0, stuck = 0, made = 0, frozen = 0;
        each_outfit(own.kind, [&](const Outfit& o) {
            ++many;
            const bool fits = load_fits(g_tuning, own.kind, o);
            over += !fits;
            Outfit now = o;
            double credits = 0;
            // Parts first, since they are paid back; then weapons by what comes back for them.
            for (size_t i = 0; i < kParts; ++i) {
                Outfit x = now;
                x.steps[i] = 0;
                if (x == now) continue;
                const double costs = outfit_costs(now, x);
                if (!outfit_allowed(g_tuning, own.kind, now, x) || costs > credits) { ++stuck; return; }
                credits -= costs, now = x;
            }
            for (size_t slot = 0; slot < 3; ++slot) {
                if (built_in(now.arms, slot)) continue;
                Outfit x = now;
                arm_put(x.arms, slot, 0);                   // the first weapon, in the mount that is there
                arms_pair(x.arms);
                if (x == now) continue;
                const double costs = outfit_costs(now, x);
                if (!outfit_allowed(g_tuning, own.kind, now, x) || costs > credits) { ++stuck; return; }
                credits -= costs, now = x;
            }
            if (!load_fits(g_tuning, own.kind, now)) ++stuck;
            // Whatever he exchanges, his money and what he would get for all he has are never more than before.
            if (many % 7 == 0) {
                bool any = false;
                for (const Outfit& x : each_change(o)) {
                    any |= outfit_allowed(g_tuning, own.kind, o, x);
                    made += worth(x) - outfit_costs(o, x) > worth(o) + 1e-6;
                    // It either fits, or it takes no more than before.
                    const FitLoad a = load_of(g_tuning, o), b = load_of(g_tuning, x);
                    if (outfit_allowed(g_tuning, own.kind, o, x) != (load_fits(g_tuning, own.kind, x) || (b.energy <= a.energy && b.tonnes <= a.tonnes))) ++stuck;
                }
                frozen += !any;
            }
        });
        std::printf("%-9s %zu ways to fit it, %zu of them above a limit\n", own.name, many, over);
        CHECK(over > 0 && stuck == 0 && frozen == 0, "%s: %zu with no way back, %zu in which nothing can be done", own.name, stuck, frozen);
        CHECK(made == 0, "%s: %zu exchanges that make money", own.name, made);
        CHECK(load_fits(g_tuning, own.kind, built), "%s as built", own.name);
    }
}

// The more there is in it the worse, without a jump, and above the limit as well.
void is_felt()
{
    for (const OwnShip& own : kOwn) {
        const FitLoad most = load_most(g_tuning, own.kind), built = load_of(g_tuning, outfit_built(own.kind));
        float lightest = 0, heaviest = 9, least = 9, full_agile = 0;
        each_outfit(own.kind, [&](const Outfit& o) {
            const FitLoad l = load_of(g_tuning, o);
            const Fitted f = fitted_of(g_tuning, own.kind, o);
            CHECK(f.agile > 0.39f && f.agile < 1.11f && f.fills > 0.29f && f.fills < 1.31f, "%.2f %.2f", static_cast<double>(f.agile), static_cast<double>(f.fills));
            CHECK((l.tonnes > built.tonnes) == (f.agile < 1) && (l.energy > built.energy) == (f.fills < 1), "%d t: %.3f; %d energy: %.3f", l.tonnes, static_cast<double>(f.agile), l.energy, static_cast<double>(f.fills));
            CHECK(f.coils == kCoils * static_cast<float>(o.steps[2]), "coils");
            lightest = std::max(lightest, f.agile), heaviest = std::min(heaviest, f.agile), least = std::min(least, f.fills);
            if (l.tonnes == most.tonnes) full_agile = f.agile;
        });
        std::printf("%-9s turns %.2f times as fast at best, %.2f full, %.2f with everything; its store fills %.2f times as fast with everything\n", own.name, static_cast<double>(lightest), static_cast<double>(full_agile), static_cast<double>(heaviest), static_cast<double>(least));
        CHECK(std::abs(lightest - 1 - g_tuning.fit.light) < 1e-5f && std::abs(full_agile - 1 + g_tuning.fit.heavy) < 1e-5f, "%s: stripped and full", own.name);
    }
    // And in the world: how long it takes to turn round, and to fill an empty store.
    const auto flies = [&](const Outfit& o) {
        Purse p;
        p.parked[1] = {.his = true, .arms = arms_built(ShipKind::Harrier)}, fighter_takes(p, 1), outfit_put(p, o);
        Fight f = fight_in_peace(1, g_tuning, false, {}, {1, 0, 0, 0});
        fight_boards(f, ShipKind::Harrier);
        purse_fits(p, g_tuning, *world_find(f.world, f.player));
        Ship& me = *world_find(f.world, f.player);
        me.store = 0, me.armed = 1;
        std::vector<Event> events;
        double turned = 0, filled = 0;
        for (int i = 0; i < 240; ++i) {
            events.clear(), fight_step(f, {.turn = {0, 1, 0}}, events);
            turned += static_cast<double>(world_find(f.world, f.player)->spin.y) * kStep, filled = static_cast<double>(world_find(f.world, f.player)->store);
        }
        return std::pair{turned, filled};
    };
    Outfit light = outfit_built(ShipKind::Harrier), heavy = light;
    arm_put(light.arms, 0, 1), heavy.steps = {2, 1, 0, 0, 0};
    const auto a = flies(outfit_built(ShipKind::Harrier)), b = flies(light), c = flies(heavy);
    const Fitted fb = fitted_of(g_tuning, ShipKind::Harrier, light), fc = fitted_of(g_tuning, ShipKind::Harrier, heavy);
    CHECK(std::abs(b.first / a.first - static_cast<double>(fb.agile)) < 1e-3 && std::abs(c.first / a.first - static_cast<double>(fc.agile)) < 1e-3 && fb.agile > 1 && fc.agile < 1, "turning: %.3f, %.3f", b.first / a.first, c.first / a.first);
    CHECK(std::abs(b.second / a.second - static_cast<double>(fb.fills)) < 1e-3 && fb.fills > 1 && c.second == a.second, "filling: %.3f", b.second / a.second);
}

// "6 s until hot" has to be true: somebody holds all triggers until they are.
void gets_hot()
{
    for (const OwnShip& own : kOwn) for (uint8_t l = 0; l < 3; ++l) for (uint8_t g = 0; g < 3; ++g) for (const bool fixed : {false, true}) {
        Arms arms = arms_built(own.kind);
        arm_put(arms, 0, l), arms.guns[0].fixed = fixed;
        if (!built_in(arms, 1)) arm_put(arms, 1, g);
        for (GunFit& x : arms.guns) if (x.gun != Gun::None) x.groups = kOnFirst;
        arms_pair(arms);
        Fight f = fight_in_peace(1, g_tuning, false, {}, {1, 0, 0, 0});
        fight_boards(f, own.kind);
        std::vector<Event> events;
        double took = 0;
        for (; took < 40; took += kStep) {
            Ship& me = *world_find(f.world, f.player);
            if (took == 0) me.arms = arms, me.armed = 1;
            me.store = 1;                                   // or it would rest for want of energy
            events.clear(), fight_step(f, {.first = true, .armed = true}, events);
            if (world_find(f.world, f.player)->overheated) break;
        }
        const double said = hot_after(g_tuning, own.kind, arms);
        CHECK(std::abs(took - said) < 0.08 * said + 0.15 || (said > 40 && took >= 40), "%s, %s and %s: %.1f s, and it says %.1f", own.name, kArmsForSale[0][l].name, kArmsForSale[1][g].name, took, said);
    }
}

void ready()
{
    for (const OwnShip& own : kOwn) {
        const Outfit built = outfit_built(own.kind);
        std::set<std::string> words;
        for (int i = 0; i < kReady; ++i) {
            const Outfit o = ready_outfit(g_tuning, own.kind, static_cast<Ready>(i));
            const FitLoad is = load_of(g_tuning, o), most = load_most(g_tuning, own.kind);
            CHECK(load_fits(g_tuning, own.kind, o), "%s, %s", own.name, ready_made(static_cast<Ready>(i)).name);
            words.insert(outfit_words(o));
            std::printf("%-9s %-15s %2d of %2d energy, %2d of %2d t, %6.0f credits: %s\n", own.name, ready_made(static_cast<Ready>(i)).name, is.energy, most.energy, is.tonnes, most.tonnes, outfit_costs(built, o), outfit_words(o).c_str());
        }
        CHECK(words.size() == kReady, "%s: three different ones", own.name);
        const Outfit trade = ready_outfit(g_tuning, own.kind, Ready::Trade), trips = ready_outfit(g_tuning, own.kind, Ready::Trips);
        CHECK(trade.steps[0] == 2 && trips.steps[3] == 2, "%s: all the room there is for a trader, all the fuel for whoever flies far", own.name);
    }
    // Into a ship that nobody has thought of: whatever its reactor and its hull are good for, as long as it can fly as built.
    uint64_t chance = 7;
    for (int i = 0; i < 400; ++i) {
        Tuning t = g_tuning;
        const ShipKind kind = kOwn[chance_next(chance) % kOwnShips].kind;
        const FitLoad built = load_of(t, outfit_built(kind));
        ShipNumbers& n = t.ships[static_cast<size_t>(kind)];
        n.reactor = static_cast<float>(built.energy + static_cast<int>(chance_next(chance) % 60)), n.carries = static_cast<float>(built.tonnes + static_cast<int>(chance_next(chance) % 90));
        for (int k = 0; k < kReady; ++k) CHECK(load_fits(t, kind, ready_outfit(t, kind, static_cast<Ready>(k))), "%.0f energy, %.0f t", static_cast<double>(n.reactor), static_cast<double>(n.carries));
    }
}

// Whatever is refused is refused for a reason, and the advice is true: whoever follows it can have it.
void helps()
{
    size_t refused = 0, without = 0, longest = 0;
    std::string longest_says;
    for (const OwnShip& own : kOwn) {
        size_t n = 0;
        each_outfit(own.kind, [&](const Outfit& o) {
            if (++n % 11 || !load_fits(g_tuning, own.kind, o)) return;
            for (const Outfit& x : each_change(o)) {
                const std::string no = fit_refused(g_tuning, own.kind, o, x);
                CHECK(no.empty() == outfit_allowed(g_tuning, own.kind, o, x), "a reason exactly where it is refused");
                if (no.empty()) continue;
                ++refused;
                const std::vector<FitHelp> ways = fit_helps(g_tuning, own.kind, o, x);
                without += ways.empty();
                CHECK(ways.size() <= 2, "two at most");
                std::string all;
                for (const FitHelp& h : ways) {
                    CHECK(load_fits(g_tuning, own.kind, h.then), "%s: %s, and it does not fit", no.c_str(), h.words.c_str());
                    all += h.words + ", or ";
                }
                if (all.size() > longest) longest = all.size(), longest_says = no + ": " + all;
            }
        });
    }
    std::printf("refused %zu times, %zu of them without advice; the longest: %s\n", refused, without, longest_says.c_str());
    CHECK(refused > 1000 && without * 20 < refused, "advice nearly always: %zu of %zu", refused - without, refused);
}

}   // namespace

int main()
{
    if (const std::string no = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning) + hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls) + system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !no.empty()) return std::printf("%s\n", no.c_str()), 1;
    room(), as_built(), nobody_is_stuck(), is_felt(), gets_hot(), ready(), helps();
    return all_checked("fitting");
}
