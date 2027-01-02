// What the player owns and what he has promised: money, a hold, things for his ship, and jobs. Everything he buys was in somebody's store, and what he sells lies there afterwards.
#pragma once

#include "game/life/life.h"

#include <array>

struct Journey;

struct Job {
    enum class Kind : uint8_t { Haul, Passenger, Raiders, Nest, Smuggle, Corvette, Parcel } kind = Kind::Haul;
    uint32_t from = 0, to = 0;          // posts; to: where he has to land
    Ware ware = Ware::Food;
    double tonnes = 0;                  // that lie in his hold for it, and that he cannot sell
    double pay = 0;
    double until = 0;                   // seconds of Life: then it is worth nothing any more
    int count = 0, done = 0;            // raiders
    std::string who;                    // who asks for it, or travels
    std::string text;                   // in a few words, such as "8 t of food to Rook"
    std::string why;
};

// The fighters that one can own. Each has weapons and upgrades of its own, and all that he does not fly lie at Kestrel.
struct OwnShip {
    ShipKind kind;
    const char *name, *what, *how, *text;           // how: to fly it, in a few words
    const char *does, *ability;                     // what the key B does: its name, and in words
    double price, hold, hold_more, tank;            // credits, 0: no yard sells it; tonnes, and more with each larger hold
};
constexpr size_t kOwnShips = 6, kFirstShip = 5;     // what a career begins with: the Gnat. Who has flown before 2027 has the Sparrow as well
extern const OwnShip kOwn[kOwnShips];
struct Parked {
    bool his = false;
    Arms arms;
    int holds = 0, racks = 0, coils = 0, tanks = 0, jets = 0;
    double fuel = 1e9;                              // more than fits: full
};

struct Purse {
    double credits = 1200;
    Goods hold = {};                    // tonnes, his own
    int holds = 0, racks = 0, coils = 0, tanks = 0, jets = 0;     // what the yard has built in: each at most twice
    Arms arms;                          // what is in the hatches of his fighter,
    size_t fighter = 0;                 // which is this one of kOwn. What stands above and `fuel` is that ship's;
    std::array<Parked, kOwnShips> parked;           // the others lie here meanwhile
    double fuel = 4;                    // tonnes in the tank of the ship that he flies,
    double fuel_other = 12;             // and in that of the one that lies at the station
    bool corvette = false, flies = false;       // it is his; and he is in it, not in the fighter
    int night = 0;                      // the first night (story/night.h): 0 never flown, else 1, and 2 for each generator and the mouth that he has broken: 2, 4, 8, and 16 if her people got out
    double owes = 0;                    // credits, for it
    bool burns = false;                 // the whole drive has set in
    std::vector<Job> jobs;
    struct News {
        std::string text;
        bool good;
        double at;
    };
    std::vector<News> news;             // for the eyes
    struct Paid { std::string text; double credits; };
    std::vector<Paid> paid;             // when he landed here: it stands over the station's screen until he leaves
    uint8_t met = 0;                    // which kinds of raiders he knows (raiders.h)
    double corvette_from = 0;           // seconds of Life: before that nobody has seen another one
    double watched = 0;                 // seconds that a patrol has been looking at him
};
// The corvette of his own, the Petrel. So much of its price at once, the rest is owed: a share of whatever a job pays goes there until it is done.
constexpr double kCorvetteCosts = 48000, kCorvetteDown = 9000, kOwesShare = 0.25, kCorvetteBack = 4000;       // the last: for bringing it back after it has been shot down
constexpr double kCorvetteHold = 60, kCorvetteTank = 12;      // tonnes
constexpr bool owns(const Purse& purse, size_t which) { return which == purse.fighter || purse.parked[which].his; }
ShipKind flown_kind(const Purse& purse);    // what he sits in
// He changes from one of his fighters into another. What is in the hold comes along: ask before whether it fits.
void fighter_takes(Purse& purse, size_t which);
double hold_of(const Purse& purse, size_t which);           // tonnes in that fighter
double tank_of(const Purse& purse, size_t which);
constexpr double kBackShare = 0.05;         // of its price, for a ship that was lost
Arms arms_of(const Purse& purse);           // in the ship that he flies
// He pays off so much, or as much as he has and owes. Returns how much it was.
double owes_paid(Purse& purse, double credits);
double hold_room(const Purse& purse);       // tonnes in all
double hold_used(const Purse& purse);       // with what he carries for others
constexpr size_t kMostJobs = 4;
// book-begin: small-work
// Small work for a small ship. In a Gnat there is one folding seat and room for a few crates: a passenger pays less for that seat and there is only one, a small lot brings what a small lot is worth, bounties are for one
// or two raiders, and there are always parcels, which fit behind any seat. Otherwise 6,000 credits for the next ship were earned in twelve minutes (test_career).
constexpr bool is_small(ShipKind kind) { return kind == ShipKind::GnatOwn; }
constexpr double kFoldingSeat = 0.33, kFullLot = 8;     // of what others pay; tonnes: with less than that the way is paid for by its share
// book-end: small-work
constexpr double kCorvetteRests = 2700;     // seconds after one has been shot down until there is a price on the next

// Fuel is for his own drive; the highway and the lanes cost nothing. Whoever has none left still gets everywhere, slowly.
double tank_room(const Purse& purse);       // tonnes
constexpr double kBurnsCruise = 0.005, kBurnsWhole = 0.009, kBurnsToBegin = 0.30;       // tonnes a second, and once when the whole drive sets in
void fuel_step(Journey& journey);           // once in a step
double fuel_price(const Post& post, double standing);       // credits for a tonne, into the tank. Every station has some, but not every one has much of it
// As much as goes into it, as is there and as he can pay. Returns how much it was.
double fuel_filled(Journey& journey, uint32_t post);
double fuel_would_fill(const Journey& journey, uint32_t post);

// Credits for a tonne. Dear where little is left, cheap where the stores are full.
double price_middle(const Post& post, Ware ware);
double price_he_pays(const Post& post, Ware ware, double standing);         // 0: they do not sell it
double price_he_gets(const Post& post, Ware ware, double standing);         // 0: they do not want it
// So many tonnes, or as many as go. Returns how many it were.
double buys(Journey& journey, uint32_t post, Ware ware, double tonnes);
double sells(Journey& journey, uint32_t post, Ware ware, double tonnes);

// What a station has to offer just now: the same for a while, whoever asks and however often.
std::vector<Job> jobs_at(const Journey& journey, uint32_t post);
// Empty: he has it. Else why not; job_refused only says so.
std::string job_refused(const Journey& journey, const Job& job);
std::string job_taken(Journey& journey, const Job& job);
void job_dropped(Journey& journey, size_t which);
// Once in a step: what has been done, what is too late, and a patrol that looks into HIS hold.
void purse_step(Journey& journey, const std::vector<Event>& events);
// He has landed there.
void purse_lands(Journey& journey, uint32_t post);
// His ship is lost: with it everything that was in it.
void purse_lost(Purse& purse);

struct Fitting {
    const char *name, *does;
    int Purse::* has;
    double price[2];
};
extern const Fitting kFittings[5];
// Weapons that a yard sells: [slot][which], slots as in Arms: laser, gun, missiles. The first of each is what every fighter is built with.
struct ArmForSale {
    const char *name, *does, *how;      // how: to fly with it, in a few words
    double price;
};
constexpr double kSizeCosts[4] = {1, 1.6, 2.4, 3.4};          // times, by the size of the mount; a pair is one price
extern const ArmForSale kArmsForSale[3][kArmsOfEach];
const ArmForSale& arm_sold(const Arms& arms, size_t slot, uint8_t which);     // the same, or what is built into this ship and cannot be exchanged
extern const char* const kArmSlots[3];
// Slots of a fighter: what shines (its first mount), what throws something (its second), and missiles. Which of kArmsForSale is in it, and putting another one in; its size, mount and groups stay.
uint8_t arm_in(const Arms& arms, size_t slot);
void arm_put(Arms& arms, size_t slot, uint8_t which);
constexpr double kFixedCosts = 0.7;     // times: a mount that does not aim for itself is the simpler one
double arm_price(const Arms& arms, size_t slot);        // of what is in it
constexpr double kTakenBack = 0.7;      // the share of its price for the one that comes out
double arm_costs(const Purse& purse, size_t slot, uint8_t which, bool fixed = false);          // for him, with what he gets for the old one; below 0: he is paid
float burst_more(const Purse& purse);       // how many times faster than out of the yard his ship is in a burst
