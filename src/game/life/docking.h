// The player lands at a station: by his own hand along rings of light, or the station takes the ship and flies it in. Then it rests in its berth until he leaves.
#pragma once

#include "game/life/life.h"
#include "game/sim/system.h"
#include "game/sim/world.h"

struct Journey;

struct Docking {
    enum class State : uint8_t { None, ByHand, Automatic, Settles, Docked, CastsOff } state = State::None;
    uint32_t post = 0;                  // of Life::posts
    int dock = kPad;                    // of its docks (Post::guest), or one of the two below
    static constexpr int kPad = -1, kQuay = -2;       // the pad in the harbour's hall; and for ships that find no room in there the quay above it
    bool large = false;                 // a ship of 150 metres: away from the quay it is moored in free space before the dock, and a boat brings him over
    std::vector<glm::dvec3> way;        // from far out to where he rests, counted from the large station
    glm::dvec3 out = {0, 0, 1};         // which way is out, there
    double since = 0;                   // seconds in this state
    Course course;                      // Automatic
    glm::dvec3 from = {};               // Settles: where he was
    glm::dquat turned = {1, 0, 0, 0};
    // By hand: how he does it.
    double left = 0, beside = 0;        // metres to go, and beside the line
    float limit = 0;                    // m/s that are asked for here
    double good = 0, all = 0;           // seconds, those that were well flown and all of them
};
constexpr bool holds_ship(Docking::State s) { return s == Docking::State::Automatic || s == Docking::State::Settles || s == Docking::State::Docked || s == Docking::State::CastsOff; }

// The quay of the large station, seen from its harbour (SmallStation, `stands`): the middle of the ship that lies there, which looks along x. The same in tools/space/quay.py.
constexpr double kQuayClear = 48;           // metres to the side, away from the quay: there it comes in and goes out, since its engines are wider than the arms leave room for
constexpr glm::dvec3 kQuayAt = {0, 340, 300};                              // where `post Quay` stands in system.txt
const SmallStation* harbour_of(const System& system, size_t place);        // nullptr: that station has none
const SmallStation* quay_of(const System& system, size_t place);
// He lies there from now on, as if he had come: after another evening, or in another ship.
void docking_lies(Journey& journey, uint32_t post);
// He changes ships at the quay of the large station: into the corvette, or back into his fighter on the pad. Empty: done; else why not.
std::string docking_takes(Journey& journey, size_t which);       // another one of his fighters, by its number in kOwn, in the hall below the pad. Empty: he is in it
std::string docking_boards(Journey& journey, bool corvette);

// Somebody has asked for a berth. Empty: he gets one; else why not.
std::string docking_asks(Journey& journey, uint32_t post);
void docking_automatic(Journey& journey);
// He leaves, or thinks better of it.
void docking_ends(Journey& journey);
// Once in a step, after the fight: moves the ship as long as the station holds it. True: it has just come to rest.
bool docking_step(Journey& journey);
// 0 to 1: how well he has flown in.
double docking_score(const Docking& docking);
