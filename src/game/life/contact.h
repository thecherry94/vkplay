// The player and everybody around Kestrel: he hails them, looks into their holds, hits them or helps them, and they answer, remember, run or shoot. What they say is true, unless they have something to
// hide.
#pragma once

#include "game/life/standing.h"
#include "game/sim/world.h"

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

struct Journey;

// What the hand wants, said once for each picture. The questions are taken by the next step.
struct ContactHand {
    uint32_t target = 0;                // a ship
    bool scans = false;                 // held
    bool hails = false;                 // pressed: begins to talk, or ends it
    int post = -1;                      // whom he hails if there is no target: one of Life::posts
    bool station = false;               // he means that one, whatever his target is
    int answer = 0;                     // 1 to 4
};

struct Reply {                          // what somebody says to the player himself
    std::string who, words;
};

struct Contact {
    Standing standing;
    // Looking into a hold.
    uint32_t scans = 0;                 // a craft
    double scanned = 0;                 // seconds
    struct Seen {
        double leaves;                  // of which trip: the next load is another one
        std::string hold;
        bool caught = false;            // with something that is not in its papers
    };
    std::map<uint32_t, Seen> seen;      // by craft
    std::map<uint32_t, int> looks;      // how often he has looked at somebody's
    struct Struck {                     // whom he has hit
        double since, last, told;       // seconds of Life
        int times = 0;
    };
    std::map<uint32_t, Struck> struck;
    double last_hit = -1e9;             // on anybody who had done nothing
    // His weapons are out although nobody fights.
    double drawn = 0;                   // seconds
    double ordered = -1e9;              // when the Watch has told him to put them away,
    std::string ordered_by;             // which of them; empty: he has done so, or it has gone into his file
    uint32_t stares = 0;                // a craft before his barrels,
    double stared = 0;                  // and for how long
    std::map<uint32_t, double> feared;  // when somebody has said something about it
    // A talk.
    uint32_t talks = 0;                 // with a craft,
    int talks_post = -1;                // or with a station
    std::vector<std::string> choices;   // what he can say; empty: nobody talks
    std::optional<Reply> reply;         // taken by whoever shows it
    bool welcomed = false;              // in the berth where he lies
    double landed = -1e9;
    double sorry = -1e9;                // when he last said that it was a mistake
    // What has changed, for the eyes.
    struct News {
        Owner owner;
        double by, at;
    };
    std::vector<News> news;
    // The Watch comes for whoever has gone too far.
    std::vector<uint32_t> hunters;
    double hunt_in = 6;                 // seconds
    int hunts = 0;
    std::set<uint32_t> enemies;         // of the step before
    struct {
        std::string name;
        double at = -1e9;
        bool lost = false;
    } last_raid;
};
constexpr double kScanTakes = 3, kScanWithin = 1200, kTalksWithin = 4000, kStationHears = 15000;

// Once in a step, after the fight and after raid_step.
void contact_step(Journey& journey, ContactHand& hand, std::vector<Event>& events);
// Out of the berth, with a word from the controller.
void contact_leaves(Journey& journey);
// Another round begins: he has paid for it.
void contact_forgives(Contact& contact);
// What is in somebody's hold, truly.
std::string hold_of(const Craft& craft);
