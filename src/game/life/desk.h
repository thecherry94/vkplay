// What a station shows to a pilot who has landed: pages with rows, and what each of them does. No picture is made here (scenes/space/hud_station.cpp), so a test can shop as well.
#pragma once

#include "game/life/about.h"
#include "game/life/market.h"

#include <optional>

struct Desk {
    enum class Page : uint8_t { Market, Jobs, Cantina, Workshop, Leave, kCount } page = Page::Market;
    bool home = true;                   // he is asked where he wants to go: large cards, and nothing else
    int card = 0;                       // which of kCards
    int row = 0;
    int tonnes = 0;                     // on the page Trade: so many of the chosen ware; 0: as many as make sense (usual_tonnes)
    std::string says;                   // the answer to what he did last
    bool good = true;
    std::array<int, 3> heard = {};      // how much each guest of the cantina has told
    uint32_t post = UINT32_MAX;         // where; another one is another evening
    double since = 0;                   // seconds of Life
};
constexpr const char* kPages[] = {"Trade", "Jobs", "Bar", "Hangar", "Take off"};      // by Page
constexpr Desk::Page kCards[] = {Desk::Page::Jobs, Desk::Page::Market, Desk::Page::Cantina, Desk::Page::Workshop, Desk::Page::Leave};       // in the order in which they are shown

// The page Trade about one ware. What stands below `tonnes` is there for the chosen one only.
struct WareSeen {
    Ware ware = Ware::Ore;
    Deal deal = Deal::None;             // what he can do with it here
    double price = 0;                   // credits for the next tonne; 0: not traded here
    double has = 0, most = 0;           // tonnes in their store, and how many it takes
    double aboard = 0;                  // his own
    int tonnes = 0, goes = 0;           // so many he has chosen, and so many he could
    std::string stops;                  // why not more: "then it is full"
    double room = 0, taken = 0;         // of his hold: tonnes, and how many of them are something else
    bool wanted = true;                 // the places below want it; else they make it
    struct Place {
        std::string name;
        const char *what = "", *sign = "";        // "the Watch", and its emblem
        double metres = 0, price = 0;
        double gain = 0;                // on a tonne: what he would win who buys at the cheaper one of here and there and sells at the other
        bool best = false;              // for as many as he has chosen
    };
    std::vector<Place> places;          // at most three, the best price first
};
struct JobSeen {
    std::string what, done;             // "Delivery"; "2 of 5", if there is something to count
    double metres = -1;                 // below 0: nobody knows
    Danger danger = {"low", 1};
    double seconds = 0;
};
struct Sum { std::string says; double credits = 0; };
struct Filled { std::string name, unit; double now = 0, with = 0, most = 1; };      // a tank: how full it is, and how full it would be

// A row of the list on the left, and all that is said about it on the right.
struct DeskRow {
    std::string group;                  // over it, if it is the first one of several
    std::string sub, value;             // under its title, and at its end: "1,306"
    About about;
    std::optional<WareSeen> ware;
    std::optional<JobSeen> job;
    std::optional<Filled> tank;
    std::string place, ship;            // where he has to go, or the ship it is about: for a picture of it
    std::vector<Sum> sums;              // what it costs and what it brings, one after the other,
    std::optional<Sum> comes;           // and what comes of it: the one number that matters
    std::string comes_short;            // the same words where the number stands first: "credits more at Wren"
    std::string more, less;             // what the button does; and what else one could do, but seldom does. Empty: there is none
    std::string no;                     // why there is no button
    bool his = false;                   // something he has or has promised
};
struct DeskSeen {
    std::string title, what, sub;       // of the station: "Dipper", "smelter", "Pell Diggers, neutral"
    const char* sign = "kestrel";
    std::vector<DeskRow> rows;
    std::vector<std::pair<std::string, std::string>> cards;       // while he is asked: a name, and what waits there
};
DeskSeen desk_seen(const Journey& journey);

struct DeskHand {                       // what the hand wants in this step
    int page = -1, row = -1, moves = 0; // row: that one; moves: up and down
    int does = 0;                       // 1: what the button of the chosen row says, -1: what else there is, 2: Enter
    int amount = 0, tonnes = 0;         // on the page Trade: so many tonnes more or less; just so many
    bool all = false;                   // as much as goes, or as little
    int card = -1;                      // that one
    bool backs = false;                 // to the cards
};
// Takes what the hand wants. True: he wants to leave.
bool desk_step(Journey& journey, DeskHand& hand);
