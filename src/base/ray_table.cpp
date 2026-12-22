#include "base/ray_table.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <iterator>

namespace {

uint64_t align_up(uint64_t value, uint64_t alignment)
{
    return (value + alignment - 1) / alignment * alignment;
}
uint64_t row_stride(const RayTableLimits& l) { return align_up(l.handle_size, l.handle_alignment); }
uint64_t row_distance(const RayTableLimits& l) { return align_up(row_stride(l), l.base_alignment); }

}   // namespace

uint64_t ray_table_size(const RayTableLimits& limits)
{
    return row_distance(limits) * kRayTableRows;
}

std::vector<uint8_t> ray_table_bytes(const RayTableLimits& limits, const std::vector<uint8_t>& handles)
{
    std::vector<uint8_t> bytes(ray_table_size(limits));
    for (size_t row = 0; row < kRayTableRows && (row + 1) * limits.handle_size <= handles.size(); ++row) {
        std::memcpy(bytes.data() + row * row_distance(limits), handles.data() + row * limits.handle_size, limits.handle_size);
    }
    return bytes;
}

RayTable ray_table_at(const RayTableLimits& limits, VkDeviceAddress address)
{
    const auto row = [&](uint64_t number) {
        return VkStridedDeviceAddressRegionKHR{address + number * row_distance(limits), row_stride(limits), row_stride(limits)};
    };
    return {.start = row(0), .miss = row(1), .hit = row(2)};
}

// book-begin: ray-table-problem
std::string ray_table_problem(const RayTable& table, const RayTableLimits& limits, VkDeviceAddress address, uint64_t size)
{
    if (limits.handle_size == 0 || limits.handle_alignment == 0 || limits.base_alignment == 0) return "the GPU's limits are missing";
    const VkStridedDeviceAddressRegionKHR* rows[] = {&table.start, &table.miss, &table.hit};
    const char* names[] = {"start", "miss", "hit"};
    for (size_t i = 0; i < std::size(rows); ++i) {
        const VkStridedDeviceAddressRegionKHR& r = *rows[i];
        const auto bad = [&](const char* what) { return std::format("shader binding table, {}: {}", names[i], what); };
        if (r.deviceAddress == 0 || r.deviceAddress % limits.base_alignment != 0) return bad("the address is empty or misaligned");
        if (r.stride < limits.handle_size || r.stride % limits.handle_alignment != 0 || r.stride > limits.max_stride) return bad("wrong distance between rows");
        if (r.size != r.stride) return bad("not exactly one row");
        if (r.deviceAddress < address || r.size > size || r.deviceAddress - address > size - r.size) return bad("outside the buffer");
        for (size_t k = 0; k < i; ++k) {
            if (r.deviceAddress < rows[k]->deviceAddress + rows[k]->size && rows[k]->deviceAddress < r.deviceAddress + r.size) return bad("overlaps another row");
        }
    }
    if (table.callable.deviceAddress != 0 || table.callable.size != 0) return "shader binding table: there are no callable shaders";
    return {};
}
// book-end: ray-table-problem
