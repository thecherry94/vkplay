#include "base/ui_light.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/display_image.h"
#include "base/gpu_timers.h"
#include "base/image.h"
#include "base/layouts.h"
#include "base/log.h"
#include "base/pipeline.h"
#include "base/vk_util.h"

#include <glm/glm.hpp>
#include <imgui_impl_vulkan.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <future>
#include <iterator>
#include <span>
#include <vector>

namespace {

// Ten bits for each colour: what is made of eight must not show steps of its own.
constexpr VkFormat kSoftFormat = VK_FORMAT_A2B10G10R10_UNORM_PACK32;

// book-begin: widths
// How far things spill, as shares of the picture's height: on every screen the same look. At 1440 lines the picture behind is blurred
// by 20 pixels (standard deviation, as the blur of a web page says it), the glow by 4.5 and by 14.5: as three boxes of 9 and of 29 after
// each other do it in ui_on_cpu.cpp, which has to show the same.
constexpr float kBehind = 20.0f / 1440, kNarrow = 4.5f / 1440, kWide = 14.5f / 1440;
// The first small image has about so many lines, whatever the size of the picture, and the second a quarter of them.
constexpr float kLines = 360;
// book-end: widths

// Must match Push in shaders/ui_light.slang.
struct Push {
    glm::vec2 ratio, from_size;
    glm::uvec2 to_size;
    glm::vec2 spread = {};
    uint32_t reach = 0;
    float strength = 0;
    uint32_t mistake = 0, unused = 0;
};

struct Pipelines {
    VkPipeline shining = VK_NULL_HANDLE, dull = VK_NULL_HANDLE;     // the UI, into the picture and into the layer
    VkPipeline shrink = VK_NULL_HANDLE, soften = VK_NULL_HANDLE, grow = VK_NULL_HANDLE, glow = VK_NULL_HANDLE, over = VK_NULL_HANDLE;
    bool good = false;
};

struct Light {
    Gpu* gpu = nullptr;
    bool patient = true;
    uint32_t mistake = 0;

    VkDescriptorSetLayout set = VK_NULL_HANDLE, picture_set = VK_NULL_HANDLE, sampler_set = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE, ui_layout = VK_NULL_HANDLE;
    VkSampler sampler = VK_NULL_HANDLE;
    std::future<Pipelines> making;
    Pipelines pipelines;
    bool asked = false;                 // for the pipelines, once

    VkExtent2D extent = {};
    GpuImage layer;                     // what shines, as large as the picture; cleared in every frame
    GpuImage glow[2];                   // a quarter of that size: what shines, and the finished glow
    GpuImage small[2];                  // a sixteenth, before and after softening: for the backdrop first, then for the glow
    GpuImage behind;                    // the backdrop, a quarter of the size
    VkDescriptorSet behind_id = VK_NULL_HANDLE;
    std::vector<const GpuImage*> fresh;     // never written
    uint32_t patience = 0;              // frames until somebody asks for memory again

    UiLight wanted;
    bool handed_out = false;            // somebody draws the backdrop in this frame
    bool layered = false;               // and what shines is drawn into the layer
    VkImageView picture = VK_NULL_HANDLE;   // what the UI is drawn into
} g;

// ---- What is made when it is first needed ----------------------------------------------------------------------------------------

bool set_create(VkDescriptorType type, VkDescriptorSetLayout& out)
{
    const VkDescriptorSetLayoutBinding binding = set_binding(0, type, VK_SHADER_STAGE_FRAGMENT_BIT);
    const VkDescriptorSetLayoutCreateInfo info = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 1, .pBindings = &binding};
    return vkCreateDescriptorSetLayout(g.gpu->device, &info, nullptr, &out) == VK_SUCCESS;
}

bool sampler_create()
{
    const VkSamplerCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT,
    };
    return vkCreateSampler(g.gpu->device, &info, nullptr, &g.sampler) == VK_SUCCESS;
}

// book-begin: pipelines
// The same sets and constants as in ImGui's Vulkan backend (1.93.1, ImGui_ImplVulkan_CreateDeviceObjects): only then do the textures that it
// binds stay bound for a pipeline of ours.
bool layouts_create()
{
    constexpr VkDescriptorType kTypes[] = {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLER, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE};
    if (!set_create(VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, g.picture_set) || !set_create(VK_DESCRIPTOR_TYPE_SAMPLER, g.sampler_set)) return false;
    const VkDescriptorSetLayout sets[] = {g.picture_set, g.sampler_set};
    return pipeline_layout_create(*g.gpu, sets, VK_SHADER_STAGE_VERTEX_BIT, 4 * sizeof(float), g.ui_layout) &&
           push_set_layout_create(*g.gpu, kTypes, VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, g.set) &&
           pipeline_layout_create(*g.gpu, {&g.set, 1}, VK_SHADER_STAGE_COMPUTE_BIT, sizeof(Push), g.layout) && sampler_create();
}

Pipelines pipelines_create(Gpu& gpu, VkPipelineLayout layout, VkPipelineLayout ui_layout, uint32_t mistake)
{
    static constexpr VkVertexInputAttributeDescription kCorner[] = {
        {.location = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(ImDrawVert, pos)},
        {.location = 1, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(ImDrawVert, uv)},
        {.location = 2, .format = VK_FORMAT_R8G8B8A8_UNORM, .offset = offsetof(ImDrawVert, col)},
    };
    static constexpr VkFormat kBoth[] = {kDisplayFormatUi, kDisplayFormatUi};
    constexpr VkColorComponentFlags kAll = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    // As ImGui blends; for both images.
    static constexpr VkPipelineColorBlendAttachmentState kAsEver = {
        .blendEnable = VK_TRUE,
        .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorWriteMask = kAll,
    };
    // c + glow (1 - c): light is added, but white stays white, and no colour jumps to it. The picture's own alpha stays.
    static constexpr VkPipelineColorBlendAttachmentState kLightens = {
        .blendEnable = VK_TRUE,
        .srcColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE,
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
        .colorWriteMask = kAll,
    };
    GraphicsPipelineDesc ui = {
        .shader_file = "ui_draw.spv",
        .vertex_entry = "vs_ui",
        .fragment_entry = "fs_ui",
        .vertex = {.stride = sizeof(ImDrawVert), .attributes = kCorner},
        .color_formats = kBoth,
        .cull = VK_CULL_MODE_NONE,
        .blend = &kAsEver,
        .fragment_constant = mistake == kBreakUiAllShines ? 2u : 0u,
        .layout = ui_layout,
    };
    const GraphicsPipelineDesc over = {
        .shader_file = "ui_light.spv",
        .vertex_entry = "vs_ui_glow",
        .fragment_entry = "fs_ui_glow",
        .color_format = kDisplayFormatUi,
        .cull = VK_CULL_MODE_NONE,
        .blend = &kLightens,
        .layout = layout,
    };
    Pipelines p;
    p.good = graphics_pipeline_create(gpu, ui, p.shining);
    ui.fragment_constant = mistake == kBreakUiBackdropShines ? 0 : 1;
    p.good = p.good && graphics_pipeline_create(gpu, ui, p.dull) && graphics_pipeline_create(gpu, over, p.over) &&
             compute_pipeline_create(gpu, "ui_light.spv", "cs_ui_shrink", layout, p.shrink) &&
             compute_pipeline_create(gpu, "ui_light.spv", "cs_ui_soften", layout, p.soften) &&
             compute_pipeline_create(gpu, "ui_light.spv", "cs_ui_grow", layout, p.grow) &&
             compute_pipeline_create(gpu, "ui_light.spv", "cs_ui_glow", layout, p.glow);
    if (!p.good) log_error("the displays go on without light of their own");
    return p;
}
// book-end: pipelines

// Whether the shaders are there. The first call has them made; no frame of a window waits for that.
bool pipelines_there()
{
    if (!g.gpu) return false;
    if (!g.asked) {
        g.asked = true;
        if (!layouts_create()) log_error("the displays go on without light of their own: no layouts");
        else g.making = std::async(std::launch::async, pipelines_create, std::ref(*g.gpu), g.layout, g.ui_layout, g.mistake);
    }
    if (g.making.valid()) {
        if (!g.patient && g.making.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
        g.pipelines = g.making.get();
    }
    return g.pipelines.good;
}

VkExtent2D large_size()
{
    const float times = std::max(1.0f, std::round(static_cast<float>(g.extent.height) / kLines));
    const auto part = [&](uint32_t whole) { return std::max(1u, static_cast<uint32_t>(std::lround(static_cast<float>(whole) / times))); };
    return {part(g.extent.width), part(g.extent.height)};
}
VkExtent2D small_size()
{
    const VkExtent2D large = large_size();
    return {std::max(1u, (large.width + 2) / 4), std::max(1u, (large.height + 2) / 4)};
}

bool image_there(GpuImage& image, VkExtent2D size, VkFormat format, VkImageUsageFlags usage)
{
    if (image.image) return true;
    if (g.patience > 0) return false;
    if (!image_create(*g.gpu, {.extent = size, .format = format, .usage = usage | VK_IMAGE_USAGE_SAMPLED_BIT}, image)) {
        g.patience = 60;    // or the log says it in every frame
        return false;
    }
    if (usage & VK_IMAGE_USAGE_STORAGE_BIT) g.fresh.push_back(&image);
    return true;
}
bool soft_there(GpuImage& image, VkExtent2D size) { return image_there(image, size, kSoftFormat, VK_IMAGE_USAGE_STORAGE_BIT); }
bool small_there() { return soft_there(g.small[0], small_size()) && soft_there(g.small[1], small_size()); }

bool backdrop_there()
{
    if (!pipelines_there() || !small_there() || !soft_there(g.behind, large_size())) return false;
    if (!g.behind_id) g.behind_id = ImGui_ImplVulkan_AddTexture(g.behind.view, VK_IMAGE_LAYOUT_GENERAL);
    return g.behind_id != VK_NULL_HANDLE;
}
bool glow_there()
{
    return pipelines_there() && small_there() && soft_there(g.glow[0], large_size()) && soft_there(g.glow[1], large_size()) &&
           image_there(g.layer, g.extent, kDisplayFormatUi, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
}

void images_destroy()
{
    if (g.behind_id) ImGui_ImplVulkan_RemoveTexture(g.behind_id);
    g.behind_id = VK_NULL_HANDLE;
    for (GpuImage* image : {&g.layer, &g.glow[0], &g.glow[1], &g.small[0], &g.small[1], &g.behind}) image_destroy(*g.gpu, *image);
    g.fresh.clear();
}

// ---- Small soft pictures ---------------------------------------------------------------------------------------------------------

constexpr VkPipelineStageFlags2 kCompute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, kFragment = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                                kVertex = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT, kDrawn = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
constexpr VkAccessFlags2 kBlended = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;

glm::vec2 size_of(VkExtent2D e) { return {e.width, e.height}; }

// An image that a pass reads, and how large it is.
struct Read {
    VkImageView view = VK_NULL_HANDLE;
    VkExtent2D size = {};
    VkImageLayout layout = VK_IMAGE_LAYOUT_GENERAL;
};
Read read_of(const GpuImage& image) { return {image.view, image.extent}; }

void pass(VkCommandBuffer cmd, VkPipeline pipeline, const Read& from, const GpuImage& to, Push push = {}, const GpuImage* close = nullptr)
{
    push.ratio = size_of(from.size) / size_of(to.extent);
    push.from_size = size_of(from.size);
    push.to_size = {to.extent.width, to.extent.height};
    push.mistake = g.mistake;
    const VkDescriptorImageInfo read = {.imageView = from.view, .imageLayout = from.layout}, sampler = {.sampler = g.sampler},
                                written = {.imageView = to.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL},
                                second = {.imageView = close ? close->view : VK_NULL_HANDLE, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
    const VkWriteDescriptorSet entries[] = {
        image_entry(0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, read),
        image_entry(1, VK_DESCRIPTOR_TYPE_SAMPLER, sampler),
        image_entry(2, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, written),
        image_entry(3, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, second),
    };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g.layout, 0, close ? 4 : 3, entries);
    vkCmdPushConstants(cmd, g.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
    vkCmdDispatch(cmd, (to.extent.width + 7) / 8, (to.extent.height + 7) / 8, 1);
}

// book-begin: softness
// Every step of the way blurs a little by itself, and squares of standard deviations add up: an image made n times smaller by n * n / 6,
// drawn larger by straight lines by as much, by our cubic curve by twice as much. What is missing to the wanted blur is left for the
// pass that softens. So it is right at every size of the picture, although the small images only have about 360 and 90 lines.
Push softening(float wanted, bool in_small)
{
    const glm::vec2 whole = size_of(g.extent), large = whole / size_of(large_size()), small = whole / size_of(small_size());
    const float sigma = wanted * whole.y;
    const glm::vec2 by_the_way = large * large / 3.0f + (in_small ? small * small / 2.0f : glm::vec2(0));
    const glm::vec2 spread = glm::sqrt(glm::max(glm::vec2(sigma * sigma) - by_the_way, glm::vec2(0))) / (in_small ? small : large);
    return {.spread = spread, .reach = std::max(spread.x, spread.y) > 1.2f ? 2u : 1u};
}
// book-end: softness

// Before the first pass in a frame: whoever read or wrote these images in the last one must be done.
void passes_begin(VkCommandBuffer cmd)
{
    for (const GpuImage* image : g.fresh) image_to_general(cmd, *image);
    g.fresh.clear();
    memory_barrier(cmd, kCompute | kVertex | kFragment, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, kCompute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
}
// What compute passes have written is going to be read while drawing.
void passes_end(VkCommandBuffer cmd) { memory_barrier(cmd, kCompute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, kVertex | kFragment, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT); }

// book-begin: backdrop
void draw_backdrop(VkCommandBuffer cmd, const DisplayImage& display, GpuTimers* timers)
{
    const uint32_t timer = gpu_timer_begin(timers, cmd, "ui backdrop");
    image_barrier(cmd, display.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, kDrawn, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, kCompute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    passes_begin(cmd);
    // Through the view that the UI is drawn through: the numbers as they are stored. The UI multiplies them with its own colours, which
    // are such numbers too, and stores the result through the same view.
    const VkImageView picture = g.mistake == kBreakUiBackdropLight ? display.view : display.view_ui;
    pass(cmd, g.pipelines.shrink, {picture, display.extent, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}, g.behind);
    compute_barrier(cmd);
    pass(cmd, g.pipelines.shrink, read_of(g.behind), g.small[0]);
    compute_barrier(cmd);
    pass(cmd, g.pipelines.soften, read_of(g.small[0]), g.small[1], softening(kBehind, true));
    compute_barrier(cmd);
    pass(cmd, g.pipelines.grow, read_of(g.small[1]), g.behind);
    passes_end(cmd);
    image_barrier(cmd, display.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, kCompute, 0, kDrawn, kBlended);
    gpu_timer_end(timers, cmd, timer);
}
// book-end: backdrop

// ---- Two images at once ------------------------------------------------------------------------------------------------------------

VkRenderingAttachmentInfo drawn_into(VkImageView view, VkAttachmentLoadOp load)
{
    return {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = view, .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .loadOp = load, .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
}
void rendering_begin(VkCommandBuffer cmd, std::span<const VkRenderingAttachmentInfo> images)
{
    const VkRenderingInfo info = {.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, g.extent}, .layerCount = 1, .colorAttachmentCount = static_cast<uint32_t>(images.size()), .pColorAttachments = images.data()};
    vkCmdBeginRendering(cmd, &info);
}
// The picture was drawn into, and will be again, in a pass of its own.
void picture_again(VkCommandBuffer cmd) { memory_barrier(cmd, kDrawn, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, kDrawn, kBlended); }

// book-begin: first-light
// Called by ImGui's backend between two of its commands: what comes now shines. So far only the picture was drawn into; from here on the layer
// is as well. Buffers, textures and the cut-out stay bound.
VkCommandBuffer backend_cmd() { return static_cast<const ImGui_ImplVulkan_RenderState*>(ImGui::GetPlatformIO().Renderer_RenderState)->CommandBuffer; }
void bind(VkPipeline pipeline) { vkCmdBindPipeline(backend_cmd(), VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline); }

void first_light(const ImDrawList*, const ImDrawCmd*)
{
    const VkCommandBuffer cmd = backend_cmd();
    vkCmdEndRendering(cmd);
    picture_again(cmd);
    // What was in the layer is not needed, but the last frame may still be reading it.
    image_barrier(cmd, g.layer.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, kCompute, 0, kDrawn, kBlended);
    const VkRenderingAttachmentInfo both[] = {drawn_into(g.picture, VK_ATTACHMENT_LOAD_OP_LOAD), drawn_into(g.layer.view, VK_ATTACHMENT_LOAD_OP_CLEAR)};
    rendering_begin(cmd, both);
    bind(g.pipelines.shining);
}

// How many corners there are before the first triangle that gives light, by the limits of ui_draw.slang. A texture can only make a colour darker.
unsigned dark_corners(const ImDrawList& list, const ImDrawCmd& c)
{
    if (g.mistake == kBreakUiAllShines) return 0;
    for (unsigned i = 0; i < c.ElemCount; ++i) {
        const ImVec4 color = ImGui::ColorConvertU32ToFloat4(list.VtxBuffer[static_cast<int>(c.VtxOffset + list.IdxBuffer[static_cast<int>(c.IdxOffset + i)])].col);
        if (std::max({color.x, color.y, color.z}) > 0.35f && color.w > 0.2f) return i - i % 3;
    }
    return c.ElemCount;
}

// Puts commands of our own between those of the UI: at the first light, and around the picture out of focus. That is drawn by the UI too, but
// it is no lamp: a sun in it must not shine a second time. False, and nothing has changed: nothing shines.
bool light_commands(ImDrawData& data)
{
    ImDrawCmd first, dull, shining;
    first.UserCallback = first_light;
    dull.UserCallback = [](const ImDrawList*, const ImDrawCmd*) { bind(g.pipelines.dull); };
    shining.UserCallback = [](const ImDrawList*, const ImDrawCmd*) { bind(g.pipelines.shining); };
    bool lit = false;
    for (ImDrawList* const list : data.CmdLists) {
        ImVector<ImDrawCmd>& all = list->CmdBuffer;
        const auto put = [&](int at, const ImDrawCmd& command) { all.insert(all.Data + at, command); };
        for (int i = 0; i < all.Size; ++i) {
            const ImDrawCmd c = all[i];
            if (c.UserCallback) {       // one of them binds ImGui's own pipeline again
                if (lit && c.UserCallback == ImGui::GetPlatformIO().DrawCallback_ResetRenderState) put(++i, shining);
                continue;
            }
            if (!c.TexRef._TexData && c.TexRef._TexID == reinterpret_cast<ImTextureID>(g.behind_id)) {
                if (lit) put(i, dull), put(i + 2, shining), i += 2;
                continue;
            }
            const unsigned dark = lit ? c.ElemCount : dark_corners(*list, c);
            if (dark == c.ElemCount) continue;
            lit = true;
            put(i, first);
            if (dark > 0) {             // panel and letters are often one command: cut it in two
                put(i, c);
                all[i].ElemCount = dark, all[i + 2].IdxOffset += dark, all[i + 2].ElemCount -= dark;
                ++i;
            }
            ++i;
        }
    }
    return lit;
}
// book-end: first-light

}   // namespace

// ---- What the UI asks for --------------------------------------------------------------------------------------------------------

void ui_light_want(const UiLight& light)
{
    g.wanted = {.glow = light.glow > 0 ? std::min(light.glow, 1.0f) : 0, .backdrop = light.backdrop};      // not a number: none
}

ImTextureID ui_backdrop()
{
    if (!g.wanted.backdrop || !backdrop_there()) return 0;
    g.handed_out = true;
    return reinterpret_cast<ImTextureID>(g.behind_id);
}

void ui_light_create(Gpu& gpu, bool patient)
{
    g.gpu = &gpu;
    g.patient = patient;
}

void ui_light_destroy()
{
    if (!g.gpu) return;
    const VkDevice device = g.gpu->device;
    if (g.making.valid()) g.pipelines = g.making.get();
    images_destroy();
    const Pipelines& p = g.pipelines;
    for (const VkPipeline pipeline : {p.shining, p.dull, p.shrink, p.soften, p.grow, p.glow, p.over}) vkDestroyPipeline(device, pipeline, nullptr);
    for (const VkPipelineLayout layout : {g.layout, g.ui_layout}) vkDestroyPipelineLayout(device, layout, nullptr);
    for (const VkDescriptorSetLayout set : {g.set, g.picture_set, g.sampler_set}) vkDestroyDescriptorSetLayout(device, set, nullptr);
    vkDestroySampler(device, g.sampler, nullptr);
    g = {};
}

void ui_light_begin(VkExtent2D extent)
{
    g.wanted = {};
    g.handed_out = g.layered = false;
    if (g.patience > 0) --g.patience;
    if (!g.gpu || (extent.width == g.extent.width && extent.height == g.extent.height)) return;
    if (g.small[0].image || g.layer.image) {
        vkDeviceWaitIdle(g.gpu->device);        // frames that read them may still be on their way
        images_destroy();
    }
    g.extent = extent;
    g.patience = 0;
}

// book-begin: layer
void ui_light_before(VkCommandBuffer cmd, const DisplayImage& display, ImDrawData& data, GpuTimers* timers)
{
    const bool late = g.mistake == kBreakUiBackdropLate;
    if (g.handed_out && !late) draw_backdrop(cmd, display, timers);
    if (g.handed_out && late) passes_begin(cmd), passes_end(cmd);
    const bool same_size = display.extent.width == g.extent.width && display.extent.height == g.extent.height;
    g.picture = display.view_ui;
    g.layered = g.wanted.glow > 0 && same_size && data.TotalVtxCount > 0 && glow_there() && light_commands(data);
}

void ui_light_after(VkCommandBuffer cmd, const DisplayImage& display, GpuTimers* timers)
{
    if (g.handed_out && g.mistake == kBreakUiBackdropLate) draw_backdrop(cmd, display, timers);
    if (!g.layered) return;
    const uint32_t timer = gpu_timer_begin(timers, cmd, "ui light");
    image_barrier(cmd, g.layer.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, kDrawn, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, kCompute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    passes_begin(cmd);
    const Pipelines& p = g.pipelines;
    pass(cmd, p.shrink, {g.layer.view, g.layer.extent, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}, g.glow[0]);
    compute_barrier(cmd);
    pass(cmd, p.shrink, read_of(g.glow[0]), g.small[0]);
    compute_barrier(cmd);
    pass(cmd, p.soften, read_of(g.small[0]), g.small[1], softening(kWide, true));
    compute_barrier(cmd);
    Push mix = softening(kNarrow, false);
    mix.strength = g.wanted.glow;
    pass(cmd, p.glow, read_of(g.small[1]), g.glow[1], mix, &g.glow[0]);
    passes_end(cmd);

    picture_again(cmd);
    const VkRenderingAttachmentInfo picture = drawn_into(g.picture, VK_ATTACHMENT_LOAD_OP_LOAD);
    rendering_begin(cmd, {&picture, 1});
    set_viewport_scissor(cmd, display.extent);
    const VkDescriptorImageInfo read = {.imageView = g.glow[1].view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL}, wide = {.imageView = g.small[1].view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL},
                                sampler = {.sampler = g.sampler};
    const VkWriteDescriptorSet entries[] = {image_entry(0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, read), image_entry(1, VK_DESCRIPTOR_TYPE_SAMPLER, sampler), image_entry(3, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, wide)};
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p.over);
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, g.layout, 0, 3, entries);
    constexpr uint32_t kTile = 4;       // as in the shader
    vkCmdDraw(cmd, (g.small[1].extent.width + kTile - 1) / kTile * ((g.small[1].extent.height + kTile - 1) / kTile) * 6, 1, 0, 0);
    vkCmdEndRendering(cmd);
    gpu_timer_end(timers, cmd, timer);
}
// book-end: layer

void ui_light_break(uint32_t mistake) { g.mistake = mistake; }
