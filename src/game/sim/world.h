// The world of the game, and the one function that makes it go on. It knows nothing of pictures, windows or
// clocks: the same world and the same commands give the same next world, byte for byte.
//
// Places are metres from the middle of the star system, in 64 bits. At the Earth's distance from the sun two
// neighbouring numbers are 0.03 mm apart; with 32 bits they would be 16 km apart.
#pragma once

#include "game/sim/power.h"
#include "game/sim/parts.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <span>
#include <vector>

struct RockGrid;
struct Tuning;

constexpr double kStep = 1.0 / 120;

// book-begin: input
constexpr float kFallsOutFor = 1.0f;     // seconds for a small ship: a point of light, its rush, and it stands

struct ShipInput {                      // what a hand on the controls says; never what is to happen
    glm::vec3 turn = {};                // -1..1: nose up, nose left, roll left
    glm::vec3 thrust = {};              // -1..1: right, up, ahead
    glm::vec3 aim = {0, 0, -1};         // where weapons point, seen from the ship; at most kAimCone from the nose
    bool boost = false, burst = false, assist_off = false, first = false, second = false, missile = false, flare = false;     // first, second: the two buttons for guns; which of them fire, says GunFit::groups
    uint8_t set = 0;                    // which of the three sets of groups he has in hand
    bool ability = false;               // what only its kind of ship can do (ability.h); once for each time it is pressed
    bool glows = false;                 // whoever is about to shoot hard shows it
    bool armed = false;                 // he wants his weapons out. They come out of the hull, lock, and only then do triggers do anything; flares always work
    uint8_t power = 0;                  // 1, 2, 3: one unit more for the engines, the weapons, the shield; 4: evenly. Once for each time it is pressed
    bool operator==(const ShipInput&) const = default;
};
// book-end: input
constexpr float kAimCone = 24;          // degrees

// Light: a little slower than a fighter, and weaker. Most enemies are of this kind.
// The last three stand where they are: a turret, a reactor and a dish are ships that cannot fly, so that everything that finds, aims at and hits ships does so with them.
// Behind them come those who only have their own business (life/life.h, in the order of Trade): somebody else says where they are in each step, and they can be hit, touched and lost.
enum class ShipKind : uint8_t { Fighter, Heavy, Light, Turret, Reactor, Dish, Shuttle, Courier, Hauler, Freighter, Tanker, Digger, Liner, Cutter, Ferry, Yacht, Frigate, Caracara, Mounted, Goshawk, Petrel, Sparrow, Lancer, Gnat, Bulwark, Harrier, Shrike, Gyrfalcon, Buzzard, GnatOwn, Meridian, Stranger, GreatMouth, Shielder };
// GnatOwn: the same ship as a Gnat, as somebody flies it who owns one, and that is how a career begins: with paint, numbers and parts of its own, and nothing that raiders do.
// Sparrow: the first one that a pilot buys, a worn fighter with poorer guns. The last three are raiders: one flies straight through, one is tiny and comes with others, one has a thick bow (pilots/pilot.h).
// Large ships that fight: corvettes, one day more. What shoots on them are turrets, ships of their own that ride on them (Ship::rides): each aims for itself, can be chosen, hit and lost.
// Giants, 700 metres: nobody steers them, a story does (story/night.h). GreatMouth and Shielder ride on the black one: what its great beam comes from, and what guards it.
constexpr bool giant(ShipKind kind) { return kind == ShipKind::Meridian || kind == ShipKind::Stranger; }
constexpr bool capital(ShipKind kind) { return kind == ShipKind::Caracara || kind == ShipKind::Goshawk || kind == ShipKind::Petrel || giant(kind); }
constexpr bool flies(ShipKind kind) { return kind < ShipKind::Turret || capital(kind) || (kind >= ShipKind::Sparrow && kind <= ShipKind::GnatOwn); }
constexpr bool is_gnat(ShipKind kind) { return kind == ShipKind::Gnat || kind == ShipKind::GnatOwn; }
constexpr bool has_racks(ShipKind kind) { return !is_gnat(kind); }       // a hatch for missiles
constexpr bool is_heavy(ShipKind kind) { return kind == ShipKind::Heavy || kind == ShipKind::Bulwark; }       // too wide for caves
constexpr bool is_fighter(ShipKind kind) { return kind == ShipKind::Fighter || kind == ShipKind::Sparrow; }      // the same hull, hatches and seat
// Whose weapons lie in the hull until somebody wants them (Ship::armed). A captain has his out always; the player's own corvette, the Petrel, is like a fighter in that.
constexpr bool puts_away(ShipKind kind) { return flies(kind) && (!capital(kind) || kind == ShipKind::Petrel); }
constexpr bool on_rails(ShipKind kind) { return kind >= ShipKind::Shuttle && kind <= ShipKind::Frigate; }
constexpr uint8_t kNobodys = 2;         // the side of whoever only has his own business
constexpr double kLowest = -0.10;       // a turret looks no deeper than that: the sine of the angle over the deck it stands on
constexpr int kBigPieces = 8;            // a large ship breaks into as many, and each begins where it was in it: two beside each other, four rows from bow to stern. The same in tools/space/corvettes.py
constexpr glm::dvec3 big_piece(int which, ShipKind kind = ShipKind::Caracara)
{
    constexpr double kRows[] = {-54, -18, 17, 52}, kGiantRows[] = {-262, -88, 88, 262};         // the latter in giants.py
    return giant(kind) ? glm::dvec3(which % 2 ? 19.0 : -19.0, 0, kGiantRows[which / 2]) : glm::dvec3(which % 2 ? 9.0 : -9.0, 0, kRows[which / 2]);
}
constexpr float dies_for(ShipKind kind) { return giant(kind) ? 14.0f : 6.0f; }        // seconds in which a large ship breaks up

constexpr std::array<float, kMostShipParts> whole_parts()
{
    std::array<float, kMostShipParts> all{};
    for (float& p : all) p = 1;
    return all;
}

// ---- Guns ----
// What a gun is, whoever carries it: the first three shine, the others throw something. What they do stands in tuning.txt (gun_numbers in weapons.h).
// The bow gun is no choice: a Shrike is built around it, and nothing else fits there.
enum class Gun : uint8_t { Beam, Pulse, Lance, Autocannon, Scatter, Rail, Bow, None };
constexpr bool shines(Gun gun) { return gun <= Gun::Lance; }
constexpr size_t kMostGuns = 6;
constexpr int kGunSets = 3;
constexpr uint8_t group_bit(int set, int button) { return static_cast<uint8_t>(1 << (2 * set + button)); }
constexpr uint8_t kOnFirst = 0b010101, kOnSecond = 0b101010;           // on that button in every set
struct GunFit {
    Gun gun = Gun::None;
    uint8_t size = 0;                   // 0 to 3: S, M, L, H
    bool fixed = false;                 // it shoots where the nose looks, and harder; else it follows the pointer
    uint8_t groups = 0;                 // the buttons that fire it, by group_bit
    bool operator==(const GunFit&) const = default;
};
// What a ship carries. The first mount of a fighter are the two bays on its engines, for what shines; the second is the hatch in its belly, for the others.
struct Arms {
    enum : uint8_t { Seekers, Swarm, Torpedo };
    std::array<GunFit, kMostGuns> guns = {GunFit{Gun::Beam, 0, false, kOnFirst}, GunFit{Gun::Autocannon, 0, false, kOnSecond}};
    uint8_t missile = Seekers;
    bool operator==(const Arms&) const = default;
};
// As every ship is built, but with this gun in the mount for its kind.
constexpr Arms arms_with(Gun gun, Arms arms = {})
{
    arms.guns[shines(gun) ? 0 : 1].gun = gun;
    return arms;
}
// What a ship of that kind leaves its yard with. The mounts have the same order in all of them: what shines, what throws something, and then whatever else there is. The Harrier: on each shoulder a laser that aims
// for itself, numbers 0 and 2, which are one choice for whoever fits it, and in its belly a large cannon that looks where that does.
constexpr Arms arms_built(ShipKind kind)
{
    Arms arms;
    if (kind == ShipKind::Gyrfalcon) {          // two guns in its breast that look ahead, two small lasers on its back
        arms.guns[0] = arms.guns[2] = {Gun::Beam, 0, false, kOnFirst};
        arms.guns[1] = arms.guns[3] = {Gun::Autocannon, 1, true, kOnSecond};
        return arms;
    }
    if (kind == ShipKind::Buzzard) {            // a large laser on each pod, and on the roof a large gun that turns
        arms.guns[0] = arms.guns[2] = {Gun::Beam, 2, false, kOnFirst};
        arms.guns[1] = {Gun::Autocannon, 2, false, kOnSecond};
        return arms;
    }
    if (kind != ShipKind::Harrier && kind != ShipKind::Shrike) return arms;
    arms.guns[0] = arms.guns[2] = {Gun::Beam, 1, false, kOnFirst};
    arms.guns[1] = kind == ShipKind::Harrier ? GunFit{Gun::Autocannon, 2, true, kOnSecond} : GunFit{Gun::Bow, 2, true, kOnSecond};
    return arms;
}
constexpr bool built_in(const Arms& arms, size_t slot) { return slot == 1 && arms.guns[1].gun == Gun::Bow; }       // nobody can take that one out
constexpr bool paired(const Arms& arms, size_t slot = 0) { return arms.guns[slot + 2].gun != Gun::None; }      // two of them, one choice
constexpr void arms_pair(Arms& arms) { for (const size_t slot : {size_t{0}, size_t{1}}) if (paired(arms, slot)) arms.guns[slot + 2] = arms.guns[slot]; }        // after any change to the first
// The same choices in another ship: its own sizes, with these guns, mounts and buttons.
constexpr Arms arms_like(ShipKind kind, const Arms& choices)
{
    Arms arms = arms_built(kind);
    for (size_t i = 0; i < 2; ++i) {
        arms.guns[i].groups = choices.guns[i].groups;
        if (!built_in(arms, i)) arms.guns[i].gun = choices.guns[i].gun, arms.guns[i].fixed = choices.guns[i].fixed;
    }
    arms.missile = choices.missile;
    arms_pair(arms);
    return arms;
}
// The first gun of a kind that this ship has; None: it has none.
constexpr Gun first_gun(const Arms& arms, bool shining)
{
    for (const GunFit& g : arms.guns) if (g.gun != Gun::None && shines(g.gun) == shining) return g.gun;
    return Gun::None;
}
struct GunNow {                         // of one mount
    float wait = 0, charge = 0, on = 0; // seconds: until the next shot, how long it has been charged, how long it still shines
    glm::vec3 aim = {0, 0, -1};         // where it points, in the ship's own frame: large ones follow slowly
    bool operator==(const GunNow&) const = default;
};
constexpr uint8_t kArmsOfEach = 3;

struct Fitted {                         // what the parts that a pilot has chosen make of his ship (life/fitting.h). Everybody else flies as built
    float agile = 1, fills = 1;         // times: how fast it turns and speeds up; how fast the store of its guns fills
    float coils = 0;                    // the share of its shield that comes back in a second on top of the usual
    bool operator==(const Fitted&) const = default;
};
struct Ship {
    uint32_t id = 0;                    // never given out twice
    ShipKind kind = ShipKind::Fighter;
    uint8_t side = 0;
    glm::dvec3 place = {}, speed = {};  // m, m/s
    glm::dvec3 rest = {};               // what did not fit into the last digit of `place`
    glm::dquat facing = {1, 0, 0, 0};   // looks along -Z, like the camera
    glm::vec3 spin = {};                // rad/s, in its own frame
    std::array<float, kMostShipParts> parts = whole_parts();      // how whole each of its parts is (parts.h), by their numbers in the list of its kind
    float mending = 0;                  // seconds that somebody on board has worked on one that is out
    uint64_t mended = 0;                // which of them he has brought back already: he can do that once for each
    float throttle = 0;                 // 0..1: the speed ahead that the assist keeps
    float shield = 1, hull = 1, heat = 0; // shares
    float armed = 0;                    // 0: its weapons are in the hull; 1: out and locked. What cannot fly has nothing to put away: 1
    bool overheated = false;            // whatever makes heat rests until half of it is gone
    float store = 1;                    // the energy for its guns, a share of all it can hold
    bool dry = false;                   // it was empty: what shines without a pause waits until there is some again
    float dazzled = 0;                  // seconds: a flare has thrown its guns off that follow the pointer
    float glow = 0;                     // seconds for which a lamp in its bow has been growing: it is about to shoot (ShipInput::glows)
    float made = 1;                     // how good it is for one of its kind: times the points of its shield, hull and guns
    bool boosts = false;                // for the picture and the sound
    float burst = 0, kick = 0;          // seconds since a burst began (burst.h), 0: there is none; m/s at which it throws the ship ahead now
    float charges = 3, burst_more = 1;  // bursts that are stored; and how many times faster than others of its kind it gets
    glm::vec3 burst_to = {0, 0, 0};     // of length 1, a direction in the world: a kick to the side or back keeps it while the nose turns; 0: ahead, wherever the nose looks
    Powers power = {kPowerEven, kPowerEven, kPowerEven};        // by Power
    uint8_t power_held = 0;             // the key for it that is still down
    bool burst_held = false;            // the key is still down: one press, one burst
    glm::vec3 aim = {0, 0, -1};         // where its weapons point, in its own frame
    uint32_t lock_on = 0;               // whom its missiles look at, and for how many seconds already
    float lock = 0;
    Arms arms;
    Fitted fitted;
    std::array<GunNow, kMostGuns> guns; // by Arms::guns
    float missile_wait = 0, flare_wait = 0;     // seconds until the next one
    uint32_t missiles = 0, flares = 0;  // how many are left
    float unhurt = 0;                   // seconds since something has hit it
    uint32_t hurt_by = 0;               // who that was
    uint32_t rides = 0;                 // the ship that it is mounted on, 0: none. It goes where that one goes, and is lost with it
    glm::dvec3 mount = {};              // where on it, in that ship's own frame,
    glm::vec3 out = {0, 1, 0};          // and which way is away from the deck there, of length 1
    bool led = false;                   // a station flies it: whoever else is under way there gives way to it
    float ability = 0, ability_wait = 0, open = 0;      // seconds (ability.h): for which it still does what only its kind can, until it can do so again, and for which its shield stops nothing
    bool ability_held = false;          // the key is still down
    float reels = 0;                    // seconds in which its nose follows the hand badly: a heavy shell has hit it
    float steady = 0;                   // seconds for which it has to fly quietly, without a burst: a large gun loads or has just fired, or its bow is shut
    float comes = 0;                    // seconds that it still needs to fall out of fast flight (scenes/space/arrivals.h): it is there, but nobody can see or choose it yet
    bool spared = false;                // a story still needs it: hurt, but never lost
    bool cut = false;                   // a great beam has killed it, there:
    float cut_at = 0;                   // metres along its own z
    float dying = 0;                    // seconds until a large ship that has no hull left bursts; 0: it lives
    bool operator==(const Ship&) const = default;
};

// What flies about besides ships. `ship` is whose it was, 0 when that one is gone; `side` stays.
struct Shot {
    uint32_t ship = 0;
    uint8_t side = 0;
    glm::dvec3 place = {}, speed = {};
    float points = 0;                   // what it costs whoever it hits
    float left = 0;                     // seconds
    Gun kind = Gun::Autocannon;         // out of which it came
    uint8_t size = 0;                   // of that gun
    bool operator==(const Shot&) const = default;
};
struct Missile {
    uint32_t id = 0, ship = 0;
    uint8_t side = 0;
    uint32_t target = 0;                // a ship or a flare; 0: it has lost it and flies straight on
    glm::dvec3 place = {}, speed = {};
    float left = 0;
    bool fighters = false;              // fired by a fighter of side 0, the player's: a better one
    uint8_t kind = 0;                   // Arms::missile of whoever fired it
    bool operator==(const Missile&) const = default;
};
struct Flare {
    uint32_t id = 0, ship = 0;
    glm::dvec3 place = {}, speed = {};
    float left = 0;
    bool operator==(const Flare&) const = default;
};
struct Wreck {                          // a piece of a ship that is gone, or what still hangs together of it (wrecks.h)
    uint32_t id = 0;
    ShipKind kind = ShipKind::Fighter;
    uint8_t side = 0;
    uint32_t shape = 0;                 // which of the renderer's pieces, any number
    glm::dvec3 place = {}, speed = {};
    glm::dquat facing = {1, 0, 0, 0};
    glm::vec3 spin = {};
    float size = 0, left = 0;           // m, s
    float fuse = 0;                     // seconds for which it still hangs together with others, or is still the whole ship; then it breaks or bursts. 0: a piece like any other
    bool whole = false;                 // the ship itself, without light and without anybody at the stick
    uint8_t breaks = 0;                 // into so many parts at the end of the fuse; 0: it bursts
    bool leads = false;                 // of those that hang together this one says what happens to them
    uint32_t group = 0;                 // they have the same number, place, way and turning,
    glm::dvec3 arm = {};                // and each is so far away from that place, in the frame that turns
    glm::vec3 wild = {};                // rad/s: how it will turn in a moment
    float next = 0;                     // seconds until something small in it bursts
    uint32_t of = 0;                    // the ship that it was
    float cut = 0;                      // seconds since a great beam has cut it here, on the plane z = `edge` of the ship's frame; 0: it was torn
    float edge = 0;
    bool operator==(const Wreck&) const = default;
};

// What happened in a step, for whoever draws it, plays its sounds or remembers it. Nobody writes back.
struct Event {
    enum class What : uint8_t {
        Laser, GunShot, MissileAway, HitShield, HitHull, HitRock, ShieldDown, ShieldBack, Explosion, ShipGone, FlareOut,
        Arrival,                        // `ship` has just come, at `at`: a flash that nobody can miss
        PartOut, PartBack,              // strength: the number of the part; `from` is its place in the ship's own frame
        Burst,                          // somebody has asked for one; strength: BurstSays
        PowerShifts,                    // strength: ShipInput::power, or 0 if there was nothing left to give
        AbilityUsed,                    // the key for it: strength 1, it begins; 0, it is not ready
        WeaponsMove, WeaponsLock        // out of the hull (strength 1) or into it (0): they begin to, they have
    } what = What::Laser;
    uint32_t ship = 0, other = 0;       // whose it is; whom it met (0: nobody). HitShield, HitHull, ShieldDown: who has been hit; who did it
    glm::dvec3 from = {}, at = {};      // HitShield, HitHull and ShieldDown by a weapon: `from` is the same place as `at`, in the ship's own frame as it stands
    glm::vec3 normal = {};
    float strength = 0;                 // hits: the share of shield or hull that is gone. Explosion: metres across
    uint8_t mount = 0;                  // Laser, GunShot: which of its guns; strength: the Gun
    bool operator==(const Event&) const = default;
};

struct World {
    uint64_t step = 0, chance = 1;      // chance: see chance_next. There is no other source of it
    uint32_t next_id = 1;
    std::vector<Ship> ships;
    std::vector<Shot> shots;
    std::vector<Missile> missiles;
    std::vector<Flare> flares;
    std::vector<Wreck> wrecks;
    bool operator==(const World&) const = default;
};

struct Command {
    uint32_t ship = 0;
    ShipInput input;
};

// One step of kStep seconds. A ship without a command gets the input of somebody who lets go of everything. `events` are added to.
void world_step(World& world, const RockGrid& rocks, const Tuning& tuning, std::span<const Command> commands, std::vector<Event>& events);

// Puts a ship into it, whole and with all its missiles, and gives it its number.
Ship& world_add(World& world, const Tuning& tuning, ShipKind kind, uint8_t side, const glm::dvec3& place, const glm::dquat& facing = {1, 0, 0, 0});
// A large ship with everything that is mounted on it (Hulls::mounts). Returns its number; the turrets have those that follow.
// Whatever rides on that ship is where it belongs on it, and looks ahead: for whoever moves the ship by hand, and not by a step.
void riders_stow(World& world, uint32_t on);
uint32_t capital_add(World& world, const Tuning& tuning, ShipKind kind, uint8_t side, const glm::dvec3& place, const glm::dquat& facing);
Ship* world_find(World& world, uint32_t id);              // nullptr: it is gone
const Ship* world_find(const World& world, uint32_t id);

// How it stands in space as one sees it: it leans into its turns, and a wing is hit where it is seen. Its nose points where it did.
glm::quat lean_of(const Ship& ship);
glm::dquat stands(const Ship& ship);

inline glm::dvec3 nose_of(const Ship& ship) { return ship.facing * glm::dvec3(0, 0, -1); }

// splitmix64: the next of 2^64 numbers, and one evenly from [0, 1) or [low, high). Not std::uniform_real_distribution,
// whose numbers differ from one compiler to another.
uint64_t chance_next(uint64_t& state);
double chance_share(uint64_t& state);
double chance_in(uint64_t& state, double low, double high);
// Evenly from a ball of radius 1. Without sine and cosine, whose last digits differ between libraries.
glm::dvec3 chance_ball(uint64_t& state);
