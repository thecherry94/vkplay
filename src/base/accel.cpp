#include "base/accel.h"

#include "base/accel_plan.h"
#include "base/log.h"
#include "base/opacity.h"
#include "base/vk_util.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace {

using Clock = std::chrono::steady_clock;

constexpr VkDeviceSize kStructureAlignment = 256;            // demanded of a structure's place in its buffer
constexpr VkDeviceSize kInstanceAlignment = 16;
constexpr VkDeviceSize kScratchBudget = 64ull << 20;         // working memory for builds that run side by side

VkDeviceSize align_up(VkDeviceSize value, VkDeviceSize alignment)
{
    return (value + alignment - 1) / alignment * alignment;
}

struct Builder {
    Gpu& gpu;
    const ModelData& data;
    const Model& model;
    AccelPlan& plan;
    SceneAccel& out;

    VkPhysicalDeviceAccelerationStructurePropertiesKHR limits = {};
    std::vector<AccelBlas> blas;
    uint64_t triangles = 0;
    VkDeviceSize size_built = 0, size_compacted = 0;

    // Needed only while building.
    GpuBuffer baked, scratch, loose_memory, instances, tlas_scratch;
    OpacityMaps opacity;
    GpuBuffer opacity_data, opacity_list, opacity_indices, opacity_scratch;
    std::vector<VkAccelerationStructureKHR> loose;   // before compaction
    VkQueryPool queries = VK_NULL_HANDLE;

    bool describe();
    void set_aside();
    bool make_bent();
    bool build_micromap();
    bool build_loose();
    bool compact();
    bool build_tlas();
    bool make_turns();
    void clean_up();
};

bool ok(VkResult result, const char* what)
{
    if (result != VK_SUCCESS) log_error("acceleration structures: {} failed (VkResult {})", what, static_cast<int>(result));
    return result == VK_SUCCESS;
}

// A wrong address in a build can hang the GPU, and then the system resets
// the driver under every other program. So everything is checked first.
bool safe(const std::string& problem)
{
    if (!problem.empty()) log_error("acceleration structures: not built, {}", problem);
    return problem.empty();
}

// A buffer whose address is a multiple of `alignment`.
bool create_aligned(Gpu& gpu, VkDeviceSize size, VkDeviceSize alignment, VkBufferUsageFlags usage, bool host_visible,
                    GpuBuffer& out)
{
    return buffer_create(gpu, size, usage | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, host_visible, out, alignment);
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

VkAccelerationStructureBuildGeometryInfoKHR build_info(const AccelBlas& blas, bool bends = false)
{
    return {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
        .type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
        // What bends is refitted in every frame, and a tree that was built quickly is also refitted in a third to half of the time:
        // 0.03 ms instead of 0.10 for one person, 0.09 instead of 0.17 for 23 (RTX 3080), and rays through them are as quick. For a meadow in the wind
        // it is 0.31 instead of 0.98, while the paths take up to 0.15 longer.
        .flags = bends ? VkFlags(VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR)
                       : VkFlags(VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_COMPACTION_BIT_KHR),
        .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
        .geometryCount = static_cast<uint32_t>(blas.geometries.size()),
        .pGeometries = blas.geometries.data(),
    };
}

// Copies the baked vertices over, describes every build to Vulkan and
// checks the description against the buffers it points into.
bool Builder::describe()
{
    if (!plan.baked.empty() &&
        !buffer_create_with_data(gpu,
                                 VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT |
                                     VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR,
                                 plan.baked.data(), plan.baked.size() * sizeof(glm::vec3), baked)) {
        return false;
    }
    const auto memory = [](const GpuBuffer& buffer) { return AccelMemory{buffer.address, buffer.size}; };
    // Only the positions: the attributes behind them are no business of a build.
    const AccelInputs inputs = {{model.vertices.address, model.position_bytes}, {model.indices.address, data.indices.size() * sizeof(uint32_t)}, memory(baked)};
    blas = accel_describe(plan, inputs);
    return safe(accel_inputs_problem(data, blas, inputs));
}

// Meshes that bend are not built here but in every frame; the rest of the
// builder need not know them.
void Builder::set_aside()
{
    const auto first = blas.end() - static_cast<ptrdiff_t>(plan.bending);
    out.bent.blas.assign(std::make_move_iterator(first), std::make_move_iterator(blas.end()));
    blas.erase(first, blas.end());
}

// book-begin: make-bent
// Room for them, and for the working memory of their builds and refits. They
// are not compacted: built anew, one may be larger than it was.
bool Builder::make_bent()
{
    AccelBent& bent = out.bent;
    if (bent.blas.empty()) return true;
    std::vector<VkDeviceSize> sizes;
    for (AccelBlas& b : bent.blas) {
        std::vector<uint32_t> counts;
        uint64_t total = 0;
        for (const auto& range : b.ranges) {
            counts.push_back(range.primitiveCount);
            total += range.primitiveCount;
        }
        if (total > limits.maxPrimitiveCount || counts.size() > limits.maxGeometryCount) {
            log_error("acceleration structures: a mesh with {} triangles in {} parts is too large for this GPU", total, counts.size());
            return false;
        }
        const VkAccelerationStructureBuildGeometryInfoKHR info = build_info(b, true);
        VkAccelerationStructureBuildSizesInfoKHR size = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
        vkGetAccelerationStructureBuildSizesKHR(gpu.device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &info, counts.data(), &size);
        b.size = size.accelerationStructureSize;
        b.scratch = std::max(size.buildScratchSize, size.updateScratchSize);
        sizes.push_back(b.size);
        bent.triangles.push_back(static_cast<uint32_t>(total));
        bent.ages.push_back(kNeverBuilt);
        bent.turns.push_back(plan.meshes[plan.meshes.size() - bent.blas.size() + bent.turns.size()].turn);
    }
    if (!create_structures(gpu, sizes, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR, bent.memory, out.blas)) return false;
    const VkDeviceSize alignment = limits.minAccelerationStructureScratchOffsetAlignment;
    bent.places = accel_place_scratch(bent.blas, alignment, kScratchBudget);
    if (!create_aligned(gpu, bent.places.size, alignment, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, bent.scratch)) return false;
    log_info("{} structures bend, {:.2f} MiB and {:.2f} MiB to work with", bent.blas.size(), static_cast<double>(bent.memory.size) / (1024.0 * 1024.0),
             static_cast<double>(bent.scratch.size) / (1024.0 * 1024.0));
    return safe(accel_scratch_problem(bent.blas, bent.places, {bent.scratch.address, bent.scratch.size}, alignment));
}
// book-end: make-bent

// book-begin: micromap
// One micromap array for the whole scene. The structures refer to it, so it
// has to exist first and stay as long as they do.
bool Builder::build_micromap()
{
    VkPhysicalDeviceOpacityMicromapPropertiesEXT able = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_OPACITY_MICROMAP_PROPERTIES_EXT};
    VkPhysicalDeviceProperties2 props = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &able};
    vkGetPhysicalDeviceProperties2(gpu.physical, &props);
    const uint32_t level = able.maxOpacity4StateSubdivisionLevel;
    opacity = opacity_maps(data, level);
    if (opacity.maps.empty()) return true;                 // nothing masked, or nothing worth it
    if (!safe(opacity_problem(data, opacity, level))) return false;

    constexpr VkDeviceSize kInputAlignment = 256;
    const VkBufferUsageFlags input = VK_BUFFER_USAGE_MICROMAP_BUILD_INPUT_READ_ONLY_BIT_EXT;
    const auto upload = [&](const auto& items, VkBufferUsageFlags usage, GpuBuffer& buffer) {
        const VkDeviceSize bytes = items.size() * sizeof(items[0]);
        return create_aligned(gpu, bytes, kInputAlignment, usage, true, buffer) && buffer_write(gpu, buffer, items.data(), bytes) &&
               (buffer.address % kInputAlignment == 0 || safe("an opacity buffer is misaligned"));
    };
    if (!upload(opacity.data, input, opacity_data) || !upload(opacity.maps, input, opacity_list) ||
        !upload(opacity.indices, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR, opacity_indices)) {
        return false;
    }
    VkMicromapBuildInfoEXT info = {
        .sType = VK_STRUCTURE_TYPE_MICROMAP_BUILD_INFO_EXT,
        .type = VK_MICROMAP_TYPE_OPACITY_MICROMAP_EXT,
        .flags = VK_BUILD_MICROMAP_PREFER_FAST_TRACE_BIT_EXT,
        .mode = VK_BUILD_MICROMAP_MODE_BUILD_EXT,
        .usageCountsCount = static_cast<uint32_t>(opacity.usage.size()),
        .pUsageCounts = opacity.usage.data(),
        .data = {.deviceAddress = opacity_data.address},
        .triangleArray = {.deviceAddress = opacity_list.address},
        .triangleArrayStride = sizeof(VkMicromapTriangleEXT),
    };
    VkMicromapBuildSizesInfoEXT size = {.sType = VK_STRUCTURE_TYPE_MICROMAP_BUILD_SIZES_INFO_EXT};
    vkGetMicromapBuildSizesEXT(gpu.device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &info, &size);
    const VkDeviceSize alignment = limits.minAccelerationStructureScratchOffsetAlignment;
    if (!create_aligned(gpu, size.micromapSize, kStructureAlignment, VK_BUFFER_USAGE_MICROMAP_STORAGE_BIT_EXT, false, out.micromap_memory) ||
        !create_aligned(gpu, std::max<VkDeviceSize>(size.buildScratchSize, 1), alignment, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, opacity_scratch)) {
        return false;
    }
    const VkMicromapCreateInfoEXT create = {
        .sType = VK_STRUCTURE_TYPE_MICROMAP_CREATE_INFO_EXT,
        .buffer = out.micromap_memory.buffer,
        .size = size.micromapSize,
        .type = VK_MICROMAP_TYPE_OPACITY_MICROMAP_EXT,
    };
    if (!ok(vkCreateMicromapEXT(gpu.device, &create, nullptr, &out.micromap), "creating a micromap")) return false;
    info.dstMicromap = out.micromap;
    info.scratchData.deviceAddress = opacity_scratch.address;
    if (info.scratchData.deviceAddress % alignment != 0) return safe("the micromap's working memory is misaligned");

    const AccelMemory indices = {opacity_indices.address, opacity_indices.size};
    accel_attach_opacity(plan, opacity, indices.address, out.micromap, blas);
    if (!safe(accel_opacity_problem(plan, opacity, indices, out.micromap, blas))) return false;
    log_info("opacity micromaps: {} of {} masked triangles have one, {:.2f} MiB, {:.1f} % of the area needs no shader",
             opacity.maps.size(), opacity.triangles, static_cast<double>(opacity.data.size()) / (1024.0 * 1024.0), 100.0 * opacity.known);
    return gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        vkCmdBuildMicromapsEXT(cmd, 1, &info);
        memory_barrier(cmd, VK_PIPELINE_STAGE_2_MICROMAP_BUILD_BIT_EXT, VK_ACCESS_2_MICROMAP_WRITE_BIT_EXT, kBuild,
                VK_ACCESS_2_MICROMAP_READ_BIT_EXT);
    });
}
// book-end: micromap

bool Builder::build_loose()
{
    if (blas.empty()) return true;         // everything bends
    std::vector<VkDeviceSize> sizes;
    for (AccelBlas& b : blas) {
        std::vector<uint32_t> counts;
        uint64_t total = 0;
        for (const auto& range : b.ranges) {
            counts.push_back(range.primitiveCount);
            total += range.primitiveCount;
        }
        triangles += total;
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
        b.scratch = size.buildScratchSize;
        sizes.push_back(b.size);
        size_built += b.size;
    }
    if (!create_structures(gpu, sizes, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR, loose_memory, loose)) return false;

    const VkDeviceSize alignment = limits.minAccelerationStructureScratchOffsetAlignment;
    const AccelScratch places = accel_place_scratch(blas, alignment, kScratchBudget);
    if (!create_aligned(gpu, places.size, alignment, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, scratch)) return false;
    const VkDeviceAddress scratch_address = scratch.address;
    if (!safe(accel_scratch_problem(blas, places, {scratch_address, scratch.size}, alignment))) return false;
    const uint32_t count = static_cast<uint32_t>(blas.size());
    const VkQueryPoolCreateInfo query_info = {
        .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
        .queryType = VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR,
        .queryCount = count,
    };
    if (!ok(vkCreateQueryPool(gpu.device, &query_info, nullptr, &queries), "creating a query pool")) return false;

    return gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        // The vertices and indices were copied here just before.
        memory_barrier(cmd, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, kBuild, VK_ACCESS_2_SHADER_READ_BIT);
        for (const AccelBatch& batch : places.batches) {
            std::vector<VkAccelerationStructureBuildGeometryInfoKHR> infos;
            std::vector<const VkAccelerationStructureBuildRangeInfoKHR*> ranges;
            for (size_t i = batch.first; i < batch.end; ++i) {
                infos.push_back(build_info(blas[i]));
                infos.back().dstAccelerationStructure = loose[i];
                infos.back().scratchData.deviceAddress = scratch_address + places.offsets[i];
                ranges.push_back(blas[i].ranges.data());
            }
            vkCmdBuildAccelerationStructuresKHR(cmd, static_cast<uint32_t>(infos.size()), infos.data(), ranges.data());
            // For the next batch's scratch, and for the question below.
            memory_barrier(cmd, kBuild, kWrite, kBuild, kRead | kWrite);
        }
        vkCmdResetQueryPool(cmd, queries, 0, count);
        vkCmdWriteAccelerationStructuresPropertiesKHR(cmd, count, loose.data(),
                                                      VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR, queries, 0);
    });
}

// Copies every structure into a buffer that is only as large as needed.
bool Builder::compact()
{
    if (blas.empty()) return true;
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
        memory_barrier(cmd, kBuild, kWrite, kBuild, kRead);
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

// How a list of objects is described to Vulkan.
VkAccelerationStructureGeometryKHR list_geometry(VkDeviceAddress list)
{
    return {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
        .geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR,
        .geometry = {.instances =
                         {
                             .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR,
                             .data = {.deviceAddress = list},
                         }},
    };
}

VkAccelerationStructureBuildGeometryInfoKHR top_build_info(const VkAccelerationStructureGeometryKHR& geometry, bool moves = false)
{
    return {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
        .type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
        .flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR | (moves ? VkFlags(VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR) : 0u),
        .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
        .geometryCount = 1,
        .pGeometries = &geometry,
    };
}

// book-begin: make-turns
// Room for one top level per frame slot. While the GPU still reads one, the
// other is built. Nothing is built here: that is accel_move's part.
bool Builder::make_turns()
{
    const uint32_t count = static_cast<uint32_t>(plan.instances.size());
    const VkDeviceSize alignment = limits.minAccelerationStructureScratchOffsetAlignment;
    const VkAccelerationStructureGeometryKHR no_list = list_geometry(0);          // the size depends on the count alone
    const VkAccelerationStructureBuildGeometryInfoKHR info = top_build_info(no_list, true);
    VkAccelerationStructureBuildSizesInfoKHR size = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
    vkGetAccelerationStructureBuildSizesKHR(gpu.device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &info, &count, &size);
    const VkDeviceSize scratch = std::max<VkDeviceSize>({size.buildScratchSize, size.updateScratchSize, 1});
    std::vector<AccelRebuild> checks;
    for (AccelTurn& turn : out.turns) {
        std::vector<VkAccelerationStructureKHR> created;
        const bool made = create_structures(gpu, {size.accelerationStructureSize}, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
                                            turn.memory, created);
        if (!created.empty()) turn.tlas = created[0];
        const VkDeviceSize bytes = plan.instances.size() * sizeof(plan.instances[0]);
        GpuBuffer first;                                    // brings the whole list there, once
        const bool listed = made && create_aligned(gpu, scratch, alignment, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, turn.scratch) &&
            create_aligned(gpu, bytes, kInstanceAlignment,
                           VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, turn.list) &&
            buffer_create(gpu, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, first) && buffer_write(gpu, first, plan.instances.data(), bytes) &&
            (plan.moving == 0 || buffer_create(gpu, plan.moving * sizeof(plan.instances[0]), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, turn.fresh)) &&
            (out.reserved.empty() || buffer_create(gpu, out.reserved.size() * sizeof(plan.instances[0]), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, turn.comers)) &&
            gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
                const VkBufferCopy all = {.size = bytes};
                vkCmdCopyBuffer(cmd, first.buffer, turn.list.buffer, 1, &all);
            });
        buffer_destroy(gpu, first);
        if (!listed) return false;
        checks.push_back({
            .list = {turn.list.address, turn.list.size},
            .scratch = {turn.scratch.address, turn.scratch.size},
            .structure = {structure_address(gpu, turn.tlas), size.accelerationStructureSize},
            .scratch_needed = scratch,
            .structure_needed = size.accelerationStructureSize,
            .count = plan.instances.size(),
        });
    }
    if (!safe(accel_rebuilds_problem(checks, alignment))) return false;
    out.moving.assign(plan.instances.end() - static_cast<ptrdiff_t>(plan.moving), plan.instances.end());
    out.objects = count;
    return true;
}
// book-end: make-turns

bool Builder::build_tlas()
{
    // The plan names each object's bottom-level structure by its number.
    // The compacted copies count, not the originals, which are about to go.
    std::vector<VkDeviceAddress> addresses;
    for (VkAccelerationStructureKHR structure : out.blas) addresses.push_back(structure_address(gpu, structure));
    std::vector<VkAccelerationStructureInstanceKHR>& placed = plan.instances;
    for (VkAccelerationStructureInstanceKHR& instance : placed) {
        instance.accelerationStructureReference = addresses[static_cast<size_t>(instance.accelerationStructureReference)];
    }
    if (!safe(accel_instances_problem(plan, data, addresses))) return false;
    // Empty places: what was checked just now is kept for whoever comes. They are parked, as in accel_place_moving.
    for (size_t i = 0; i < placed.size(); ++i) {
        if (!data.nodes[i].reserved) continue;
        out.reserved.push_back(placed[i]);
        placed[i].mask = 0;
    }
    if (plan.moving + plan.swaying > 0 || !out.reserved.empty()) return make_turns();
    const uint32_t count = static_cast<uint32_t>(placed.size());
    const VkDeviceSize bytes = placed.size() * sizeof(placed[0]);
    if (!create_aligned(gpu, bytes, kInstanceAlignment, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR,
                        true, instances) ||
        !buffer_write(gpu, instances, placed.data(), bytes)) {
        return false;
    }
    if (instances.address % kInstanceAlignment != 0) return safe("the list of objects is misaligned");

    const VkAccelerationStructureGeometryKHR geometry = list_geometry(instances.address);
    VkAccelerationStructureBuildGeometryInfoKHR info = top_build_info(geometry);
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
    info.scratchData.deviceAddress = tlas_scratch.address;
    if (info.scratchData.deviceAddress % limits.minAccelerationStructureScratchOffsetAlignment != 0) {
        return safe("the working memory is misaligned");
    }
    const VkAccelerationStructureBuildRangeInfoKHR range = {.primitiveCount = count};
    const VkAccelerationStructureBuildRangeInfoKHR* ranges = &range;
    return gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        memory_barrier(cmd, kBuild, kWrite, kBuild, kRead);
        vkCmdBuildAccelerationStructuresKHR(cmd, 1, &info, &ranges);
        memory_barrier(cmd, kBuild, kWrite, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, kRead);
    });
}

void Builder::clean_up()
{
    for (VkAccelerationStructureKHR structure : loose) vkDestroyAccelerationStructureKHR(gpu.device, structure, nullptr);
    if (queries) vkDestroyQueryPool(gpu.device, queries, nullptr);
    for (GpuBuffer* buffer : {&baked, &scratch, &loose_memory, &instances, &tlas_scratch, &opacity_data, &opacity_list,
                              &opacity_indices, &opacity_scratch}) buffer_destroy(gpu, *buffer);
}

}   // namespace

bool accel_build(Gpu& gpu, const ModelData& data, const Model& model, SceneAccel& out, bool micromaps)
{
    const Clock::time_point start = Clock::now();
    AccelPlan plan;
    if (!accel_plan(data, plan)) return false;
    Builder builder = {.gpu = gpu, .data = data, .model = model, .plan = plan, .out = out};
    builder.limits.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR;
    VkPhysicalDeviceProperties2 props = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &builder.limits};
    vkGetPhysicalDeviceProperties2(gpu.physical, &props);

    if (plan.instances.size() > builder.limits.maxInstanceCount) {
        log_error("acceleration structures: {} objects are more than this GPU can place", plan.instances.size());
        return false;
    }
    const bool described = builder.describe();
    if (described && micromaps && gpu.micromaps && !builder.build_micromap()) {
        log_warn("no opacity micromaps, going on without");   // they only make rays faster
        builder.clean_up();
        accel_destroy(gpu, out);
        return accel_build(gpu, data, model, out, false);
    }
    if (described) builder.set_aside();
    const bool built = described && builder.build_loose() && builder.compact() && builder.make_bent() && builder.build_tlas();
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

// book-begin: accel-bend
bool accel_bend(SceneAccel& accel, VkCommandBuffer cmd, uint32_t every, std::span<const Bending> bending, uint32_t turns)
{
    AccelBent& bent = accel.bent;
    if (bending.size() > bent.blas.size()) return safe("nobody knows which structures bend");
    const auto [rests, builds] = accel_bend_work(bent.ages, bent.triangles, bent.turns, bending, turns, every);
    if (!safe(accel_bend_problem(bent.ages, builds, bent.blas.size()))) return false;
    const VkAccelerationStructureKHR* structures = accel.blas.data() + (accel.blas.size() - bent.blas.size());
    const VkDeviceAddress scratch = bent.scratch.address;

    // The frame before may still trace rays through these structures, or build
    // its top level from them, and its builds have used the same working memory.
    memory_barrier(cmd, kBuild | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, kWrite, kBuild, kRead | kWrite);
    for (const AccelBatch& batch : bent.places.batches) {
        std::vector<VkAccelerationStructureBuildGeometryInfoKHR> infos;
        std::vector<const VkAccelerationStructureBuildRangeInfoKHR*> ranges;
        for (size_t i = batch.first; i < batch.end; ++i) {
            if (rests[i]) continue;
            VkAccelerationStructureBuildGeometryInfoKHR info = build_info(bent.blas[i], true);
            if (!builds[i]) {                   // in place: the old one becomes the new one
                info.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR;
                info.srcAccelerationStructure = structures[i];
            }
            info.dstAccelerationStructure = structures[i];
            info.scratchData.deviceAddress = scratch + bent.places.offsets[i];
            infos.push_back(info);
            ranges.push_back(bent.blas[i].ranges.data());
        }
        if (infos.empty()) continue;
        vkCmdBuildAccelerationStructuresKHR(cmd, static_cast<uint32_t>(infos.size()), infos.data(), ranges.data());
        memory_barrier(cmd, kBuild, kWrite, kBuild, kRead | kWrite);
    }
    for (size_t i = 0; i < builds.size(); ++i) if (!rests[i]) bent.ages[i] = builds[i] ? 0 : bent.ages[i] + 1;
    return true;
}
// book-end: accel-bend

// book-begin: accel-put
bool accel_put(Gpu& gpu, SceneAccel& accel, VkCommandBuffer cmd, uint32_t slot, std::span<const AccelRow> rows, uint32_t most_strangers)
{
    if (rows.empty()) return true;
    AccelTurn& turn = accel.turns[slot];
    if (rows.size() > accel.reserved.size() || !turn.comers.buffer) return safe("more things come than there are places");
    std::vector<AccelPlaced> list;
    std::vector<VkBufferCopy> copies;       // neighbours in one
    for (const AccelRow& r : rows) {
        if (r.entry >= accel.objects) return safe("a thing comes to a place that does not exist");
        if (r.row.accelerationStructureReference == 0 || !accel_usable(accel_transform(r.row))) return safe("a thing that comes or goes has no structure or no usable place");
        const VkDeviceSize to = VkDeviceSize{r.entry} * sizeof(AccelPlaced);
        if (!copies.empty() && copies.back().dstOffset + copies.back().size == to) copies.back().size += sizeof(AccelPlaced);
        else copies.push_back({list.size() * sizeof(AccelPlaced), to, sizeof(AccelPlaced)});
        list.push_back(r.row);
        turn.strangers += r.stranger;
    }
    if (!buffer_write(gpu, turn.comers, list.data(), list.size() * sizeof(AccelPlaced))) return false;
    vkCmdCopyBuffer(cmd, turn.comers.buffer, turn.list.buffer, static_cast<uint32_t>(copies.size()), copies.data());
    memory_barrier(cmd, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, kBuild | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                   VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    // Otherwise a refit is enough: everybody was in the tree before.
    if (turn.strangers > most_strangers && turn.age != kNeverBuilt) {
        turn.age = kNeverBuilt;
        ++accel.built_for_strangers;
    }
    return true;
}
// book-end: accel-put

// book-begin: accel-move
VkAccelerationStructureKHR accel_move(Gpu& gpu, SceneAccel& accel, VkCommandBuffer cmd, uint32_t slot,
                                      std::span<const glm::mat4> worlds, std::span<const uint8_t> shown, uint32_t every)
{
    AccelTurn& turn = accel.turns[slot];
    const std::vector<AccelPlaced> moving = accel_place_moving(accel.moving, worlds, shown);
    if (!safe(turn.tlas ? accel_moving_problem(moving, accel.moving) : "nothing in it moves")) return VK_NULL_HANDLE;
    if (!moving.empty()) {
        const VkBufferCopy last = {.dstOffset = (accel.objects - moving.size()) * sizeof(AccelPlaced), .size = moving.size() * sizeof(AccelPlaced)};
        if (!buffer_write(gpu, turn.fresh, moving.data(), last.size)) return VK_NULL_HANDLE;
        vkCmdCopyBuffer(cmd, turn.fresh.buffer, turn.list.buffer, 1, &last);
        memory_barrier(cmd, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, kBuild, VK_ACCESS_2_SHADER_READ_BIT);
    }

    const VkAccelerationStructureGeometryKHR geometry = list_geometry(turn.list.address);
    VkAccelerationStructureBuildGeometryInfoKHR info = top_build_info(geometry, true);
    info.dstAccelerationStructure = turn.tlas;
    const bool refit = accel_may_refit(moving, turn.placed, turn.age, every);
    if (refit) {                                // in place, as in accel_bend
        info.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR;
        info.srcAccelerationStructure = turn.tlas;
    }
    turn.age = refit ? turn.age + 1 : 0;
    if (!refit) turn.strangers = 0;
    turn.placed = moving;
    info.scratchData.deviceAddress = turn.scratch.address;
    const VkAccelerationStructureBuildRangeInfoKHR range = {.primitiveCount = accel.objects};
    const VkAccelerationStructureBuildRangeInfoKHR* ranges = &range;
    // Before: the bottom levels, in the first frame. This slot's structure
    // itself was last read by a frame that has finished. After: the rays.
    memory_barrier(cmd, kBuild, kWrite, kBuild, kRead | kWrite);
    vkCmdBuildAccelerationStructuresKHR(cmd, 1, &info, &ranges);
    memory_barrier(cmd, kBuild, kWrite, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, kRead);
    return turn.tlas;
}
// book-end: accel-move

void accel_destroy(Gpu& gpu, SceneAccel& accel)
{
    if (accel.tlas) vkDestroyAccelerationStructureKHR(gpu.device, accel.tlas, nullptr);
    for (AccelTurn& turn : accel.turns) {
        if (turn.tlas) vkDestroyAccelerationStructureKHR(gpu.device, turn.tlas, nullptr);
        for (GpuBuffer* buffer : {&turn.memory, &turn.list, &turn.scratch, &turn.fresh, &turn.comers}) buffer_destroy(gpu, *buffer);
    }
    for (VkAccelerationStructureKHR structure : accel.blas) vkDestroyAccelerationStructureKHR(gpu.device, structure, nullptr);
    if (accel.micromap) vkDestroyMicromapEXT(gpu.device, accel.micromap, nullptr);
    for (GpuBuffer* buffer : {&accel.tlas_memory, &accel.blas_memory, &accel.micromap_memory, &accel.bent.memory, &accel.bent.scratch}) {
        buffer_destroy(gpu, *buffer);
    }
    accel = {};
}
