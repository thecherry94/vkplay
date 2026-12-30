// What a station shows to a pilot who has landed: pages with rows, and what each of them does. No picture is made here (scenes/space/hud.cpp), so a test can shop as well.
#pragma once

#include "game/life/about.h"
#include "game/life/purse.h"

struct Desk {
    enum class Page : uint8_t { Market, Jobs, Cantina, Workshop, Leave, kCount } page = Page::Market;
    bool home = true;                   // he is asked where he wants to go: large cards, and nothing else
    int card = 0;                       // which of kCards
    int row = 0;
    std::string says;                   // the answer to what he did last
    bool good = true;
    std::array<int, 3> heard = {};      // how much each guest of the cantina has told
    uint32_t post = UINT32_MAX;         // where; another one is another evening
    double since = 0;                   // seconds of Life
};
constexpr const char* kPages[] = {"Trade", "Jobs", "Bar", "Hangar", "Take off"};      // by Page
constexpr Desk::Page kCards[] = {Desk::Page::Jobs, Desk::Page::Market, Desk::Page::Cantina, Desk::Page::Workshop, Desk::Page::Leave};       // in the order in which they are shown

// A row of the list on the left, and all that is said about it on the right.
struct DeskRow {
    std::string sub, value;             // under its title, and at its end: "1,306"
    About about;
    std::string less, more;             // what its two buttons do; empty: there is none
    bool his = false;                   // something he has or has promised
};
struct DeskSeen {
    std::string title, sub;             // of the station
    std::vector<DeskRow> rows;
    std::vector<std::pair<std::string, std::string>> cards;       // while he is asked: a name, and what waits there
};
DeskSeen desk_seen(const Journey& journey);

struct DeskHand {                       // what the hand wants in this step
    int page = -1, row = -1, moves = 0; // row: the pointer lies on it; moves: up and down
    int does = 0;                       // -1: the left button of the chosen row, 1: the right one, 2: whichever there is
    bool all = false;                   // as much as goes
    int card = -1;                      // that one
    bool backs = false;                 // to the cards
};
// Takes what the hand wants. True: he wants to leave.
bool desk_step(Journey& journey, DeskHand& hand);
