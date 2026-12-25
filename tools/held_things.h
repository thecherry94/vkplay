// How close something that somebody holds comes to their own head and body, on the CPU. For check_people and for finding out how to hold it.
#pragma once

#include "base/model_data.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

// Whatever lies within kFelt of a thing, in the thing's own coordinates. Points of its surface, and for each cubic centimetre the closest of them.
struct Felt {
    static constexpr float kFelt = 0.08f, kCell = 0.01f;       // metres
    std::vector<glm::vec3> points;
    glm::vec3 corner = {};
    glm::ivec3 size = {};
    std::vector<uint32_t> closest;
    float distance(glm::vec3 at) const;    // kFelt: that far, or further
};
Felt feel(const ModelData& model, const NodeData& thing);

// The skin of somebody without the arm that holds the thing: points on it, dense enough that no umbrella's stick gets between them.
struct OwnBody {
    struct Part {
        std::string name;                  // of its material: "man_suit head"
        std::vector<uint32_t> corners;     // of ModelData::rest
        std::vector<std::array<uint16_t, 5>> between;   // points inside of larger triangles: three of the corners, and how much of the second and third (1/1000)
    };
    std::vector<Part> parts;
};
// `arm`: which nodes of the animation belong to the arm that holds it.
OwnBody own_body(const ModelData& model, uint32_t skin, std::span<const uint32_t> arm);

struct Closest {
    float metres = Felt::kFelt;
    glm::vec3 at = {};                     // in the thing's coordinates
};
// One for each part. `thing`: where it is.
void closest_to(const ModelData& model, const OwnBody& body, std::span<const JointMatrix> joints, const Felt& felt, const glm::mat4& thing, std::vector<Closest>& out);
