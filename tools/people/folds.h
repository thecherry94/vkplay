// Folds in the shape of clothes. The people of the library wear coats of few triangles with folds that are only drawn on them: nothing sticks out where
// trousers bunch over a shoe. Here cloth gets more triangles where a fold needs them, and moves outwards and inwards by the heights that its
// relief shows (relief.h). The light goes on seeing the relief alone, so the pictures stay as they are.
#pragma once

#include "../person.h"
#include "relief.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

// Deliberate mistakes.
constexpr uint32_t kBreakUpsideDown = 636;   // the relief is believed as it is
constexpr uint32_t kBreakOneSide = 637;      // each side of a seam is cut as it likes
constexpr uint32_t kBreakThrough = 638;      // nobody looks what is worn above and below
constexpr uint32_t kBreakSewn = 639;         // the two sides of a seam count as two layers, one above the other
constexpr uint32_t kBreakShoes = 640;        // shoes are made round as well, and their soles grow into the ground

struct FoldRules {
    float off = 0.003f;                      // metres: an edge is cut whose cloth is further away from it than that
    float shortest = 0.010f;                 // metres: no shorter one is cut
    uint32_t mistake = 0;
};

Pattern pattern_of(const MeshData& mesh, uint32_t side);

// Everything somebody wears, and behind it what else there is of them: hands and a head, which stay as they are.
struct Worn {
    BentPart part;                           // the places are those without folds until `shape`
    size_t corners = 0, triangles = 0;       // so many are cloth
    std::vector<uint32_t> point;             // for each corner: the same number for all in one place
    std::vector<uint32_t> piece;             // for each corner
    std::vector<glm::vec3> out;              // for each point: away from the body
    std::vector<float> height;               // for each point: metres that it shall move there
    std::vector<char> still;                 // for each point: it never moves; shoes, and where cloth is joined to a hand or a neck
};
// `folds`: for each piece of the pattern whether it is cloth. What is not, such as a shoe, stays as it is.
Worn cut(const BentPart& cloth, const Pattern& pattern, const std::vector<char>& folds, const std::vector<float>& height, const std::vector<const BentPart*>& others, const FoldRules& rules = {});

// What each joint does to a place on the body, in one pose.
using Bends = std::vector<glm::mat4>;
Bends bends_of(const Person& person, const JointPlaces& places);

// A corner of one piece and a second piece that lies on it, or below it: a skirt and a jacket.
struct Layered {
    uint32_t corner = 0, other = 0;
    bool below = false;                      // the corner is worn below the other piece
};
std::vector<Layered> layers_of(const Worn& worn, uint32_t mistake = 0);

// Folds get flatter where they would meet another layer, in any pose. What is worn below and lies too close moves in.
void keep_apart(Worn& worn, const std::vector<Layered>& layers, const std::vector<Bends>& poses);
// Moves the cloth. Returns where it was.
std::vector<glm::vec3> shape(Worn& worn);

// Where what is worn below comes out by more than it did without the folds: the worst place of each pose, the worst pose first.
struct Through {
    float metres = 0;
    size_t pose = 0;
    uint32_t corner = 0, first = 0;          // this corner, and the first index of the triangle that it went through, or that went through it
};
std::vector<Through> comes_through(const Worn& worn, const std::vector<glm::vec3>& flat, const std::vector<Layered>& layers, const std::vector<Bends>& poses);
// Takes the folds away there.
void flatten(Worn& worn, const Through& at);

// The cloth alone.
BentPart cloth_of(const Worn& worn);
