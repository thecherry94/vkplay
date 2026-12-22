// The shader binding table: where a ray tracing pipeline looks up which
// shaders to run. The hardware computes addresses from these numbers without
// any check, so a wrong one hangs the GPU. Plain arithmetic, tested on the CPU.
#pragma once

#include <volk.h>

#include <cstdint>
#include <string>
#include <vector>

struct RayTableLimits {
    uint32_t handle_size = 0, handle_alignment = 0, base_alignment = 0, max_stride = 0;
};

// book-begin: ray-table
// The smallest table there can be: one row for the shader that starts rays,
// one for a miss, one for all triangles. Nothing in the scene or the shader
// ever adds to a row number, so all of them are 0.
constexpr uint32_t kRayTableRows = 3;

struct RayTable {
    VkStridedDeviceAddressRegionKHR start = {}, miss = {}, hit = {}, callable = {};   // callable: none
};
// book-end: ray-table

uint64_t ray_table_size(const RayTableLimits& limits);
// The bytes: `handles` holds kRayTableRows of them, one after the other.
std::vector<uint8_t> ray_table_bytes(const RayTableLimits& limits, const std::vector<uint8_t>& handles);
RayTable ray_table_at(const RayTableLimits& limits, VkDeviceAddress address);

// Why the GPU must not be given this table; empty = nothing found.
std::string ray_table_problem(const RayTable& table, const RayTableLimits& limits, VkDeviceAddress address, uint64_t size);
