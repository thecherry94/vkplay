#include "base/pane_drops.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/log.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace {

// Offsets as slangc lays PaneDropsFrame out in a uniform buffer: structs begin and end at multiples of 16 bytes.
static_assert(sizeof(WetPane) == 144 && offsetof(PaneDropsFrame, rain) == 96 && sizeof(PaneRain) == 48 && offsetof(PaneDropsFrame, depths) == 144 &&
              offsetof(PaneDropsFrame, kept) == 152 && offsetof(PaneDropsFrame, panes) == 160);
constexpr uint32_t kFrame = 6;              // binding in pane_drops.slang
constexpr float kFlattest = 0.35f;          // sine of 20 degrees: on a flatter pane water does not run
constexpr float kGustsOnGlass = 0.36f;      // metres that rain is carried sideways per metre that it falls; see below
constexpr VkBufferUsageFlags kReadByAddress = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;

// How much of the rain gets to a place on a pane, from the side to which `out`
// points. Stone soaks up what the usual gusts bring and dries again. On glass a drop
// stays for minutes, so there counts the strongest gust of the last minutes, three
// times as strong. The map knows squares of 5 cm. The one that touches the pane
// may count as indoors, because half of it is; then the next one is asked.
float reached_at(const RainMap& map, glm::dvec3 on_pane, glm::dvec3 out)
{
    for (const double before : {0.06, 0.11}) {
        const glm::vec3 at = on_pane + before * out;
        const glm::vec2 place = (glm::vec2(at.x, at.z) - map.corner) * map.per_metre;
        if (!(place.x >= 0 && place.y >= 0 && place.x < static_cast<float>(map.size.x) && place.y < static_cast<float>(map.size.y))) return 0;
        if (open_to_sky(map, at)) return 1;
        const RainSquare& square = map.squares[static_cast<size_t>(place.y) * map.size.x + static_cast<size_t>(place.x)];
        if ((square.lid & kIndoors) == 0) return rain_blown_in(square, at.y, 0, kGustsOnGlass);
    }
    return 0;
}

// Each number becomes the largest, or the smallest, of those up to `reach` parts away along one edge.
template <typename Choose>
void widen(std::vector<float>& parts, int step, int reach, const Choose& choose)
{
    const std::vector<float> was = parts;
    for (int i = 0; i < int(kPaneParts * kPaneParts); ++i) {
        const int along = step == 1 ? i % int(kPaneParts) : i / int(kPaneParts);
        for (int k = std::max(-reach, -along); k <= std::min(reach, int(kPaneParts) - 1 - along); ++k) parts[i] = choose(parts[i], was[i + k * step]);
    }
}
// Beside a post or behind a flower pot the map takes a few squares for indoors.
// Gusts do not leave a stripe of a pane dry, so gaps narrower than 30 cm are
// closed; and where the wet part ends, it ends softly.
void close_gaps(std::vector<float>& parts, const PaneInWorld& pane)
{
    for (const auto& [step, edge] : {std::pair(1, pane.edge1), std::pair(int(kPaneParts), pane.edge2)}) {
        const int reach = static_cast<int>(std::ceil(0.15 * kPaneParts / std::max(glm::length(edge), 0.15)));
        widen(parts, step, reach, [](float a, float b) { return std::max(a, b); });
        widen(parts, step, reach, [](float a, float b) { return std::min(a, b); });
        const std::vector<float> was = parts;
        for (int i = 0; i < int(kPaneParts * kPaneParts); ++i) {
            const int along = step == 1 ? i % int(kPaneParts) : i / int(kPaneParts);
            parts[i] = (was[along > 0 ? i - step : i] + 2 * was[i] + was[along + 1 < int(kPaneParts) ? i + step : i]) / 4;
        }
    }
}

WetPane in_world(const RainedPane& p, std::span<const GpuInstance> moving)
{
    const PaneInWorld w = pane_in_world(p.shape, moving);
    const glm::dvec3 right = glm::dvec3(double(p.right.x) * w.edge1 + double(p.right.y) * w.edge2), down = double(p.down.x) * w.edge1 + double(p.down.y) * w.edge2;
    const glm::dvec3 out = glm::normalize(glm::cross(w.edge1, w.edge2)) * double(p.outside);
    // The same as p.right and p.down, turned over: a step along right is so many edges.
    WetPane pane = {.corner = glm::vec4(w.corner, p.shape.picture.w), .edge1 = glm::vec4(w.edge1, 0), .edge2 = glm::vec4(w.edge2, 0),
                    .right = glm::vec4(glm::normalize(right), 0), .down = glm::vec4(glm::normalize(down), 0), .out = glm::vec4(out, 0),
                    .to_edges = glm::vec4(p.right, p.down)};
    glm::vec2 lo(0), hi(0);
    for (const glm::dvec3& corner : {w.edge1, w.edge2, w.edge1 + w.edge2}) {
        const glm::vec2 at = {static_cast<float>(glm::dot(corner, right)), static_cast<float>(glm::dot(corner, down))};
        lo = glm::min(lo, at);
        hi = glm::max(hi, at);
    }
    pane.reach = {lo.x, hi.x, lo.y, hi.y};
    return pane;
}

}   // namespace

// book-begin: rained-panes
std::vector<RainedPane> rained_panes(std::span<const PaneShape> shapes, std::span<const GpuInstance> moving, const RainMap& map, uint32_t mistake)
{
    std::vector<RainedPane> panes;
    if (map.squares.empty()) return panes;
    for (const PaneShape& shape : shapes) {
        const PaneInWorld w = pane_in_world(shape, moving);
        const glm::dvec3 across = glm::cross(w.edge1, w.edge2);
        const double area = glm::length(across);
        if (!(area > 1e-6) || !std::isfinite(area + glm::dot(w.corner, w.corner))) continue;
        // Water runs where the pane falls off most steeply.
        const glm::dvec3 normal = across / area, falls = glm::dvec3(0, -1, 0) + normal * normal.y;
        if (!(glm::length(falls) > kFlattest)) continue;
        const glm::dvec3 down = glm::normalize(falls), right = glm::cross(down, normal);
        // Any vector along the pane is so many times the one edge and the other.
        const glm::dvec3 off1 = glm::cross(w.edge2, normal) / area, off2 = glm::cross(normal, w.edge1) / area;
        const auto in_edges = [&](glm::dvec3 v) { return glm::vec2(glm::dvec2(glm::dot(v, off1), glm::dot(v, off2))); };
        RainedPane pane = {.shape = shape, .right = in_edges(right), .down = in_edges(down)};
        // One side of a window is a room, and no rain gets there.
        double most = 0;
        for (const float side : {1.0f, -1.0f}) {
            std::vector<float> reached;
            double sum = 0;
            for (uint32_t i = 0; i < kPaneParts * kPaneParts; ++i) {
                const glm::dvec2 at = (glm::dvec2(i % kPaneParts, i / kPaneParts) + 0.5) / double(kPaneParts);
                reached.push_back(mistake == kBreakPanesNoLedges ? 1.0f : reached_at(map, w.corner + at.x * w.edge1 + at.y * w.edge2, double(side) * normal));
                sum += reached.back();
            }
            if (sum <= most) continue;
            close_gaps(reached, w);
            most = sum;
            pane.outside = side;
            pane.reached = std::move(reached);
        }
        if (most > 0) panes.push_back(std::move(pane));
    }
    return panes;
}
// book-end: rained-panes

PaneTurns pane_turns(std::span<const RainedPane> panes, std::span<const GpuInstance> moving, const glm::mat4& view_proj, glm::vec3 eye, VkExtent2D output)
{
    struct Turn {
        float distance;
        WetPane pane;
        VkRect2D area;
    };
    std::vector<Turn> turns;
    for (size_t i = 0; i < panes.size(); ++i) {
        WetPane pane = in_world(panes[i], moving);
        pane.numbers = {i * kPaneParts * kPaneParts, i, 0, 0};
        glm::vec3 lo(1e30f), hi(-1e30f);
        for (const glm::vec2 k : {glm::vec2(0, 0), {1, 0}, {0, 1}, {1, 1}}) {
            const glm::vec3 at = pane.corner + k.x * pane.edge1 + k.y * pane.edge2;
            lo = glm::min(lo, at);
            hi = glm::max(hi, at);
        }
        const float distance = glm::distance(eye, glm::clamp(eye, lo, hi));
        VkRect2D area;
        if (!(distance < kDropsSeenTo) || !pane_area(lo, hi, view_proj, output, area)) continue;
        turns.push_back({distance, pane, area});
    }
    std::ranges::stable_sort(turns, {}, &Turn::distance);
    turns.resize(std::min(turns.size(), kMostWetPanes));
    PaneTurns out;
    for (size_t i = turns.size(); i-- > 0; ++out.count) {
        out.panes[out.count] = turns[i].pane;
        out.panes[out.count].numbers.z = out.count;
        out.areas[out.count] = turns[i].area;
    }
    return out;
}

bool pane_drops_create(Gpu& gpu, VkDescriptorSetLayout textures, std::vector<RainedPane> panes, PaneDrops& out)
{
    if (panes.empty()) return true;
    std::vector<float> reached;
    for (const RainedPane& pane : panes) reached.insert(reached.end(), pane.reached.begin(), pane.reached.end());
    const VkDescriptorSetLayoutBinding bindings[] = {
        {.binding = kFrame, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
    };
    if (!gbuffer_set_layout_create(gpu, out.set_layout, bindings) || !pass_layout_create(gpu, textures, out.set_layout, sizeof(PaneDropsPush), out.layout) ||
        !buffer_create_with_data(gpu, kReadByAddress, reached.data(), reached.size() * sizeof(float), out.reached) ||
        !buffer_create(gpu, PaneTracks::kSize, kReadByAddress, false, out.running)) {
        return false;
    }
    for (GpuBuffer& frame : out.frames) {
        if (!buffer_create(gpu, sizeof(PaneDropsFrame), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true, frame)) return false;
    }
    log_info("rain reaches {} pane(s)", panes.size());
    out.panes = std::move(panes);
    return compute_pipeline_create(gpu, "pane_drops.spv", "cs_pane_tracks", out.layout, out.tracks) &&
           compute_pipeline_create(gpu, "pane_drops.spv", "cs_pane_look", out.layout, out.look) &&
           compute_pipeline_create(gpu, "pane_drops.spv", "cs_pane_put", out.layout, out.put);
}

void pane_drops_destroy(Gpu& gpu, PaneDrops& drops)
{
    for (GpuBuffer& frame : drops.frames) buffer_destroy(gpu, frame);
    for (GpuBuffer* buffer : {&drops.reached, &drops.running, &drops.kept}) buffer_destroy(gpu, *buffer);
    for (VkPipeline pipeline : {drops.tracks, drops.look, drops.put}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (drops.layout) vkDestroyPipelineLayout(gpu.device, drops.layout, nullptr);
    if (drops.set_layout) vkDestroyDescriptorSetLayout(gpu.device, drops.set_layout, nullptr);
    drops = {};
}

void pane_drops_forget_size(Gpu& gpu, PaneDrops& drops) { buffer_destroy(gpu, drops.kept); }

// book-begin: draw-pane-drops
bool pane_drops_draw(Gpu& gpu, PaneDrops& drops, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& picture,
                     const ViewRays& output, const glm::mat4& view_proj, std::span<const GpuInstance> moving, const RainData& rain)
{
    if (!(rain.amount > 0.0f) || drops.panes.empty()) return true;
    const PaneTurns turns = pane_turns(drops.panes, moving, view_proj, output.camera, picture.extent);
    if (turns.count == 0) return true;      // most of the time: no pane close by
    if (!drops.kept.buffer && !buffer_create(gpu, VkDeviceSize{4} * picture.extent.width * picture.extent.height, kReadByAddress, false, drops.kept)) return false;
    const VkDeviceAddress running = buffer_address(gpu, drops.running);
    PaneDropsFrame data = {.view = output,
                           .rain = {.amount = rain.amount, .clock = rain.clock, .mistake = rain.mistake, .reached = buffer_address(gpu, drops.reached), .lanes = running, .tracks = running + PaneTracks::kLanes},
                           .depths = {gbuffer.depth.extent.width, gbuffer.depth.extent.height},
                           .kept = buffer_address(gpu, drops.kept)};
    std::copy_n(turns.panes, turns.count, data.panes);
    buffer_write(gpu, drops.frames[slot], &data, sizeof(data));

    const uint32_t timer = gpu_timer_begin(timers, cmd, "pane drops");
    const VkDescriptorBufferInfo buffer = {.buffer = drops.frames[slot].buffer, .range = VK_WHOLE_SIZE};
    const VkWriteDescriptorSet frame = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstBinding = kFrame,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .pBufferInfo = &buffer,
    };
    gbuffer_push(cmd, drops.layout, 1, gbuffer, picture, {&frame, 1});
    compute_barrier(cmd);                   // the picture, and the tracks of the last frame
    const auto tell = [&](uint32_t pane) {
        const VkOffset2D from = turns.areas[pane].offset;       // multiples of 8 pixels
        const PaneDropsPush push = {.pane = pane, .first = static_cast<uint32_t>(from.x / 8) | static_cast<uint32_t>(from.y / 8) << 16};
        vkCmdPushConstants(cmd, drops.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
    };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, drops.tracks);
    for (uint32_t i = 0; i < turns.count; ++i) {
        tell(i);
        vkCmdDispatch(cmd, lane_groups(turns.panes[i]), kPaneRows / 8, 1);
    }
    compute_barrier(cmd);
    for (uint32_t i = 0; i < turns.count; ++i) {
        const VkRect2D& area = turns.areas[i];
        tell(i);
        for (const VkPipeline pipeline : {drops.look, drops.put}) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
            const uint32_t tile = pipeline == drops.look ? 16 : 8;
            vkCmdDispatch(cmd, (area.extent.width + tile - 1) / tile, (area.extent.height + tile - 1) / tile, 1);
            compute_barrier(cmd);
        }
    }
    gpu_timer_end(timers, cmd, timer);
    return true;
}
// book-end: draw-pane-drops
