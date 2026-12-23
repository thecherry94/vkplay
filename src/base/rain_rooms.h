// What keeps rain out besides the roof: the walls. The map from above
// (rain_map.h) sees a house as a high roof, under which gusts would reach far
// in. Here each square under a roof looks outwards, to see whether a gust finds
// a way in at all. Used by rain_map_build only.
#pragma once

#include "base/rain_map.h"

#include <array>
#include <vector>

using RainTriangle = std::array<glm::vec3, 3>;      // in the world

// Fills in RainSquare::lid, and `shelter` where the way in is longer than the
// way to the edge of the roof. `lowest`: the height of the lowest surface in
// each square, kNothingBelow where there is none. False: too much work, and the
// map is as it was.
constexpr float kNothingBelow = 1e9f;
bool rain_find_rooms(RainMap& map, const std::vector<float>& lowest, const std::vector<RainTriangle>& triangles);
