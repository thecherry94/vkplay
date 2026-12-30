// One fight: the place where it happens, who takes part, and who wins.
#pragma once

#include "game/pilots/pilot.h"
#include "game/sim/touch.h"
#include "game/sim/tuning.h"
#include "game/sim/world.h"

#include <iosfwd>

// ---- The place ------------------------------------------------------------------
// A layer of rocks, 20 x 20 km wide and 4 km thick, with a dozen dense clumps. Everything here is counted from its middle.
constexpr glm::dvec3 kFieldHalf = {10000, 2000, 10000};
constexpr int kClumps = 12;
constexpr double kClumpRadius = 1500;
// One starts at the edge, looks along -Z at the nearest clump, and has the station behind that, to the right.
constexpr glm::dvec3 kStart = {0, 0, 7300}, kNearestClump = {0, 0, 5000}, kStation = {2000, 350, 4300};
constexpr glm::dvec3 kStationLooks = kStart - kStation + glm::dvec3(900, 500, 0);     // the way out of its bay: past those who begin, so that they see into it and along the hub
constexpr double kStartFree = 300, kStationFree = 1500;      // no rock is closer than that
constexpr double kRockGap = 25;                              // between any two rocks: a fighter gets through

std::vector<glm::dvec3> field_clumps(uint64_t seed);
std::vector<Rock> rocks_scatter(uint64_t seed, uint32_t count = 5000);

// ---- The fight --------------------------------------------------------------------
constexpr uint8_t kOurs = 0, kTheirs = 1, kNobodys = 2;      // sides; the last: whoever only has his own business
constexpr int kWaves = 3;                                    // of 2, 3 and 4 enemies, the last with a heavy one
constexpr int kFriends = 2;
constexpr double kTooFar = 30000, kTooLong = 20;             // metres from the middle, and seconds beyond that until the fight is lost

struct Fight {
    World world;
    Tuning tuning;                       // may be changed at any time
    RockGrid grid;                       // the rocks, and the station as it stands in this step
    std::vector<Pilot> pilots;           // of all ships but the player's, unless that one flies by itself, too
    uint32_t player = 0;                 // stays the same when that ship is gone
    int wave = 0;                        // how many have come
    enum class State : uint8_t { Runs, Won, Lost } state = State::Runs;
    glm::dvec3 middle = {};              // of the field
    double next_wave = 0;                // seconds until it comes, while no enemy is left
    double outside = 0;                  // seconds that the player has been too far away: a warning while it is above 0
    uint64_t chance = 1;
    double air = kAir;                   // seconds that the player can still breathe; all of it as long as his life support works
    bool weapons_in = false;             // the player's stay in the hull, whatever his hand says: see weapons_held in journey.h
    ShipInput said;                      // what the player's ship was told in the last step
    uint32_t prey = 0;                   // somebody who only has his own business, and whom the enemies are after all the same
    float purse = 0;                     // points, in place of fight.purse in tuning.txt, by the place where it happens; 0: those
    int more = 1;                        // times as many in each wave
    std::vector<ShipKind> kinds;         // who comes in waves, one after the other and round again; empty: light ones, and a heavy one at the end
    float made = 1;                      // Ship::made of whoever comes in waves
    uint32_t mark = 0;                   // whom the turrets of the player's ship shall take, if they see him
    bool peace = false;                  // no waves, no end, and nobody is too far away
};

Fight fight_begin(uint64_t seed, const Tuning& tuning, bool player_is_a_pilot, glm::dvec3 middle = {}, float player_skill = 0.5f, ShipKind his = ShipKind::Fighter);

// The player alone, nowhere in particular: no rocks, no station, no enemies. More ships are added by world_add, and flown if fight_joins is told.
Fight fight_in_peace(uint64_t seed, const Tuning& tuning, bool player_is_a_pilot, const glm::dvec3& place, const glm::dquat& facing);
void fight_joins(Fight& fight, uint32_t ship, float skill, uint32_t beside);

// A large ship with its captain, and somebody at each of its turrets. Returns its number.
uint32_t fight_capital(Fight& fight, ShipKind kind, uint8_t side, const glm::dvec3& place, const glm::dquat& facing, float skill);

// The player sits in another ship from now on, whole and with everything that rides on it, where the one before was. Its number stays, so everybody who means him still does.
void fight_boards(Fight& fight, ShipKind kind);
void fight_mounts(Fight& fight);            // his corvette has all its turrets again, and somebody at each

// One step. It also goes on after somebody has won, with whoever is left. `events` are added to.
// Enemies that fly: turrets, a reactor or a dish may be left, and the fight is over all the same.
int fight_enemies(const Fight& fight);
// What an attack on the player costs of the purse, by the kind of ship; and whether he can see somebody there: he looks ahead.
float raider_costs(ShipKind kind);
bool in_view(const Ship& who, const glm::dvec3& place);
// A step of the player's life support: also where nobody fights.
void fight_breathes(Fight& fight);
void fight_step(Fight& fight, const ShipInput& player, std::vector<Event>& events);

// Everything that a fight needs to happen again: how it began, and what the player's hand said in each step.
struct Recording {
    uint64_t seed = 0;
    Tuning tuning;
    glm::dvec3 middle = {};
    std::vector<ShipInput> inputs;
    bool operator==(const Recording&) const = default;
};
bool fight_record(std::ostream& out, const Recording& recording);
// False if that is no such recording, or a damaged one; `recording` stays as it was.
bool fight_replay(std::istream& in, Recording& recording);
