// Runs the entry points of test_pbr_probe.slang: on the GPU, or on the CPU,
// where slangc has translated the same file to C++. The CPU run finds
// mistakes in the maths; the GPU run also those of drivers and of 32-bit
// arithmetic done another way.
#pragma once

#include "base/buffer.h"
#include "base/compute.h"
#include "base/gpu.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

// What slangc generates for an entry point (ComputeVaryingInput in its
// prelude): groups from `first` up to but not including `end`.
struct CpuGroups {
    uint32_t first[3], end[3];
};
#define PROBE_ENTRY(name) extern "C" void name(CpuGroups* groups, void* entry_parameters, void* globals)
PROBE_ENTRY(evaluate);
PROBE_ENTRY(furnace);
PROBE_ENTRY(sample_many);
PROBE_ENTRY(sample_given);
PROBE_ENTRY(add_up_cells);
PROBE_ENTRY(numbers);
PROBE_ENTRY(bent);
#undef PROBE_ENTRY

struct ProbeEntry {
    const char* name;
    void (*on_cpu)(CpuGroups*, void*, void*);
};
#define PROBE(entry) ProbeEntry{#entry, entry}

struct Query {
    glm::vec4 v_roughness, l_metallic, base_color;
    glm::vec4 n = {0, 0, 1, 0};
    glm::vec4 u = {};
};

struct ProbePush {
    VkDeviceAddress queries, results;
    uint32_t count, query_count;
};

// gpu == nullptr: on the CPU.
inline bool probe_run(Gpu* gpu, ProbeEntry entry, const std::vector<Query>& queries, uint32_t groups, uint32_t count,
                      size_t result_count, std::vector<glm::vec4>& results)
{
    results.assign(result_count, glm::vec4(0));
    const uint32_t query_count = static_cast<uint32_t>(queries.size());
    if (!gpu) {
        // Addresses are ordinary pointers here.
        struct {
            const Query* queries;
            glm::vec4* results;
            uint32_t count, query_count;
        } push = {queries.data(), results.data(), count, query_count};
        static_assert(sizeof(push) == sizeof(ProbePush));
        void* globals[] = {&push};
        CpuGroups range = {{0, 0, 0}, {groups, 1, 1}};
        entry.on_cpu(&range, nullptr, globals);
        return true;
    }

    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    const VkDeviceSize bytes = result_count * sizeof(glm::vec4);
    const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ProbePush)};
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    GpuBuffer in, out;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    const bool ok =
        buffer_create_with_data(*gpu, usage, queries.data(), queries.size() * sizeof(Query), in) &&
        buffer_create(*gpu, bytes, usage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, out) &&
        vkCreatePipelineLayout(gpu->device, &layout_info, nullptr, &layout) == VK_SUCCESS &&
        compute_pipeline_create(*gpu, "test_pbr_probe.spv", entry.name, layout, pipeline) &&
        gpu_run_commands(*gpu,
                         [&](VkCommandBuffer cmd) {
                             const ProbePush push = {buffer_address(*gpu, in), buffer_address(*gpu, out), count, query_count};
                             vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
                             vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
                             vkCmdDispatch(cmd, groups, 1, 1);
                         }) &&
        buffer_read(*gpu, out, results.data(), bytes);
    vkDestroyPipeline(gpu->device, pipeline, nullptr);
    vkDestroyPipelineLayout(gpu->device, layout, nullptr);
    buffer_destroy(*gpu, in);
    buffer_destroy(*gpu, out);
    return ok;
}

// `--cpu` on the command line: no GPU is touched. Calls tests(gpu) and
// returns the program's exit code.
template <typename Tests>
int probe_main(int argc, char** argv, const int& failures, const char* passed, Tests tests)
{
    if (argc == 2 && std::strcmp(argv[1], "--cpu") == 0) {
        tests(static_cast<Gpu*>(nullptr));
        if (failures == 0) std::printf("%s (on the CPU)\n", passed);
        return failures == 0 ? 0 : 1;
    }
    Gpu gpu;
    if (!gpu_create({.validate = true, .validate_required = true, .present = false}, gpu)) return 1;
    tests(&gpu);
    gpu_destroy(gpu);
    const bool ok = failures == 0 && validation_error_count() == 0;
    if (ok) std::printf("%s\n", passed);
    return ok ? 0 : 1;
}
