// All numbers of the game that somebody may want to change while flying. They stand in assets/game/tuning.txt and
// nowhere else: a Tuning that nobody has read from a file is all zeros.
#pragma once

#include "game/sim/ability.h"
#include "game/sim/hull.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

// What a kind of ship can do. Metres, seconds, degrees.
struct ShipNumbers {
    float length = 0;
    float speed = 0;             // the highest one without boost; against physics, so that a fight stays where one sees it
    float boost = 0;             // the highest one with it
    float burst = 0;             // the highest one in a burst (burst.h); 0: it cannot do that
    float full_after = 0;        // seconds from rest to either of them
    float sideways = 0;          // the highest speed sideways and upwards
    float grip = 0;              // m/s^2: how hard the assist bends the way to where the nose points
    float turning = 0;           // degrees a second, for the nose
    float rolling = 0;           // the same around the long axis
    float mass = 0;              // only against that of others: who is pushed away when two meet
    float shield = 0, hull = 0;  // points that it takes until they are gone
    float shield_back = 0;       // the share of the shield that comes back in a second
    float laser = 0;             // points a second of a small gun that shines,
    float gun = 0;               // and a shot of one that does not
    float store = 0, store_back = 0;     // energy for its guns: all it holds, and what comes back in a second
    float heat_room = 1;         // how much more heat it stands than a fighter
    float missiles = 0, flares = 0;      // how many it carries
    float reactor = 0, carries = 0;      // energy and tonnes for what is fitted into it (life/fitting.h). Only ships that the player fits have them: 0, nobody has said
    bool operator==(const ShipNumbers&) const = default;
};

constexpr int kShipKinds = static_cast<int>(ShipKind::Shielder) + 1;
static_assert(kPartShips == static_cast<size_t>(kShipKinds), "tables of shapes and parts have a row for each kind of ship");       // on 2026-12-31 they had two too few, and the night ended in a crash

struct TouchNumbers {
    float safe_speed = 0;        // m/s: a ship that is stopped by less loses nothing
    float hull_per_speed = 0;    // the share of the hull that every m/s above it costs
    float bounce = 0;            // the share of the speed with which one is thrown back
    bool operator==(const TouchNumbers&) const = default;
};

// Points count more against a shield, or more against a hull.
struct LaserNumbers {
    float on_shield = 0, on_hull = 0, on_parts = 0;
    float range = 0;
    float hot_after = 0;         // seconds of fire, from cold
    float cold_after = 0;        // seconds of rest, from the highest heat
    float width = 0;             // m by which it may miss and still hits
    float strength = 1;          // times the points of its ship, while it shines
    float charge = 0;            // seconds that the trigger is held before it shines
    float lasts = 0;             // seconds that it shines then; 0: as long as the trigger is held
    float every = 0;             // seconds from one such time to the next
    float through = 0;           // the share that no shield stops
    float energy = 0;            // that it takes in a second of shining, or for each time if it shines in hits
    bool operator==(const LaserNumbers&) const = default;
};
struct GunNumbers {
    float on_shield = 0, on_hull = 0, on_parts = 0;
    float speed = 0;             // m/s, on top of the ship's
    float left = 0;              // seconds that a shot flies
    float every = 0;             // seconds from shot to shot
    float width = 0;
    float strength = 1;          // times the points of its ship, each piece
    float pieces = 1;            // that leave it at once,
    float spread = 0;            // and by how many degrees they do so
    float heat = 0;              // of all the heat that a fighter stands, a shot
    float energy = 0;            // a shot
    float charge = 0;            // seconds between the trigger and the shot: the muzzle glows, and it goes off by itself
    float steady = 0;            // seconds after a shot without a burst
    float throws = 0;            // m/s by which a hit throws a ship of mass 1 off its way, and it turns with that
    float kicks = 0;             // m/s by which a shot pushes a ship of mass 1 back
    bool operator==(const GunNumbers&) const = default;
};
struct SizeNumbers {             // what each step from S to M, L and H does to a gun: times
    float points = 1, slower = 1, energy = 1, heat = 1;      // points a second; seconds between shots; both others by the second
    float follows = 0;           // degrees a second with which one of size M follows the pointer, each larger one half as fast; S is there at once
    bool operator==(const SizeNumbers&) const = default;
};
struct FixedNumbers {            // guns that look where the nose does
    float points = 1, draws = 1; // times: what a shot counts, and what it takes in energy and heat
    float helps = 0;             // degrees from the nose within which they still follow the hand
    float snaps_all = 0, snaps_none = 0;         // degrees beside the place where a shot would meet somebody: up to the first it goes there, from the second on nothing helps
    bool operator==(const FixedNumbers&) const = default;
};
struct GreatNumbers {            // the beam of a giant (sim/great.h)
    float warns = 0, glows = 0, burns = 0, rests = 0;          // seconds of each
    float points = 0, large = 0, giant = 0;     // that it costs in a second: small ships, large ones, giants
    float radius = 0, reach = 0;        // metres
    bool operator==(const GreatNumbers&) const = default;
};
struct DazzleNumbers {           // a flare throws guns off that follow the pointer
    float reach = 0, lasts = 0, wide = 0;        // metres; seconds; degrees
    bool operator==(const DazzleNumbers&) const = default;
};
struct BowNumbers {              // of a Bulwark: what comes from ahead
    float takes = 1, wide = 0;   // the share that counts; degrees from its nose
    bool operator==(const BowNumbers&) const = default;
};
struct MountNumbers {            // on which weapons come out of the hull
    float out = 0, in = 0;       // seconds of the whole way
    bool operator==(const MountNumbers&) const = default;
};
struct MissileNumbers {
    float points = 0, on_shield = 0, on_hull = 0, on_parts = 0;
    float parts_near = 0;        // m around where it bursts: parts of a ship that close are hurt
    float lock = 0;              // seconds of aim that it needs
    float range = 0;             // of that aim
    float speed = 0;
    float turning = 0;           // degrees a second
    float sees = 0;              // degrees from its nose
    float blast = 0;             // m: it goes off that close to whatever it follows
    float left = 0;              // seconds that it flies
    float every = 0;
    // Those of a fighter, which only the player and his friends fly, are better than what raiders have.
    float fighter_points = 0, fighter_turning = 0, fighter_sees = 0, fighter_blast = 0;
    float fighter_fooled = 0;    // the share of flares that it follows; raiders' missiles follow each
    float salvo = 1;             // so many leave at once
    float carry = 0;             // salvos on board; 0: as many as ShipNumbers says
    float rack = 2;              // salvos more for each rack that the yard has built in
    bool operator==(const MissileNumbers&) const = default;
};
struct FlareNumbers {
    float reach = 0;             // m: missiles that are closer follow the flare
    float left = 0, every = 0;
    bool operator==(const FlareNumbers&) const = default;
};

// Those who fly by themselves. Skill goes from 0 to 1.
struct PilotNumbers {
    float enemy_skill = 0, friend_skill = 0;
    float wobble = 0;            // degrees by which a hand without any skill misses
    float late = 0;              // seconds until it notices that somebody flies another way
    float reach = 0;             // m: from there on it shoots
    float close = 0;             // m: closer than that it breaks off, and sooner when both come closer fast
    float run = 0;               // seconds that an attack takes at most
    float rest = 0;              // seconds that it stays away afterwards
    float hides = 0;             // how often it does so behind a rock: a share
    float missile_every = 0;     // seconds between two missiles, on average
    bool operator==(const PilotNumbers&) const = default;
};
// What the scene does for somebody who aims with a mouse. The rules know nothing of it: they get a direction, whoever has found it.
struct HandNumbers {
    float helps_all = 0;         // degrees: a pointer that is so close to an enemy hits him, if the weapon can
    float helps_none = 0;        // from there on it does not help; in between less and less
    bool operator==(const HandNumbers&) const = default;
};
struct FightNumbers {
    float first = 0;             // seconds until the first wave
    float pause = 0;             // seconds from the last enemy of a wave to the next wave
    float purse = 0;             // points that those who attack the player at the same time may cost together (raider_costs)
    float behind = 0;            // points more for somebody whom he cannot see,
    float unseen = 0;            // and how many of those there may be at once
    float missiles = 0;          // how many missiles may be after him at once
    float offers = 0;            // seconds for which a raider flies straight on after his attack: the chance of whoever he has attacked
    bool operator==(const FightNumbers&) const = default;
};

// What a weapon or a part takes of a ship, for a mount of size S and for each step: the yard multiplies it by the size (life/fitting.h).
struct TakesNumbers {
    float energy = 0, tonnes = 0;
    bool operator==(const TakesNumbers&) const = default;
};
struct FitNumbers {
    TakesNumbers arms[3][3];     // as kArmsForSale: laser, gun, missiles, and which of them
    TakesNumbers bow_gun;        // which nobody can take out
    TakesNumbers parts[5];       // as kFittings
    float fixed = 1;             // times, for a mount that he aims himself
    float store = 0;             // the store fills faster by that share if nothing used any energy, and less in proportion
    float light = 0, heavy = 0;  // it turns and speeds up faster by that share with the least that can be in it, and slower with all that it carries
    float hot = 1;               // seconds: whoever is hot sooner is warned
    bool operator==(const FitNumbers&) const = default;
};

const char* ship_word(size_t kind);       // as in tuning.txt, by ShipKind

struct BurstNumbers {
    float charges = 0, every = 0;       // how many are stored; seconds until another one is
    bool operator==(const BurstNumbers&) const = default;
};
struct Tuning {
    ShipNumbers ships[kShipKinds];      // by ShipKind
    TouchNumbers touch;
    float shield_after = 0;             // seconds without a hit until a shield comes back
    LaserNumbers laser, pulse, lance;   // the first of each is what everybody has, the others the yard sells (Arms in world.h)
    GunNumbers gun, scatter, rail, bow_gun;
    SizeNumbers size;
    FixedNumbers fixed;
    GreatNumbers great;
    DazzleNumbers dazzle;
    AbilityNumbers dark, snap, plates, dive, splinters, kick;
    float dive_faster = 1, dive_turns = 1, dive_hits = 1;       // times: its boost, its turning, the points of what it shoots
    float kick_faster = 1, kick_turns = 1, kick_slides = 1;     // times: its boost and its turning while it lasts, and how well it brakes while the engine coughs
    float splinters_take = 0, splinters_reach = 1, splinters_ships = 0, splinters_points = 0;      // the share of its guns' store; metres in which a missile ends, and in which ships are hurt; how much
    float plates_take = 1;              // the share of whatever comes from ahead that counts while they are shut
    float snap_turns = 4;               // times faster than otherwise
    BowNumbers bow;
    MountNumbers mount;
    BurstNumbers burst;
    MissileNumbers missile, swarm, torpedo;
    FlareNumbers flare;
    PilotNumbers pilot;
    FightNumbers fight;
    HandNumbers hand;
    FitNumbers fit;
    Hulls hulls;                        // not in that text: hulls_load reads them, and whoever reads numbers anew keeps them
    bool operator==(const Tuning&) const = default;
};

// Lines such as `fighter.speed 180`, and comments behind a #. Every number has to be there, once and within its limits. Returns
// nothing if all is well; else what is wrong and in which line, and `out` stays as it was.
std::string tuning_read(std::string_view text, Tuning& out);

// The same numbers as such a text, exact to the last bit.
std::string tuning_text(const Tuning& tuning);

// The same from a file, once. What is wrong is returned, and nothing is logged.
std::string tuning_load(const std::filesystem::path& file, Tuning& out);

// A file that somebody changes while the game runs.
struct TuningFile {
    std::filesystem::path path;
    std::filesystem::file_time_type changed = {};
    std::uintmax_t size = 0;
    std::chrono::steady_clock::time_point next = {};       // when to look again
};

// Looks once a second whether the file has changed. True: `out` has new numbers. If they are not good, one line in the log says
// which line of the file is wrong, once for each change, and the last good numbers stay.
bool tuning_follow(TuningFile& file, Tuning& out);
