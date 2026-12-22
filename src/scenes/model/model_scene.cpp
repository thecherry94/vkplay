#include "scenes/model/model_scene.h"

#include "base/accel.h"
#include "base/assets.h"
#include "base/compute.h"
#include "base/frustum.h"
#include "base/gbuffer.h"
#include "base/log.h"
#include "base/model.h"
#include "base/motion.h"
#include "base/pipeline.h"
#include "base/presenter.h"   // kFramesInFlight
#include "base/taa.h"
#include "base/tonemap.h"
#include "base/vk_util.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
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

class ModelScene final : public Scene {
public:
    bool create(Gpu& gpu, const SceneInit& init) override;
    bool resize(Gpu& gpu, VkExtent2D extent) override;
    void draw(const SceneFrame& frame) override;
    void ui() override;
    bool set(std::string_view name, float value) override;
    CameraPose start_pose() const override { return start_; }
    void destroy(Gpu& gpu) override;

private:
    bool create_all(Gpu& gpu, const SceneInit& init);
    bool create_pipelines(Gpu& gpu);
    bool create_lighting(Gpu& gpu);
    void draw_geometry(const SceneFrame& frame, VkDeviceAddress frame_data);
    void light(const SceneFrame& frame, VkDeviceAddress frame_data);

    // Upscaling: everything up to the light is drawn at `render_size()`, tone
    // mapping happens at the size of the output.
    UpscalerKind upscaler() const;
    VkExtent2D render_size() const;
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
    VkPipelineLayout layout_ = VK_NULL_HANDLE;
    VkPipeline depth_ = VK_NULL_HANDLE, opaque_ = VK_NULL_HANDLE, masked_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout lighting_set_layout_ = VK_NULL_HANDLE;
    VkPipelineLayout lighting_layout_ = VK_NULL_HANDLE;
    VkPipeline lighting_ = VK_NULL_HANDLE;
    GpuBuffer frame_data_[kFramesInFlight];   // one per frame in flight
    GBuffer gbuffer_;
    GpuImage hdr_;
    Tonemap tonemap_;
    CameraPose start_;
    SkyMotion sky_motion_;
    Taa taa_;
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
    uint32_t drawn_ = 0;   // objects drawn in the last frame
    float sun_azimuth_ = 47.49f, sun_elevation_ = 36.39f;   // towards (0.6, 0.6, 0.55)
    float sun_strength_ = 3.0f;
    float sun_size_ = 0.0f;     // apparent diameter in degrees; the real one is 0.53
    int shadow_rays_ = 1;       // per pixel; more only matter for a sun with a size
    int break_ = 0;             // a deliberate mistake, see lighting.slang
    int upscaler_ = 0;          // UpscalerKind
    float scale_ = 1.0f;        // render size / output size, while there is an upscaler
    float mip_bias_ = 0.0f;     // on top of what the scale asks for
};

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
    ModelData data;
    if (!model_load(file, data)) return false;

    // Entry 0 is white: a material without a texture multiplies by 1.
    const uint8_t white[4] = {255, 255, 255, 255};
    if (!texture_table_create(gpu, table_) || !sampler_create(gpu, sampler_) ||
        !texture_create(gpu, white, 1, 1, white_, false) ||
        texture_table_add(gpu, table_, white_.view, sampler_) != 0 || !model_upload(gpu, data, table_, model_) ||
        !accel_build(gpu, data, model_, accel_)) {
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
           taa_create(gpu, taa_) && create_pipelines(gpu) && create_lighting(gpu);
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
    if (!graphics_pipeline_create(gpu, desc, depth_)) return false;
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
    output_size_ = output;
    since_cut_ = 0;
    const VkExtent2D extent = render_size();
    image_destroy(gpu, hdr_);
    image_destroy(gpu, upscaled_);
    gbuffer_destroy(gpu, gbuffer_);
    if (upscaler() != UpscalerKind::None &&
        (!image_create(gpu,
                       {.extent = output,
                        .format = kHdrFormat,
                        .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT},
                       upscaled_) ||
         !taa_resize(gpu, extent, output, taa_))) {
        return false;
    }
    return image_create(gpu,
                        {.extent = extent,
                         .format = kHdrFormat,
                         .usage = kGBufferHdrUsage | VK_IMAGE_USAGE_SAMPLED_BIT},
                        hdr_) &&
           gbuffer_create(gpu, extent, gbuffer_);
}

// ---- Upscaling ---------------------------------------------------------------
// Deliberate mistakes (--set break=N) made here; the others are in
// shaders/taa_core.slang and lighting.slang.
constexpr int kBreakJitterInMotion = 41, kBreakIgnoreCut = 43, kBreakRaysNotJittered = 46, kBreakNoMipBias = 47;

UpscalerKind ModelScene::upscaler() const
{
    // DLSS is not part of this build yet; our own takes its place.
    return upscaler_ == 0 ? UpscalerKind::None : UpscalerKind::Taa;
}

VkExtent2D ModelScene::render_size() const
{
    if (upscaler() == UpscalerKind::None) return output_size_;
    const auto scaled = [&](uint32_t n) { return std::max(static_cast<uint32_t>(std::lround(static_cast<float>(n) * scale_)), 1u); };
    return {scaled(output_size_.width), scaled(output_size_.height)};
}

// Settings change while frames are being drawn; the images follow here.
bool ModelScene::prepare_upscaling(const SceneFrame& output)
{
    const VkExtent2D size = render_size();
    const bool wanted = upscaler() != UpscalerKind::None, there = upscaled_.image != VK_NULL_HANDLE;
    if (wanted != there || size.width != hdr_.extent.width || size.height != hdr_.extent.height) {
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
    if (upscaler() == UpscalerKind::None) return frame;
    frame.extent = render_size();
    jitter_ = jitter_at(since_cut_, static_cast<float>(frame.extent.width) / static_cast<float>(output.extent.width));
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
    const float bias = break_ == kBreakNoMipBias ? 0.0f : upscaling_mip_bias(frame.extent.width, output_size_.width);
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
        .exposure = std::exp2(exposure_),
        .reset = since_cut_ == 0 && break_ != kBreakIgnoreCut,
        .dt = frame.dt,
    };
    taa_.mistake = static_cast<uint32_t>(break_);
    taa_evaluate(taa_, inputs, depth_terms_);
    gpu_timer_end(frame.timers, frame.cmd, timer);
    image_barrier(frame.cmd, upscaled_.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, compute,
                  VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                  VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    ++since_cut_;
    return upscaled_;
}

void ModelScene::draw(const SceneFrame& output)
{
    if (!prepare_upscaling(output)) return;
    const SceneFrame frame = at_render_size(output);
    const float azimuth = glm::radians(sun_azimuth_), elevation = glm::radians(sun_elevation_);
    const glm::vec3 to_sun = {std::sin(azimuth) * std::cos(elevation), std::sin(elevation),
                              std::cos(azimuth) * std::cos(elevation)};
    FrameData data = {
        .view_proj = frame.view_proj,
        .view = view_rays(frame.view, frame.proj, frame.camera_position, frame.extent),
        .to_sun = glm::vec4(to_sun, std::tan(glm::radians(sun_size_) * 0.5f)),
        .sun_light = glm::vec4(glm::vec3(1.0f, 0.96f, 0.90f) * sun_strength_, 0.0f),
        .options = {static_cast<uint32_t>(view_), rays_per_pixel(sun_size_, shadow_rays_, frame.extent),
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

    timer = gpu_timer_begin(frame.timers, frame.cmd, "lighting");
    light(frame, frame_data);
    gpu_timer_end(frame.timers, frame.cmd, timer);

    const GpuImage* lit = &hdr_;
    if (upscaler() == UpscalerKind::None) {
        image_barrier(frame.cmd, hdr_.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                      VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                      VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    } else {
        lit = &upscale(frame);
    }
    timer = gpu_timer_begin(frame.timers, frame.cmd, "tonemap");
    tonemap_draw(tonemap_, frame.cmd, lit->view, output.target, output.extent, exposure_,
                 static_cast<ToneMapper>(tonemapper_));
    gpu_timer_end(frame.timers, frame.cmd, timer);
    // book-end: passes
}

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
            .vertices = vertices + draw.first_vertex * sizeof(ModelVertex),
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
    ImGui::Text("%u of %zu objects drawn", drawn_, model_.draws.size());
    ImGui::Checkbox("skip objects out of view", &culling_);
    ImGui::Checkbox("draw depth first", &depth_first_);
    ImGui::SliderFloat("exposure", &exposure_, -6.0f, 6.0f, "%.1f stops", ImGuiSliderFlags_AlwaysClamp);
    ImGui::Combo("tone mapper", &tonemapper_, "neutral\0ACES\0none\0");
    ImGui::Combo("view", &view_, "lit\0base colour\0normals\0roughness\0metalness\0occlusion\0geometric normals\0sun visibility\0rays against raster\0");
    ImGui::Combo("upscaler", &upscaler_, "none\0our own\0DLSS\0");
    if (upscaler_ != 0) {
        ImGui::SliderFloat("render scale", &scale_, 0.5f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::Text("rendered at %u x %u", render_size().width, render_size().height);
    }
    ImGui::SliderFloat("sun azimuth", &sun_azimuth_, -180.0f, 180.0f, "%.0f deg", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("sun elevation", &sun_elevation_, 0.0f, 90.0f, "%.0f deg", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("sun strength", &sun_strength_, 0.0f, 20.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("sun size", &sun_size_, 0.0f, 5.0f, "%.2f deg", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderInt("shadow rays", &shadow_rays_, 1, kMaxShadowRays, "%d", ImGuiSliderFlags_AlwaysClamp);
}

bool ModelScene::set(std::string_view name, float value)
{
    if (name == "exposure") exposure_ = value;
    else if (name == "tonemapper") tonemapper_ = std::clamp(static_cast<int>(value), 0, 2);
    else if (name == "view") view_ = std::clamp(static_cast<int>(value), 0, 8);
    else if (name == "culling") culling_ = value != 0.0f;
    else if (name == "depth_first") depth_first_ = value != 0.0f;
    else if (name == "sun_azimuth") sun_azimuth_ = value;
    else if (name == "sun_elevation") sun_elevation_ = value;
    else if (name == "sun_strength") sun_strength_ = value;
    else if (name == "sun_size") sun_size_ = std::clamp(value, 0.0f, 90.0f);
    else if (name == "shadow_rays") shadow_rays_ = std::clamp(static_cast<int>(value), 1, kMaxShadowRays);
    else if (name == "upscaler") upscaler_ = std::clamp(static_cast<int>(value), 0, 2);
    else if (name == "scale") scale_ = std::clamp(value, 0.25f, 1.0f);
    else if (name == "mip_bias") mip_bias_ = std::clamp(value, -8.0f, 8.0f);
    else if (name == "break") break_ = std::max(static_cast<int>(value), 0);
    else return false;
    return true;
}

void ModelScene::destroy(Gpu& gpu)
{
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
    tonemap_destroy(gpu, tonemap_);
    sky_motion_destroy(gpu, sky_motion_);
    taa_destroy(gpu, taa_);
    image_destroy(gpu, upscaled_);
    image_destroy(gpu, hdr_);
    gbuffer_destroy(gpu, gbuffer_);
    for (GpuBuffer& buffer : frame_data_) buffer_destroy(gpu, buffer);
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
