// The space around one large station, as it lives by itself: posts that turn wares into others, and craft that carry them. Nothing here is decoration, and nothing knows of the player: every post and
// every craft belongs to somebody and follows an order. Whoever owns one later gives the orders (docs/superpowers/specs/2026-12-29-living-universe-design.md).
//
// It is a list, not a simulation of flight. A craft decides once, when something has ended; from then on its way is known, and where it is at any moment is worked out when somebody asks. So hundreds
// of them cost next to nothing. Those near the player become ships in the full sense (traffic.h).
//
//     Life life = life_begin(posts, seed);
//     life_until(life, seconds);                                    // everybody who has arrived by then unloads, and decides anew
//     const Flown f = craft_at(life, life.craft[i], seconds);       // where it is, how fast, and which way it looks
//
// Places are metres from the middle of the large station; it does not matter where that is.
#pragma once

#include "game/life/highway.h"
#include "game/life/wares.h"
#include "game/sim/world.h"
#include "game/sim/system.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// ---- Who there is -------------------------------------------------------------------------------------
enum class Owner : uint8_t { Port, Miners, Guild, Watch, Private };       // who a thing belongs to: the station itself, those who dig, those who trade, those who keep the peace; or just somebody
constexpr const char* kOwnerNames[] = {"Kestrel Port", "Pell Diggers", "Halden Guild", "Aster Watch", "private"};

struct Post {
    enum class Kind : uint8_t { Port, Habitat, Smelter, Farm, Depot, Store, Watch, Gate, Field, Power, Shabby } kind = Kind::Port;      // Gate: the ring of a lane, by which things come from elsewhere. Field: rocks in which one digs
    std::string name;
    Owner owner = Owner::Port;
    glm::dvec3 at = {};
    double keeps_away = 0;                     // metres around `at` through which no way leads, but for its own docks
    std::vector<Dock> docks;
    int guest = -1;                            // the one that no craft ever gets: it is for the player
    Goods has = {}, most = {}, coming = {};    // tonnes: in its stores, how much fits, and how much is on its way there
    Goods makes = {};                          // tonnes an hour; negative: it needs that. All of it or nothing: whatever is short holds the rest up
    double works = 0;                          // 0 to 1: how much of the last minutes it could work
};

enum class Trade : uint8_t { Shuttle, Courier, Hauler, Freighter, Tanker, Miner, Liner, Patrol, Ferry, Yacht, Frigate, kCount };
constexpr size_t kTrades = static_cast<size_t>(Trade::kCount);
struct TradeNumbers {
    const char* name;
    float length;                              // metres
    float speed;                               // m/s, on the way
    float pull;                                // m/s^2: how fast it gets there, and stops
    float hold;                                // tonnes
    float stays;                               // seconds at a dock
};
extern const TradeNumbers kTradeNumbers[kTrades];

// A way from dock to dock: straight out, over some corners, straight in. Never through a post.
struct Course {
    std::vector<glm::dvec3> over;              // all places of it, the first and the last are the docks
    std::vector<double> far;                   // metres from its beginning to each of them
    bool from_gate = false, to_gate = false;   // of a lane: there it neither starts from rest nor stops
    double fast_from = 0, fast_to = 0;         // metres: between them it goes along the highway; both 0: it does not
    double rises = 0, sinks = 0;        // metres at its beginning and end that lead up from a pad and down to one (Dock::lift)
    double length() const { return far.empty() ? 0 : far.back(); }
};

struct Craft {
    uint32_t id = 0;                           // never given out twice
    Trade trade = Trade::Shuttle;
    Owner owner = Owner::Port;
    std::string name;
    // The order it follows.
    enum class Order : uint8_t { Waits, Carries, Fetches, Digs, Rounds, Brings, Runs } order = Order::Waits;       // Fetches: it flies empty to where its load is. Brings: people. Runs: for the nearest lane, since somebody has seen what it hides
    uint32_t from = 0, to = 0;                 // posts
    uint32_t dock_from = 0, dock_to = 0;
    Ware ware = Ware::Ore;
    double tonnes = 0;                         // in its hold
    uint32_t then_to = 0;                      // Fetches: where the load is to go
    double leaves = 0, arrives = 0;            // seconds
    enum class Hides : uint8_t { Nothing, Arms, Dust, Stolen } hides = Hides::Nothing;       // on this trip: what is not in its papers
    double hurry = 1;                          // so many times faster than usual; it takes some seconds to get there
    bool gone = false;                         // it does not come back
    double docked = -1e9;                      // since when it has been at the dock where it is, or was last
    Course course;
    // Or it goes its rounds in a group, and then nothing of what stands above moves it.
    int beat = -1;                             // of Life::beats
    uint32_t slot = 0;                         // 0: it flies ahead
    double joined = -1e9;
};

// A round that a group flies in formation, again and again.
struct Beat {
    Tube way;
    Owner owner = Owner::Watch;
    double speed = 120, ahead = 0;             // m/s; metres along it at the beginning
    uint32_t ships = 3;
    Trade leads = Trade::Patrol;               // what the first of them is
};

struct Life {
    std::vector<Post> posts;
    Highway highway;
    std::vector<Craft> craft;
    std::vector<Beat> beats;
    double now = 0;                            // seconds
    uint32_t next_id = 1;
    uint64_t chance = 1;
    double next_tick = 0;                      // when the posts work again, a little at a time
    struct Missing {
        Trade trade;
        Owner owner;
        double again;                          // seconds: when another one may come
        int beat = -1;
        uint32_t slot = 0;
    };
    std::vector<Missing> missing;
    struct Facts {
        uint64_t trips = 0, lost = 0;
        Goods carried = {};
    } facts;
};

// How many of each kind there shall be. Lost ones are replaced after a while, by whoever they belonged to, if his post has the parts for one.
using Fleet = std::array<uint32_t, kTrades>;
constexpr Fleet kFleet = {60, 20, 28, 20, 13, 26, 14, 10, 24, 34, 0};     // frigates only lead groups (Beat)
// The posts around a place of a system: itself, the smaller stations near it (System::posts), where its lanes begin, and the rocks in which somebody digs. All of it counted from that place.
// digs: docks beside rocks, from whoever has scattered them.
std::vector<Post> posts_around(const System& system, size_t place, std::vector<Dock> digs);
// The highway past all of them that stand still.
Highway highway_around(const std::vector<Post>& posts);
Life life_begin(std::vector<Post> posts, const Fleet& fleet, uint64_t seed, Highway highway = {}, std::vector<Beat> beats = {});
// The rounds that groups fly past those posts: the Watch most of them, and each of those who own something here.
std::vector<Beat> beats_around(const std::vector<Post>& posts);
// Time goes on. Never back. The same for whoever asks in one step or in a thousand.
void life_until(Life& life, double seconds);

struct Flown {
    glm::dvec3 at = {}, speed = {};
    glm::dquat facing = {1, 0, 0, 0};          // it looks along -Z
    float work = 0;                            // 0 to 1: how hard its engines work; below 0: it brakes
    bool docked = false;
    bool carried = false;                      // by the highway
    bool in_lane = false;                      // in a gate, but still to be seen: it has just gone, or comes at once
};
Flown craft_at(const Life& life, const Craft& craft, double seconds);
// It is gone, and what it carried. Whoever has waited for that waits longer.
void craft_lost(Life& life, uint32_t id);
// It drops all else and runs for the nearest lane, from where it is.
void craft_runs(Life& life, uint32_t id, const glm::dvec3& speed);
const Craft* craft_find(const Life& life, uint32_t id);

// What one reads who points at it, such as "40 t plates, Dipper to Kestrel".
std::string craft_says(const Life& life, const Craft& craft);
// Any way over such places, and where somebody with those numbers is on it after so many seconds: for whoever is flown but is no craft.
Course course_along(const std::vector<glm::dvec3>& over);
double course_seconds(const Course& course, const TradeNumbers& numbers);
Flown course_at(const Course& course, const TradeNumbers& numbers, double seconds);
void course_goes_round(const std::vector<Post>& posts, std::vector<glm::dvec3>& over);
// The way between two docks. For tests, and for whoever wants to draw it.
Course course_between(const std::vector<Post>& posts, const Highway& highway, uint32_t from, uint32_t dock_from, uint32_t to, uint32_t dock_to, float length, uint64_t& chance);
