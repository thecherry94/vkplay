#include "base/effects.h"

#include "base/layouts.h"
#include "base/log.h"
#include "base/pipeline.h"
#include "base/vk_util.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr uint32_t kStarCount = 26000;
constexpr uint32_t kDepth = 0, kFrame = 1;      // bindings in shaders/effects.slang

// Must match EffectsFrame there.
struct EffectsFrame {
    glm::mat4 to_screen;        // for places seen from the camera
    ViewRays view, drawn;
    glm::vec4 stars;            // x: strength, y: cosine of the planet's edge, z: sine of half its width
    glm::vec4 ring;
    glm::vec4 to_sun, sun;
    glm::vec4 to_planet;
    glm::vec4 others[8];
    VkDeviceAddress list;
    VkDeviceAddress patches;
};
// Must match StoredEffect. Places are counted from the camera.
struct StoredEffect {
    glm::vec4 place;            // w: size
    glm::vec4 other;            // w: the look
    glm::vec4 light;            // a: hides
};

// Must match StoredPatch.
struct StoredPatch {
    glm::vec4 light;            // w: radius
    glm::vec4 more;             // x: how strong the shield is, y: how far the ring has come
    glm::vec4 net[kPatchSide * kPatchSide][2];      // place from the camera, normal; w: the place among the cells
};

bool is_line(Look look) { return look == Look::Streak || look == Look::Beam || look == Look::Flame; }
bool usable(glm::vec3 v) { return glm::dot(v, v) < 1e20f; }     // not for NaN either

}   // namespace

void effect_add(Effects& e, const EffectBirth& birth)
{
    if (!(birth.life > 0) || !(birth.size >= 0) || !usable(birth.place) || !usable(birth.speed) || !usable(birth.light) || !usable(birth.along)) return;
    if (e.living.size() >= kMostEffects) {
        const auto ends = [](const Effects::Living& l) { return l.born + static_cast<double>(l.birth.life); };
        const auto soonest = std::ranges::min_element(e.living, {}, ends);
        if (ends(*soonest) >= e.clock + static_cast<double>(birth.life)) return;
        *soonest = {birth, e.clock};
        return;
    }
    e.living.push_back({birth, e.clock});
}

void effect_show(Effects& e, const EffectNow& effect)
{
    if (e.now.size() < kMostEffects && usable(effect.place) && usable(effect.other) && usable(effect.light) && effect.size > 0) e.now.push_back(effect);
}

void effect_show(Effects& e, const EffectPatch& patch)
{
    if (e.patches.size() >= kMostPatches || !usable(patch.light) || !(patch.radius > 0) || !std::ranges::all_of(patch.corners, [](const EffectPatch::Corner& c) { return usable(c.place) && usable(c.normal); })) return;
    e.patches.push_back(patch);
}

void effects_shift(Effects& e, glm::vec3 by)
{
    for (EffectPatch& p : e.patches)
        for (EffectPatch::Corner& c : p.corners) c.place += by;
    for (Effects::Living& l : e.living) l.birth.place += by;
    for (EffectNow& n : e.now) {
        n.place += by;
        if (is_line(n.look)) n.other += by;
    }
}

void effects_forget(Effects& e)
{
    e.living.clear();
    e.now.clear();
    e.patches.clear();
}

// book-begin: effect-at
EffectNow effect_at(const EffectBirth& b, float age)
{
    const float x = std::clamp(age / b.life, 0.0f, 1.0f), left = 1 - x;
    // What bursts apart is fast at first: two thirds of the way in the first third of its life.
    const float spread = b.grows * b.life * (1 - left * left * left) / 3;
    EffectNow n = {.look = b.look, .place = b.place + b.speed * age, .light = b.light, .size = b.size + spread, .hides = b.hides};
    switch (b.look) {
    case Look::Smoke:
        n.hides = b.hides * left * std::min(1.0f, 12 * x);          // it does not pop into being
        n.light = b.light * n.hides;
        break;
    case Look::Fire:
        n.light = b.light;
        n.other = {x, glm::fract(glm::dot(b.place, glm::vec3(0.317f, 0.539f, 0.713f)) + 13.7f * b.size), b.tail > 0 ? b.tail : 1.0f};
        break;
    case Look::Flash: n.light = b.light * left * left * left; break;
    case Look::Streak: n.light = b.light * left, n.other = n.place - (b.speed - b.along) * std::min(b.tail, age); break;
    default: n.light = b.light * left * left; break;
    }
    return n;
}
// book-end: effect-at

// book-begin: line-before-eye
LineSeen line_before_eye(glm::vec3 from, glm::vec3 to, glm::vec3 ahead)
{
    const glm::vec3 along = to - from;
    const float length = glm::length(along), beside = length > 1e-6f ? glm::length(glm::cross(along, from)) / length : glm::length(from);
    const float least = glm::mix(2.5f, 0.2f, std::clamp((beside - 0.8f) / 0.6f, 0.0f, 1.0f)), f = glm::dot(from, ahead), t = glm::dot(to, ahead);
    if (f < least && t > least) return {glm::mix(from, to, (least - f) / (t - f)), to};
    if (t < least && f > least) return {from, glm::mix(to, from, (least - t) / (f - t))};
    return {from, to};
}

std::optional<glm::vec3> line_knee(const LineSeen& line, float wide, glm::vec3 ahead)
{
    const float knee = wide / kThickest, f = glm::dot(line.from, ahead), t = glm::dot(line.to, ahead);
    if (std::min(f, t) > 0.7f * knee || std::max(f, t) < 1.3f * knee) return std::nullopt;
    return glm::mix(line.from, line.to, (knee - f) / (t - f));
}
// book-end: line-before-eye

std::vector<EffectNow> effects_in_sight(const Effects& e, glm::vec3 eye, glm::vec3 ahead)
{
    struct Seen {
        float far_away;
        EffectNow effect;
    };
    std::vector<Seen> seen;
    const auto look_at = [&](const EffectNow& n) {
        const bool line = is_line(n.look);
        const float a = glm::dot(n.place - eye, ahead), b = line ? glm::dot(n.other - eye, ahead) : a;
        if (std::max(a, b) + n.size > 0 && (glm::dot(n.light, n.light) > 0 || n.hides > 0)) seen.push_back({0.5f * (a + b), n});
    };
    for (const Effects::Living& l : e.living) look_at(effect_at(l.birth, static_cast<float>(e.clock - l.born)));
    for (const EffectNow& n : e.now) look_at(n);
    std::ranges::stable_sort(seen, std::greater(), &Seen::far_away);
    std::vector<EffectNow> all;
    all.reserve(seen.size());
    for (const Seen& s : seen) all.push_back(s.effect);
    return all;
}

bool effects_create(Gpu& gpu, VkFormat picture, Effects& out)
{
    constexpr VkShaderStageFlags both = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    const std::vector<VkDescriptorSetLayoutBinding> bindings = {set_binding(kDepth, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, both), set_binding(kFrame, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, both)};
    if (!push_set_layout_create(gpu, bindings, out.set_layout)) return false;
    const VkPipelineLayoutCreateInfo info = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &out.set_layout};
    if (vkCreatePipelineLayout(gpu.device, &info, nullptr, &out.layout) != VK_SUCCESS) return false;
    for (GpuBuffer& frame : out.frames) if (!buffer_create(gpu, sizeof(EffectsFrame), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true, frame)) return false;
    for (GpuBuffer& list : out.list) {
        if (!buffer_create(gpu, 2 * kMostEffects * sizeof(StoredEffect), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, true, list)) return false;
    }
    for (GpuBuffer& net : out.net) {
        if (!buffer_create(gpu, kMostPatches * sizeof(StoredPatch), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, true, net)) return false;
    }
    GraphicsPipelineDesc desc = {.shader_file = "effects.spv", .vertex_entry = "vs_effects", .fragment_entry = "fs_effects", .color_format = picture, .cull = VK_CULL_MODE_NONE, .adds = true, .layout = out.layout};
    if (!graphics_pipeline_create(gpu, desc, out.draw)) return false;
    desc.vertex_entry = "vs_patches", desc.fragment_entry = "fs_patches";
    if (!graphics_pipeline_create(gpu, desc, out.draw_patches)) return false;
    desc.vertex_entry = "vs_stars", desc.fragment_entry = "fs_stars";
    return graphics_pipeline_create(gpu, desc, out.draw_stars);
}

void effects_destroy(Gpu& gpu, Effects& e)
{
    for (GpuBuffer& b : e.frames) buffer_destroy(gpu, b);
    for (GpuBuffer& b : e.list) buffer_destroy(gpu, b);
    for (GpuBuffer& b : e.net) buffer_destroy(gpu, b);
    for (const VkPipeline p : {e.draw, e.draw_stars, e.draw_patches}) if (p) vkDestroyPipeline(gpu.device, p, nullptr);
    if (e.layout) vkDestroyPipelineLayout(gpu.device, e.layout, nullptr);
    if (e.set_layout) vkDestroyDescriptorSetLayout(gpu.device, e.set_layout, nullptr);
    e = {};
}

// book-begin: effects-draw
void effects_draw(Gpu& gpu, Effects& e, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& picture, const ViewRays& output, const ViewRays& drawn,
                  const glm::mat4& to_screen, float dt, VkPipelineStageFlags2 readers)
{
    const glm::vec3 eye = glm::vec3(output.camera);
    const std::vector<EffectNow> seen = effects_in_sight(e, eye, glm::vec3(output.ahead));
    e.clock += static_cast<double>(dt);
    e.now.clear();
    std::vector<StoredPatch> nets;
    for (const EffectPatch& p : e.patches) {
        StoredPatch& s = nets.emplace_back();
        s.light = glm::vec4(p.light, p.radius), s.more = {p.strong, p.ring, p.curtain, 0};
        for (size_t i = 0; i < p.corners.size(); ++i) s.net[i][0] = glm::vec4(p.corners[i].place - eye, p.corners[i].cell.x), s.net[i][1] = glm::vec4(p.corners[i].normal, p.corners[i].cell.y);
    }
    e.patches.clear();
    std::erase_if(e.living, [&](const Effects::Living& l) { return e.clock - l.born >= static_cast<double>(l.birth.life); });
    if (!e.draw || (seen.empty() && nets.empty() && !(e.stars.strength > 0))) return;

    std::vector<StoredEffect> stored;
    stored.reserve(seen.size());
    for (const EffectNow& n : seen) {
        const bool direction = n.look == Look::Glare || n.look == Look::Ghost || n.look == Look::Fire || n.look == Look::Rift;
        LineSeen at = {n.place - eye, direction ? n.other : n.other - eye};
        const auto store = [&](glm::vec3 from, glm::vec3 to) { stored.push_back({glm::vec4(from, n.size), glm::vec4(to, static_cast<float>(n.look)), glm::vec4(n.light, n.hides)}); };
        std::optional<glm::vec3> knee;
        if (is_line(n.look)) at = line_before_eye(at.from, at.to, glm::vec3(output.ahead));
        if (n.look == Look::Beam && stored.size() + seen.size() < 2 * kMostEffects) knee = line_knee(at, n.size, glm::vec3(output.ahead));
        if (knee) store(at.from, *knee), store(*knee, at.to);
        else store(at.from, at.to);
    }
    EffectsFrame frame = {.to_screen = to_screen, .view = output, .drawn = drawn,
                                .stars = {e.stars.strength, e.stars.planet_degrees > 0 ? std::cos(glm::radians(e.stars.planet_degrees / 2)) : 2.0f, std::sin(glm::radians(e.stars.planet_degrees / 2)), 0},
                                .ring = glm::vec4(e.stars.ring, 0), .to_sun = glm::vec4(e.to_sun, 0), .sun = glm::vec4(e.sun, 0),
                                .to_planet = glm::vec4(e.stars.to_planet, 0), .others = {}, .list = e.list[slot].address, .patches = e.net[slot].address};
    std::ranges::copy(e.stars.others, frame.others);
    if (!buffer_write(gpu, e.frames[slot], &frame, sizeof(frame)) || (!stored.empty() && !buffer_write(gpu, e.list[slot], stored.data(), stored.size() * sizeof(StoredEffect))) ||
        (!nets.empty() && !buffer_write(gpu, e.net[slot], nets.data(), nets.size() * sizeof(StoredPatch)))) return;

    const uint32_t timer = gpu_timer_begin(timers, cmd, "effects");
    const VkImageLayout readable = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, target = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    const VkPipelineStageFlags2 drawing = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    // Lamps look at the depth of the picture at their corners, before a pixel is drawn.
    memory_barrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT, VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_MEMORY_READ_BIT);
    image_barrier(cmd, picture.image, readable, target, readers, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, drawing, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    const VkRenderingAttachmentInfo color = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = picture.view, .imageLayout = target, .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD, .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
    const VkRenderingInfo rendering = {.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, picture.extent}, .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &color};
    vkCmdBeginRendering(cmd, &rendering);
    set_viewport_scissor(cmd, picture.extent);
    const VkDescriptorImageInfo depth = {.imageView = gbuffer.depth.view, .imageLayout = readable};
    const VkDescriptorBufferInfo own = {.buffer = e.frames[slot].buffer, .range = sizeof(EffectsFrame)};
    const VkWriteDescriptorSet writes[] = {
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = kDepth, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &depth},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = kFrame, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &own},
    };
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, e.layout, 0, 2, writes);
    if (e.stars.strength > 0) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, e.draw_stars);
        vkCmdDraw(cmd, 6, kStarCount, 0, 0);
    }
    if (!stored.empty()) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, e.draw);
        vkCmdDraw(cmd, 6, static_cast<uint32_t>(stored.size()), 0, 0);
    }
    if (!nets.empty()) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, e.draw_patches);
        vkCmdDraw(cmd, 6 * (kPatchSide - 1) * (kPatchSide - 1), static_cast<uint32_t>(nets.size()), 0, 0);
    }
    vkCmdEndRendering(cmd);
    image_barrier(cmd, picture.image, target, readable, drawing, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, readers, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    gpu_timer_end(timers, cmd, timer);
}
// book-end: effects-draw
