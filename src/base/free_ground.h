// Where somebody can stand in a scene, and how high the ground is there: a map from above, one square of 20 cm beside the other. People who leave their way ask it, on the
// processor and in every frame, so it cannot be the scene itself. check_people writes it (ground=), as a picture beside people.txt, which names it.
#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <filesystem>
#include <vector>

struct FreeGround {
    glm::vec2 corner = {};             // x and z of its first square
    float square = 0.2f;               // metres
    int width = 0, depth = 0;          // squares along x and z. 0: there is no map, and nobody knows anything
    std::vector<uint8_t> what;         // row by row. 0: a wall, a table, or nothing at all; else a ground on which there is room for a body, (n - 51) centimetres high
};
constexpr int kGroundZero = 51;

// False: not free, or outside of the map.
bool free_ground(const FreeGround& map, glm::vec3 at);
// The height of the ground there; where the map knows of none, `otherwise`.
float free_ground_height(const FreeGround& map, glm::vec3 at, float otherwise);

// `picture`: grey, one pixel for each square.
bool free_ground_read(const std::filesystem::path& picture, glm::vec2 corner, float square, FreeGround& out);
bool free_ground_write(const std::filesystem::path& picture, const FreeGround& map);
