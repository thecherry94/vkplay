#include "base/model_copies.h"

#include "base/light_list.h"
#include "base/log.h"
#include "base/model.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace {

// As the loader's limit. A hit's number has 24 bits to travel in; this is 16 times less.
constexpr uint64_t kMostInstances = 1u << 20;
constexpr float kBetween = 0.5f;           // metres, at least: walls in the same place would flicker

// Whether a node has a place in the copies, too.
bool repeats(const NodeData& node) { return node.skin == kNoSkin && !node.travels; }

// Places are counted along x, row by row.
struct Rows {
    uint32_t across, deep;                 // places along x, and along z
    uint32_t own;                          // where the model itself is: in the middle
};
Rows rows_for(uint32_t copies)
{
    const auto across = static_cast<uint32_t>(std::ceil(std::sqrt(static_cast<double>(copies))));
    const uint32_t deep = (copies + across - 1) / across;
    return {across, deep, std::min(deep / 2 * across + across / 2, copies - 1)};
}
// From the model itself to a copy.
glm::mat4 way_to(uint32_t place, const Rows& rows, glm::vec2 step)
{
    glm::mat4 to(1.0f);
    to[3].x = step.x * (static_cast<float>(place % rows.across) - static_cast<float>(rows.own % rows.across));
    to[3].z = step.y * (static_cast<float>(place / rows.across) - static_cast<float>(rows.own / rows.across));
    return to;
}

}   // namespace

glm::vec2 model_copies_step(const ModelData& data)
{
    glm::vec3 lo(1e30f), hi(-1e30f);
    for (const NodeData& node : data.nodes) {
        if (!repeats(node)) continue;
        for (uint32_t i = 0; i < data.meshes[node.mesh].primitive_count; ++i) {
            const Primitive& p = data.primitives[data.meshes[node.mesh].first_primitive + i];
            glm::vec3 low, high;
            world_box(node.world, p.min, p.max, low, high);
            lo = glm::min(lo, low);
            hi = glm::max(hi, high);
        }
    }
    return {std::ceil(std::max(hi.x - lo.x, 0.0f) + kBetween), std::ceil(std::max(hi.z - lo.z, 0.0f) + kBetween)};
}

std::string model_copies_problem(const ModelData& data, uint32_t copies)
{
    if (copies <= 1) return "";
    uint64_t parts = 0, glowing = 0;       // of one copy
    for (const NodeData& node : data.nodes) {
        if (!repeats(node)) continue;
        const MeshRange& mesh = data.meshes[node.mesh];
        parts += mesh.primitive_count;
        for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
            const Primitive& p = data.primitives[mesh.first_primitive + i];
            if (light_glows(data.materials[p.material])) glowing += p.index_count / 3;
        }
    }
    if (parts == 0) return "nothing in the model can be repeated";
    if (data.instances.size() + parts * (copies - 1) > kMostInstances) {
        return std::format("{} copies of {} objects are more than the {} that can be numbered", copies, parts, kMostInstances);
    }
    if (glowing * copies > kMaxLights) {
        return std::format("{} copies of {} glowing triangles are more than the {} among which paths can choose", copies, glowing, kMaxLights);
    }
    const glm::vec2 step = model_copies_step(data);
    const Rows rows = rows_for(copies);
    const float farthest = std::max(step.x * static_cast<float>(rows.across / 2 + 1), step.y * static_cast<float>(rows.deep / 2 + 1));
    if (!(farthest <= kFarthestCopy)) {
        return std::format("{} copies would reach {:.0f} m far, and beyond {:.0f} m numbers get too coarse for shadows", copies, farthest, kFarthestCopy);
    }
    return "";
}

// book-begin: copies
bool model_copies(ModelData& data, uint32_t copies, uint32_t mistake)
{
    if (copies <= 1) return true;
    if (const std::string problem = model_copies_problem(data, copies); !problem.empty()) {
        log_error("copies={} is refused: {}", copies, problem);
        return false;
    }
    const glm::vec2 step = model_copies_step(data);
    const Rows rows = rows_for(copies);

    const auto first_moving = std::ranges::find_if(data.nodes, [](const NodeData& node) { return node.moving != kNoNode; });
    std::vector<NodeData> nodes(data.nodes.begin(), first_moving);
    std::vector<Instance> instances(data.instances.begin(), data.instances.end() - data.moving_instances);
    for (uint32_t place = 0; place < copies; ++place) {
        if (place == rows.own) continue;
        const glm::mat4 there = way_to(place, rows, step), drawn = way_to(mistake == kBreakCopyBeside ? place + 1 : place, rows, step);
        for (const NodeData& node : data.nodes) {
            if (!repeats(node)) continue;
            nodes.push_back({.mesh = node.mesh, .first_instance = static_cast<uint32_t>(instances.size()), .world = there * node.world, .sways = node.sways});
            const MeshRange& mesh = data.meshes[node.mesh];
            for (uint32_t i = 0; i < mesh.primitive_count; ++i) instances.push_back({mesh.first_primitive + i, drawn * node.world});
        }
    }
    // What moves comes last, as before, only further back.
    const auto further = static_cast<uint32_t>(instances.size() - (data.instances.size() - data.moving_instances));
    for (auto node = first_moving; node != data.nodes.end(); ++node) {
        nodes.push_back(*node);
        nodes.back().first_instance += further;
    }
    instances.insert(instances.end(), data.instances.end() - data.moving_instances, data.instances.end());
    log_info("{} copies, {} x {}, {:.0f} m and {:.0f} m apart: {} objects instead of {}", copies, rows.across, rows.deep, step.x, step.y, instances.size(),
             data.instances.size());
    data.nodes = std::move(nodes);
    data.instances = std::move(instances);
    if (data.swaying_instances > 0) model_moving_last(data);            // the copies of what sways came after those that stand still
    return true;
}
// book-end: copies
