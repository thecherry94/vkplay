#include "base/rain.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/log.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace {

// Offsets as slangc lays RainFrame out behind an address.
static_assert(offsetof(RainFrame, grid) == 128 && offsetof(RainFrame, vertices) == 176 && offsetof(RainFrame, stored) == 208 &&
              offsetof(RainFrame, environment) == 216 && offsetof(RainFrame, lights) == 272 && offsetof(RainFrame, rain) == 320 && offsetof(RainFrame, rows) == 368 && offsetof(RainFrame, splashes) == 376 && offsetof(RainFrame, drip_rows) == 400 && offsetof(RainFrame, leans) == 408 && offsetof(RainFrame, first_direction) == 416 && offsetof(RainFrame, near_first) == 424 && sizeof(RainFrame) == 456);
static_assert(kMaxRainCells * kRainTries * 3 <= kMaxPathSegmentsPerDispatch);
static_assert(offsetof(RingsFrame, drawn) == 96 && offsetof(RingsFrame, rain) == 192 && offsetof(RingsFrame, work) == 240 && offsetof(RingsFrame, distance_in_x) == 264 && sizeof(RingsFrame) == 272);
constexpr uint32_t kWorld = 6;              // binding in rain.slang
constexpr VkDeviceSize kDripsBehind = 512;  // bytes from the beginning of a frame's data
static_assert(sizeof(RainFrame) <= kDripsBehind);
constexpr uint32_t kMirrored = 6;           // in rings_after.slang
constexpr uint32_t kFrame = 7;              // in both
constexpr VkBufferUsageFlags kReadByAddress = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;

}   // namespace

RainData rain_data(const RainMap& map, VkDeviceAddress squares, float amount, double clock, uint32_t mistake, float wet)
{
    const bool known = map.size.x > 0 && squares != 0;
    const auto share = [&](float x) { return known && std::isfinite(x) ? std::clamp(x, 0.0f, 1.0f) : 0.0f; };
    return {
        .amount = share(amount),
        // Wet things do not change with time, and whoever adds up frames wants to see that.
        .clock = amount > 0 ? static_cast<float>(std::fmod(std::max(clock, 0.0), 256.0)) : 0.0f,
        .mistake = mistake,
        .parts = kStreaks | kSplashes | kDrips,
        .corner = map.corner,
        .per_metre = map.per_metre,
        .wet = share(wet),
        .size = map.size,
        .squares = squares,
    };
}

RainGrid rain_grid(const RainMap& map)
{
    if (map.size.x == 0) return {};
    // So many metres above the lowest ground the light in the air is kept.
    // Above, it counts as that of the highest layer. A shaft or a pit may lie
    // deeper: a fiftieth of the ground that is more than a metre lower than
    // the rest is left out, or all of the light could end up below the street.
    constexpr float kHigh = 8.0f, kPit = 1.0f;
    std::vector<float> ground;
    for (const RainSquare& square : map.squares) {
        if (square.height > kNoGround) ground.push_back(square.height);
    }
    if (ground.empty()) return {};
    float lowest = *std::min_element(ground.begin(), ground.end());
    const auto usual = ground.begin() + static_cast<ptrdiff_t>(ground.size() / 50);
    std::nth_element(ground.begin(), usual, ground.end());
    if (*usual - lowest > kPit) lowest = *usual;
    const glm::vec3 space = {static_cast<float>(map.size.x) / map.per_metre, kHigh, static_cast<float>(map.size.y) / map.per_metre};
    float side = std::max(std::cbrt(space.x * space.y * space.z / static_cast<float>(kMaxRainCells)), 0.25f);
    const auto cells = [&] { return glm::max(glm::ceil(space / side), glm::vec3(1)); };
    while (cells().x * cells().y * cells().z > static_cast<float>(kMaxRainCells)) side *= 1.03f;
    return {glm::vec4(map.corner.x, lowest, map.corner.y, 1 / side), glm::uvec3(cells())};
}

// book-begin: rain-directions
// Seen from above, the four corners of the picture enclose all that is in it; unless one looks
// so steeply that the point straight above or below is in the picture, and with it every direction.
// Drops lean with the wind, and so does "straight above" for them. What falls from edges does not.
RainDirections rain_directions(const ViewRays& output, glm::vec2 leans)
{
    const glm::vec3 right = output.right, down = output.down, ahead = output.forward;
    const auto from_above = [](glm::vec3 v, glm::vec2 lean) { return glm::vec2(v.x, v.z) - lean * v.y; };
    const auto shorter_way = [](float turn) { return turn - 4 * std::round(turn / 4); };
    const float middle = compass(from_above(ahead, {}));
    float least = 0, most = 0;
    for (const glm::vec2 lean : {glm::vec2(0), leans}) {
        // Where the way straight up meets the picture: -1 to 1 are inside.
        const glm::vec3 place = glm::inverse(glm::mat3(right, down, ahead)) * glm::vec3(lean.x, 1, lean.y);
        if (std::abs(place.x) < 1.05f * std::abs(place.z) && std::abs(place.y) < 1.05f * std::abs(place.z)) return {};
        const float own = compass(from_above(ahead, lean)), aside = shorter_way(own - middle);
        if (std::abs(aside) > 0.5f) return {};
        for (const float x : {-1.0f, 1.0f}) {
            for (const float y : {-1.0f, 1.0f}) {
                const float turn = aside + shorter_way(compass(from_above(ahead + x * right + y * down, lean)) - own);
                least = std::min(least, turn), most = std::max(most, turn);
            }
        }
    }
    constexpr float kPerTurn = kRainDirections / 4 / 64.0f;     // groups
    const int first = static_cast<int>(std::floor((middle + least) * kPerTurn - 0.02f)), last = static_cast<int>(std::floor((middle + most) * kPerTurn + 0.02f));
    constexpr int kAll = kRainDirections / 64;
    if (last - first + 1 >= kAll) return {};
    return {static_cast<uint32_t>((first + kAll) % kAll), static_cast<uint32_t>(last - first + 1)};
}
// book-end: rain-directions

// book-begin: rain-turns
RainTurns rain_turns(const RainGrid& grid, glm::vec3 camera, uint32_t frame)
{
    // Eight frames for everybody, so that there is light at once, wherever one looks.
    if (frame < 8 || grid.cells.x == 0) return {.count = grid.cells};
    const uint32_t cells = grid.cells.x * grid.cells.y * grid.cells.z, every = (cells + kRainCellsPerFrame - 1) / kRainCellsPerFrame;
    const glm::vec3 there = (camera - glm::vec3(grid.corner)) * grid.corner.w, last = glm::vec3(grid.cells) - 1.0f;
    const float reach = kRainLitWithin * grid.corner.w;
    const glm::uvec3 first = glm::clamp(glm::floor(there - reach), glm::vec3(0), last), end = glm::clamp(glm::floor(there + reach), glm::vec3(0), last);
    return {.first = first, .count = end - first + 1u, .every = every, .turn = frame % every};
}

RainFrame rain_frame(const RainGrid& grid, const RainData& rain, const ViewRays& output, VkExtent2D depth, const PathLight& light, const PathScene& scene,
                     uint32_t lamps, RainPast& past, uint32_t& turns, glm::vec2 leans)
{
    const uint32_t count = grid.cells.x * grid.cells.y * grid.cells.z;
    const AirLit lit = air_lit({.lamps = lamps}, light, scene);
    // Where things move, lamps may, too. Then light is kept for two seconds
    // at 60 frames per second, not for the eight that a large scene takes.
    const uint32_t most = scene.moves ? std::clamp(120 * kRainCellsPerFrame / std::max(count, 1u), 8u, kRainMemory) : kRainMemory;
    const uint32_t memory = past.turns == 0 ? 1 : air_memory(past.lit, lit, most, rain.mistake);
    if (memory == 1) past.turns = 0;        // other light: from the beginning
    if (past.turns == 0) past.began = glm::vec3(output.camera);
    const RainTurns now = rain_turns(grid, rain.mistake == kBreakRainLitWhereItBegan ? past.began : glm::vec3(output.camera), past.turns);
    turns = now.threads();
    RainFrame out = {
        .view = output,
        .light = light,
        .grid = grid.corner,
        .cells = {grid.cells, 0},
        .options = {past.turns, memory, depth.width, depth.height},
        .vertices = scene.vertices,
        .indices = scene.indices,
        .instances = scene.instances,
        .materials = scene.materials,
        .environment = scene.environment,
        .lights = scene.lights,
        .rain = rain,
    };
    out.leans = leans;
    out.near_first = {now.first, now.every};
    out.near_count = {now.count, now.turn};
    out.lights.candidates = scene.lights.count > 0 ? std::min(lamps, kMaxLightCandidates) : 0;
    past.lit = lit;
    ++past.turns;
    return out;
}
// book-end: rain-turns

bool rain_create(Gpu& gpu, VkDescriptorSetLayout textures, RainPass& out)
{
    const VkDescriptorSetLayoutBinding bindings[] = {
        {.binding = kWorld, .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
        pass_frame_binding(kFrame),
    };
    if (!gbuffer_set_layout_create(gpu, out.set_layout, bindings) ||
        !pass_layout_create(gpu, textures, out.set_layout, 0, out.layout)) {
        return false;
    }
    for (GpuBuffer& frame : out.frames) {
        if (!buffer_create(gpu, kDripsBehind + sizeof(Drip) * kMostDrips + sizeof(uint32_t) * (kDripSectors + 1 + kMostInSectors), kReadByAddress | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true, frame)) return false;
    }
    const VkDescriptorSetLayoutBinding distance[] = {
        {.binding = kMirrored, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
        pass_frame_binding(kFrame),
    };
    if (!gbuffer_set_layout_create(gpu, out.rings_set_layout, distance) ||
        !pass_layout_create(gpu, textures, out.rings_set_layout, 0, out.rings_layout)) {
        return false;
    }
    for (GpuBuffer& frame : out.ring_frames) {
        if (!buffer_create(gpu, sizeof(RingsFrame), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true, frame)) return false;
    }
    return compute_pipeline_create(gpu, "rings_after.spv", "cs_rings_tiles", out.rings_layout, out.rings_tiles) &&
           compute_pipeline_create(gpu, "rings_after.spv", "cs_rings_look", out.rings_layout, out.rings_look) &&
           compute_pipeline_create(gpu, "rings_after.spv", "cs_rings_put", out.rings_layout, out.rings_put) &&
           compute_pipeline_create(gpu, "rain.spv", "cs_rain_light", out.layout, out.shine) &&
           compute_pipeline_create(gpu, "rain.spv", "cs_rain_rows", out.layout, out.look) &&
           compute_pipeline_create(gpu, "rain.spv", "cs_rain", out.layout, out.fall);
}

bool rain_upload(Gpu& gpu, const RainMap& map, RainPass& rain)
{
    const VkBufferUsageFlags usage = kReadByAddress;
    rain.grid = rain_grid(map);
    if (rain.grid.cells.x == 0) {
        log_warn("no rain: nothing in this scene can be seen from above, or it is far too large");
        return false;
    }
    if (!buffer_create_with_data(gpu, usage, map.squares.data(), map.squares.size() * sizeof(RainSquare), rain.squares) ||
        !buffer_create(gpu, sizeof(glm::vec4) * kMaxRainCells, usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, rain.cells) ||
        !buffer_create(gpu, VkDeviceSize{16} * kRainDirections * (kRainRows + kRainSplashes + kDripRows), usage, false, rain.rows)) {
        log_warn("no memory for the rain, doing without");
        for (GpuBuffer* buffer : {&rain.squares, &rain.cells, &rain.rows}) buffer_destroy(gpu, *buffer);
        return false;
    }
    rain.map = {.corner = map.corner, .per_metre = map.per_metre, .size = map.size};
    log_info("rain over {} x {} squares of {:.2f} m, light in {} x {} x {} cells of {:.2f} m", map.size.x, map.size.y, 1 / map.per_metre,
             rain.grid.cells.x, rain.grid.cells.y, rain.grid.cells.z, 1 / rain.grid.corner.w);
    return true;
}

void rain_destroy(Gpu& gpu, RainPass& rain)
{
    for (GpuBuffer& frame : rain.frames) buffer_destroy(gpu, frame);
    for (GpuBuffer& frame : rain.ring_frames) buffer_destroy(gpu, frame);
    for (GpuBuffer* buffer : {&rain.squares, &rain.cells, &rain.rows, &rain.rings}) buffer_destroy(gpu, *buffer);
    for (VkPipeline pipeline : {rain.shine, rain.look, rain.fall, rain.rings_tiles, rain.rings_look, rain.rings_put}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    for (VkPipelineLayout layout : {rain.layout, rain.rings_layout}) {
        if (layout) vkDestroyPipelineLayout(gpu.device, layout, nullptr);
    }
    for (VkDescriptorSetLayout layout : {rain.set_layout, rain.rings_set_layout}) {
        if (layout) vkDestroyDescriptorSetLayout(gpu.device, layout, nullptr);
    }
    rain = {};
}

RainData rain_data(Gpu& gpu, const RainPass& rain, float amount, double clock, uint32_t mistake, float wet)
{
    return rain_data(rain.map, rain.squares.buffer ? buffer_address(gpu, rain.squares) : 0, amount, clock, mistake, wet);
}

// book-begin: draw-rain
void rain_trace(Gpu& gpu, RainPass& pass, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const PathScene& scene, const GBuffer& gbuffer,
                const GpuImage& hdr, const ViewRays& output, const PathLight& light, uint32_t lamps, const RainData& rain, const DripsNear& drips,
                glm::vec2 leans)
{
    if (!(rain.amount > 0.0f) || rain.parts == 0 || !pass.cells.buffer) return;
    pass.traced = true;
    uint32_t turns = 0;
    RainFrame data = rain_frame(pass.grid, rain, output, gbuffer.depth.extent, light, scene, lamps, pass.past, turns, leans);
    RainDirections directions = rain_directions(output, leans);
    if (rain.mistake == kBreakNarrowCompass) directions = {directions.first + directions.groups / 4, directions.groups / 2};
    data.first_direction = directions.first * 64;
    data.stored = buffer_address(gpu, pass.cells);
    data.rows = buffer_address(gpu, pass.rows);
    data.splashes = data.rows + VkDeviceSize{16} * kRainDirections * kRainRows;
    data.drip_rows = data.splashes + VkDeviceSize{16} * kRainDirections * kRainSplashes;
    if ((rain.parts & kDrips) != 0 && drips.drips.empty()) data.rain.parts &= ~kDrips;
    if ((data.rain.parts & kDrips) != 0) {      // behind `data` in the same buffer
        const VkDeviceSize sectors = kDripsBehind + sizeof(Drip) * kMostDrips;
        data.drips = buffer_address(gpu, pass.frames[slot]) + kDripsBehind;
        data.drip_sectors = buffer_address(gpu, pass.frames[slot]) + sectors;
        buffer_write(gpu, pass.frames[slot], drips.drips.data(), sizeof(Drip) * drips.drips.size(), kDripsBehind);
        buffer_write(gpu, pass.frames[slot], drips.sectors.data(), sizeof(uint32_t) * drips.sectors.size(), sectors);
    }
    buffer_write(gpu, pass.frames[slot], &data, sizeof(data));

    if (data.options.x == 0) {              // the first frame, or other light
        memory_barrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                       VK_ACCESS_2_TRANSFER_WRITE_BIT);
        vkCmdFillBuffer(cmd, pass.cells.buffer, 0, VK_WHOLE_SIZE, 0);
        memory_barrier(cmd, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                       VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    }
    const VkWriteDescriptorSetAccelerationStructureKHR tlas = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
        .accelerationStructureCount = 1,
        .pAccelerationStructures = &scene.tlas,
    };
    const VkWriteDescriptorSet world = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = &tlas,
        .dstBinding = kWorld,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
    };
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pass.layout, 0, 1, &scene.textures, 0, nullptr);
    gbuffer_push(cmd, pass.layout, 1, gbuffer, hdr, {&world, 1});
    pass_frame_push(cmd, pass.layout, kFrame, pass.frames[slot], sizeof(RainFrame));
    // The light, and which drops one may meet where: neither needs the other.
    const uint32_t timer = gpu_timer_begin(timers, cmd, "rain light");
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pass.shine);
    vkCmdDispatch(cmd, (turns + 63) / 64, 1, 1);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pass.look);
    vkCmdDispatch(cmd, directions.groups, 1, 1);
    gpu_timer_end(timers, cmd, timer);
}

void rain_draw(RainPass& pass, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& picture)
{
    if (!std::exchange(pass.traced, false)) return;
    gbuffer_push(cmd, pass.layout, 1, gbuffer, picture);
    pass_frame_push(cmd, pass.layout, kFrame, pass.frames[slot], sizeof(RainFrame));
    compute_barrier(cmd);                   // the picture
    const uint32_t timer = gpu_timer_begin(timers, cmd, "rain");
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pass.fall);
    vkCmdDispatch(cmd, (picture.extent.width + 7) / 8, (picture.extent.height + 7) / 8, 1);
    compute_barrier(cmd);
    gpu_timer_end(timers, cmd, timer);
}
// book-end: draw-rain

void rings_forget_size(Gpu& gpu, RainPass& pass) { buffer_destroy(gpu, pass.rings); }

// book-begin: draw-rings
bool rings_draw(Gpu& gpu, RainPass& pass, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& picture,
                const MirrorDistance& distance, const ViewRays& output, const ViewRays& drawn, const RainData& rain)
{
    if (!(rain.amount > 0.0f) || !distance.image) return true;
    const RingsMemory memory = rings_memory(picture.extent);
    if (!pass.rings.buffer && !buffer_create(gpu, memory.size, kReadByAddress | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, pass.rings)) {
        return false;
    }
    const VkDeviceAddress start = buffer_address(gpu, pass.rings);
    const RingsFrame data = {.view = output, .drawn = drawn, .rain = rain, .work = start, .tiles = start + memory.tiles, .kept = start + memory.kept,
                             .distance_in_x = distance.in_x ? 1u : 0u};
    buffer_write(gpu, pass.ring_frames[slot], &data, sizeof(data));

    const VkDescriptorImageInfo image = {.imageView = distance.image->view, .imageLayout = distance.layout};
    const VkWriteDescriptorSet mirrored = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstBinding = kMirrored,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
        .pImageInfo = &image,
    };
    gbuffer_push(cmd, pass.rings_layout, 1, gbuffer, picture, {&mirrored, 1});
    pass_frame_push(cmd, pass.rings_layout, kFrame, pass.ring_frames[slot], sizeof(RingsFrame));
    const uint32_t timer = gpu_timer_begin(timers, cmd, "rings");
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, indirect = VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT, transfer = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
    const VkAccessFlags2 both = VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    // No tiles yet. The previous frame may still be reading its own.
    memory_barrier(cmd, compute | indirect, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    vkCmdUpdateBuffer(cmd, pass.rings.buffer, 0, sizeof(kNoRingsYet), &kNoRingsYet);
    memory_barrier(cmd, transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT, compute, both);
    compute_barrier(cmd);                   // the picture
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pass.rings_tiles);
    vkCmdDispatch(cmd, (picture.extent.width + 63) / 64, (picture.extent.height + 63) / 64, 1);
    memory_barrier(cmd, compute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, compute | indirect, both | VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT);
    for (const VkPipeline pipeline : {pass.rings_look, pass.rings_put}) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdDispatchIndirect(cmd, pass.rings.buffer, 0);
        compute_barrier(cmd);
    }
    gpu_timer_end(timers, cmd, timer);
    return true;
}
// book-end: draw-rings
