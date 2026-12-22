#include "base/accel_plan.h"

#include "base/log.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace {

constexpr size_t kMaxBakedVertices = 1u << 25;   // as the loader's limit for a whole model

// book-begin: needs-baking
// The hardware turns the ray into the object's own space, so it needs the
// inverse of the transform. An object scaled to nothing along one axis has
// none, and one scaled to nearly nothing has a useless one. The product of
// the lengths of a matrix and its inverse says how unevenly it stretches:
// 3 for a pure rotation, without limit towards a plane.
bool needs_baking(const glm::mat4& world)
{
    const glm::dmat3 m(world);
    const double determinant = glm::determinant(m);
    if (!(std::abs(determinant) > 1e-30)) return true;   // the driver computes in single precision
    const glm::dmat3 inverse = glm::inverse(m);
    double length = 0, inverse_length = 0;
    for (int i = 0; i < 3; ++i) {
        length += glm::dot(m[i], m[i]);
        inverse_length += glm::dot(inverse[i], inverse[i]);
    }
    return !(length * inverse_length < 1e4 * 1e4);
}
// book-end: needs-baking

// One part of a mesh; with `node`, its vertices are put in their place in the
// world and kept in the plan.
bool add_part(const ModelData& data, uint32_t primitive, const NodeData* node, AccelPlan& plan, AccelMesh& mesh)
{
    const Primitive& p = data.primitives[primitive];
    AccelPart part = {p.first_index, p.index_count, p.first_vertex, p.vertex_count, !data.materials[p.material].alpha_mask, primitive};
    if (node) {
        if (plan.baked.size() + p.vertex_count > kMaxBakedVertices) {
            log_error("acceleration structures: flattened objects with more than {} vertices", kMaxBakedVertices);
            return false;
        }
        part.first_vertex = static_cast<uint32_t>(plan.baked.size());
        for (uint32_t v = 0; v < p.vertex_count; ++v) {
            plan.baked.push_back(node->world * glm::vec4(data.vertices[p.first_vertex + v].position, 1.0f));
        }
    }
    mesh.parts.push_back(part);
    return true;
}

// book-begin: instances
// Structure `number`, placed once. Its parts are the objects from
// `first_object` on.
VkAccelerationStructureInstanceKHR place(uint32_t number, uint32_t first_object, const NodeData& node, bool baked)
{
    const glm::mat4 world = baked ? glm::mat4(1.0f) : node.world;
    VkAccelerationStructureInstanceKHR instance = {};
    // Vulkan wants three rows of four; GLM stores four columns.
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) instance.transform.matrix[row][column] = world[column][row];
    }
    instance.instanceCustomIndex = first_object & 0xffffffu;
    instance.mask = 0xff;
    // Front and back are told apart in the object's own space, where a
    // mirroring transform has no effect. A baked object has been
    // mirrored before it got here.
    const bool flip = baked && is_mirrored(node.world);
    instance.flags = (VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR |
                      (flip ? VK_GEOMETRY_INSTANCE_TRIANGLE_FLIP_FACING_BIT_KHR : 0)) & 0xff;
    instance.accelerationStructureReference = number;   // the address follows once it is built
    return instance;
}
// book-end: instances

// book-begin: merged
// Neighbours in the list of nodes share one structure, so that the number of
// an object is still the first one's plus the part's. Mirrored objects have
// front and back swapped, which is said for a whole structure at a time.
bool plan_merged(const ModelData& data, AccelPlan& out)
{
    bool last_mirrored = false;
    for (const NodeData& node : data.nodes) {
        if (data.meshes[node.mesh].primitive_count == 0) continue;
        const bool mirrored = is_mirrored(node.world);
        if (out.meshes.empty() || mirrored != last_mirrored) {
            out.instances.push_back(place(static_cast<uint32_t>(out.meshes.size()), node.first_instance, node, true));
            out.meshes.push_back({.baked = true});
        }
        last_mirrored = mirrored;
        const MeshRange& range = data.meshes[node.mesh];
        for (uint32_t i = 0; i < range.primitive_count; ++i) {
            if (!add_part(data, range.first_primitive + i, &node, out, out.meshes.back())) return false;
        }
    }
    return true;
}
// book-end: merged

}   // namespace

bool accel_plan(const ModelData& data, AccelPlan& out, AccelLayout layout)
{
    out = {};
    // An instance's number has 24 bits to travel in.
    if (data.nodes.empty() || data.instances.size() > (1u << 24)) {
        log_error("acceleration structures: cannot handle {} objects", data.instances.size());
        return false;
    }
    if (layout == AccelLayout::Merged) return plan_merged(data, out);

    // The structure of each mesh, or of each of its parts, once there is one.
    const bool alone = layout == AccelLayout::PerPart;
    std::vector<uint32_t> shared(alone ? data.primitives.size() : data.meshes.size(), UINT32_MAX);
    for (const NodeData& node : data.nodes) {
        const MeshRange& range = data.meshes[node.mesh];
        const bool baked = needs_baking(node.world);
        const uint32_t step = alone ? 1 : std::max(range.primitive_count, 1u);
        for (uint32_t first = 0; first < range.primitive_count; first += step) {
            uint32_t& known = shared[alone ? range.first_primitive + first : node.mesh];
            uint32_t number = baked ? UINT32_MAX : known;
            if (number == UINT32_MAX) {
                number = static_cast<uint32_t>(out.meshes.size());
                if (!baked) known = number;
                AccelMesh mesh = {.baked = baked};
                for (uint32_t i = first; i < first + step; ++i) {
                    if (!add_part(data, range.first_primitive + i, baked ? &node : nullptr, out, mesh)) return false;
                }
                out.meshes.push_back(std::move(mesh));
            }
            out.instances.push_back(place(number, node.first_instance + first, node, baked));
        }
    }
    return true;
}

std::vector<AccelBlas> accel_describe(const AccelPlan& plan, const AccelInputs& inputs)
{
    std::vector<AccelBlas> all;
    // book-begin: geometry
    for (const AccelMesh& mesh : plan.meshes) {
        AccelBlas blas;
        for (const AccelPart& part : mesh.parts) {
            blas.geometries.push_back({
                .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
                .geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR,
                .geometry = {.triangles =
                                 {
                                     .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR,
                                     .vertexFormat = VK_FORMAT_R32G32B32_SFLOAT,
                                     .vertexData = {.deviceAddress = (mesh.baked ? inputs.baked : inputs.vertices).address},
                                     .vertexStride = kPositionBytes,   // nothing but positions
                                     .maxVertex = part.first_vertex + part.vertex_count - 1,
                                     .indexType = VK_INDEX_TYPE_UINT32,
                                     .indexData = {.deviceAddress = inputs.indices.address},
                                 }},
                // Opaque: a hit counts without asking the shader. Masked
                // parts have holes, so the shader must look.
                .flags = part.opaque ? VkGeometryFlagsKHR(VK_GEOMETRY_OPAQUE_BIT_KHR) : VkGeometryFlagsKHR(0),
            });
            blas.ranges.push_back({
                .primitiveCount = part.index_count / 3,
                .primitiveOffset = part.first_index * static_cast<uint32_t>(sizeof(uint32_t)),   // bytes
                .firstVertex = part.first_vertex,                                                // vertices
            });
        }
        all.push_back(std::move(blas));
    }
    // book-end: geometry
    return all;
}

// book-begin: batches
// Builds in one batch may run side by side, so each needs its own piece of
// working memory; the next batch uses the same memory again.
AccelScratch accel_place_scratch(const std::vector<AccelBlas>& blas, VkDeviceSize alignment, VkDeviceSize budget)
{
    AccelScratch out;
    VkDeviceSize used = 0;
    for (size_t i = 0; i < blas.size(); ++i) {
        const VkDeviceSize needed = (std::max<VkDeviceSize>(blas[i].scratch, 1) + alignment - 1) / alignment * alignment;
        if (out.batches.empty() || used + needed > budget) {
            out.batches.push_back({i, i});
            used = 0;
        }
        out.batches.back().end = i + 1;
        out.offsets.push_back(used);
        used += needed;
        out.size = std::max(out.size, used);
    }
    return out;
}
// book-end: batches

// book-begin: problems
std::string accel_inputs_problem(const ModelData& data, const std::vector<AccelBlas>& blas, const AccelInputs& inputs)
{
    if (inputs.indices.size > data.indices.size() * sizeof(uint32_t)) return "the index buffer is not the model's";
    // Attributes follow the positions in the same buffer; taken for positions
    // they would be anything at all, infinite and undefined included.
    if (inputs.vertices.size > data.vertices.size() * kPositionBytes) return "more positions than the model has";
    for (size_t m = 0; m < blas.size(); ++m) {
        if (blas[m].geometries.size() != blas[m].ranges.size()) return std::format("mesh {} is described incompletely", m);
        for (size_t g = 0; g < blas[m].geometries.size(); ++g) {
            const auto& t = blas[m].geometries[g].geometry.triangles;
            const auto& range = blas[m].ranges[g];
            const bool is_baked = inputs.baked.size > 0 && t.vertexData.deviceAddress == inputs.baked.address;
            const AccelMemory& vertices = is_baked ? inputs.baked : inputs.vertices;
            const auto bad = [&](const char* what) { return std::format("mesh {} part {}: {}", m, g, what); };

            if (t.vertexData.deviceAddress != vertices.address || t.indexData.deviceAddress != inputs.indices.address) {
                return bad("an address that belongs to no buffer of the model");
            }
            if (t.vertexData.deviceAddress == 0 || t.vertexData.deviceAddress % sizeof(float) != 0 ||
                t.indexData.deviceAddress == 0 || t.indexData.deviceAddress % sizeof(uint32_t) != 0) {
                return bad("an address is empty or misaligned");
            }
            if (t.vertexStride != kPositionBytes || t.vertexFormat != VK_FORMAT_R32G32B32_SFLOAT) return bad("a wrong vertex size");
            if (range.primitiveOffset % sizeof(uint32_t) != 0) return bad("the index offset is not a multiple of 4");
            const uint64_t count = uint64_t(range.primitiveCount) * 3;
            if (range.primitiveOffset + count * sizeof(uint32_t) > inputs.indices.size) return bad("indices outside the buffer");
            if ((uint64_t(t.maxVertex) + 1) * t.vertexStride > vertices.size) return bad("vertices outside the buffer");
            const uint32_t* indices = data.indices.data() + range.primitiveOffset / sizeof(uint32_t);
            for (uint64_t i = 0; i < count; ++i) {
                if (uint64_t(range.firstVertex) + indices[i] > t.maxVertex) return bad("an index above maxVertex");
            }
        }
    }
    return {};
}

std::string accel_scratch_problem(const std::vector<AccelBlas>& blas, const AccelScratch& scratch, AccelMemory memory,
                                  VkDeviceSize alignment)
{
    if (scratch.offsets.size() != blas.size()) return "working memory is missing";
    size_t next = 0;
    for (const AccelBatch& batch : scratch.batches) {
        if (batch.first != next || batch.end <= batch.first || batch.end > blas.size()) return "a build is missing or done twice";
        next = batch.end;
        VkDeviceSize free = 0;            // up to here the batch's memory is taken
        for (size_t i = batch.first; i < batch.end; ++i) {
            if ((memory.address + scratch.offsets[i]) % alignment != 0) return "working memory is misaligned";
            if (scratch.offsets[i] < free) return "two builds share working memory";
            free = scratch.offsets[i] + blas[i].scratch;
            if (free > memory.size) return "working memory outside its buffer";
        }
    }
    return next == blas.size() ? "" : "a build is missing";
}

std::string accel_instances_problem(const AccelPlan& plan, const ModelData& data, const std::vector<VkDeviceAddress>& addresses)
{
    if (addresses.size() != plan.meshes.size()) return "structures are missing";
    std::vector<std::pair<VkDeviceAddress, size_t>> known;
    for (size_t i = 0; i < addresses.size(); ++i) known.push_back({addresses[i], i});
    std::sort(known.begin(), known.end());
    for (const VkAccelerationStructureInstanceKHR& instance : plan.instances) {
        const VkDeviceAddress address = instance.accelerationStructureReference;
        const auto found = std::lower_bound(known.begin(), known.end(), std::make_pair(address, size_t(0)));
        if (address == 0 || found == known.end() || found->first != address) return "an object refers to a structure that will not exist";
        const std::vector<AccelPart>& parts = plan.meshes[found->second].parts;
        if (instance.instanceCustomIndex + parts.size() > data.instances.size()) return "an object's number is out of range";
        // A shader looks up the triangle it was told in that object's
        // indices, so they must be the ones the structure was built from.
        for (size_t i = 0; i < parts.size(); ++i) {
            const Primitive& p = data.primitives[data.instances[instance.instanceCustomIndex + i].primitive];
            if (p.first_index != parts[i].first_index || p.index_count != parts[i].index_count) {
                return "an object's number belongs to other triangles";
            }
        }
        // Added to row numbers of the shader binding table, which has one row.
        if (instance.instanceShaderBindingTableRecordOffset != 0) return "an object asks for a row of the shader binding table that does not exist";
        glm::mat4 world(1.0f);
        for (int row = 0; row < 3; ++row) {
            for (int column = 0; column < 4; ++column) world[column][row] = instance.transform.matrix[row][column];
        }
        if (needs_baking(world)) return "an object's transform has no usable inverse";
    }
    return {};
}
// book-end: problems
