// A ship seen from above, as lines, out of its measured shape (game/sim/hull.h): for the display of its parts. Any ship that has been measured has one, however large. One whose parts lie above each other is seen from its right side.
#pragma once

#include "game/sim/hull.h"

#include <string>
#include <vector>

struct ShipOutline {
    std::vector<glm::vec4> lines;       // from x, z to x, z, in metres
    glm::vec2 low = {}, high = {};      // what they fill
    bool upright = false;               // from the side: then x is how far down, and z as always
    glm::vec2 seen(const glm::vec3& place) const { return {upright ? -place.y : place.x, place.z}; }
};
ShipOutline outline_of(const HullShape& shape, bool upright = false);
// Whether one tells its parts apart from the side, and from above not.
bool stands_upright(const ShipParts& parts);
// "left engine": with its side, if there is more than one of its kind.
std::string part_name(const ShipParts& parts, size_t which);
