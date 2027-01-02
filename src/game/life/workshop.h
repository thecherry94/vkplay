// The workshop: a hall below the pad of a large station, into which the ship is lowered. There he chooses a place on his ship, a hatch for weapons or a part that can be made better, and sees what he chooses: a weapon comes out of its hatch;
// for another one it goes in, the hatch is closed for a moment while it is exchanged, and the other comes out. Nothing is paid before that, and whoever goes on without paying gets his own back.
#pragma once

#include "game/life/fitting.h"
#include "game/life/purse.h"

#include <array>

struct Journey;

enum class Bay : uint8_t { Laser, Gun, Missiles, Engines, Shields, Racks, Tank, Hold, Ships, Practice, Triggers, Ready, kCount };
constexpr int kBays = static_cast<int>(Bay::kCount);
constexpr const char* kBayNames[kBays] = {"Laser", "Gun", "Missiles", "Engines", "Shield generator", "Missile racks", "Fuel tank", "Hold", "Your ships", "Training", "Triggers", "Ready-made fittings"};
// The hall has three rooms, and one chooses between them first: "why is there not a clean separation in the UI between the parts of my ship I can upgrade and the training missions?" (Philipp, 2026-12-30).
enum class ShopRoom : uint8_t { Home, Fit, Ships, Training };
constexpr Bay kFitted[] = {Bay::Ready, Bay::Laser, Bay::Gun, Bay::Missiles, Bay::Engines, Bay::Shields, Bay::Racks, Bay::Tank, Bay::Hold, Bay::Triggers};        // the list of the workshop itself, in this order
constexpr ShopRoom room_of(int bay) { return bay < 0 || bay >= kBays ? ShopRoom::Home : bay == static_cast<int>(Bay::Ships) ? ShopRoom::Ships : bay == static_cast<int>(Bay::Practice) ? ShopRoom::Training : ShopRoom::Fit; }
constexpr bool is_hatch(int bay) { return bay >= 0 && bay < 3; }       // its number is that of a slot of Arms

struct Workshop {
    enum class State : uint8_t { Away, Sinks, There, Rises } state = State::Away;
    double since = 10;                  // seconds in it
    int card = 0;                       // at first: which room
    int bay = kBays;                    // where he looks; kBays: at none of them, he is choosing a room
    bool by_hand = false;               // the gun that he looks at, in a mount that he aims himself
    bool inside = false;                // his hand is in the list of what there is for that place, not in that of the places
    int offer = 0;                      // the row there
    Arms shown;                         // what lies in the hatches now, for the eyes
    ShipKind ship = ShipKind::Sparrow;  // which one stands in the hall: his own, or the one that he looks at in the list of ships
    std::array<float, 3> out = {};      // how far each hatch has let out what is in it, as Ship::armed
    bool boards = false;                // he goes over to his corvette as soon as it is dark
    int practice = -1;                  // he goes out for a fight against these as soon as it is dark (practice.h)
    double exchanges = 0;               // seconds that a closed hatch still needs
    std::string says;
    bool good = true;
    double said = 0;                    // seconds that these words still stand
};
struct WorkshopHand {                   // what the hand wants in this step
    bool opens = false, leaves = false; // from the station's screen, and back to it
    bool enters = false, backs = false, takes = false;      // into the list of a place, out of it, and: that one
    bool turns = false;                 // the other way to aim
    int moves = 0, card = -1, bay = -1, offer = -1;         // up and down; what the pointer has chosen
};
constexpr double kSinks = 1.7, kComesDown = 2.6;            // seconds: through the pad; and onto the clamps
constexpr double kFolds = 1.15, kExchanges = 0.45;          // of a weapon, one way; with the hatch closed

bool workshop_here(const Journey& journey);                 // where he lies there is one
constexpr bool in_workshop(const Workshop& w) { return w.state != Workshop::State::Away; }
void workshop_step(Journey& journey, WorkshopHand& hand);
// Where his ship is meanwhile, counted from where it rests on the pad, whose way up this is; and how dark it is before his eyes, 0 to 1.
glm::dvec3 workshop_place(const Workshop& workshop, const glm::dvec3& up);
constexpr double kBelow = 52;                               // metres from the pad to the hall
float workshop_dark(const Workshop& workshop);
bool has_bay(const Purse& purse, int bay);                  // whether the fighter that stands there has such a place: not every one has a hatch for missiles
// In the list of ships there are those that the yard sells, whatever else is his, and the corvette last. Which one of kOwn a row is; kOwnShips: the corvette.
size_t ship_in_row(const Purse& purse, int row);

// All that is said on the screen there.
struct WorkshopBar {
    std::string name, value;
    std::string says = {};              // against his own, in words: "53 % more"; empty: there is nothing to compare
    int better = 0;                     // 1 better, -1 worse than his own
    float by = 0;                       // and by how much, as a share of his own: 0.5 is half as much again, or half of it gone
};
struct Card { std::string name, says; };
struct WorkshopRow {
    std::string title, sub, value;
    bool his = false, dear = false;     // it is in his ship; he cannot have it now, for want of money or of room
    std::string group = {};             // over the first one of a group
    int level = 0, of = 0;              // small blocks: how far it is, or how hard
    int bay = -1;                       // of a place: its number
    int size = 0;                       // of a place for weapons: 1 to 4; 0: nobody asks
    uint8_t buttons = 0;                // that fire it: 1 the left one, 2 the right one
};
struct WorkshopFact { std::string name, value, unit; };
struct WorkshopLimit {                  // energy, weight, heat (fitting.h)
    std::string name;
    float now = 0, with = 0, most = 1;  // for a bar: as it is, and with what he looks at. Above `most` it does not fit, or is a warning
    std::string has, was, of, note;     // in words: "31", "27", "of 46", "15 left"
};
struct WorkshopSeen {
    std::vector<Card> cards;            // the rooms, while he chooses one
    std::vector<WorkshopRow> places, offers;
    bool aims = false, by_hand = false; // there are two ways to aim this one, and which of them he looks at
    std::string title, kind, text, how, button;     // of what he looks at; button: empty if there is nothing to pay
    std::string ability, does;          // of a ship: what the key B does there, its name and in words
    std::string changes;                // what it would change about his ship as a whole, in a line: "Turns 4 % slower."
    std::string needs, advice;          // in place of a button that he cannot press: what is missing, or that it is his already; and what he can do instead
    std::vector<WorkshopBar> bars;
    std::string than;                   // what they are measured against: "your beam laser"; empty: with nothing, he looks at his own
    std::string ship;                   // the one that stands there,
    std::vector<WorkshopFact> whole;    // and what it can do as a whole, with the part he looks at
    std::vector<WorkshopLimit> limits;  // and what it has only so much of
    std::string warns;                  // there is more in it than it can carry or feed: a pilot from before there were limits
};
WorkshopSeen workshop_seen(const Journey& journey);
