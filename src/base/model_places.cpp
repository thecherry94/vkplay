#include "base/model_places.h"

#include <cgltf.h>

#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <format>
#include <string_view>

std::string model_places(const cgltf_node& node, size_t most, std::vector<glm::mat4>& out)
{
    out.clear();
    const cgltf_mesh_gpu_instancing& many = node.mesh_gpu_instancing;
    if (!node.has_mesh_gpu_instancing || many.attributes_count == 0) return "places its mesh nowhere";
    struct { std::string_view name; cgltf_type type; const cgltf_accessor* from = nullptr; } wanted[] = {
        {"TRANSLATION", cgltf_type_vec3}, {"ROTATION", cgltf_type_vec4}, {"SCALE", cgltf_type_vec3}, {"_SLOPE", cgltf_type_vec2}, {"_LEAN", cgltf_type_vec2}};
    const size_t count = many.attributes[0].data ? many.attributes[0].data->count : 0;
    for (size_t i = 0; i < many.attributes_count; ++i) {
        const cgltf_attribute& a = many.attributes[i];
        if (!a.data || a.data->count != count) return "places its mesh by lists of different lengths";
        for (auto& w : wanted) {
            if (!a.name || w.name != a.name) continue;
            if (a.data->type != w.type) return std::format("places its mesh by a {} of the wrong kind", w.name);
            w.from = a.data;
        }
    }
    if (count > most) return std::format("places its mesh {} times", count);
    out.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        float v[5][4] = {{0, 0, 0, 0}, {0, 0, 0, 1}, {1, 1, 1, 0}, {}, {}};
        for (int k = 0; k < 5; ++k) {
            const size_t numbers = cgltf_num_components(wanted[k].type);
            if (wanted[k].from && !cgltf_accessor_read_float(wanted[k].from, i, v[k], numbers)) return "places its mesh by a list that cannot be read";
            for (size_t n = 0; n < numbers; ++n) if (!(std::abs(v[k][n]) <= 1e9f)) return "places its mesh by impossible numbers";
        }
        const glm::quat turn(v[1][3], v[1][0], v[1][1], v[1][2]);
        if (!(glm::dot(turn, turn) > 1e-6f)) return "places its mesh by a turn without a direction";
        glm::mat4 shear(1);
        shear[0][1] = v[3][0], shear[2][1] = v[3][1];
        shear[1][0] = v[4][0], shear[1][2] = v[4][1];
        glm::mat4 place = shear * glm::mat4_cast(glm::normalize(turn)) * glm::mat4(glm::vec4(v[2][0], 0, 0, 0), glm::vec4(0, v[2][1], 0, 0), glm::vec4(0, 0, v[2][2], 0), glm::vec4(0, 0, 0, 1));
        place[3] = glm::vec4(v[0][0], v[0][1], v[0][2], 1);
        out.push_back(place);
    }
    return {};
}
