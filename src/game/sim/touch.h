// Things that touch each other. For this a rock is a ball, and a ship is up to 32 balls that fill its hull (hull.h), or three in a row if nobody has measured it.
//
// Whatever moves is followed along its whole way of a step, since at 400 m/s a step is 3.3 m long, and a small rock would
// lie between two places.
#pragma once

#include "game/sim/hull.h"
#include "game/sim/station.h"
#include "game/sim/world.h"

#include <array>
#include <memory>
#include <optional>


struct Life;

struct Rock {
    glm::dvec3 place = {};
    float size = 1;                       // m: radius of the ball that stands for it, 1 to 200
    uint32_t shape = 0;                   // which of the renderer's shapes, any number
    glm::quat turned = {1, 0, 0, 0};
    bool operator==(const Rock&) const = default;
};

// All that stands in the way. The rocks, and which of them lie in which cube of the space they fill: they never move. And the station, if there is one.
struct RockGrid {
    RockGrid() = default;
    explicit RockGrid(std::vector<Rock> all);

    std::vector<Rock> rocks;
    std::optional<Station> station;       // no rock is close to it
    std::vector<Station> others;          // smaller ones around it, which rest
    std::shared_ptr<const Life> lives;    // who lives and works around it, as it is when somebody comes for the first time (life/life.h)

    // The numbers of all rocks that a ball of this radius touches on its way, in rising order. `out` is emptied first.
    void rocks_beside(glm::dvec3 from, glm::dvec3 to, float radius, std::vector<uint32_t>& out) const;

private:
    glm::dvec3 low = {};
    double cell = 1;
    glm::ivec3 cells = {};
    std::vector<uint32_t> first, held;    // the rocks of cube i are held[first[i]] to held[first[i + 1]]
};

// How far a ball of this radius gets in that direction (of length 1) before it touches a rock: `length` if it touches none.
// `which`: the number of that rock, or kTheStation.
constexpr uint32_t kTheStation = UINT32_MAX;      // and kTheStation - 1 - i: others[i]
constexpr bool is_station(uint32_t which) { return which > UINT32_MAX - 1000; }
float ray_to_rock(const RockGrid& rocks, const glm::dvec3& from, const glm::dvec3& direction, float length, float radius = 0, uint32_t* which = nullptr);

// Where its surface looks to there, for whoever has touched it.
glm::dvec3 normal_of(const RockGrid& rocks, uint32_t which, const glm::dvec3& at);

struct Ball {
    glm::dvec3 place = {};
    double radius = 0;
};
struct Balls {
    std::array<Ball, kMostHullBalls> all;
    size_t count = 0;
    const Ball* begin() const { return all.data(); }
    const Ball* end() const { return all.data() + count; }
};
Balls ship_balls(const Ship& ship, const Tuning& tuning);
// Metres from its middle to the farthest point of any of them.
float ship_reach(const Ship& ship, const Tuning& tuning);

// A point goes from `from` by `way`, both seen from the middle of a ball: after which share of the way does it touch the ball? 2: not on
// this way. 0: it is inside already and goes deeper.
double touches_after(const glm::dvec3& from, const glm::dvec3& way, double radius);

// Where a ship was before this step.
struct Before {
    glm::dvec3 place;
    glm::dquat facing;
};

// Ships have just moved. Whatever they have met on the way stops them, pushes them away and costs hull. Afterwards nobody is in a rock,
// provided that nobody was before.
void touch_step(World& world, std::span<const Before> before, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events);
