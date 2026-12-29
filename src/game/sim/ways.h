// How to get from one place to another inside something one can fly into: a rock with caves, a mine, a dock. Looking ahead is not enough there: whoever only avoids walls circles before the
// one behind which the other one hides.
//
// It is found out once, from the measured distances alone (hull.h), so nobody has to draw it: places in the middle of whatever is free, which of them see each other, and for each pair of
// them the first step of the shortest way.
//
//     station.ways = ways_of(station.shape);                       // a fifth of a second the first time: for another thread
//     const Route way = way_to(station, me, other, 9);               // where to fly now
#pragma once

#include "game/sim/station.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <vector>

struct Ways {
    struct Node {
        glm::dvec3 at = {};             // in the station's own space
        double room = 0;                // metres to the nearest wall, at most as many as the shape knows
        bool inside = false;            // walls all around, or nearly
    };
    std::vector<Node> nodes;
    std::vector<uint16_t> next;         // [from * nodes + to]: the node after `from`; kNoWay
    std::vector<float> far;             // the same: metres
    static constexpr uint16_t kNoWay = UINT16_MAX;
};
constexpr double kWayWide = 12;         // metres on all sides that every way has: a light ship is 18 long

std::shared_ptr<const Ways> ways_of(const std::shared_ptr<const HullShape>& shape);       // the same one for the same shape

struct Route {
    bool found = false;
    bool straight = false;              // nothing is between the two: `next` is where one wants to go
    glm::dvec3 next = {};               // to be flown at
    double length = 0;                  // metres of all of it
};
// half: of the one who flies, in metres: so much room he needs.
Route way_to(const Station& station, const glm::dvec3& from, const glm::dvec3& to, double half);

// The whole way as places one after the other, for eyes: a rope pulled tight through the caves, so it cuts every corner that a ship of that size can cut. The last one is `to`; empty: there is no way.
std::vector<glm::dvec3> way_all(const Station& station, const glm::dvec3& from, const glm::dvec3& to, double half);

// Whether somebody there has walls around him.
bool way_inside(const Station& station, const glm::dvec3& at);
// A place inside, `least` to `most` metres of flight away from `from`, and not closer to `other` than that: to hide, or to turn. `from` itself if there is none.
glm::dvec3 way_aside(const Station& station, const glm::dvec3& from, const glm::dvec3& other, double least, double most, uint64_t& chance);
