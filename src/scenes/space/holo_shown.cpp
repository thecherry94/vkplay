#include "scenes/space/holo_shown.h"

#include "base/buffer.h"
#include "base/compute.h"
#include "base/image_io.h"
#include "base/layouts.h"
#include "base/log.h"
#include "base/pipeline.h"
#include "base/platform.h"
#include "base/vk_util.h"
#include "game/sim/hull.h"
#include "scenes/space/fight_shown.h"
#include "scenes/space/mounts.h"

#include <glm/gtc/matrix_transform.hpp>
#include <imgui_impl_vulkan.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

using glm::vec3;

// ---- What is drawn -----------------------------------------------------------------

namespace {

// The meshes of those that ship_mesh does not know: what stands somewhere, and the craft that only have their own business, in the order of ShipKind.
const char* hull_mesh(ShipKind kind)
{
    constexpr const char* kCraft[] = {"boat", "courier", "hauler_craft", "freighter_craft", "tanker", "digger", "liner", "cutter", "ferry", "yacht", "osprey"};
    if (on_rails(kind)) return kCraft[static_cast<size_t>(kind) - static_cast<size_t>(ShipKind::Shuttle)];
    switch (kind) {
    case ShipKind::Turret: return "turret";
    case ShipKind::Reactor: return "reactor";
    case ShipKind::Dish: return "dish";
    case ShipKind::Mounted: return "corvette_turret";
    case ShipKind::Meridian: return "meridian";
    case ShipKind::Stranger: return "stranger";
    case ShipKind::GreatMouth: return "great_mouth";
    case ShipKind::Shielder: return "shielder";
    default: return ship_mesh(kind, kind == ShipKind::Light ? kTheirs : kOurs);
    }
}

}   // namespace

// book-begin: parts
std::vector<HoloPart> holo_parts(ShipKind kind)
{
    const std::string hull = hull_mesh(kind);
    std::vector<HoloPart> parts = {{hull}, {is_gnat(kind) ? "gnat_glass" : hull + "_glass"}};         // both paints of a Gnat share it
    if (!flies(kind) || capital(kind)) return parts;
    // Whatever moves on it is a mesh of its own. Of these everything that closes a hole, throws the ship around or is built onto it; the rest are weapons and what carries them.
    const Mounts mounts = mounts_of(kind, kind == ShipKind::Light || kind == ShipKind::Heavy ? kTheirs : kOurs, 0, {0, 0, -1});
    for (int i = 0; i < mounts.count; ++i) {
        const MountPart& part = mounts.parts[static_cast<size_t>(i)];
        const std::string_view mesh = part.mesh;
        constexpr std::string_view kHull[] = {"_lid_", "_hatch_", "_door", "_shutter_", "_plate_", "_turner", "_more", "arm_pod"};
        if (std::ranges::any_of(kHull, [&](std::string_view word) { return mesh.find(word) != std::string_view::npos; })) parts.push_back({std::string(mesh), part.at});
    }
    return parts;
}
// book-end: parts

Stage::Lies Holograms::lies(const std::string& mesh) const
{
    if (const uint32_t own = stage_->mesh(mesh); own != UINT32_MAX) return stage_->lies(own);
    const Handle other = arrived_ ? arrived_(mesh) : Handle{};
    return other ? stage_->lies(other) : Stage::Lies{};
}

// book-begin: reach
// From its middle to its farthest point, so that it fits into the square whichever way it turns. Half the diagonal of its box would do as well, but no ship fills the corners of its box: a Skua would be a sixth smaller than it may be.
// The measured shape knows better. Of that every cell counts that lies within its own width of the surface: the tip of a wing may be thinner than a cell, and then none lies in it.
float holo_reach(const HullShape* shape, const vec3& low, const vec3& high)
{
    const vec3 middle = 0.5f * (low + high);
    const float diagonal = glm::distance(middle, high);
    if (!shape) return diagonal;
    float far2 = 0;
    size_t i = 0;
    for (int z = 0; z < shape->cells.z; ++z)
        for (int y = 0; y < shape->cells.y; ++y)
            for (int x = 0; x < shape->cells.x; ++x, ++i)
                if (static_cast<float>(shape->far[i]) * shape->step < shape->cell) {
                    const vec3 d = shape->low + shape->cell * vec3(x, y, z) - middle;
                    far2 = std::max(far2, glm::dot(d, d));
                }
    return far2 > 0 ? std::min(std::sqrt(far2), diagonal) : diagonal;
}
// book-end: reach

const Holograms::Body& Holograms::body_of(ShipKind kind)
{
    Body& body = bodies_[kind];
    if (body.reach > 0) return body;
    if (body.parts.empty()) body.parts = holo_parts(kind);
    const Stage::Lies hull = lies(body.parts.front().mesh);
    if (hull.parts.empty()) return body;                    // not yet, or not any more
    body.middle = 0.5f * (hull.min + hull.max);
    body.reach = holo_reach(static_cast<size_t>(kind) < hulls_->of.size() ? hulls_->of[static_cast<size_t>(kind)].get() : nullptr, hull.min, hull.max);
    return body;
}

HoloPicture Holograms::ship(ShipKind kind, int which, const glm::mat3& turned)
{
    if (!id_ || which < 0 || which >= kBoth) return {};
    if (const Body& body = body_of(kind); !(body.reach > 0) || lies(body.parts.front().mesh).parts.empty()) return {};          // a giant comes and goes
    wanted_[static_cast<size_t>(which)] = {kind, mistake == kBreakHoloStands ? glm::mat3(1) : turned};
    const float half = 1.0f / kBoth, x = half * static_cast<float>(which);
    return {id_, {x, 0}, {x + half, 1}};
}
HoloPicture Holograms::picture(HoloThing thing, std::string_view name)
{
    const HoloSquare* const square = sheet_id_ ? squares_.find(thing, name) : nullptr;
    if (!square) return {};
    const glm::vec2 from = one_ * glm::vec2(square->column, square->row);
    return {sheet_id_, from, from + one_};
}

// book-begin: show
void holo_show(HoloSource& holo, int what, ShipKind own, ShipKind target, double seconds, ImDrawList& list, glm::vec2 size)
{
    const float side = 0.3556f * size.y, small = 0.14f * size.y, apart = 0.02f * size.y;
    const auto put = [&](const HoloPicture& p, glm::vec2 from, float wide, ImU32 colour) { if (p) list.AddImage(p.id, {from.x, from.y}, {from.x + wide, from.y + wide}, {p.from.x, p.from.y}, {p.to.x, p.to.y}, colour); };
    const glm::vec2 corner = 0.5f * size - glm::vec2(side + 0.5f * apart, 0.5f * side);
    list.AddRectFilled({corner.x - apart, corner.y - apart}, {corner.x + 2 * side + 2 * apart, corner.y + side + small + 2 * apart}, IM_COL32(0, 0, 0, 255));
    for (const int which : {0, 1}) {
        const float around = glm::radians(static_cast<float>(what == 3 ? 0 : 12 * seconds) + (which ? 215.0f : 20.0f));
        const glm::mat4 turned = glm::rotate(glm::rotate(glm::mat4(1), glm::radians(24.0f), vec3(1, 0, 0)), around, vec3(0, 1, 0));
        const HoloPicture p = holo.ship(what == 2 ? ShipKind::Stranger : which ? target : own, which, glm::mat3(turned));
        const glm::vec2 at = corner + glm::vec2(static_cast<float>(which) * (side + apart), 0);
        put(p, at, side, IM_COL32_WHITE), put(p, at + glm::vec2(0.5f * (side - small), side), small, IM_COL32_WHITE);
    }
}
// book-end: show

void holo_show_all(HoloSource& holo, const std::vector<std::pair<HoloThing, std::string>>& names, ImDrawList& list, glm::vec2 size)
{
    constexpr int kAcross = 10;
    const float side = 0.15f * size.y;
    const int rows = (static_cast<int>(names.size()) + kAcross - 1) / kAcross;
    const glm::vec2 corner = 0.5f * (size - side * glm::vec2(kAcross, rows));
    list.AddRectFilled({corner.x, corner.y}, {size.x - corner.x, size.y - corner.y}, IM_COL32(0, 0, 0, 255));
    for (size_t i = 0; i < names.size(); ++i) {
        const ImVec2 from = {corner.x + side * static_cast<float>(i % kAcross), corner.y + side * static_cast<float>(i / kAcross)}, to = {from.x + side, from.y + side};
        if (const HoloPicture p = holo.picture(names[i].first, names[i].second)) list.AddImage(p.id, from, to, {p.from.x, p.from.y}, {p.to.x, p.to.y}, IM_COL32_WHITE);
        else list.AddRectFilled(from, to, IM_COL32(255, 0, 0, 255));
    }
}

// ---- On the card --------------------------------------------------------------------

namespace {

constexpr VkFormat kFacing = VK_FORMAT_R16G16_SNORM, kNear = VK_FORMAT_D16_UNORM, kMarks = VK_FORMAT_R8G8B8A8_UNORM, kLines = VK_FORMAT_R8_UNORM;
constexpr uint32_t kFiner = 2;              // pixels that are drawn for each one that is kept, each way
constexpr uint32_t kSpare = 4;              // as in hologram_lines.slang

// Must match Push in hologram.slang.
struct DrawPush {
    glm::vec4 rows[3];
    VkDeviceAddress vertices;
    uint32_t first_vertex;
    float fit;
};
// Must match Push in hologram_lines.slang.
struct LinesPush {
    glm::uvec2 from, low, high;
    uint32_t size;
    float step;
    uint32_t mistake;
};

constexpr VkDescriptorType kEntries[] = {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLER, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE};

}   // namespace

bool Holograms::create(Gpu& gpu, const Stage& stage, const Hulls& hulls, std::function<Handle(std::string_view)> arrived)
{
    stage_ = &stage, hulls_ = &hulls, arrived_ = std::move(arrived);
    return picture_sampler_create(gpu, sampler_) && push_set_layout_create(gpu, kEntries, VK_SHADER_STAGE_COMPUTE_BIT, set_layout_) &&
           pipeline_layout_create(gpu, {&set_layout_, 1}, VK_SHADER_STAGE_COMPUTE_BIT, sizeof(LinesPush), lines_layout_) &&
           pipeline_layout_create(gpu, {}, VK_SHADER_STAGE_VERTEX_BIT, sizeof(DrawPush), draw_layout_) &&
           graphics_pipeline_create(gpu, {.shader_file = "hologram.spv", .color_format = kFacing, .depth_format = kNear, .dynamic_culling = true, .layout = draw_layout_}, draw_) &&
           compute_pipeline_create(gpu, "hologram_lines.spv", "cs_marks", lines_layout_, find_) && compute_pipeline_create(gpu, "hologram_lines.spv", "cs_lines", lines_layout_, widen_) && compute_pipeline_create(gpu, "hologram_lines.spv", "cs_half", lines_layout_, half_);
}

// Without displays there is nobody who could look at them.
static bool has_displays() { return ImGui::GetCurrentContext() && ImGui::GetIO().BackendRendererUserData; }

// book-begin: white
// The displays multiply a picture with their own colour. So it is white to them everywhere, and how much of it there is stands in alpha; only the one number is kept.
static bool white_view(Gpu& gpu, const GpuImage& image, VkImageView& out)
{
    const VkImageViewCreateInfo view = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = image.image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = image.format,
        .components = {VK_COMPONENT_SWIZZLE_ONE, VK_COMPONENT_SWIZZLE_ONE, VK_COMPONENT_SWIZZLE_ONE, VK_COMPONENT_SWIZZLE_R},
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, image.mip_levels, 0, 1},
    };
    return vkCreateImageView(gpu.device, &view, nullptr, &out) == VK_SUCCESS;
}
// book-end: white

// ---- Drawn beforehand ----------------------------------------------------------------

Holograms::Beforehand Holograms::read(const std::filesystem::path& folder)
{
    Beforehand b;
    std::vector<uint8_t> rgba, text;
    const auto wrong = [&](const std::string& why) { return log_warn("no pictures of weapons, wares and stations on the displays: {}", why), Beforehand{}; };
    if (!read_image(folder / "holo.png", b.width, b.height, rgba) || !read_file(folder / "holo.txt", text)) return wrong("they cannot be read from '" + path_text(folder) + "'");
    if (const std::string problem = holo_squares_read({reinterpret_cast<const char*>(text.data()), text.size()}, b.width, b.height, b.squares); !problem.empty()) return wrong("holo.txt, " + problem);
    std::vector<uint8_t> level(size_t{b.width} * b.height);
    for (size_t i = 0; i < level.size(); ++i) level[i] = rgba[4 * i];
    for (uint32_t halved = 0; halved < 4; ++halved) {               // 384, 192, 96 and 48 pixels
        b.levels.push_back(level);
        level = holo_half(level, b.width >> halved, b.height >> halved);
    }
    return b;
}

void Holograms::reads(const std::filesystem::path& assets)
{
    reading_ = std::async(std::launch::async, [folder = assets / "ui"] { return read(folder); });
}

void Holograms::take(Gpu& gpu)
{
    Beforehand b = reading_.get();
    if (b.levels.empty()) return;                                   // the log has said why; everything goes on without
    VkDeviceSize bytes = 0;
    std::vector<VkBufferImageCopy> copies;
    for (const std::vector<uint8_t>& level : b.levels) {
        const auto i = static_cast<uint32_t>(copies.size());
        copies.push_back({.bufferOffset = bytes, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, i, 0, 1}, .imageExtent = {b.width >> i, b.height >> i, 1}});
        bytes += level.size();
    }
    GpuBuffer staging;
    bool ok = buffer_create(gpu, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, staging) &&
              image_create(gpu, {.extent = {b.width, b.height}, .format = kLines, .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, .mip_levels = static_cast<uint32_t>(copies.size())}, sheet_);
    for (size_t i = 0; ok && i < copies.size(); ++i) ok = buffer_write(gpu, staging, b.levels[i].data(), b.levels[i].size(), copies[i].bufferOffset);
    ok = ok && gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        constexpr VkPipelineStageFlags2 kCopy = VK_PIPELINE_STAGE_2_COPY_BIT, kLooks = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        image_barrier(cmd, sheet_.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, 0, kCopy, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        vkCmdCopyBufferToImage(cmd, staging.buffer, sheet_.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, static_cast<uint32_t>(copies.size()), copies.data());
        image_barrier(cmd, sheet_.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, kCopy, VK_ACCESS_2_TRANSFER_WRITE_BIT, kLooks, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }) && white_view(gpu, sheet_, sheet_seen_);
    buffer_destroy(gpu, staging);
    if (!ok) return log_error("no pictures on the displays: the card does not take them");
    sheet_id_ = reinterpret_cast<ImTextureID>(ImGui_ImplVulkan_AddTexture(sheet_seen_, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    squares_ = std::move(b.squares), one_ = static_cast<float>(squares_.size) / glm::vec2(b.width, b.height);
    log_info("holograms: {} pictures that were drawn beforehand, {:.1f} MiB", squares_.all.size(), static_cast<double>(bytes) / 1048576);
}

// ---- Drawn while one flies ------------------------------------------------------------

void Holograms::forget_images(Gpu& gpu)
{
    if (id_ && has_displays()) ImGui_ImplVulkan_RemoveTexture(reinterpret_cast<VkDescriptorSet>(id_));
    id_ = {};
    for (VkImageView* view : {&level_[0], &level_[1], &seen_}) {
        if (*view) vkDestroyImageView(gpu.device, *view, nullptr);
        *view = VK_NULL_HANDLE;
    }
    for (GpuImage* image : {&facing_, &near_, &marks_, &lines_}) image_destroy(gpu, *image);
}

void Holograms::resize(Gpu& gpu, VkExtent2D output)
{
    if (has_displays() && reading_.valid()) take(gpu);
    // 512 pixels where the picture has 1440 lines, so that a line is as wide for the eye on every screen.
    const uint32_t size = std::clamp((output.height * 512 / 1440 + 15) / 16 * 16, 192u, 1024u);
    if (size == size_ && id_) return;
    forget_images(gpu);
    size_ = size;
    if (!has_displays()) return;
    const VkExtent2D small = {kBoth * size, size}, large = {kFiner * small.width, kFiner * small.height};
    bool ok = image_create(gpu, {.extent = large, .format = kFacing, .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT}, facing_) &&
        image_create(gpu, {.extent = large, .format = kNear, .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, .aspect = VK_IMAGE_ASPECT_DEPTH_BIT}, near_) &&
        image_create(gpu, {.extent = large, .format = kMarks, .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT}, marks_) &&
        image_create(gpu, {.extent = small, .format = kLines, .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, .mip_levels = kLevels}, lines_) && white_view(gpu, lines_, seen_);
    VkImageViewCreateInfo view = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = lines_.image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = kLines,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
    };
    for (uint32_t level = 0; level < kLevels; ++level) {
        view.subresourceRange.baseMipLevel = level;
        ok = ok && vkCreateImageView(gpu.device, &view, nullptr, &level_[level]) == VK_SUCCESS;
    }
    // From now on it may be looked at, whether something has been drawn or not.
    ok = ok && gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        for (const GpuImage* image : {&marks_, &lines_}) image_barrier(cmd, image->image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_2_NONE, 0, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT);
    });
    if (ok) id_ = reinterpret_cast<ImTextureID>(ImGui_ImplVulkan_AddTexture(seen_, VK_IMAGE_LAYOUT_GENERAL));
    if (!id_) return log_error("no holograms of ships: their picture cannot be made");
    log_info("holograms: two of {0}x{0} pixels, {1:.1f} MiB", size, static_cast<double>(large.width) * large.height * 10 / 1048576 + static_cast<double>(small.width) * small.height * 1.25 / 1048576);
}

// book-begin: draw
void Holograms::draw(VkCommandBuffer cmd, GpuTimers* timers)
{
    if (mistake == kBreakHoloAlways && id_) for (std::optional<Wanted>& w : wanted_) if (!w && body_of(ShipKind::Sparrow).reach > 0) w = {ShipKind::Sparrow, glm::mat3(1)};
    const auto wanted = std::exchange(wanted_, {});
    if (!id_ || std::ranges::none_of(wanted, [](const auto& w) { return w.has_value(); })) return;
    const uint32_t timer = gpu_timer_begin(timers, cmd, "holograms");
    constexpr VkPipelineStageFlags2 kCompute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, kDepth = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    constexpr VkPipelineStageFlags2 kColour = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    constexpr VkAccessFlags2 kColourWrite = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, kDepthUse = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    // The frame before may still be reading them.
    image_barrier(cmd, facing_.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, kCompute, 0, kColour, kColourWrite);
    image_barrier(cmd, near_.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, kCompute, 0, kDepth, kDepthUse, VK_IMAGE_ASPECT_DEPTH_BIT);

    // First the triangles.
    const VkRenderingAttachmentInfo colour = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = facing_.view, .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                                              .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
    const VkRenderingAttachmentInfo depth = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = near_.view, .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                                             .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE, .clearValue = {.depthStencil = {0, 0}}};
    const VkRenderingInfo rendering = {.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, facing_.extent}, .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &colour, .pDepthAttachment = &depth};
    vkCmdBeginRendering(cmd, &rendering);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, draw_);
    const uint32_t side = kFiner * size_;
    std::array<std::array<glm::uvec2, 2>, kBoth> fills = {};          // of its square, in pixels that are kept
    for (uint32_t which = 0; which < kBoth; ++which) {
        if (!wanted[which]) continue;
        const VkViewport viewport = {static_cast<float>(which * side), 0, static_cast<float>(side), static_cast<float>(side), 0, 1};
        const VkRect2D scissor = {{static_cast<int32_t>(which * side), 0}, {side, side}};
        vkCmdSetViewport(cmd, 0, 1, &viewport), vkCmdSetScissor(cmd, 0, 1, &scissor);
        const Body& body = body_of(wanted[which]->kind);
        const glm::mat4 to_eye = glm::mat4(wanted[which]->turned / body.reach);
        glm::vec2 low(1), high(-1);                          // what it fills: of each box the corners
        for (const HoloPart& part : body.parts) {
            const Stage::Lies lies = this->lies(part.mesh);
            if (lies.parts.empty()) continue;
            glm::mat4 at = part.at;
            at[3] -= glm::vec4(body.middle, 0);
            at = to_eye * at;
            const glm::mat4 rows = glm::transpose(at);
            for (int corner = 0; corner < 8; ++corner) {
                const glm::vec2 seen = kHoloFit * glm::vec2(at * glm::vec4(glm::mix(lies.min, lies.max, glm::bvec3(corner & 1, corner & 2, corner & 4)), 1));
                low = glm::min(low, seen * glm::vec2(1, -1)), high = glm::max(high, seen * glm::vec2(1, -1));
            }
            vkCmdBindIndexBuffer(cmd, lies.indices, 0, VK_INDEX_TYPE_UINT32);
            for (const MeshShape::Part& p : lies.parts) {
                vkCmdSetCullMode(cmd, p.both_sides ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT), vkCmdSetFrontFace(cmd, VK_FRONT_FACE_COUNTER_CLOCKWISE);
                const DrawPush push = {.rows = {rows[0], rows[1], rows[2]}, .vertices = lies.positions, .first_vertex = p.first_vertex, .fit = kHoloFit};
                vkCmdPushConstants(cmd, draw_layout_, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(push), &push);
                vkCmdDrawIndexed(cmd, p.index_count, 1, p.first_index, 0, 0);
            }
        }
        const float half = 0.5f * static_cast<float>(size_);
        fills[which] = {glm::uvec2(glm::clamp(glm::floor(half + half * low), 0.0f, 2 * half)), glm::uvec2(glm::clamp(glm::ceil(half + half * high), 0.0f, 2 * half))};
    }
    vkCmdEndRendering(cmd);
    image_barrier(cmd, facing_.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, kColour, kColourWrite, kCompute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    image_barrier(cmd, near_.image, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, kDepth, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, kCompute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);

    // Then the lines, and the same at half the size. The displays of the frame before may still be looking at the last ones.
    memory_barrier(cmd, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0, kCompute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    const auto pass = [&](VkPipeline pipeline, VkImageView finer, uint32_t level) {
        const VkDescriptorImageInfo images[] = {{.imageView = facing_.view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}, {.imageView = near_.view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}, {.imageView = finer, .imageLayout = VK_IMAGE_LAYOUT_GENERAL},
                                                {.sampler = sampler_}, {.imageView = marks_.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL}, {.imageView = level_[level], .imageLayout = VK_IMAGE_LAYOUT_GENERAL}};
        VkWriteDescriptorSet writes[std::size(images)];
        for (uint32_t i = 0; i < std::size(images); ++i) writes[i] = image_entry(i, kEntries[i], images[i]);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lines_layout_, 0, static_cast<uint32_t>(std::size(writes)), writes);
        for (uint32_t which = 0; which < kBoth; ++which) {
            if (!wanted[which]) continue;
            const uint32_t size = size_ >> level;
            const auto [low, high] = fills[which];
            const LinesPush push = {.from = {which * size, 0}, .low = low, .high = high, .size = size, .step = 2 / (kHoloFit * static_cast<float>(side)), .mistake = mistake};
            vkCmdPushConstants(cmd, lines_layout_, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
            const glm::uvec2 groups = ((pipeline == find_ ? kFiner * (high - low) + 2 * kSpare : glm::uvec2(size)) + 7u) / 8u;
            vkCmdDispatch(cmd, groups.x, groups.y, 1);
        }
        memory_barrier(cmd, kCompute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, kCompute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    };
    pass(find_, level_[0], 0);
    pass(widen_, marks_.view, 0);
    pass(half_, level_[0], 1);
    memory_barrier(cmd, kCompute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    gpu_timer_end(timers, cmd, timer);
}
// book-end: draw

void Holograms::destroy(Gpu& gpu)
{
    forget_images(gpu);
    if (sheet_id_ && has_displays()) ImGui_ImplVulkan_RemoveTexture(reinterpret_cast<VkDescriptorSet>(sheet_id_));
    if (sheet_seen_) vkDestroyImageView(gpu.device, sheet_seen_, nullptr);
    image_destroy(gpu, sheet_);
    if (sampler_) vkDestroySampler(gpu.device, sampler_, nullptr);
    for (const VkPipeline pipeline : {draw_, find_, widen_, half_}) if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    for (const VkPipelineLayout layout : {draw_layout_, lines_layout_}) if (layout) vkDestroyPipelineLayout(gpu.device, layout, nullptr);
    if (set_layout_) vkDestroyDescriptorSetLayout(gpu.device, set_layout_, nullptr);
    *this = {};
}
