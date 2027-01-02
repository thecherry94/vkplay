// What goes into a ship of his, and what does not: energy that its reactor gives, weight that its hull carries, and how long its guns shoot until they are too hot.
//
// All of it follows from what is in the ship (Outfit) and from numbers in tuning.txt (`<ship>.reactor`, `<ship>.carries`, `fit.*`), so nothing of it is saved. Energy and weight are whole numbers, so that what he reads adds up.
// As it was built a ship flies as if there were no such rules, to the bit, and so does everybody else's.
#pragma once

#include "game/life/purse.h"

#include <array>
#include <string>
#include <vector>

struct Tuning;

constexpr size_t kParts = 5;            // kFittings
constexpr int kMostSteps = 2;           // of each
struct Outfit {                         // everything that he can choose about one of his fighters
    Arms arms;
    std::array<int, kParts> steps = {}; // how far each of kFittings is built in
    bool racks = true;                  // it has a hatch for missiles; a Gnat has none, and then nothing that is said about missiles counts
    bool operator==(const Outfit&) const = default;
};
Outfit outfit_of(const Purse& purse);                       // of the fighter that he flies
Outfit outfit_built(ShipKind kind);
void outfit_put(Purse& purse, const Outfit& outfit);        // nothing is paid, and what does not fit into a smaller tank is gone
// For him, with what he gets back for what comes out; below 0: he is paid. Only what differs is exchanged.
double steps_cost(size_t part, int from, int to);
double outfit_costs(const Outfit& now, const Outfit& then);

// ---- What it takes, and what there is
struct FitLoad {
    int energy = 0, tonnes = 0;
    bool operator==(const FitLoad&) const = default;
};
FitLoad load_of(const Tuning& tuning, const Outfit& outfit);
FitLoad load_most(const Tuning& tuning, ShipKind kind);        // {}: nobody has said, and then there are no limits
bool has_limits(const Tuning& tuning, ShipKind kind);
bool load_fits(const Tuning& tuning, ShipKind kind, const Outfit& outfit);
// He may have whatever fits. Above a limit, as a pilot from before there were any may be, he may still have whatever takes no more than what he has.
bool outfit_allowed(const Tuning& tuning, ShipKind kind, const Outfit& now, const Outfit& then);
// Everything that can be bought and has no numbers yet, in a sentence; empty: all is there. A new ship: `<ship>.reactor` and `<ship>.carries`.
std::string fitting_lacks(const Tuning& tuning);

// ---- What it does
Fitted fitted_of(const Tuning& tuning, ShipKind kind, const Outfit& outfit);
double hot_after(const Tuning& tuning, ShipKind kind, const Arms& arms);     // seconds with all triggers held, from cold; 1e9: never
constexpr float kCoils = 0.06f;         // the share of a shield that each step of coils brings back in a second
// His ship as he has fitted it: weapons, and all that these do. Once in a step.
void purse_fits(const Purse& purse, const Tuning& tuning, Ship& ship);

// ---- In words
std::string fit_refused(const Tuning& tuning, ShipKind kind, const Outfit& now, const Outfit& then);       // "Needs 4 more energy"; empty: it is allowed
// What would make room for it: at most two ways, the cheapest first, each with what his ship would be after both, that and what he wanted.
struct FitHelp { std::string words; Outfit then; };
std::vector<FitHelp> fit_helps(const Tuning& tuning, ShipKind kind, const Outfit& now, const Outfit& then);

// ---- Ready-made
enum class Ready : uint8_t { Fight, Trade, Trips, kCount };
constexpr int kReady = static_cast<int>(Ready::kCount);
struct ReadyMade { const char *name, *what, *weak; };         // weak: what it is not good at
const ReadyMade& ready_made(Ready which);
Outfit ready_outfit(const Tuning& tuning, ShipKind kind, Ready which);      // computed from what there is: it always fits
// For whoever cannot pay for all of it: the most important piece of it that he can have now, "one step for the shield generator: 3,200". Empty: none.
std::string ready_begins(const Tuning& tuning, ShipKind kind, const Outfit& now, Ready which, double credits);
std::string outfit_words(const Outfit& outfit);             // "Lance, autocannon, seekers, shield coils II"
