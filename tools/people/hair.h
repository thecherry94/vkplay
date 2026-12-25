// Where the pictures of a head show hair. The library has painted it on: a skull with a photograph of hair around it.
#pragma once

#include "../person.h"

#include <glm/glm.hpp>

#include <vector>

// For each pixel of a part's picture the place on the body that it covers, and which way that faces. Pixels between the pieces have none (y < 0).
struct Spot {
    glm::vec3 at = glm::vec3(0, -1, 0), facing = glm::vec3(0);
};
std::vector<Spot> spots_of(const MeshData& mesh, uint32_t width, uint32_t height);

// For each pixel how much of it is hair, or a woollen cap, 0 to 1. `eyes`: between them.
std::vector<float> hair_in(const PersonPicture& color, const std::vector<Spot>& spots, glm::vec3 eyes, bool woman, uint32_t mistake = 0);

// Deliberate mistakes.
constexpr uint32_t kBreakShadowsAreHair = 627;     // whatever is darker than the cheeks is hair
constexpr uint32_t kBreakSameGrain = 628;          // all skin is as smooth in a picture as light skin
