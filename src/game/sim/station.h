// A space station as the rules know it: a shape that answers how far it is to its surface. Balls would not do: one flies through its ring and into its bay.
//
// Without a `shape` it is Kestrel. Its numbers are those of tools/space/station.py, which builds what one sees; tools/check_station.cpp compares both. What is thinner than
// two metres, such as an antenna, is not in it. With one it is whatever has been measured, such as the mine, and rests.
#pragma once

#include "game/sim/hull.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <string>

struct Ways;                                  // ways.h
struct Station {
    glm::dvec3 place = {};
    glm::dmat3 stands = glm::dmat3(1);        // its own axes in the world; it turns around the third, and its bay is open towards that
    glm::dvec2 turned = {1, 0};               // cosine and sine of how far it has turned
    std::shared_ptr<const HullShape> shape;
    std::string file = "kestrel";              // what stands there, as Place::file says
    std::shared_ptr<const Ways> ways;          // through its caves and halls, for pilots; nullptr: nobody has looked for any
};
// At the rim one weighs as much as on Earth: 575 metres from the middle that takes 48 seconds for a turn.
constexpr uint64_t kStationSteps = 5772;      // of the world, for a turn
constexpr double kStationReach = 850;         // m: nothing of Kestrel is farther from its middle

Station station_at(const glm::dvec3& place, const glm::dvec3& looks, std::shared_ptr<const HullShape> shape = nullptr, std::string file = "kestrel");
// As it stands in that step of the world.
void station_turns(Station& station, uint64_t step);
// Cosine and sine, the same on every computer: libraries differ in the last digit.
glm::dvec2 station_turned(uint64_t step);

// Metres to its surface, below 0 inside. Never more than there are, but sometimes less when it is still far away.
double station_distance(const Station& station, const glm::dvec3& at);
// The direction in which that grows fastest, of length 1.
glm::dvec3 station_normal(const Station& station, const glm::dvec3& at);
// How fast its surface moves there, m/s.
glm::dvec3 station_speed(const Station& station, const glm::dvec3& at);
// How far a ball gets in this direction (of length 1) before it touches it; `length` if it does not. Whoever touches it already and moves away from it is free.
double ray_to_station(const Station& station, const glm::dvec3& from, const glm::dvec3& direction, double length, double radius);
