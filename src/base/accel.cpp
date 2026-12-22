#include "base/accel.h"

#include "base/log.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace {

using Clock = std::chrono::steady_clock;

constexpr VkDeviceSize kStructureAlignment = 256;            // demanded of a structure's place in its buffer
constexpr VkDeviceSize kInstanceAlignment = 16;
constexpr VkDeviceSize kScratchBudget = 64ull << 20;         // working memory for builds that run side by side
constexpr size_t kMaxBakedVertices = 1u << 25;               // as the loader's limit for a whole model

VkDeviceSize align_up(VkDeviceSize value, VkDeviceSize alignment)
{
    return (value + alignment - 1) / alignment * alignment;
}

// One bottom-level structure to build.
struct Blas {
    std::vector<VkAccelerationStructureGeometryKHR> geometries;
    std::vector<VkAccelerationStructureBuildRangeInfoKHR> ranges;
    VkDeviceSize size = 0, scratch = 0;
};

struct Builder {
    Gpu& gpu;
    const ModelData& data;
    const Model& model;
    SceneAccel& out;

    VkPhysicalDeviceAccelerationStructurePropertiesKHR limits = {};
    std::vector<Blas> blas;
    std::vector<uint32_t> blas_of_node;
    std::vector<uint8_t> node_is_baked;
    uint64_t triangles = 0;
    VkDeviceSize size_built = 0, size_compacted = 0;

    // Needed only while building.
    GpuBuffer baked, scratch, loose_memory, instances, tlas_scratch;
    std::vector<VkAccelerationStructureKHR> loose;   // before compaction
    VkQueryPool queries = VK_NULL_HANDLE;

    bool collect();
    bool build_loose();
    bool compact();
    bool build_tlas();
    void clean_up();
};

bool ok(VkResult result, const char* what)
{
    if (result != VK_SUCCESS) log_error("acceleration structures: {} failed (VkResult {})", what, static_cast<int>(result));
    return result == VK_SUCCESS;
}

// A buffer whose address is a multiple of `alignment`.
bool create_aligned(Gpu& gpu, VkDeviceSize size, VkDeviceSize alignment, VkBufferUsageFlags usage, bool host_visible,
                    GpuBuffer& out)
{
    const VkBufferCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = usage | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
    };
    VmaAllocationCreateInfo alloc = {.usage = VMA_MEMORY_USAGE_AUTO};
    if (host_visible) alloc.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;
    out.size = size;
    return ok(vmaCreateBufferWithAlignment(gpu.allocator, &info, &alloc, alignment, &out.buffer, &out.allocation, nullptr),
              "creating a buffer");
}

void barrier(VkCommandBuffer cmd, VkPipelineStageFlags2 src_stage, VkAccessFlags2 src_access,
             VkPipelineStageFlags2 dst_stage, VkAccessFlags2 dst_access)
{
    const VkMemoryBarrier2 memory = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = src_stage,
        .srcAccessMask = src_access,
        .dstStageMask = dst_stage,
        .dstAccessMask = dst_access,
    };
    const VkDependencyInfo info = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .memoryBarrierCount = 1,
        .pMemoryBarriers = &memory,
    };
    vkCmdPipelineBarrier2(cmd, &info);
}

constexpr VkPipelineStageFlags2 kBuild = VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR;
constexpr VkAccessFlags2 kRead = VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR;
constexpr VkAccessFlags2 kWrite = VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;

VkDeviceAddress structure_address(Gpu& gpu, VkAccelerationStructureKHR structure)
{
    const VkAccelerationStructureDeviceAddressInfoKHR info = {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR,
        .accelerationStructure = structure,
    };
    return vkGetAccelerationStructureDeviceAddressKHR(gpu.device, &info);
}

// One buffer with a structure of each size in it.
bool create_structures(Gpu& gpu, const std::vector<VkDeviceSize>& sizes, VkAccelerationStructureTypeKHR type,
                       GpuBuffer& memory, std::vector<VkAccelerationStructureKHR>& out)
{
    VkDeviceSize total = 0;
    for (VkDeviceSize size : sizes) total += align_up(size, kStructureAlignment);
    if (!create_aligned(gpu, total, kStructureAlignment, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR, false, memory)) {
        return false;
    }
    VkDeviceSize offset = 0;
    for (VkDeviceSize size : sizes) {
        const VkAccelerationStructureCreateInfoKHR info = {
            .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR,
            .buffer = memory.buffer,
            .offset = offset,
            .size = size,
            .type = type,
        };
        VkAccelerationStructureKHR structure = VK_NULL_HANDLE;
        if (!ok(vkCreateAccelerationStructureKHR(gpu.device, &info, nullptr, &structure), "creating a structure")) return false;
        out.push_back(structure);
        offset += align_up(size, kStructureAlignment);
    }
    return true;
}

VkAccelerationStructureBuildGeometryInfoKHR build_info(const Blas& blas)
{
    return {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
        .type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
        .flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR |
                 VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_COMPACTION_BIT_KHR,
        .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
        .geometryCount = static_cast<uint32_t>(blas.geometries.size()),
        .pGeometries = blas.geometries.data(),
    };
}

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

// Decides which bottom-level structures there are and describes them.
bool Builder::collect()
{
    std::vector<glm::vec3> positions;                                // baked ones, in the world
    struct Part { size_t blas, geometry; };
    std::vector<Part> baked_parts;                                   // still without the buffer's address
    std::vector<uint32_t> blas_of_mesh(data.meshes.size(), UINT32_MAX);
    const VkDeviceAddress vertices = buffer_address(gpu, model.vertices), indices = buffer_address(gpu, model.indices);

    // book-begin: geometry
    const auto add = [&](const NodeData& node, bool bake) {
        const MeshRange& mesh = data.meshes[node.mesh];
        Blas b;
        for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
            const Primitive& p = data.primitives[mesh.first_primitive + i];
            uint32_t first_vertex = p.first_vertex;
            if (bake) {
                first_vertex = static_cast<uint32_t>(positions.size());
                for (uint32_t v = 0; v < p.vertex_count; ++v) {
                    positions.push_back(node.world * glm::vec4(data.vertices[p.first_vertex + v].position, 1.0f));
                }
                baked_parts.push_back({blas.size(), i});
            }
            b.geometries.push_back({
                .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
                .geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR,
                .geometry = {.triangles =
                                 {
                                     .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR,
                                     .vertexFormat = VK_FORMAT_R32G32B32_SFLOAT,
                                     .vertexData = {.deviceAddress = vertices},
                                     .vertexStride = bake ? sizeof(glm::vec3) : sizeof(ModelVertex),
                                     .maxVertex = first_vertex + p.vertex_count - 1,
                                     .indexType = VK_INDEX_TYPE_UINT32,
                                     .indexData = {.deviceAddress = indices},
                                 }},
                // Opaque: a hit counts without asking the shader. Masked
                // parts have holes, so the shader must look.
                .flags = data.materials[p.material].alpha_mask ? VkGeometryFlagsKHR(0) : VK_GEOMETRY_OPAQUE_BIT_KHR,
            });
            b.ranges.push_back({
                .primitiveCount = p.index_count / 3,
                .primitiveOffset = p.first_index * static_cast<uint32_t>(sizeof(uint32_t)),
                .firstVertex = first_vertex,
            });
            triangles += p.index_count / 3;
        }
        blas.push_back(std::move(b));
        return static_cast<uint32_t>(blas.size() - 1);
    };
    // book-end: geometry

    for (const NodeData& node : data.nodes) {
        const bool bake = needs_baking(node.world);
        node_is_baked.push_back(bake);
        if (bake) {
            size_t count = positions.size();
            const MeshRange& mesh = data.meshes[node.mesh];
            for (uint32_t i = 0; i < mesh.primitive_count; ++i) count += data.primitives[mesh.first_primitive + i].vertex_count;
            if (count > kMaxBakedVertices) {
                log_error("acceleration structures: flattened objects with more than {} vertices", kMaxBakedVertices);
                return false;
            }
            blas_of_node.push_back(add(node, true));
        } else {
            uint32_t& shared = blas_of_mesh[node.mesh];
            if (shared == UINT32_MAX) shared = add(node, false);
            blas_of_node.push_back(shared);
        }
    }
    if (blas.empty()) {
        log_error("acceleration structures: the model has no objects");
        return false;
    }
    if (!positions.empty()) {
        if (!buffer_create_with_data(gpu,
                                     VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT |
                                         VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR,
                                     positions.data(), positions.size() * sizeof(glm::vec3), baked)) {
            return false;
        }
        const VkDeviceAddress address = buffer_address(gpu, baked);
        for (const Part& part : baked_parts) {
            blas[part.blas].geometries[part.geometry].geometry.triangles.vertexData.deviceAddress = address;
        }
    }
    return true;
}

bool Builder::build_loose()
{
    std::vector<VkDeviceSize> sizes;
    for (Blas& b : blas) {
        std::vector<uint32_t> counts;
        uint64_t total = 0;
        for (const auto& range : b.ranges) {
            counts.push_back(range.primitiveCount);
            total += range.primitiveCount;
        }
        if (total > limits.maxPrimitiveCount || counts.size() > limits.maxGeometryCount) {
            log_error("acceleration structures: a mesh with {} triangles in {} parts is too large for this GPU", total,
                      counts.size());
            return false;
        }
        const VkAccelerationStructureBuildGeometryInfoKHR info = build_info(b);
        VkAccelerationStructureBuildSizesInfoKHR size = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
        vkGetAccelerationStructureBuildSizesKHR(gpu.device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &info,
                                                counts.data(), &size);
        b.size = size.accelerationStructureSize;
        b.scratch = align_up(size.buildScratchSize, limits.minAccelerationStructureScratchOffsetAlignment);
        sizes.push_back(b.size);
        size_built += b.size;
    }
    if (!create_structures(gpu, sizes, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR, loose_memory, loose)) return false;

    // book-begin: batches
    // Builds in one batch may run side by side, so each needs its own piece
    // of scratch memory; the next batch uses the same memory again.
    struct Batch { size_t first, end; };
    std::vector<Batch> batches;
    VkDeviceSize used = 0, needed = 0;
    for (size_t i = 0; i < blas.size(); ++i) {
        if (batches.empty() || used + blas[i].scratch > kScratchBudget) {
            batches.push_back({i, i});
            used = 0;
        }
        batches.back().end = i + 1;
        used += blas[i].scratch;
        needed = std::max(needed, used);
    }
    // book-end: batches
    if (!create_aligned(gpu, std::max<VkDeviceSize>(needed, 4), limits.minAccelerationStructureScratchOffsetAlignment,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, scratch)) {
        return false;
    }
    const uint32_t count = static_cast<uint32_t>(blas.size());
    const VkQueryPoolCreateInfo query_info = {
        .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
        .queryType = VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR,
        .queryCount = count,
    };
    if (!ok(vkCreateQueryPool(gpu.device, &query_info, nullptr, &queries), "creating a query pool")) return false;

    return gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        // The vertices and indices were copied here just before.
        barrier(cmd, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, kBuild, VK_ACCESS_2_SHADER_READ_BIT);
        for (const Batch& batch : batches) {
            std::vector<VkAccelerationStructureBuildGeometryInfoKHR> infos;
            std::vector<const VkAccelerationStructureBuildRangeInfoKHR*> ranges;
            VkDeviceAddress place = buffer_address(gpu, scratch);
            for (size_t i = batch.first; i < batch.end; ++i) {
                infos.push_back(build_info(blas[i]));
                infos.back().dstAccelerationStructure = loose[i];
                infos.back().scratchData.deviceAddress = place;
                ranges.push_back(blas[i].ranges.data());
                place += blas[i].scratch;
            }
            vkCmdBuildAccelerationStructuresKHR(cmd, static_cast<uint32_t>(infos.size()), infos.data(), ranges.data());
            // For the next batch's scratch, and for the question below.
            barrier(cmd, kBuild, kWrite, kBuild, kRead | kWrite);
        }
        vkCmdResetQueryPool(cmd, queries, 0, count);
        vkCmdWriteAccelerationStructuresPropertiesKHR(cmd, count, loose.data(),
                                                      VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR, queries, 0);
    });
}

// Copies every structure into a buffer that is only as large as needed.
bool Builder::compact()
{
    std::vector<VkDeviceSize> sizes(blas.size());
    if (!ok(vkGetQueryPoolResults(gpu.device, queries, 0, static_cast<uint32_t>(sizes.size()),
                                  sizes.size() * sizeof(VkDeviceSize), sizes.data(), sizeof(VkDeviceSize),
                                  VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT),
            "reading the compacted sizes")) {
        return false;
    }
    for (VkDeviceSize size : sizes) size_compacted += size;
    if (!create_structures(gpu, sizes, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR, out.blas_memory, out.blas)) return false;
    return gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        barrier(cmd, kBuild, kWrite, kBuild, kRead);
        for (size_t i = 0; i < sizes.size(); ++i) {
            const VkCopyAccelerationStructureInfoKHR copy = {
                .sType = VK_STRUCTURE_TYPE_COPY_ACCELERATION_STRUCTURE_INFO_KHR,
                .src = loose[i],
                .dst = out.blas[i],
                .mode = VK_COPY_ACCELERATION_STRUCTURE_MODE_COMPACT_KHR,
            };
            vkCmdCopyAccelerationStructureKHR(cmd, &copy);
        }
    });
}

bool Builder::build_tlas()
{
    // book-begin: instances
    std::vector<VkAccelerationStructureInstanceKHR> placed;
    for (size_t i = 0; i < data.nodes.size(); ++i) {
        const NodeData& node = data.nodes[i];
        const glm::mat4 world = node_is_baked[i] ? glm::mat4(1.0f) : node.world;
        VkAccelerationStructureInstanceKHR instance = {};
        // Vulkan wants three rows of four; GLM stores four columns.
        for (int row = 0; row < 3; ++row) {
            for (int column = 0; column < 4; ++column) instance.transform.matrix[row][column] = world[column][row];
        }
        instance.instanceCustomIndex = node.first_instance & 0xffffffu;
        instance.mask = 0xff;
        instance.flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
        // Front and back are told apart in the object's own space, where a
        // mirroring transform has no effect. A baked object has been
        // mirrored before it got here.
        if (node_is_baked[i] && is_mirrored(node.world)) instance.flags |= VK_GEOMETRY_INSTANCE_TRIANGLE_FLIP_FACING_BIT_KHR;
        instance.accelerationStructureReference = structure_address(gpu, out.blas[blas_of_node[i]]);
        placed.push_back(instance);
    }
    // book-end: instances
    const uint32_t count = static_cast<uint32_t>(placed.size());
    const VkDeviceSize bytes = placed.size() * sizeof(placed[0]);
    if (!create_aligned(gpu, bytes, kInstanceAlignment, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR,
                        true, instances) ||
        !buffer_write(gpu, instances, placed.data(), bytes)) {
        return false;
    }

    const VkAccelerationStructureGeometryKHR geometry = {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
        .geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR,
        .geometry = {.instances =
                         {
                             .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR,
                             .data = {.deviceAddress = buffer_address(gpu, instances)},
                         }},
    };
    VkAccelerationStructureBuildGeometryInfoKHR info = {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
        .type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
        .flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR,
        .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
        .geometryCount = 1,
        .pGeometries = &geometry,
    };
    VkAccelerationStructureBuildSizesInfoKHR size = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
    vkGetAccelerationStructureBuildSizesKHR(gpu.device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &info, &count, &size);
    std::vector<VkAccelerationStructureKHR> created;
    const bool made = create_structures(gpu, {size.accelerationStructureSize}, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
                                        out.tlas_memory, created);
    if (!created.empty()) out.tlas = created[0];
    if (!made || !create_aligned(gpu, size.buildScratchSize, limits.minAccelerationStructureScratchOffsetAlignment,
                                 VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, tlas_scratch)) {
        return false;
    }
    info.dstAccelerationStructure = out.tlas;
    info.scratchData.deviceAddress = buffer_address(gpu, tlas_scratch);
    const VkAccelerationStructureBuildRangeInfoKHR range = {.primitiveCount = count};
    const VkAccelerationStructureBuildRangeInfoKHR* ranges = &range;
    return gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        barrier(cmd, kBuild, kWrite, kBuild, kRead);
        vkCmdBuildAccelerationStructuresKHR(cmd, 1, &info, &ranges);
        barrier(cmd, kBuild, kWrite, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, kRead);
    });
}

void Builder::clean_up()
{
    for (VkAccelerationStructureKHR structure : loose) vkDestroyAccelerationStructureKHR(gpu.device, structure, nullptr);
    if (queries) vkDestroyQueryPool(gpu.device, queries, nullptr);
    for (GpuBuffer* buffer : {&baked, &scratch, &loose_memory, &instances, &tlas_scratch}) buffer_destroy(gpu, *buffer);
}

}   // namespace

bool accel_build(Gpu& gpu, const ModelData& data, const Model& model, SceneAccel& out)
{
    const Clock::time_point start = Clock::now();
    Builder builder = {.gpu = gpu, .data = data, .model = model, .out = out};
    builder.limits.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR;
    VkPhysicalDeviceProperties2 props = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &builder.limits};
    vkGetPhysicalDeviceProperties2(gpu.physical, &props);

    // An instance's number has 24 bits to travel in.
    if (data.instances.size() > (1u << 24) || data.nodes.size() > builder.limits.maxInstanceCount) {
        log_error("acceleration structures: {} objects are more than this GPU can tell apart", data.instances.size());
        return false;
    }
    const bool built = builder.collect() && builder.build_loose() && builder.compact() && builder.build_tlas();
    builder.clean_up();
    if (!built) {
        accel_destroy(gpu, out);
        return false;
    }
    constexpr double kMiB = 1024.0 * 1024.0;
    log_info("acceleration structures: {} bottom-level, {} triangles, {:.2f} MiB compacted to {:.2f} MiB, built in {:.1f} ms",
             builder.blas.size(), builder.triangles, static_cast<double>(builder.size_built) / kMiB,
             static_cast<double>(builder.size_compacted) / kMiB,
             std::chrono::duration<double, std::milli>(Clock::now() - start).count());
    return true;
}

void accel_destroy(Gpu& gpu, SceneAccel& accel)
{
    if (accel.tlas) vkDestroyAccelerationStructureKHR(gpu.device, accel.tlas, nullptr);
    for (VkAccelerationStructureKHR structure : accel.blas) vkDestroyAccelerationStructureKHR(gpu.device, structure, nullptr);
    buffer_destroy(gpu, accel.tlas_memory);
    buffer_destroy(gpu, accel.blas_memory);
    accel = {};
}
