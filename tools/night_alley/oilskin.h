// The raincoat of the person who walks through the lane (person_walks.cpp):
// yellow outside, blue inside, as fishermen wear it. Made like a real one: cut,
// laid out as a sewing pattern, and everything else sewn onto the pattern. How it
// falls is worked out by cloth.h, not here.
#pragma once

#include "alley.h"

#include "../cloth.h"

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace alley {

// A corner of something sewn on: it stays at this place of the cloth, however that folds.
struct Sewn {
    glm::uvec3 points = glm::uvec3(0); // of the cut: the triangle it lies on
    glm::vec3 shares = {1, 0, 0};
    float above = 0;                   // metres off the cloth, to the outside
    glm::vec2 uv = glm::vec2(0);
};
struct CoatPiece {
    std::string material;
    std::vector<Sewn> corners;
    std::vector<uint32_t> indices;
    int looks = 1;                     // 1: outwards, -1: inwards, 0: to all sides
};
struct Oilskin {
    ClothCut cut;                      // around somebody with the arms half raised, as people in files stand
    std::vector<uint32_t> crown;       // points that sit firmly on the head
    std::array<std::vector<uint32_t>, 2> cuffs;   // the rims of the left and the right sleeve,
    std::vector<uint32_t> opening;     // and that of the hood, around the face
    std::vector<CoatPiece> pieces;     // what is seen; the first is the cloth itself
};
// `step`: about how far its points lie apart, in metres. `cloth_only`: nothing is sewn on.
Oilskin sew_oilskin(float step, bool cloth_only = false);
// Where each point of one cut lies on another one of the same coat.
std::vector<Sewn> lie_on(const ClothCut& cut, const ClothCut& other);
// The coat at one moment, twice: with the few triangles that are drawn, and as finely as it was worked out.
struct Worn {
    const Oilskin& coat;
    const std::vector<glm::vec3>&points, &normals;
};
// Its pictures: <folder>/oilskin_base.jpg, _normal.jpg, _orm.jpg. All that `fine` has and `drawn` has not goes into them.
// mistake 634, for the test: folds are painted upside down.
void oilskin_pictures(const Worn& drawn, const Worn& fine, const std::filesystem::path& folder, uint32_t mistake = 0);
void oilskin_materials();

// Where the corners are, and which way they face, while the points of the cut are at `points`.
std::vector<glm::vec3> cloth_normals(const ClothCut& cut, const std::vector<glm::vec3>& points);
glm::vec3 where(const Sewn& corner, const std::vector<glm::vec3>& points, const std::vector<glm::vec3>& normals);

}   // namespace alley
