#include "scenes/model/enlarging.h"

#include "scenes/model/model_settings.h"

#include "base/dlss.h"
#include "base/log.h"
#include "base/motion.h"
#include "base/vk_util.h"

#include <algorithm>
#include <cmath>

namespace {

// Deliberate mistakes (--set break=N); the others are in shaders/taa_core.slang and lighting.slang.
constexpr uint32_t kBreakUpscalerGivesUp = 49;   // a fault rather than a mistake: NVIDIA's library refuses
constexpr int kBreakJitterInMotion = 41, kBreakRaysNotJittered = 46, kBreakNoMipBias = 47;
constexpr uint32_t kBreakIgnoreCut = 43;

constexpr const char* kReconstruction = "DLSS Ray Reconstruction";

void none_here(const char* upscaler, const std::string& why_not, bool& failed)
{
    log_info("no {}, doing without: {}", upscaler, why_not);
    failed = true;
}

// Sets one of NVIDIA's upscalers up for this output size and says at which
// size to render. On false there is none here (`failed`), or not at this size.
template <typename T>
bool start(Gpu& gpu, std::unique_ptr<T>& upscaler, std::unique_ptr<T> (*create)(Gpu&, std::string&, bool), const char* name, bool& failed, int wanted,
           VkExtent2D output, VkExtent2D& render)
{
    if (!upscaler) {
        std::string why_not;
        upscaler = create(gpu, why_not, false);
        if (!upscaler) {
            none_here(name, why_not, failed);
            return false;
        }
    }
    const auto quality = static_cast<UpscalerQuality>(wanted);
    const VkExtent2D size = upscaler->render_size(output, quality);
    if (size.width == 0 || !upscaler->resize(size, output, quality)) return false;
    render = size;
    return true;
}

}   // namespace

bool enlarging_create(Gpu& gpu, VkDescriptorSetLayout textures, Enlarging& out)
{
    return taa_create(gpu, out.taa) && guides_create(gpu, textures, out.guides);
}

void enlarging_destroy(Gpu& gpu, Enlarging& e)
{
    e.dlss.reset();
    e.reconstruction.reset();
    guides_destroy(gpu, e.guides);
    taa_destroy(gpu, e.taa);
    image_destroy(gpu, e.picture);
}

EnlargingWish enlarging_wanted(const Enlarging& e, const ModelSettings& settings, bool adding_up)
{
    if (settings.upscaler == 0 || adding_up) return {};
    if (settings.upscaler == 3 && !e.no_reconstruction) return {.kind = UpscalerKind::RayReconstruction, .quality = settings.quality, .paths = settings.path_tracing()};
    // Otherwise the reference collects samples of its own and stays untouched.
    if (settings.path_tracing()) return {};
    if (settings.upscaler >= 2 && !e.no_dlss) return {.kind = UpscalerKind::Dlss, .quality = settings.quality};
    return {.kind = UpscalerKind::Taa, .scale = settings.scale};
}

void enlarging_take(Enlarging& e, std::unique_ptr<RayReconstruction> started, const std::string& why_not)
{
    e.reconstruction = std::move(started);
    if (!e.reconstruction) none_here(kReconstruction, why_not, e.no_reconstruction);
}

bool enlarging_resize(Gpu& gpu, Enlarging& e, const EnlargingWish& wish, VkExtent2D output, bool drawn_into, VkExtent2D& render)
{
    e.output = output;
    e.kind = wish.kind;
    render = output;
    if (e.kind == UpscalerKind::RayReconstruction &&
        !start(gpu, e.reconstruction, dlss_rr_create, kReconstruction, e.no_reconstruction, wish.quality, output, render)) {
        e.kind = wish.paths ? UpscalerKind::None : UpscalerKind::Dlss;
    }
    if (e.kind == UpscalerKind::Dlss && !start(gpu, e.dlss, dlss_create, "DLSS", e.no_dlss, wish.quality, output, render)) e.kind = UpscalerKind::Taa;
    if (e.kind == UpscalerKind::Taa) {
        const auto scaled = [&](uint32_t n) { return std::max(static_cast<uint32_t>(std::lround(static_cast<float>(n) * wish.scale)), 1u); };
        render = {scaled(output.width), scaled(output.height)};
    }
    image_destroy(gpu, e.picture);
    guides_free_images(gpu, e.guides);
    if (e.kind == UpscalerKind::None) return true;
    if (e.kind == UpscalerKind::RayReconstruction && !guides_resize(gpu, render, e.guides)) return false;
    const VkImageUsageFlags usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | kUpscalerOutputUsage | (drawn_into ? VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT : 0u);
    return image_create(gpu, {.extent = output, .format = kHdrFormat, .usage = usage}, e.picture) && (e.kind != UpscalerKind::Taa || taa_resize(gpu, render, output, e.taa));
}

// book-begin: render-size
// The frame as the passes before the upscaler see it: smaller, and shifted
// by a fraction of a pixel. Without an upscaler it is the frame itself.
SceneFrame at_render_size(Enlarging& e, const SceneFrame& output, VkExtent2D render, uint64_t number, bool adding_up)
{
    SceneFrame frame = output;
    e.previous_jitter = number == 0 ? glm::vec2(0) : e.jitter;
    e.jitter = {};
    if (e.kind == UpscalerKind::None && !adding_up) return frame;
    frame.extent = render;
    e.jitter = jitter_at(number, static_cast<float>(frame.extent.width) / static_cast<float>(output.extent.width),
                        e.kind == UpscalerKind::RayReconstruction ? kRayReconstructionJitters : 1);
    if (adding_up) {   // every frame another place in the pixel, as in the path tracer
        const uint32_t n = static_cast<uint32_t>(number) + 1;
        e.jitter = {halton(n, 2) - 0.5f, halton(n, 3) - 0.5f};
    }
    frame.proj = jittered_projection(output.proj, e.jitter, frame.extent);
    frame.view_proj = frame.proj * frame.view;
    return frame;
}
// book-end: render-size

void add_motion(Enlarging& e, const SceneFrame& frame, const ModelSettings& settings, FrameData& data)
{
    CameraState now = {frame.view, frame.proj, frame.camera_position}, before = frame.previous;
    if (settings.mistake == kBreakJitterInMotion) {
        before.proj = jittered_projection(before.proj, e.previous_jitter, frame.extent);
    } else {
        // Undo the shift: motion is that of the scene alone.
        now.proj[2][0] = now.proj[2][1] = 0.0f;
    }
    data.motion = motion_camera(now, before, frame.extent);
    const float wanted_bias = e.kind == UpscalerKind::None ? 0.0f
                              : e.kind == UpscalerKind::Taa ? upscaling_mip_bias(frame.extent.width, e.output.width)
                                                           : upscaler_mip_bias(frame.extent, e.output);
    const float bias = settings.mistake == kBreakNoMipBias ? 0.0f : wanted_bias;
    data.jitter = {e.jitter, std::clamp(bias + settings.mip_bias, -8.0f, 8.0f), 0.0f};
    if (settings.mistake == kBreakRaysNotJittered) data.view = view_rays(frame.view, now.proj, frame.camera_position, frame.extent);
    e.depth_terms = previous_depth_terms(data.motion, data.view);
    e.depth_of_moved = previous_depth_of_moved(data.motion, data.view);
}

// book-begin: reconstruct
static bool reconstruct(Enlarging& e, const ThisFrame& now, const UpscalerInputs& inputs, const ModelSettings& settings)
{
    const bool looks_through = settings.reflections == static_cast<int>(ReflectionGuide::ThroughMirrors);
    glm::mat4 proj = now.frame.proj;
    proj[2][0] = proj[2][1] = 0.0f;   // it wants the camera without jitter
    UpscalerInputs seen = inputs;
    if (looks_through) seen.depth = &e.guides.depth, seen.motion = &e.guides.motion;
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    const auto hand_over = [&](VkImageLayout from, VkAccessFlags2 done, VkImageLayout to, VkAccessFlags2 next) {
        if (e.laid_over) image_barrier(inputs.cmd, e.laid_over->image, from, to, compute, done, compute, next);
    };
    hand_over(VK_IMAGE_LAYOUT_GENERAL, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    const bool done = e.reconstruction->evaluate({
        .frame = seen,
        .diffuse_albedo = &e.guides.diffuse_albedo,
        .specular_albedo = &e.guides.specular_albedo,
        .normal_roughness = &e.guides.normal_roughness,
        .specular_distance = settings.reflections && !looks_through ? &e.guides.reflection_distance : nullptr,
        .specular_motion = looks_through ? &e.guides.motion : nullptr,     // mirrored light moves as the pixel does
        .laid_over = e.laid_over,
        .view = now.frame.view,
        .proj = proj,
    });
    hand_over(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, 0, VK_IMAGE_LAYOUT_GENERAL, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    return done;
}
// book-end: reconstruct

// From the lit picture at render size to one at output size, both HDR.
const GpuImage& enlarge(Enlarging& e, const ThisFrame& now, GpuImage& hdr, GBuffer& gbuffer, bool moves, const ModelSettings& settings)
{
    const SceneFrame& frame = now.frame;
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    image_barrier(frame.cmd, hdr.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, compute,
                  VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, compute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    // Last read by the previous frame's tone mapping, bloom and exposure.
    // Written by a shader, or cleared when an upscaler refuses.
    const VkPipelineStageFlags2 writes = compute | VK_PIPELINE_STAGE_2_CLEAR_BIT;
    const VkAccessFlags2 written = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT;
    image_barrier(frame.cmd, e.picture.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL,
                  kLightReaders, 0, writes, written);
    const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "upscale");
    const UpscalerInputs inputs = {
        .cmd = frame.cmd,
        .color = &hdr,
        .depth = &gbuffer.depth,
        .motion = &gbuffer.motion,
        .output = &e.picture,
        .jitter = e.jitter,
        .exposure = now.stops,
        .reset = now.number == 0 && now.mistake != kBreakIgnoreCut,
        .dt = frame.dt,
    };
    if (e.kind == UpscalerKind::Dlss || e.kind == UpscalerKind::RayReconstruction) {
        const bool dlss = e.kind == UpscalerKind::Dlss;
        if (now.mistake == kBreakUpscalerGivesUp || !(dlss ? e.dlss->evaluate(inputs) : reconstruct(e, now, inputs, settings))) {
            // One black frame; the next one is made without it.
            log_error("{} gave up; going on without", dlss ? "DLSS" : "DLSS Ray Reconstruction");
            (dlss ? e.no_dlss : e.no_reconstruction) = true;
            const VkClearColorValue black = {};
            const VkImageSubresourceRange all = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            vkCmdClearColorImage(frame.cmd, e.picture.image, VK_IMAGE_LAYOUT_GENERAL, &black, 1, &all);
            memory_barrier(frame.cmd, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, compute,
                           VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);       // the shadows of moving things are laid over it
        }
    } else {
        e.taa.mistake = now.mistake;
        taa_evaluate(e.taa, inputs, e.depth_terms, {moves ? &gbuffer.moved : nullptr, e.depth_of_moved});
    }
    gpu_timer_end(frame.timers, frame.cmd, timer);
    return e.picture;
}
