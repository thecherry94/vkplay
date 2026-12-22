#include "scenes/model/model_scene.h"

#include "base/accel.h"
#include "base/assets.h"
#include "base/compact_triangles.h"
#include "base/compute.h"
#include "base/denoiser.h"
#include "base/dlss.h"
#include "base/frustum.h"
#include "base/gbuffer.h"
#include "base/hdr_readback.h"
#include "base/log.h"
#include "base/mesh_order.h"
#include "base/model.h"
#include "base/motion.h"
#include "base/pathtracer.h"
#include "base/pipeline.h"
#include "base/presenter.h"   // kFramesInFlight
#include "base/realtime_paths.h"
#include "base/taa.h"
#include "base/tonemap.h"
#include "base/upscaler.h"
#include "base/vk_util.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
#include <format>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace {

constexpr const char* kDefaultModel = "models/test_scene.gltf";

// Must match FrameData in model_frame.slang.
struct FrameData {
    glm::mat4 view_proj;
    ViewRays view;
    glm::vec4 to_sun, sun_light;
    glm::uvec4 options;
    MotionCamera motion;
    glm::vec4 jitter;   // xy: pixels, z: added to the texture level
};

// Must match Push in model.slang.
struct Push {
    VkDeviceAddress frame, vertices, instance, material;
};

// Must match Push in lighting.slang.
struct LightingPush {
    VkDeviceAddress frame;
    VkDeviceAddress vertices, indices, instances, materials;   // SceneRef in raytrace.slang
    uint32_t first_row, row_count;
};

constexpr int kLastSurfaceView = 8, kLastView = 17;
constexpr uint32_t kSceneBinding = kGBufferFirstFreeBinding;
constexpr int kMaxShadowRays = 64;
constexpr uint64_t kMaxRaysPerFrame = 600'000'000;   // 64 per pixel at 3840x2160

// Rays each pixel really gets. The one place that decides it: a number typed
// into a slider arrives unchecked, and an absurd one would keep the GPU busy
// until the system resets it.
uint32_t rays_per_pixel(float sun_size, int wanted, VkExtent2D extent)
{
    if (!(sun_size > 0.0f)) return 1;
    const uint64_t pixels = std::max<uint64_t>(uint64_t{extent.width} * extent.height, 1);
    const uint64_t most = std::max<uint64_t>(kMaxRaysPerFrame / pixels, 1);
    return static_cast<uint32_t>(std::min<uint64_t>(static_cast<uint64_t>(std::clamp(wanted, 1, kMaxShadowRays)), most));
}

// How the structures for rays are built: also part of --set rays=N, on top of
// PathFeature. Read once, when the scene appears.
enum StructureFeature : uint32_t { kMicromaps = 512, kMergedObjects = 1024, kPartsAlone = 2048 };
constexpr int kAllRays = 4095;

// book-begin: sweep
// --set sweep=1: another one of these every frame, each timed under its own
// name. Measured in turns like this, all of them meet the same clock rates
// and temperatures. 1 leaves out the ray tracing pipelines, 2 has all.
constexpr size_t kSweepCompute = 10;
constexpr uint32_t kSweep[] = {
    0,                                                         // the reference
    kSideBySide,                                               // then each idea alone, on top of that one
    kSideBySide | kQuickCamera,
    kSideBySide | kCompactHits,
    kSideBySide | kLateLight,
    15,                                                        // the four that change nothing but the time
    15 | kTextureCones,
    15 | kOneLight,
    15 | kEarlyRoulette,
    127,                                                       // everything without a pipeline
    kSideBySide | kPipeline | kLateLight,                      // compare with 9
    kSideBySide | kPipeline | kLateLight | kReorder,
    15 | kPipeline,                                            // compare with 15
    15 | kPipeline | kReorder,
    kAllPathFeatures,
};
// book-end: sweep

class ModelScene final : public Scene {
public:
    bool create(Gpu& gpu, const SceneInit& init) override;
    bool resize(Gpu& gpu, VkExtent2D extent) override;
    void draw(const SceneFrame& frame) override;
    void ui() override;
    bool set(std::string_view name, float value) override;
    bool set_realtime(std::string_view name, float value);
    CameraPose start_pose() const override { return start_; }
    uint32_t least_frames() const override;
    bool read_light(Gpu& gpu, FloatImage& out) override;
    void destroy(Gpu& gpu) override;

private:
    bool create_all(Gpu& gpu, const SceneInit& init);
    bool create_for_rays(Gpu& gpu);
    bool create_pipelines(Gpu& gpu);
    bool create_lighting(Gpu& gpu);
    void draw_geometry(const SceneFrame& frame, VkDeviceAddress frame_data);
    void light(const SceneFrame& frame, VkDeviceAddress frame_data);
    void rasterize(const SceneFrame& frame, const ViewRays& view, const PathLight& light);
    void trace_paths(const SceneFrame& frame, const ViewRays& view, const PathLight& light);
    void light_by_paths(const SceneFrame& frame, const ViewRays& view, const PathLight& light);
    PathScene path_scene();
    // Views 1 to 8 show the G-buffer, whichever renderer is chosen; those from
    // 9 on show parts of the real-time paths.
    bool path_tracing() const { return renderer_ == 1 && view_ == 0; }
    bool realtime() const { return renderer_ == 2 && (view_ == 0 || view_ > kLastSurfaceView); }
    bool adding_up() const { return realtime() && add_up_; }

    // Upscaling: everything up to the light is drawn at `render_size()`, tone
    // mapping happens at the size of the output.
    struct Upscaling {
        UpscalerKind kind = UpscalerKind::None;
        int quality = 0;
        float scale = 1.0f;
        bool paths = false, sum = false;   // the images of renderer 2 are needed; the exact sum too
        bool operator==(const Upscaling&) const = default;
    };
    Upscaling wanted_upscaling() const;
    UpscalerKind upscaler() const { return kind_; }
    VkExtent2D render_size() const { return hdr_.extent; }
    bool start_dlss(VkExtent2D output, VkExtent2D& render);
    bool prepare_upscaling(const SceneFrame& output);
    SceneFrame at_render_size(const SceneFrame& output);
    void add_motion(const SceneFrame& frame, FrameData& data);
    const GpuImage& upscale(const SceneFrame& frame);

    Gpu* gpu_ = nullptr;
    TextureTable table_;
    GpuImage white_;
    VkSampler sampler_ = VK_NULL_HANDLE;
    Model model_;
    SceneAccel accel_;
    std::unique_ptr<ModelData> data_;         // until the structures are built
    GpuBuffer triangles_, first_triangles_;   // see compact_triangles.h; only if asked for at the start
    Environment environment_;   // for the path tracer: the computed sky or a photograph
    VkPipelineLayout layout_ = VK_NULL_HANDLE;
    VkPipeline depth_ = VK_NULL_HANDLE, opaque_ = VK_NULL_HANDLE, masked_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout lighting_set_layout_ = VK_NULL_HANDLE;
    VkPipelineLayout lighting_layout_ = VK_NULL_HANDLE;
    VkPipeline lighting_ = VK_NULL_HANDLE;
    GpuBuffer frame_data_[kFramesInFlight];   // one per frame in flight
    GBuffer gbuffer_;
    GpuImage hdr_;
    Tonemap tonemap_;
    PathTracer paths_;
    RealtimePaths realtime_;
    Denoiser denoiser_;
    CameraPose start_;
    SkyMotion sky_motion_;
    Taa taa_;
    std::unique_ptr<Upscaler> dlss_;   // started when first asked for
    bool dlss_failed_ = false;         // then our own takes its place
    Upscaling asked_;                  // what the images were made for
    UpscalerKind kind_ = UpscalerKind::None;   // what is really used
    GpuImage upscaled_;           // HDR, output size; exists while there is an upscaler
    VkExtent2D output_size_ = {};
    uint64_t since_cut_ = 0;      // frames; the jitter starts anew after a cut
    glm::vec2 jitter_ = {}, previous_jitter_ = {};
    glm::vec4 depth_terms_ = {};  // of this frame, see previous_depth_terms

    // Settings, by panel or --set.
    float exposure_ = 0.0f;
    int tonemapper_ = 0, view_ = 0;
    bool culling_ = true;
    bool depth_first_ = true;
    // Only before the scene is created (--set), for measuring what each brings.
    bool compress_textures_ = true;
    bool mesh_order_ = true;      // triangles and vertices in the order the GPU likes best
    bool lean_depth_ = true;      // the depth pass reads positions only
    uint32_t drawn_ = 0;   // objects drawn in the last frame
    float sun_azimuth_ = 47.49f, sun_elevation_ = 36.39f;   // towards (0.6, 0.6, 0.55)
    float sun_strength_ = 3.0f;
    float sun_size_ = 0.0f;     // apparent diameter in degrees; the real one is 0.53
    int shadow_rays_ = 1;       // per pixel; more only matter for a sun with a size
    float sky_ = 1.0f;          // strength of the light from the surroundings
    int break_ = 0;             // a deliberate mistake, see lighting.slang and pathtrace.slang
    int renderer_ = 0;          // 0: G-buffer, 1: path tracer, 2: G-buffer lit by real-time paths
    RealtimeSettings realtime_settings_;       // of renderer 2, as is what follows
    DenoiserSettings denoiser_settings_;
    bool denoise_ = true;
    bool add_up_ = false;       // show the mean of all frames, without a filter: for tests
    int bounces_ = 8, samples_per_frame_ = 1;
    int samples_ = 0;           // per pixel, then stop; 0: 64 in a screenshot, no end in a window
    int seed_ = 0;
    float most_light_ = 0.0f;   // of one path; 0: no limit
    bool furnace_ = false;
    int rays_ = 0;              // PathFeature and StructureFeature
    int sweep_ = 0;
    PathSettings path_settings() const;
    int upscaler_ = 0;          // UpscalerKind
    int quality_ = 1;           // UpscalerQuality, for DLSS
    float scale_ = 1.0f;        // render size / output size, for our own upscaler
    float mip_bias_ = 0.0f;     // on top of what the scale asks for
};

constexpr uint32_t kScreenshotSamples = 64;

// A setting typed as text to a whole number within limits, whatever it was.
int whole(float value, int least, int most)
{
    if (!(value > static_cast<float>(least))) return least;
    return value < static_cast<float>(most) ? static_cast<int>(value) : most;
}

// A place from which the whole model is in view, or, for a building one can
// stand in, a place inside.
CameraPose pose_for(const std::filesystem::path& file, glm::vec3 min, glm::vec3 max)
{
    if (file.stem() == "Sponza") return {.position = {-8.0f, 1.7f, 0.3f}, .yaw = -90.0f, .pitch = 5.0f};
    const glm::vec3 centre = (min + max) * 0.5f;
    const float radius = std::max(glm::length(max - min) * 0.5f, 0.01f);
    CameraPose pose;
    pose.pitch = -15.0f;
    pose.position = centre - camera_forward(pose) * (radius / std::sin(glm::radians(pose.fov_y * 0.5f)));
    return pose;
}

bool ModelScene::create(Gpu& gpu, const SceneInit& init)
{
    // A model can need more memory than there is.
    try {
        return create_all(gpu, init);
    } catch (const std::exception& e) {
        log_error("cannot show the model: {}", e.what());
        return false;
    }
}

bool ModelScene::create_all(Gpu& gpu, const SceneInit& init)
{
    gpu_ = &gpu;

    // A path as given, or one inside the assets folder.
    std::filesystem::path file = init.model;
    std::error_code ec;
    if (file.empty() || !std::filesystem::is_regular_file(file, ec)) {
        const std::string relative = file.empty() ? kDefaultModel : file.string();
        if (!asset_path(init.assets, relative.c_str(), file)) return false;
    }
    data_ = std::make_unique<ModelData>();
    const ModelData& data = *data_;
    if (!model_load(file, *data_, {.bake = true, .compress = compress_textures_ && gpu.bc_textures, .cache = VKPLAY_TEXTURE_CACHE})) return false;
    if (mesh_order_) mesh_order_optimize(*data_);

    // Entry 0 is white: a material without a texture multiplies by 1.
    const uint8_t white[4] = {255, 255, 255, 255};
    if (!texture_table_create(gpu, table_) || !sampler_create(gpu, sampler_) ||
        !texture_create(gpu, white, 1, 1, white_, false) ||
        texture_table_add(gpu, table_, white_.view, sampler_) != 0 || !model_upload(gpu, data, table_, model_) ||
        !(init.environment.empty() ? environment_from_sky(gpu, environment_)
                                   : environment_from_file(gpu, init.environment, environment_))) {
        return false;
    }
    start_ = pose_for(file, model_.min, model_.max);

    for (GpuBuffer& buffer : frame_data_) {
        if (!buffer_create(gpu, sizeof(FrameData),
                           VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, true, buffer)) {
            return false;
        }
    }
    return tonemap_create(gpu, init.target_format, tonemap_) && sky_motion_create(gpu, sky_motion_) &&
           taa_create(gpu, taa_) && create_pipelines(gpu) && create_lighting(gpu) &&
           pathtracer_create(gpu, table_.layout, paths_) && realtime_paths_create(gpu, table_.layout, realtime_) &&
           denoiser_create(gpu, denoiser_);
}

// What depends on settings that are only known after `create`.
bool ModelScene::create_for_rays(Gpu& gpu)
{
    const uint32_t rays = static_cast<uint32_t>(rays_);
    const AccelLayout layout = rays & kMergedObjects ? AccelLayout::Merged : rays & kPartsAlone ? AccelLayout::PerPart : AccelLayout::PerMesh;
    if ((rays & kMicromaps) && !gpu.micromaps) log_warn("this GPU has no opacity micromaps, going on without");
    if (!accel_build(gpu, *data_, model_, accel_, {.layout = layout, .micromaps = (rays & kMicromaps) != 0})) return false;

    if (sweep_ > 0 || (rays & (kCompactHits | kTextureCones))) {
        CompactTriangles compact;
        if (compact_triangles(*data_, compact) && !compact.triangles.empty()) {
            const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
            const VkDeviceSize bytes = compact.triangles.size() * sizeof(CompactTriangle);
            if (!buffer_create_with_data(gpu, usage, compact.triangles.data(), bytes, triangles_) ||
                !buffer_create_with_data(gpu, usage, compact.first.data(), compact.first.size() * sizeof(uint32_t), first_triangles_)) {
                return false;
            }
            log_info("{} triangles in one piece each, {:.1f} MiB", compact.triangles.size(), static_cast<double>(bytes) / (1024.0 * 1024.0));
        }
    }
    data_.reset();
    return true;
}

bool ModelScene::create_pipelines(Gpu& gpu)
{
    const VkPushConstantRange range = {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Push)};
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &table_.layout,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &layout_) != VK_SUCCESS) {
        log_error("cannot create the model pipeline layout");
        return false;
    }
    GraphicsPipelineDesc desc = {
        .shader_file = "model.spv",
        .color_formats = kGBufferColorFormats,
        .depth_format = kGBufferDepthFormat,
        .dynamic_culling = true,
        .layout = layout_,
    };
    if (!graphics_pipeline_create(gpu, desc, opaque_)) return false;
    desc.depth_only = true;
    if (lean_depth_) desc.vertex_entry = "vs_depth";
    if (!graphics_pipeline_create(gpu, desc, depth_)) return false;
    desc.vertex_entry = "vs_main";
    desc.depth_only = false;
    desc.fragment_entry = "fs_masked";
    return graphics_pipeline_create(gpu, desc, masked_);
}

bool ModelScene::create_lighting(Gpu& gpu)
{
    const VkDescriptorSetLayoutBinding scene = {
        .binding = kSceneBinding,
        .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
    };
    if (!gbuffer_set_layout_create(gpu, lighting_set_layout_, {&scene, 1})) return false;
    const VkDescriptorSetLayout sets[] = {table_.layout, lighting_set_layout_};
    const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(LightingPush)};
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2,
        .pSetLayouts = sets,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &lighting_layout_) != VK_SUCCESS) {
        log_error("cannot create the lighting pipeline layout");
        return false;
    }
    return compute_pipeline_create(gpu, "lighting.spv", "cs_main", lighting_layout_, lighting_);
}

bool ModelScene::resize(Gpu& gpu, VkExtent2D output)
{
    try {
        if (data_ && !create_for_rays(gpu)) return false;
    } catch (const std::exception& e) {
        log_error("cannot prepare the model for rays: {}", e.what());
        return false;
    }
    output_size_ = output;
    since_cut_ = 0;
    asked_ = wanted_upscaling();
    kind_ = asked_.kind;
    VkExtent2D extent = output;
    if (kind_ == UpscalerKind::Dlss && !start_dlss(output, extent)) kind_ = UpscalerKind::Taa;
    if (kind_ == UpscalerKind::Taa) {
        const auto scaled = [&](uint32_t n) { return std::max(static_cast<uint32_t>(std::lround(static_cast<float>(n) * asked_.scale)), 1u); };
        extent = {scaled(output.width), scaled(output.height)};
    }
    image_destroy(gpu, hdr_);
    image_destroy(gpu, upscaled_);
    gbuffer_destroy(gpu, gbuffer_);
    if (kind_ != UpscalerKind::None &&
        (!image_create(gpu,
                       {.extent = output,
                        .format = kHdrFormat,
                        .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | kUpscalerOutputUsage},
                       upscaled_) ||
         (kind_ == UpscalerKind::Taa && !taa_resize(gpu, extent, output, taa_)))) {
        return false;
    }
    return image_create(gpu,
                        {.extent = extent,
                         .format = kHdrFormat,
                         .usage = kGBufferHdrUsage | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT},
                        hdr_) &&
           gbuffer_create(gpu, extent, gbuffer_) && pathtracer_resize(gpu, extent, paths_) &&
           realtime_paths_resize(gpu, asked_.paths ? extent : VkExtent2D{}, realtime_) &&
           denoiser_resize(gpu, asked_.paths && !asked_.sum ? extent : VkExtent2D{}, denoiser_);
}

PathSettings ModelScene::path_settings() const
{
    const auto count = [](int n) { return static_cast<uint32_t>(std::max(n, 0)); };
    return {
        .bounces = count(bounces_),
        .samples = count(samples_),
        .samples_per_frame = count(samples_per_frame_),
        .seed = count(seed_),
        .most_light = most_light_,
        .mistake = count(break_),
        .features = count(rays_) & kAllPathFeatures,
        .furnace = furnace_,
    };
}

uint32_t ModelScene::least_frames() const
{
    if (adding_up()) return samples_ > 0 ? static_cast<uint32_t>(samples_) : kScreenshotSamples;   // one per frame
    if (!path_tracing()) return 1;
    const PathSettings settings = path_settings();
    return path_frames(hdr_.extent, settings, settings.samples > 0 ? settings.samples : kScreenshotSamples);
}

// The last frame's light, before exposure and tone mapping.
bool ModelScene::read_light(Gpu& gpu, FloatImage& out)
{
    if (adding_up()) {
        if (realtime_.dropped > 0) {
            log_error("{} paths were dropped: the light cannot be read exactly", realtime_.dropped);
            return false;
        }
        if (realtime_.in_sum == 0 || !hdr_read_back(gpu, realtime_.sum, VK_IMAGE_LAYOUT_GENERAL, out)) return false;
        for (float& value : out.rgb) value /= static_cast<float>(realtime_.in_sum);
        return true;
    }
    if (!path_tracing()) {
        const GpuImage& lit = kind_ == UpscalerKind::None ? hdr_ : upscaled_;
        return hdr_read_back(gpu, lit, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, out);
    }
    // The sum rather than hdr_, whose 16 bits are too coarse to find a small
    // error. Each pixel has the same number of samples unless some were dropped.
    if (paths_.dropped > 0) {
        log_error("{} samples were dropped: the light cannot be read exactly", paths_.dropped);
        return false;
    }
    if (paths_.progress.sample == 0 || !hdr_read_back(gpu, paths_.sum, VK_IMAGE_LAYOUT_GENERAL, out)) return false;
    for (float& value : out.rgb) value /= static_cast<float>(paths_.progress.sample);
    return true;
}

// ---- Upscaling ---------------------------------------------------------------
// Deliberate mistakes (--set break=N) made here; the others are in
// shaders/taa_core.slang and lighting.slang.
constexpr int kBreakJitterInMotion = 41, kBreakIgnoreCut = 43, kBreakRaysNotJittered = 46, kBreakNoMipBias = 47,
              kBreakDenoiserIgnoresCut = 66;

ModelScene::Upscaling ModelScene::wanted_upscaling() const
{
    // What collects samples of its own stays untouched.
    if (upscaler_ == 0 || path_tracing() || adding_up()) return {.paths = realtime(), .sum = adding_up()};
    if (upscaler_ == 2 && !dlss_failed_) return {.kind = UpscalerKind::Dlss, .quality = quality_, .paths = realtime()};
    return {.kind = UpscalerKind::Taa, .scale = scale_, .paths = realtime()};
}

// Sets DLSS up for this output size and says at which size to render. On
// false there is no DLSS here, or not at this size.
bool ModelScene::start_dlss(VkExtent2D output, VkExtent2D& render)
{
    if (!dlss_) {
        std::string why_not;
        dlss_ = dlss_create(*gpu_, why_not);
        if (!dlss_) {
            log_info("no DLSS, using our own upscaler: {}", why_not);
            dlss_failed_ = true;
            return false;
        }
    }
    const auto quality = static_cast<UpscalerQuality>(quality_);
    const VkExtent2D size = dlss_->render_size(output, quality);
    if (size.width == 0 || !dlss_->resize(size, output, quality)) return false;
    render = size;
    return true;
}

// Settings change while frames are being drawn; the images follow here.
bool ModelScene::prepare_upscaling(const SceneFrame& output)
{
    if (wanted_upscaling() != asked_) {
        vkDeviceWaitIdle(gpu_->device);
        if (!resize(*gpu_, output.extent)) return false;
    }
    if (output.cut) since_cut_ = 0;
    return true;
}

// book-begin: render-size
// The frame as the passes before the upscaler see it: smaller, and shifted
// by a fraction of a pixel. Without an upscaler it is the frame itself.
SceneFrame ModelScene::at_render_size(const SceneFrame& output)
{
    SceneFrame frame = output;
    previous_jitter_ = since_cut_ == 0 ? glm::vec2(0) : jitter_;
    jitter_ = {};
    if (upscaler() == UpscalerKind::None && !adding_up()) return frame;
    frame.extent = render_size();
    jitter_ = jitter_at(since_cut_, static_cast<float>(frame.extent.width) / static_cast<float>(output.extent.width));
    if (adding_up()) {   // every frame another place in the pixel, as in the path tracer
        const uint32_t n = static_cast<uint32_t>(since_cut_) + 1;
        jitter_ = {halton(n, 2) - 0.5f, halton(n, 3) - 0.5f};
    }
    frame.proj = jittered_projection(output.proj, jitter_, frame.extent);
    frame.view_proj = frame.proj * frame.view;
    return frame;
}
// book-end: render-size

void ModelScene::add_motion(const SceneFrame& frame, FrameData& data)
{
    CameraState now = {frame.view, frame.proj, frame.camera_position}, before = frame.previous;
    if (break_ == kBreakJitterInMotion) {
        before.proj = jittered_projection(before.proj, previous_jitter_, frame.extent);
    } else {
        // Undo the shift: motion is that of the scene alone.
        now.proj[2][0] = now.proj[2][1] = 0.0f;
    }
    data.motion = motion_camera(now, before, frame.extent);
    const float wanted_bias = kind_ == UpscalerKind::None ? 0.0f
                              : kind_ == UpscalerKind::Dlss ? upscaler_mip_bias(frame.extent, output_size_)
                                                            : upscaling_mip_bias(frame.extent.width, output_size_.width);
    const float bias = break_ == kBreakNoMipBias ? 0.0f : wanted_bias;
    data.jitter = {jitter_, std::clamp(bias + mip_bias_, -8.0f, 8.0f), 0.0f};
    if (break_ == kBreakRaysNotJittered) data.view = view_rays(frame.view, now.proj, frame.camera_position, frame.extent);
    depth_terms_ = previous_depth_terms(data.motion, data.view);
}

// From the lit picture at render size to one at output size, both HDR.
const GpuImage& ModelScene::upscale(const SceneFrame& frame)
{
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    image_barrier(frame.cmd, hdr_.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, compute,
                  VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, compute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    // Last read by the previous frame's tone mapping.
    image_barrier(frame.cmd, upscaled_.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL,
                  VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0, compute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "upscale");
    const UpscalerInputs inputs = {
        .cmd = frame.cmd,
        .color = &hdr_,
        .depth = &gbuffer_.depth,
        .motion = &gbuffer_.motion,
        .output = &upscaled_,
        .jitter = jitter_,
        .exposure = exposure_,
        .reset = since_cut_ == 0 && break_ != kBreakIgnoreCut,
        .dt = frame.dt,
    };
    if (kind_ == UpscalerKind::Dlss) {
        if (!dlss_->evaluate(inputs)) {
            // One black frame; the next one is made by our own upscaler.
            log_error("DLSS gave up; using our own upscaler");
            dlss_failed_ = true;
            const VkClearColorValue black = {};
            const VkImageSubresourceRange all = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            vkCmdClearColorImage(frame.cmd, upscaled_.image, VK_IMAGE_LAYOUT_GENERAL, &black, 1, &all);
        }
    } else {
        taa_.mistake = static_cast<uint32_t>(break_);
        taa_evaluate(taa_, inputs, depth_terms_);
    }
    gpu_timer_end(frame.timers, frame.cmd, timer);
    image_barrier(frame.cmd, upscaled_.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, compute,
                  VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                  VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    return upscaled_;
}

void ModelScene::draw(const SceneFrame& output)
{
    if (!prepare_upscaling(output)) return;
    const SceneFrame frame = at_render_size(output);
    const float azimuth = glm::radians(sun_azimuth_), elevation = glm::radians(sun_elevation_);
    const glm::vec3 to_sun = {std::sin(azimuth) * std::cos(elevation), std::sin(elevation),
                              std::cos(azimuth) * std::cos(elevation)};
    const ViewRays view = view_rays(frame.view, frame.proj, frame.camera_position, frame.extent);
    const PathLight light = {
        .to_sun = glm::vec4(to_sun, std::tan(glm::radians(sun_size_) * 0.5f)),
        .sun_light = glm::vec4(glm::vec3(1.0f, 0.96f, 0.90f) * sun_strength_, sky_),
    };

    // book-begin: renderers
    if (path_tracing()) trace_paths(frame, view, light);
    else rasterize(frame, view, light);
    const GpuImage* lit = &hdr_;
    if (upscaler() == UpscalerKind::None) {
        image_barrier(frame.cmd, hdr_.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                      VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                      VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    } else {
        lit = &upscale(frame);
    }
    const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "tonemap");
    tonemap_draw(tonemap_, frame.cmd, lit->view, output.target, output.extent, exposure_,
                 static_cast<ToneMapper>(tonemapper_));
    gpu_timer_end(frame.timers, frame.cmd, timer);
    // book-end: renderers
    ++since_cut_;
}

PathScene ModelScene::path_scene()
{
    return {
        .tlas = accel_.tlas,
        .textures = table_.set,
        .vertices = buffer_address(*gpu_, model_.vertices),
        .indices = buffer_address(*gpu_, model_.indices),
        .instances = buffer_address(*gpu_, model_.instances),
        .materials = buffer_address(*gpu_, model_.materials),
        .environment = path_environment(*gpu_, environment_),
        .triangles = triangles_.buffer ? buffer_address(*gpu_, triangles_) : 0,
        .first_triangles = first_triangles_.buffer ? buffer_address(*gpu_, first_triangles_) : 0,
    };
}

// The reference: slow, and right in the long run.
void ModelScene::trace_paths(const SceneFrame& frame, const ViewRays& view, const PathLight& light)
{
    PathSettings settings = path_settings();
    if (sweep_ > 0) settings.features = kSweep[frame.index % (sweep_ == 1 ? kSweepCompute : std::size(kSweep))];
    const std::string name = sweep_ > 0 ? std::format("rays={}", settings.features) : "paths";
    const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, name.c_str());
    pathtracer_draw(*gpu_, paths_, frame.cmd, frame.slot, path_scene(), view, light, settings, hdr_);
    gpu_timer_end(frame.timers, frame.cmd, timer);
}

void ModelScene::rasterize(const SceneFrame& frame, const ViewRays& view, const PathLight& light_in)
{
    FrameData data = {
        .view_proj = frame.view_proj,
        .view = view,
        .to_sun = light_in.to_sun,
        .sun_light = light_in.sun_light,
        .options = {static_cast<uint32_t>(view_ <= kLastSurfaceView ? view_ : 0), rays_per_pixel(sun_size_, shadow_rays_, frame.extent),
                    static_cast<uint32_t>(break_), 0},
    };
    add_motion(frame, data);
    buffer_write(*gpu_, frame_data_[frame.slot], &data, sizeof(data));
    const VkDeviceAddress frame_data = buffer_address(*gpu_, frame_data_[frame.slot]);

    // book-begin: passes
    uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "gbuffer");
    gbuffer_begin(frame.cmd, gbuffer_, hdr_);
    draw_geometry(frame, frame_data);
    sky_motion_draw(sky_motion_, frame.cmd, frame_data + offsetof(FrameData, view), frame_data + offsetof(FrameData, motion));
    gbuffer_end(frame.cmd, gbuffer_, hdr_);
    gpu_timer_end(frame.timers, frame.cmd, timer);

    if (realtime()) {
        light_by_paths(frame, data.view, light_in);
        return;
    }
    timer = gpu_timer_begin(frame.timers, frame.cmd, "lighting");
    light(frame, frame_data);
    gpu_timer_end(frame.timers, frame.cmd, timer);
    // book-end: passes
}

// book-begin: light-by-paths
// The other way to light the G-buffer: noisy paths, a filter, and then the
// picture put together. The upscaler follows as always.
void ModelScene::light_by_paths(const SceneFrame& frame, const ViewRays& view, const PathLight& light)
{
    RealtimeSettings settings = realtime_settings_;
    settings.seed = static_cast<uint32_t>(std::max(seed_, 0));
    settings.mistake = static_cast<uint32_t>(break_);
    uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "paths");
    realtime_paths_draw(*gpu_, realtime_, frame.cmd, frame.slot, path_scene(), gbuffer_, hdr_, view, light,
                        static_cast<uint32_t>(since_cut_), settings);
    gpu_timer_end(frame.timers, frame.cmd, timer);

    FilteredLight filtered = unfiltered(realtime_);
    if (denoise_ && !adding_up()) {
        const DenoiserInputs inputs = {
            .signals = &realtime_.signals,
            .gbuffer = &gbuffer_,
            .hdr = &hdr_,
            .view = view,
            .jitter = jitter_,
            .sun_has_size = light.to_sun.w > 0.0f,
            .reset = since_cut_ == 0 && break_ != kBreakDenoiserIgnoresCut,
        };
        denoiser_settings_.mistake = settings.mistake;
        timer = gpu_timer_begin(frame.timers, frame.cmd, "denoise");
        filtered = denoise(*gpu_, denoiser_, frame.cmd, frame.slot, frame.timers, inputs, denoiser_settings_);
        gpu_timer_end(frame.timers, frame.cmd, timer);
    }

    timer = gpu_timer_begin(frame.timers, frame.cmd, "compose");
    if (!realtime_compose(*gpu_, realtime_, frame.cmd, frame.slot, gbuffer_, hdr_, filtered, static_cast<uint32_t>(view_), add_up_)) {
        log_error("cannot put the picture together");
    }
    gpu_timer_end(frame.timers, frame.cmd, timer);
}
// book-end: light-by-paths

void ModelScene::draw_geometry(const SceneFrame& frame, VkDeviceAddress frame_data)
{
    // book-begin: draw-loop
    vkCmdBindDescriptorSets(frame.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout_, 0, 1, &table_.set, 0, nullptr);
    vkCmdBindIndexBuffer(frame.cmd, model_.indices.buffer, 0, VK_INDEX_TYPE_UINT32);
    const VkDeviceAddress vertices = buffer_address(*gpu_, model_.vertices);
    const VkDeviceAddress instances = buffer_address(*gpu_, model_.instances);
    const VkDeviceAddress materials = buffer_address(*gpu_, model_.materials);
    const VkShaderStageFlags stages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    const Frustum frustum = frustum_from(frame.view_proj);
    drawn_ = 0;
    VkPipeline bound = VK_NULL_HANDLE;
    const auto draw_one = [&](const ModelDraw& draw, VkPipeline pipeline) {
        if (pipeline != bound) vkCmdBindPipeline(frame.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        bound = pipeline;
        vkCmdSetCullMode(frame.cmd, draw.double_sided ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT);
        vkCmdSetFrontFace(frame.cmd, draw.mirrored ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE);
        const Push push = {
            .frame = frame_data,
            .vertices = vertices,
            .instance = instances + draw.instance * sizeof(GpuInstance),
            .material = materials + draw.material * sizeof(GpuMaterial),
        };
        vkCmdPushConstants(frame.cmd, layout_, stages, 0, sizeof(push), &push);
        vkCmdDrawIndexed(frame.cmd, draw.index_count, 1, draw.first_index, 0, 0);
    };
    std::vector<const ModelDraw*> visible;
    for (const ModelDraw& draw : model_.draws) {
        if (!culling_ || frustum_sees_box(frustum, draw.min, draw.max)) visible.push_back(&draw);
    }
    drawn_ = static_cast<uint32_t>(visible.size());

    // Depth first: cheap, without any material. The second time round only
    // the nearest surface of each pixel passes the depth test, and textures
    // are read for nothing that is hidden. Parts with holes need their
    // texture to know where they are, so they come only once.
    if (depth_first_) {
        for (const ModelDraw* draw : visible) {
            if (!draw->masked) draw_one(*draw, depth_);
        }
    }
    for (const ModelDraw* draw : visible) draw_one(*draw, draw->masked ? masked_ : opaque_);
    // book-end: draw-loop

    if (frame.index == 0) log_info("drawing {} of {} objects", drawn_, model_.draws.size());
}

// Fills the HDR image: light added to what surfaces emit, sky elsewhere.
void ModelScene::light(const SceneFrame& frame, VkDeviceAddress frame_data)
{
    vkCmdBindPipeline(frame.cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lighting_);
    vkCmdBindDescriptorSets(frame.cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lighting_layout_, 0, 1, &table_.set, 0, nullptr);
    const VkWriteDescriptorSetAccelerationStructureKHR scene = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
        .accelerationStructureCount = 1,
        .pAccelerationStructures = &accel_.tlas,
    };
    const VkWriteDescriptorSet write = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = &scene,
        .dstBinding = kSceneBinding,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
    };
    gbuffer_push(frame.cmd, lighting_layout_, 1, gbuffer_, hdr_, {&write, 1});

    // book-begin: bands
    // The operating system resets the graphics driver when one piece of work
    // keeps the GPU busy for about two seconds. With many rays per pixel the
    // image is therefore lit in bands, between which the GPU can be
    // interrupted: at most about 60 000 pixels times 64 rays each.
    const uint32_t rays = rays_per_pixel(sun_size_, shadow_rays_, frame.extent);
    const uint32_t pixels = 4'000'000u / rays;
    const uint32_t rows = std::max(pixels / std::max(frame.extent.width, 1u) / 8 * 8, 8u);   // whole groups of 8x8
    for (uint32_t first = 0; first < frame.extent.height; first += rows) {
        const LightingPush push = {
            .frame = frame_data,
            .vertices = buffer_address(*gpu_, model_.vertices),
            .indices = buffer_address(*gpu_, model_.indices),
            .instances = buffer_address(*gpu_, model_.instances),
            .materials = buffer_address(*gpu_, model_.materials),
            .first_row = first,
            .row_count = std::min(rows, frame.extent.height - first),
        };
        vkCmdPushConstants(frame.cmd, lighting_layout_, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
        vkCmdDispatch(frame.cmd, (frame.extent.width + 7) / 8, (push.row_count + 7) / 8, 1);
    }
    // book-end: bands
}

void ModelScene::ui()
{
    ImGui::Combo("renderer", &renderer_, "G-buffer\0path tracer (reference)\0real-time paths\0");
    if (path_tracing()) {
        ImGui::Text("%u samples per pixel, %llu dropped", paths_.progress.sample, static_cast<unsigned long long>(paths_.dropped));
        ImGui::SliderInt("bounces", &bounces_, 1, static_cast<int>(kMaxBounces), "%d", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderInt("samples per frame", &samples_per_frame_, 1, static_cast<int>(kMaxSamplesPerFrame), "%d",
                         ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderInt("samples", &samples_, 0, 65536, samples_ == 0 ? "no end" : "%d",
                         ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
        ImGui::SliderFloat("limit of a path's light", &most_light_, 0.0f, 100.0f, most_light_ > 0.0f ? "%.1f (darkens)" : "none",
                           ImGuiSliderFlags_AlwaysClamp);
        // Only what works without building anything new.
        constexpr std::pair<uint32_t, const char*> kFast[] = {
            {kSideBySide, "bands side by side"}, {kQuickCamera, "quick camera rays"}, {kCompactHits, "triangles in one piece"},
            {kLateLight, "light looked up late"}, {kTextureCones, "coarser textures after a bounce"}, {kOneLight, "one shadow ray"},
            {kEarlyRoulette, "early roulette"}, {kPipeline, "ray tracing pipeline"}, {kReorder, "sorting between rays"}};
        for (const auto& [feature, label] : kFast) {
            if ((feature & (kCompactHits | kTextureCones)) && !triangles_.buffer) continue;
            if ((feature & (kPipeline | kReorder)) && gpu_->reorder == Reorder::None) continue;
            bool on = (static_cast<uint32_t>(rays_) & feature) != 0;
            if (ImGui::Checkbox(label, &on)) rays_ ^= static_cast<int>(feature);
        }
    } else {
        ImGui::Text("%u of %zu objects drawn", drawn_, model_.draws.size());
        ImGui::Checkbox("skip objects out of view", &culling_);
        ImGui::Checkbox("draw depth first", &depth_first_);
    }
    if (realtime()) {
        const auto slider = [](const char* name, uint32_t& value, uint32_t least, uint32_t most) {
            ImGui::SliderScalar(name, ImGuiDataType_U32, &value, &least, &most, "%u", ImGuiSliderFlags_AlwaysClamp);
        };
        const auto stage = [&](const char* name, uint32_t bit) { ImGui::CheckboxFlags(name, &denoiser_settings_.stages, bit); };
        slider("surfaces per path", realtime_settings_.bounces, 1, kMaxRealtimeBounces);
        slider("light rays from later surfaces", realtime_settings_.light_rays, 0, 2);
        ImGui::Checkbox("sky ray", &realtime_settings_.sky_ray);
        ImGui::Checkbox("denoise", &denoise_);
        if (denoise_) {
            slider("frames in the mean", denoiser_settings_.most_frames, 1, 128);
            slider("filter passes", denoiser_settings_.passes, 0, kMaxFilterPasses);
            ImGui::SliderFloat("difference allowed", &denoiser_settings_.difference, 0.0f, 8.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp);
            stage("filter neighbours", kFilterNeighbours);
            stage("repair short histories", kRepairShort);
            stage("replace old light", kAntiLag);
            stage("follow mirrored things", kMirrorMotion);
        }
    }
    ImGui::SliderFloat("exposure", &exposure_, -6.0f, 6.0f, "%.1f stops", ImGuiSliderFlags_AlwaysClamp);
    ImGui::Combo("tone mapper", &tonemapper_, "neutral\0ACES\0none\0");
    ImGui::Combo("view", &view_, "lit\0base colour\0normals\0roughness\0metalness\0occlusion\0geometric normals\0sun visibility\0rays against raster\0"
                 "paths: diffuse\0paths: specular\0paths: sun\0filtered: diffuse\0filtered: specular\0filtered: sun\0"
                 "frames in the mean\0remaining noise\0distance to what is mirrored\0");
    ImGui::Combo("upscaler", &upscaler_, "none\0our own\0DLSS\0");
    if (upscaler_ != 0) {
        if (upscaler_ == 2 && !dlss_failed_) ImGui::Combo("quality", &quality_, "DLAA\0quality\0balanced\0performance\0ultra performance\0");
        else ImGui::SliderFloat("render scale", &scale_, 0.5f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        if (upscaler_ == 2 && dlss_failed_) ImGui::TextUnformatted("no DLSS here (see the log): our own instead");
        ImGui::Text("rendered at %u x %u", render_size().width, render_size().height);
    }
    ImGui::SliderFloat("sun azimuth", &sun_azimuth_, -180.0f, 180.0f, "%.0f deg", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("sun elevation", &sun_elevation_, 0.0f, 90.0f, "%.0f deg", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("sun strength", &sun_strength_, 0.0f, 20.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("sun size", &sun_size_, 0.0f, 5.0f, "%.2f deg", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("sky strength", &sky_, 0.0f, 5.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    if (!path_tracing()) ImGui::SliderInt("shadow rays", &shadow_rays_, 1, kMaxShadowRays, "%d", ImGuiSliderFlags_AlwaysClamp);
}

bool ModelScene::set(std::string_view name, float value)
{
    if (name == "exposure") exposure_ = value;
    else if (name == "tonemapper") tonemapper_ = std::clamp(static_cast<int>(value), 0, 2);
    else if (name == "view") view_ = whole(value, 0, kLastView);
    else if (name == "culling") culling_ = value != 0.0f;
    else if (name == "depth_first") depth_first_ = value != 0.0f;
    else if (name == "compress_textures") compress_textures_ = value != 0.0f;
    else if (name == "mesh_order") mesh_order_ = value != 0.0f;
    else if (name == "lean_depth") lean_depth_ = value != 0.0f;
    else if (name == "sun_azimuth") sun_azimuth_ = value;
    else if (name == "sun_elevation") sun_elevation_ = value;
    else if (name == "sun_strength") sun_strength_ = value;
    else if (name == "sun_size") sun_size_ = std::clamp(value, 0.0f, 90.0f);
    else if (name == "shadow_rays") shadow_rays_ = std::clamp(static_cast<int>(value), 1, kMaxShadowRays);
    else if (name == "sky") sky_ = value > 0.0f ? value : 0.0f;
    else if (name == "break") break_ = whole(value, 0, 1000);
    else if (name == "renderer") renderer_ = whole(value, 0, 2);
    else if (name == "bounces") bounces_ = whole(value, 1, static_cast<int>(kMaxBounces));
    else if (name == "samples") samples_ = whole(value, 0, static_cast<int>(kMaxPathSamples));
    else if (name == "samples_per_frame") samples_per_frame_ = whole(value, 1, static_cast<int>(kMaxSamplesPerFrame));
    else if (name == "seed") seed_ = whole(value, 0, 1 << 20);
    else if (name == "clamp") most_light_ = value > 0.0f ? value : 0.0f;
    else if (name == "rays") rays_ = whole(value, 0, kAllRays);
    else if (name == "sweep") sweep_ = whole(value, 0, 2);
    else if (name == "furnace") furnace_ = value != 0.0f;
    else if (name == "upscaler") upscaler_ = std::clamp(static_cast<int>(value), 0, 2);
    else if (name == "quality") quality_ = whole(value, 0, kUpscalerQualityCount - 1);
    else if (name == "scale") scale_ = std::clamp(value, 0.25f, 1.0f);
    else if (name == "mip_bias") mip_bias_ = std::clamp(value, -8.0f, 8.0f);
    else return set_realtime(name, value);
    return true;
}

// The settings of renderer 2.
bool ModelScene::set_realtime(std::string_view name, float value)
{
    const auto count = [&](int least, uint32_t most) { return static_cast<uint32_t>(whole(value, least, static_cast<int>(most))); };
    if (name == "rt_bounces") realtime_settings_.bounces = count(1, kMaxRealtimeBounces);
    else if (name == "rt_noise") realtime_settings_.noise = static_cast<NoisePattern>(count(0, 1));
    else if (name == "rt_sky_ray") realtime_settings_.sky_ray = value != 0.0f;
    else if (name == "rt_light_rays") realtime_settings_.light_rays = count(0, 2);
    else if (name == "rt_clamp") realtime_settings_.most_light = value > 0.0f ? value : 0.0f;
    else if (name == "rt_sum") add_up_ = value != 0.0f;
    else if (name == "denoise") denoise_ = value != 0.0f;
    else if (name == "denoise_steps") denoiser_settings_.stages = count(0, kAllDenoiseStages);
    else if (name == "denoise_frames") denoiser_settings_.most_frames = count(1, kMaxDenoiserFrames);
    else if (name == "denoise_passes") denoiser_settings_.passes = count(0, kMaxFilterPasses);
    else if (name == "denoise_difference") denoiser_settings_.difference = value;
    else if (name == "denoise_old_light") denoiser_settings_.old_light = value;
    else return false;
    return true;
}

void ModelScene::destroy(Gpu& gpu)
{
    dlss_.reset();   // before everything it was handed
    for (VkPipeline* pipeline : {&depth_, &opaque_, &masked_, &lighting_}) {
        if (*pipeline) vkDestroyPipeline(gpu.device, *pipeline, nullptr);
        *pipeline = VK_NULL_HANDLE;
    }
    for (VkPipelineLayout* layout : {&layout_, &lighting_layout_}) {
        if (*layout) vkDestroyPipelineLayout(gpu.device, *layout, nullptr);
        *layout = VK_NULL_HANDLE;
    }
    if (lighting_set_layout_) vkDestroyDescriptorSetLayout(gpu.device, lighting_set_layout_, nullptr);
    lighting_set_layout_ = VK_NULL_HANDLE;
    pathtracer_destroy(gpu, paths_);
    realtime_paths_destroy(gpu, realtime_);
    denoiser_destroy(gpu, denoiser_);
    tonemap_destroy(gpu, tonemap_);
    sky_motion_destroy(gpu, sky_motion_);
    taa_destroy(gpu, taa_);
    image_destroy(gpu, upscaled_);
    image_destroy(gpu, hdr_);
    gbuffer_destroy(gpu, gbuffer_);
    for (GpuBuffer& buffer : frame_data_) buffer_destroy(gpu, buffer);
    environment_destroy(gpu, environment_);
    buffer_destroy(gpu, triangles_);
    buffer_destroy(gpu, first_triangles_);
    data_.reset();
    accel_destroy(gpu, accel_);
    model_destroy(gpu, model_);
    image_destroy(gpu, white_);
    if (sampler_) vkDestroySampler(gpu.device, sampler_, nullptr);
    sampler_ = VK_NULL_HANDLE;
    texture_table_destroy(gpu, table_);
}

}   // namespace

std::unique_ptr<Scene> make_model_scene()
{
    return std::make_unique<ModelScene>();
}
