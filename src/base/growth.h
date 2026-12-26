// What grows follows whoever walks: which squares of plants stand around a place, worked out from the map alone (growth_map.h). The same place gives the same squares,
// down to the blade, however one got there. Plain functions; no GPU involved.
#pragma once

#include "base/growth_map.h"
#include "base/model_data.h"

#include <vector>

// Deliberate mistakes (--set break=N).
constexpr int kBreakGrowsTwice = 911;       // a large square stays when it is divided
constexpr int kBreakOverRoads = 912;        // large squares ask only what grows in their middle
constexpr int kBreakOtherBlades = 913;      // which blades stand there depends on how one got there
constexpr int kBreakGrowsLevel = 914;       // feet do not follow the ground

// How far the squares of each size reach, in metres from whoever looks. The first and the second end where the change to the next one is not seen (docs/book, "What grows follows whoever walks").
struct GrowthReach {
    float fine = 45, middle = 90, last = 300;
    bool operator==(const GrowthReach&) const = default;
};
// The same for somebody who is so many metres above the ground: what lies below them is that far away as well, and needs no fine squares. They go twice as fast
// as the distance asks for, since from above one sees where they end: at 48 metres only the largest are left. In steps, so that not every beat of a wing
// changes everything; a hill or a roof counts as nothing.
GrowthReach growth_from_above(const GrowthReach& reach, float above);
constexpr uint32_t kMostGrown = 20'000;     // squares and small things at one time

constexpr uint8_t kSmallThing = 255;

// One square, or one small thing, and how it stands. Two that have the same `place` are the same in all other ways.
struct GrownSquare {
    uint64_t place = 0;
    glm::vec2 at = {};                      // its middle, x and z
    uint32_t mesh = 0;                      // of the model, in the order of its file
    uint8_t kind = 0, size = 0;             // in GrowthMap::kinds, counted from 0; or kSmallThing, and `place` ends with its number in GrowthMap::things
    uint8_t quarters = 0;                   // so often it is turned by a quarter, beyond its rows
    uint8_t unused = 0;
};

// What of the map lies on the same grid: kinds whose rows run the same way, in squares of the same sizes.
struct GrowthGrid {
    glm::vec2 rows = {1, 0};
    float metres[3] = {1, 4, 8};
    std::vector<uint8_t> has;               // for each number of the map: whether it stands on this grid
    bool walls = false;                     // whether one of those is GrowthKind::wall
};
std::vector<GrowthGrid> growth_grids(const GrowthMap& map);
float growth_sways(const GrowthMap& map, const GrownSquare& square);
const GrowthThing& growth_thing(const GrowthMap& map, const GrownSquare& square);        // only of a small thing

// All squares and small things around `eye`, sorted by their place. mistake: one of those above.
void growth_squares(const GrowthMap& map, const std::vector<GrowthGrid>& grids, glm::vec2 eye, const GrowthReach& reach, std::vector<GrownSquare>& out, int mistake = 0);

// What has to go and what comes when `before` becomes `after`: numbers in either list, both of which are sorted.
struct GrowthChange {
    std::vector<uint32_t> goes, comes;
};
GrowthChange growth_change(const std::vector<GrownSquare>& before, const std::vector<GrownSquare>& after);

// Where the eye is taken to be: it goes on in steps, and between two of them nothing changes. `last`: what this returned before.
glm::vec2 growth_step(glm::vec2 last, glm::vec2 eye, float metres_a_second);

// How high the ground is that is drawn, for whatever stands on it: the triangles of one mesh, sorted into squares of eight metres.
struct GrowthGround {
    glm::vec2 corner = {};
    glm::ivec2 cells = {};
    std::vector<uint32_t> number;               // of each cell's list of triangles, or 2^31 and more: that of the first of 32 by 32 lists
    std::vector<uint32_t> first, in_cell;       // where each list begins, and at the end how many there are; numbers of triangles
    std::vector<glm::vec3> corners;             // three for each triangle, in the world

    // Of the highest triangle there; 0 where there is none.
    float operator()(glm::vec2 at) const;
};
// `place`: where the mesh stands. Only what lies within the map is kept.
GrowthGround growth_ground(const GrowthMap& map, const ModelData& data, uint32_t mesh, const glm::mat4& place);

// How a square is placed: on the ground, whose height is asked for at the middles of its sides, upright, as tall as the map says and leaning with it. `ground`: a GrowthGround, or
// any other function of a place.
glm::mat4 growth_upright(const GrowthMap& map, const GrownSquare& square, float height, glm::vec2 slope);
template <typename Ground> glm::mat4 growth_stands(const GrowthMap& map, const GrownSquare& square, const Ground& ground, int mistake = 0)
{
    if (square.kind == kSmallThing) return growth_upright(map, square, 0, {});         // it brings its own height
    const float half = map.kinds[square.kind].sizes[square.size].metres / 2;
    const glm::vec2 x(half, 0), z(0, half), rises(ground(square.at + x) - ground(square.at - x), ground(square.at + z) - ground(square.at - z));
    return growth_upright(map, square, ground(square.at), mistake == kBreakGrowsLevel ? glm::vec2(0) : rises / (2 * half));
}
