#include "base/free_lamps.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/layouts.h"
#include "base/log.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace {

float brightness(glm::vec3 light) { return glm::dot(light, glm::vec3(0.2126f, 0.7152f, 0.0722f)); }
bool finite(glm::vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

Handle refuse(FreeLamps& lamps, const std::string& why, const FreeLamp& l)
{
    if (!std::exchange(lamps.refused, true)) log_warn("a lamp is refused: {} (at {} {} {}, radius {}, light {} {} {})", why, l.place.x, l.place.y, l.place.z, l.radius, l.light.x, l.light.y, l.light.z);
    return {};
}
// Its place in `lamps`, or nothing.
const uint32_t* place_of(const FreeLamps& l, Handle h) { return h && h.number < l.turns.size() && l.turns[h.number] == h.turn ? &l.lamp_of[h.number] : nullptr; }

struct CellsPush {
    FreeLampsRef lamps;
    VkDeviceAddress blocks;
    uint32_t mistake, words;
};

}   // namespace

std::string free_lamp_problem(const FreeLamp& l)
{
    if (!finite(l.place) || glm::length(l.place) > 1e6f) return "its place is no place";
    if (!(l.radius >= 0.001f && l.radius <= 10)) return "its radius is not from 1 mm to 10 m";
    if (!finite(l.light) || !(std::min({l.light.x, l.light.y, l.light.z}) >= 0) || !(std::max({l.light.x, l.light.y, l.light.z}) <= 1e8f)) return "its light is no light";
    if (!(l.cone >= 0 && l.cone <= 90) || !(l.edge >= 0)) return "its cone is not from 0 to 90 degrees";
    if (l.cone > 0 && (!finite(l.ahead) || !(glm::length(l.ahead) > 1e-6f))) return "it shines through a cone, but nowhere";
    return {};
}

// book-begin: handles
Handle lamp_add(FreeLamps& l, const FreeLamp& lamp)
{
    if (const std::string problem = free_lamp_problem(lamp); !problem.empty()) return refuse(l, problem, lamp);
    if (l.lamps.size() == kMostFreeLamps) return refuse(l, "there are too many", lamp);
    uint32_t number = static_cast<uint32_t>(l.turns.size());
    if (l.unused.empty()) {
        l.turns.push_back(0);
        l.lamp_of.push_back(0);
    } else {
        number = l.unused.back();
        l.unused.pop_back();
    }
    l.lamp_of[number] = static_cast<uint32_t>(l.lamps.size());
    l.lamps.push_back(lamp);
    l.number_of.push_back(number);
    ++l.version;
    return {number, ++l.turns[number]};
}

void lamps_shift(FreeLamps& lamps, glm::vec3 by)
{
    for (FreeLamp& lamp : lamps.lamps) lamp.place += by;
    ++lamps.version;
}

bool lamp_remove(FreeLamps& l, Handle handle)
{
    const uint32_t* found = place_of(l, handle);
    if (!found) return false;
    // The last one moves into the gap. Nothing on the card remembers a lamp by its number, so that harms nobody.
    const uint32_t gap = *found;
    l.lamps[gap] = l.lamps.back();
    l.number_of[gap] = l.number_of.back();
    l.lamp_of[l.number_of[gap]] = gap;
    l.lamps.pop_back();
    l.number_of.pop_back();
    ++l.version;
    ++l.turns[handle.number];
    l.unused.push_back(handle.number);
    return true;
}
// book-end: handles

bool lamp_change(FreeLamps& l, Handle handle, const FreeLamp& lamp)
{
    const uint32_t* found = place_of(l, handle);
    if (!found) return false;
    if (const std::string problem = free_lamp_problem(lamp); !problem.empty()) {
        refuse(l, problem, lamp);
        return false;
    }
    if (l.lamps[*found] == lamp) return true;
    l.lamps[*found] = lamp;
    ++l.version;
    return true;
}

const FreeLamp* lamp_find(const FreeLamps& l, Handle handle)
{
    const uint32_t* found = place_of(l, handle);
    return found ? &l.lamps[*found] : nullptr;
}

std::vector<FreeLamp> lamps_noticed(std::span<const FreeLamp> lamps, float noticed)
{
    std::vector<FreeLamp> out;
    for (const FreeLamp& l : lamps) {
        const float half_a_metre = 4 * brightness(l.light);
        if (half_a_metre > 0 && half_a_metre >= noticed) out.push_back(l);
    }
    return out;
}

FreeLampData free_lamp_data(const FreeLamp& l)
{
    FreeLampData d = {.place = l.place, .radius = l.body ? -l.radius : l.radius, .light = l.light, .cos_cone = -2, .ahead = {0, 0, -1}, .cos_edge = -2};
    if (l.cone > 0) {
        d.ahead = glm::normalize(l.ahead);
        d.cos_cone = std::cos(glm::radians(l.cone));
        d.cos_edge = std::max(std::cos(glm::radians(std::min(l.edge, l.cone))), d.cos_cone + 1e-4f);        // never as sharp as a knife: it is divided by what lies between them
    }
    return d;
}

std::vector<FreeSlot> free_lamp_table(std::span<const FreeLamp> lamps, float& whole)
{
    // Vose's alias method, as in light_list.cpp. A dark lamp is drawn now and then, too: so nobody divides by nothing.
    const size_t n = lamps.size();
    std::vector<double> share(n);
    double sum = 0;
    for (size_t i = 0; i < n; ++i) sum += share[i] = std::max(brightness(lamps[i].light), 1e-9f);
    whole = static_cast<float>(sum);
    std::vector<FreeSlot> table(n);
    std::vector<uint32_t> small, large;
    for (uint32_t i = 0; i < n; ++i) {
        table[i] = {1.0f, i};
        share[i] *= static_cast<double>(n) / sum;
        (share[i] < 1 ? small : large).push_back(i);
    }
    while (!small.empty() && !large.empty()) {
        const uint32_t s = small.back(), l = large.back();
        small.pop_back();
        table[s] = {static_cast<float>(share[s]), l};
        share[l] -= 1 - share[s];
        if (share[l] < 1) {
            large.pop_back();
            small.push_back(l);
        }
    }
    return table;
}

namespace {

bool lists_create(Gpu& gpu, FreeLampsPass& pass)
{
    if (pass.lists[0].buffer) return true;
    for (GpuBuffer& list : pass.lists) {
        if (!buffer_create(gpu, kMostFreeLamps * (sizeof(FreeLampData) + sizeof(FreeSlot)), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, true, list)) return false;
    }
    return true;
}

// False: not yet, or never.
bool cells_create(Gpu& gpu, FreeLampsPass& pass)
{
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    return (pass.blocks.buffer || buffer_create(gpu, kFreeBlocks * sizeof(FreeBlock), usage, false, pass.blocks)) &&
           (pass.cells.buffer || buffer_create(gpu, kAllFreeCells * sizeof(FreeCell), usage, false, pass.cells)) &&
           (pass.layout || pipeline_layout_create(gpu, {}, VK_SHADER_STAGE_COMPUTE_BIT, sizeof(CellsPush), pass.layout)) &&
           pass.shaders.there(gpu, pass.layout, {{"free_cells.spv", "cs_free_least"}, {"free_cells.spv", "cs_free_blocks"}, {"free_cells.spv", "cs_free_cells"}}, pass.patient);
}

}   // namespace

void free_lamps_destroy(Gpu& gpu, FreeLampsPass& pass)
{
    for (GpuBuffer& list : pass.lists) buffer_destroy(gpu, list);
    buffer_destroy(gpu, pass.blocks);
    buffer_destroy(gpu, pass.cells);
    pass.shaders.destroy(gpu);
    if (pass.layout) vkDestroyPipelineLayout(gpu.device, pass.layout, nullptr);
    pass = {};
}

FreeLampsRef free_lamps_draw(Gpu& gpu, FreeLampsPass& pass, VkCommandBuffer cmd, uint32_t slot, std::span<const FreeLamp> lamps, glm::vec3 eye, uint32_t mistake)
{
    const size_t count = std::min<size_t>(lamps.size(), kMostFreeLamps);
    if (count == 0 || !lists_create(gpu, pass)) return {};
    FreeLampsRef ref = {.lamps = pass.lists[slot].address, .count = static_cast<uint32_t>(count)};
    std::vector<uint8_t> bytes(count * (sizeof(FreeLampData) + sizeof(FreeSlot)));
    for (size_t i = 0; i < count; ++i) {
        const FreeLampData data = free_lamp_data(lamps[i]);
        std::memcpy(bytes.data() + i * sizeof(data), &data, sizeof(data));
    }
    const std::vector<FreeSlot> table = free_lamp_table(lamps.first(count), ref.whole);
    std::memcpy(bytes.data() + count * sizeof(FreeLampData), table.data(), count * sizeof(FreeSlot));
    ref.table = ref.lamps + count * sizeof(FreeLampData);
    if (!buffer_write(gpu, pass.lists[slot], bytes.data(), bytes.size())) return {};
    if (count <= kFewLamps) return ref;
    if (!cells_create(gpu, pass)) {
        // Only the first few are left then: without cells everybody looks at all that there are.
        ref.count = kFewLamps;
        ref.table = 0;
        return ref;
    }

    ref.grid = glm::vec4(eye, kFinestCell);
    ref.cells = pass.cells.address;
    const uint32_t words = static_cast<uint32_t>(count + 31) / 32;
    const CellsPush push = {ref, pass.blocks.address, mistake, words};
    compute_barrier(cmd);                       // the frame before still reads them
    for (const auto& [pipeline, groups] : {std::pair(pass.shaders[0], kFreeBlocks * kFreeBest / 64), std::pair(pass.shaders[1], (kFreeBlocks * words + 63) / 64), std::pair(pass.shaders[2], kFreeBlocks)}) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdPushConstants(cmd, pass.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
        vkCmdDispatch(cmd, groups, 1, 1);
        compute_barrier(cmd);
    }
    return ref;
}
