// What grows where: a map with one number for each square metre, and a short list of what the numbers mean. Beside it small things that somebody has put in their places, one by one:
// tufts, stones, grass along a fence. A program that makes land writes both beside the model (<its name>.growth), and growth.h puts them around whoever walks there. No GPU involved.
//
// Heights are not in it. Plants stand on the triangles of the ground that is drawn, and those know them.
#pragma once

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// book-begin: growth-kind
// One thing that covers the ground: a meadow full of sorrel, wheat whose rows run that way.
struct GrowthKind {
    // Its squares. The first size has every blade and is for who stands beside it, the others are larger and thinner. A size has several meshes, one as good as the other.
    struct Size {
        float metres = 1;
        uint32_t first = 0, count = 0;          // in GrowthMap::meshes
    };
    Size sizes[3];
    glm::vec2 rows = {1, 0};                    // where the X axis of its squares points to, as x and z
    uint32_t family = 0;                        // kinds of one family grow into each other: a larger square may stand on several of them
    uint32_t turns = 1;                         // 4: a square may be turned by quarters, 2: by halves
    float sways = 0;                            // how far it gives way to the wind (sway.h)
    float leans = 0;                            // how much of the map's leaning it takes
    float least = 1, most = 1;                  // how tall it is, times its mesh, where the map says 0 and 255
    // Metres from one lane to the next, across the rows: a pair of wheel marks, or a row of hay; 0: there are none. Then `first_lane` and the one after it are the squares of the first size
    // beside its middle, which is at their edge on the side of -Z, and next to those. Two squares of the second size from one lane to the next: they have one at the same edge.
    float lanes = 0;
    uint32_t first_lane = 0;
    uint32_t wall = 0;                          // 1: a field of it ends in a wall, light or in the shade, which is seen from further away than single blades, and so are the edges of what grows before it
};
// book-end: growth-kind

constexpr int kGrowthPiece = 32;                // metres. The map consists of such pieces, and one that has a single kind is a single number
constexpr int kTallEvery = 4, kLeanEvery = 8;   // metres from one number to the next
constexpr uint32_t kMixedPiece = 256;           // from here on a piece says which of GrowthMap::cells are its own

struct GrowthThing {
    glm::vec4 rows[3] = {};                     // its place, as the upper three rows of a matrix
    uint32_t mesh = 0;                          // in GrowthMap::meshes
    float sways = 0, reach = 60;                // from so many metres on nobody misses it
    uint32_t name = 0;                          // in GrowthMap::names
};

using GrowthName = std::array<char, 16>;         // ends with a 0
GrowthName growth_name(std::string_view text);   // as much of it as fits

struct GrowthMap {
    glm::ivec2 corner = {}, pieces = {};        // where it begins, in whole metres, and how many pieces it has, along x and z
    std::vector<GrowthKind> kinds;              // a cell with the number n grows kinds[n - 1]; 0: nothing
    std::vector<uint32_t> meshes;               // of the model, in the order of its file
    std::vector<uint32_t> piece;                // row by row: a number of the map, or kMixedPiece and more
    std::vector<uint8_t> cells;                 // 32 rows of 32 for each mixed piece
    std::vector<uint8_t> tall;                  // at the corners of a grid: (pieces.x * 8 + 1) in a row
    std::vector<glm::i8vec2> lean;              // likewise, (pieces.x * 4 + 1) in a row; 127: a metre aside for each metre of height
    std::vector<GrowthThing> things;            // sorted by the piece they stand in
    std::vector<GrowthName> names;              // what they are, for whoever checks the land
    std::vector<uint32_t> first_thing;          // for each piece where its own begin, and at the end how many there are
    uint32_t ground = 0;                        // the mesh on which all of it stands, in the order of the model's file
    float farthest = 0;                         // the largest reach of all things; not in the file

    bool empty() const { return pieces.x == 0; }
};

// What grows there, 0 outside of the map.
inline uint32_t growth_at(const GrowthMap& map, glm::vec2 at)
{
    const glm::ivec2 cell = glm::ivec2(glm::floor(at)) - map.corner;
    if (cell.x < 0 || cell.y < 0 || cell.x >= map.pieces.x * kGrowthPiece || cell.y >= map.pieces.y * kGrowthPiece) return 0;
    const uint32_t piece = map.piece[static_cast<size_t>(cell.y / kGrowthPiece) * static_cast<size_t>(map.pieces.x) + static_cast<size_t>(cell.x / kGrowthPiece)];
    if (piece < kMixedPiece) return piece;
    return map.cells[size_t{piece - kMixedPiece} * kGrowthPiece * kGrowthPiece + static_cast<size_t>((cell.y % kGrowthPiece) * kGrowthPiece + cell.x % kGrowthPiece)];
}
float growth_tall(const GrowthMap& map, glm::vec2 at);          // 0 to 1, between the numbers around it
glm::vec2 growth_lean(const GrowthMap& map, glm::vec2 at);      // metres along x and z for each metre of height

// A map out of one number for each square metre, row by row; its sides are whole pieces. Kinds, heights and leaning are for whoever makes it.
GrowthMap growth_map_of(glm::ivec2 corner, glm::ivec2 pieces, std::span<const uint8_t> what);

// Sorts things by their pieces. What stands outside of the map is left out.
void growth_put(GrowthMap& map, std::vector<GrowthThing> things);

// Says why this must not be used; empty = nothing found. meshes: how many the model has.
std::string growth_problem(const GrowthMap& map, size_t meshes);

std::vector<uint8_t> growth_bytes(const GrowthMap& map);
// What it says is not believed. Returns what is wrong, or nothing; then `out` can be used if growth_problem says so as well.
std::string growth_parse(std::span<const uint8_t> bytes, GrowthMap& out);
