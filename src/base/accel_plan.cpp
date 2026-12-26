#include "base/accel_plan.h"

#include "base/log.h"
#include "base/sway.h"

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
    const MaterialData& material = data.materials[p.material];
    AccelPart part = {
        .first_index = p.first_index,
        .index_count = p.index_count,
        .first_vertex = p.first_vertex,
        .vertex_count = p.vertex_count,
        .opaque = !material.alpha_mask && !(material.pane > 0.0f) && !(material.clear > 0.0f),
        .pane = material.pane > 0.0f,
        .clear = material.clear > 0.0f,
        .two_sided = material.double_sided,
        .primitive = primitive,
    };
    if (!mesh.parts.empty() && (mesh.parts.back().pane != part.pane || mesh.parts.back().clear != part.clear)) {
        log_error("acceleration structures: a mesh is partly of glass");       // rays tell only whole objects apart
        return false;
    }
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

// Vulkan wants three rows of four; GLM stores four columns.
void set_transform(VkAccelerationStructureInstanceKHR& instance, const glm::mat4& world)
{
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) instance.transform.matrix[row][column] = world[column][row];
    }
}

glm::mat4 transform_of(const VkAccelerationStructureInstanceKHR& instance)
{
    glm::mat4 world(1.0f);
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) world[column][row] = instance.transform.matrix[row][column];
    }
    return world;
}

// book-begin: instances
// Structure `number`, placed once.
VkAccelerationStructureInstanceKHR place(uint32_t number, const NodeData& node, const AccelMesh& mesh)
{
    const bool baked = mesh.baked, pane = mesh.parts.front().pane, clear = mesh.parts.front().clear;
    VkAccelerationStructureInstanceKHR instance = {};
    set_transform(instance, baked ? glm::mat4(1.0f) : node.world);
    instance.instanceCustomIndex = node.first_instance & 0xffffffu;
    instance.mask = pane ? kPanes : clear ? kClearThings : kSolidThings | (node.travels ? 0u : kStayingThings);
    // Front and back are told apart in the object's own space, where a
    // mirroring transform has no effect. A baked object has been
    // mirrored before it got here.
    const bool flip = baked && is_mirrored(node.world);
    // Light meets both sides of everything. Only the camera looks through the backs of what
    // has one side (find_visible in traced.slang), and asks the hardware to.
    const bool one_sided = std::ranges::none_of(mesh.parts, [](const AccelPart& part) { return part.two_sided; });
    instance.flags = ((one_sided ? 0 : VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR) |
                      (flip ? VK_GEOMETRY_INSTANCE_TRIANGLE_FLIP_FACING_BIT_KHR : 0)) & 0xff;
    instance.accelerationStructureReference = number;   // the address follows once it is built
    return instance;
}
// book-end: instances

}   // namespace

glm::mat4 accel_transform(const VkAccelerationStructureInstanceKHR& instance) { return transform_of(instance); }
void accel_place(VkAccelerationStructureInstanceKHR& instance, const glm::mat4& world) { set_transform(instance, world); }

bool accel_usable(const glm::mat4& world)
{
    for (int i = 0; i < 4; ++i) {
        for (int k = 0; k < 3; ++k) {
            if (!(std::abs(world[i][k]) <= 1e9f)) return false;   // NaN too
        }
    }
    return !needs_baking(world);
}

bool accel_plan(const ModelData& data, AccelPlan& out)
{
    out = {};
    // An instance's number has 24 bits to travel in.
    if (data.nodes.empty() || data.instances.size() > (1u << 24)) {
        log_error("acceleration structures: cannot handle {} objects", data.instances.size());
        return false;
    }
    std::vector<uint32_t> shared(data.meshes.size(), UINT32_MAX);   // the structure of each mesh, once there is one
    uint64_t moving_parts = 0, swaying_parts = 0;
    // Meshes that bend get the last numbers. Those bent by a skin come last anyway; those that wind bends are put aside.
    std::vector<AccelMesh> windy;
    const std::vector<uint8_t> turns = wind_turns(data);
    std::vector<std::pair<size_t, uint32_t>> places_of_windy;           // object, number in `windy`
    for (const NodeData& node : data.nodes) {
        const MeshRange& range = data.meshes[node.mesh];
        if (range.primitive_count == 0) continue;
        const bool moves = node.moving != kNoNode, sways = !moves && node.sways > 0.0f;
        // Something that moves is flat for a moment at most, and is left out then.
        const bool baked = !moves && !sways && needs_baking(node.world);
        uint32_t number = baked ? UINT32_MAX : shared[node.mesh];
        if (range.windy != Windy::No) {
            if (!sways || needs_baking(node.world)) {
                log_error("acceleration structures: an object that wind bends does not lean in it, or is flat");
                return false;
            }
            if (number == UINT32_MAX) {
                number = shared[node.mesh] = static_cast<uint32_t>(windy.size());
                windy.push_back({.turn = turns[node.mesh], .bends = true});
                for (uint32_t i = 0; i < range.primitive_count; ++i) if (!add_part(data, range.first_primitive + i, nullptr, out, windy.back())) return false;
            }
            places_of_windy.push_back({out.instances.size(), number});
            out.instances.push_back(place(number, node, windy[number]));
            out.swaying += 1;
            swaying_parts += range.primitive_count;
            continue;
        }
        if (number == UINT32_MAX) {
            number = static_cast<uint32_t>(out.meshes.size());
            if (!baked) shared[node.mesh] = number;
            AccelMesh mesh = {.baked = baked, .bends = node.skin != kNoSkin};
            if (!mesh.bends && out.bending > 0) {
                log_error("acceleration structures: a mesh that keeps its shape comes after one that bends");
                return false;
            }
            out.bending += mesh.bends;
            for (uint32_t i = 0; i < range.primitive_count; ++i) {
                if (!add_part(data, range.first_primitive + i, baked ? &node : nullptr, out, mesh)) return false;
            }
            out.meshes.push_back(std::move(mesh));
        }
        if ((!moves && out.moving > 0) || (!moves && !sways && out.swaying > 0)) {
            log_error("acceleration structures: an object that stands still comes after one that moves");
            return false;
        }
        out.moving += moves;
        out.swaying += sways;
        swaying_parts += sways ? range.primitive_count : 0;
        moving_parts += moves ? range.primitive_count : 0;
        out.instances.push_back(place(number, node, out.meshes[number]));
    }
    // If something moves, the top level is built in every frame, by whoever
    // moves it. Those who do that count parts. If they know of none, nobody
    // would build it, and rays would be sent into nothing.
    if (moving_parts != data.moving_instances || swaying_parts != data.swaying_instances) {
        log_error("acceleration structures: {} parts of objects move and {} sway, but the model says {} and {}", moving_parts, swaying_parts, data.moving_instances, data.swaying_instances);
        return false;
    }
    for (const auto& [object, number] : places_of_windy) out.instances[object].accelerationStructureReference = out.meshes.size() + number;
    out.bending += windy.size();
    for (AccelMesh& mesh : windy) out.meshes.push_back(std::move(mesh));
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
                // parts have holes, so the shader must look. A pane, or a face of a clear body, is
                // never a hit for a shadow ray, which counts it and goes on:
                // no pane may be reported twice, as the hardware is
                // otherwise free to do.
                .flags = part.opaque ? VkGeometryFlagsKHR(VK_GEOMETRY_OPAQUE_BIT_KHR)
                         : part.pane || part.clear ? VkGeometryFlagsKHR(VK_GEOMETRY_NO_DUPLICATE_ANY_HIT_INVOCATION_BIT_KHR)
                                     : VkGeometryFlagsKHR(0),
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
    if (plan.moving > plan.instances.size()) return "more objects move than there are";
    size_t still = plan.instances.size() - plan.moving;
    for (const VkAccelerationStructureInstanceKHR& instance : plan.instances) {
        const bool moves = still == 0;
        if (!moves) --still;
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
        const bool leaves = moves && instance.mask == kSolidThings;     // only what can move leaves its place
        if (instance.mask != (parts.front().pane ? kPanes : parts.front().clear ? kClearThings : leaves ? kSolidThings : kSolidThings | kStayingThings)) return "rays take glass for a wall, or a wall for glass";
        // Added to row numbers of the shader binding table, which has one row.
        if (instance.instanceShaderBindingTableRecordOffset != 0) return "an object asks for a row of the shader binding table that does not exist";
        // Where a moving one is gets checked every frame.
        if (!moves && !accel_usable(transform_of(instance))) return "an object's transform has no usable inverse";
    }
    return {};
}
// book-end: problems

// book-begin: moving-problems
std::vector<AccelPlaced> accel_place_moving(std::span<const AccelPlaced> checked, std::span<const glm::mat4> worlds, std::span<const uint8_t> shown)
{
    std::vector<AccelPlaced> list(checked.begin(), checked.end());
    for (size_t i = 0; i < list.size(); ++i) {
        // Whoever is not there is parked: he stays where he was, and no ray sees him. A refit can bring him back. Without a
        // structure (address 0) he would be out of the tree, and to come back into it takes a new one
        // (VUID-vkCmdBuildAccelerationStructuresKHR-pInfos-03663 and -03664). See accel_put for what a refit may change.
        const bool there = i < worlds.size() && i < shown.size() && shown[i];
        if (i < worlds.size() && accel_usable(worlds[i])) set_transform(list[i], worlds[i]);
        else list[i].accelerationStructureReference = 0;
        if (!there) list[i].mask = 0;
    }
    return list;
}

std::string accel_moving_problem(std::span<const AccelPlaced> now, std::span<const AccelPlaced> checked)
{
    if (now.size() != checked.size()) return "moving objects are missing";
    for (size_t i = 0; i < now.size(); ++i) {
        const AccelPlaced &a = now[i], &b = checked[i];
        if (a.instanceCustomIndex != b.instanceCustomIndex) return "a moving object has another number";
        if ((a.mask != b.mask && a.mask != 0) || a.flags != b.flags || a.instanceShaderBindingTableRecordOffset != b.instanceShaderBindingTableRecordOffset) {
            return "a moving object has other flags";
        }
        if (a.accelerationStructureReference == 0) continue;      // left out: nobody reads the rest
        if (a.accelerationStructureReference != b.accelerationStructureReference) return "a moving object refers to another structure";
        if (!accel_usable(transform_of(a))) return "a moving object's transform has no usable inverse";
    }
    return {};
}

// book-begin: may-refit
bool accel_may_refit(std::span<const AccelPlaced> now, std::span<const AccelPlaced> before, uint32_t age, uint32_t every)
{
    if (age == kNeverBuilt || (every > 0 && !now.empty() && age >= every) || now.size() != before.size()) return false;
    for (size_t i = 0; i < now.size(); ++i) {
        if ((now[i].accelerationStructureReference == 0) != (before[i].accelerationStructureReference == 0)) return false;
    }
    return true;
}
// book-end: may-refit

// book-begin: choose-builds
std::vector<uint8_t> accel_choose_builds(std::span<const uint32_t> ages, std::span<const uint32_t> triangles, uint32_t every, uint64_t budget)
{
    std::vector<uint8_t> builds(ages.size());
    std::vector<size_t> old;
    for (size_t i = 0; i < ages.size(); ++i) {
        if (ages[i] == kNeverBuilt) builds[i] = 1;          // whatever it costs: there is nothing to refit
        else if (every > 0 && ages[i] >= every) old.push_back(i);
    }
    std::stable_sort(old.begin(), old.end(), [&](size_t a, size_t b) { return ages[a] > ages[b]; });
    uint64_t used = 0;
    for (const size_t i : old) {
        if (used > 0 && used + triangles[i] > budget) break;    // it is the oldest next time
        builds[i] = 1;
        used += std::max(triangles[i], 1u);
    }
    return builds;
}
// book-end: choose-builds

// book-begin: bend-work
BendWork accel_bend_work(std::span<const uint32_t> ages, std::span<const uint32_t> triangles, std::span<const uint8_t> turns, std::span<const Bending> bending, uint32_t turns_now, uint32_t every)
{
    BendWork work = {.rests = std::vector<uint8_t>(ages.size()), .builds = {}};
    std::vector<uint32_t> old(ages.begin(), ages.end());
    for (size_t i = 0; i < ages.size(); ++i) {
        if (ages[i] == kNeverBuilt) continue;               // whatever else is true: there is nothing yet
        const bool windy = turns[i] != 0;
        work.rests[i] = windy ? (turns[i] & turns_now) == 0 : i < bending.size() && bending[i] == Bending::Stays;
        if (windy || work.rests[i]) old[i] = 0;             // does not wait to be built
    }
    work.builds = accel_choose_builds(old, triangles, every);
    return work;
}
// book-end: bend-work

std::string accel_bend_problem(std::span<const uint32_t> ages, std::span<const uint8_t> builds, size_t count)
{
    if (ages.size() != count || builds.size() != count) return "a structure that bends is missing";
    for (size_t i = 0; i < count; ++i) {
        if (!builds[i] && ages[i] == kNeverBuilt) return std::format("structure {} would be refitted before it was built", i);
    }
    return {};
}

std::string accel_rebuilds_problem(std::span<const AccelRebuild> turns, VkDeviceSize scratch_alignment)
{
    std::vector<AccelMemory> taken;
    for (const AccelRebuild& r : turns) {
        if (r.count == 0) return "there is nothing to build";
        if (r.list.address == 0 || r.list.address % 16 != 0) return "the list of objects is misaligned";
        if (r.list.size / sizeof(AccelPlaced) < r.count) return "the list of objects is too short";
        if (r.scratch.address == 0 || r.scratch.address % scratch_alignment != 0) return "working memory is misaligned";
        if (r.scratch.size < r.scratch_needed) return "working memory is too small";
        if (r.structure.size < r.structure_needed) return "a structure does not fit its place";
        // One is still being read, or built, while the next one is prepared.
        for (const AccelMemory& mine : {r.list, r.scratch, r.structure}) {
            for (const AccelMemory& other : taken) {
                if (mine.address < other.address + other.size && other.address < mine.address + mine.size) return "two builds share memory";
            }
            taken.push_back(mine);
        }
    }
    return {};
}
// book-end: moving-problems
