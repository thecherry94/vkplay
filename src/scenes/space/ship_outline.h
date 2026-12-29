// A ship seen from above, as lines, out of its measured shape (game/sim/hull.h): for the display of its parts. Any ship that has been measured has one, however large.
#pragma once

#include "game/sim/hull.h"

#include <string>
#include <vector>

struct ShipOutline {
    std::vector<glm::vec4> lines;       // from x, z to x, z, in metres
    glm::vec2 low = {}, high = {};      // what they fill
};
ShipOutline outline_of(const HullShape& shape);
// "left engine": with its side, if there is more than one of its kind.
std::string part_name(const ShipParts& parts, size_t which);
