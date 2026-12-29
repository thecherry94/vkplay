// The player lands at a station: by his own hand along rings of light, or the station takes the ship and flies it in. Then it rests in its berth until he leaves.
#pragma once

#include "game/life/life.h"
#include "game/sim/world.h"

struct Journey;

struct Docking {
    enum class State : uint8_t { None, ByHand, Automatic, Settles, Docked } state = State::None;
    uint32_t post = 0;                  // of Life::posts
    int dock = -1;                      // of its docks (Post::guest); -1: the pad in the harbour's hall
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
constexpr bool holds_ship(Docking::State s) { return s == Docking::State::Automatic || s == Docking::State::Settles || s == Docking::State::Docked; }

// Somebody has asked for a berth. Empty: he gets one; else why not.
std::string docking_asks(Journey& journey, uint32_t post);
void docking_automatic(Journey& journey);
// He leaves, or thinks better of it.
void docking_ends(Journey& journey);
// Once in a step, after the fight: moves the ship as long as the station holds it. True: it has just come to rest.
bool docking_step(Journey& journey);
// 0 to 1: how well he has flown in.
double docking_score(const Docking& docking);
