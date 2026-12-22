#include "scenes/model/model_scene.h"

#include "base/assets.h"
#include "base/frustum.h"
#include "base/log.h"
#include "base/model.h"
#include "base/pipeline.h"
#include "base/presenter.h"   // kFramesInFlight
#include "base/tonemap.h"
#include "base/vk_util.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <exception>
#include <vector>

namespace {

constexpr VkFormat kDepthFormat = VK_FORMAT_D32_SFLOAT;
constexpr const char* kDefaultModel = "models/test_scene.gltf";

// Must match FrameData in model.slang.
struct FrameData {
    glm::mat4 view_proj;
    glm::vec4 camera, to_sun, sun_light;
    glm::vec4 ray_right, ray_down, ray_forward;
    glm::uvec4 options;
};

// Must match Push in model.slang.
struct Push {
    VkDeviceAddress frame, vertices, instance, material;
};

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
    void draw_geometry(const SceneFrame& frame, VkDeviceAddress frame_data);

    Gpu* gpu_ = nullptr;
    TextureTable table_;
    GpuImage white_;
    VkSampler sampler_ = VK_NULL_HANDLE;
    Model model_;
    VkPipelineLayout layout_ = VK_NULL_HANDLE;
    VkPipeline opaque_ = VK_NULL_HANDLE, masked_ = VK_NULL_HANDLE, sky_ = VK_NULL_HANDLE;
    GpuBuffer frame_data_[kFramesInFlight];   // one per frame in flight
    GpuImage hdr_, depth_;
    Tonemap tonemap_;
    CameraPose start_;

    // Settings, by panel or --set.
    float exposure_ = 0.0f;
    int tonemapper_ = 0, view_ = 0;
    bool culling_ = true;
    uint32_t drawn_ = 0;   // objects drawn in the last frame
    float sun_azimuth_ = 47.49f, sun_elevation_ = 36.39f;   // towards (0.6, 0.6, 0.55)
    float sun_strength_ = 3.0f;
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
        texture_table_add(gpu, table_, white_.view, sampler_) != 0 || !model_upload(gpu, data, table_, model_)) {
        return false;
    }
    start_ = pose_for(file, model_.min, model_.max);

    for (GpuBuffer& buffer : frame_data_) {
        if (!buffer_create(gpu, sizeof(FrameData),
                           VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, true, buffer)) {
            return false;
        }
    }
    return tonemap_create(gpu, init.target_format, tonemap_) && create_pipelines(gpu);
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
        .color_format = kHdrFormat,
        .depth_format = kDepthFormat,
        .dynamic_culling = true,
        .layout = layout_,
    };
    if (!graphics_pipeline_create(gpu, desc, opaque_)) return false;
    desc.fragment_entry = "fs_masked";
    if (!graphics_pipeline_create(gpu, desc, masked_)) return false;
    desc.vertex_entry = "vs_sky";
    desc.fragment_entry = "fs_sky";
    return graphics_pipeline_create(gpu, desc, sky_);
}

bool ModelScene::resize(Gpu& gpu, VkExtent2D extent)
{
    image_destroy(gpu, hdr_);
    image_destroy(gpu, depth_);
    return image_create(gpu,
                        {.extent = extent,
                         .format = kHdrFormat,
                         .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT},
                        hdr_) &&
           image_create(gpu,
                        {.extent = extent,
                         .format = kDepthFormat,
                         .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                         .aspect = VK_IMAGE_ASPECT_DEPTH_BIT},
                        depth_);
}

void ModelScene::draw(const SceneFrame& frame)
{
    const float azimuth = glm::radians(sun_azimuth_), elevation = glm::radians(sun_elevation_);
    const glm::vec3 to_sun = {std::sin(azimuth) * std::cos(elevation), std::sin(elevation),
                              std::cos(azimuth) * std::cos(elevation)};
    // The camera's axes are the rows of the view matrix; the projection says
    // how far the image reaches along them.
    const glm::mat4 axes = glm::transpose(frame.view);
    const FrameData data = {
        .view_proj = frame.view_proj,
        .camera = glm::vec4(frame.camera_position, 1.0f),
        .to_sun = glm::vec4(to_sun, 0.0f),
        .sun_light = glm::vec4(glm::vec3(1.0f, 0.96f, 0.90f) * sun_strength_, 0.0f),
        .ray_right = glm::vec4(glm::vec3(axes[0]) / frame.proj[0][0], 0.0f),
        .ray_down = glm::vec4(glm::vec3(axes[1]) / frame.proj[1][1], 0.0f),   // proj[1][1] is negative: the Y flip
        .ray_forward = glm::vec4(-glm::vec3(axes[2]), 0.0f),
        .options = {static_cast<uint32_t>(view_), 0, 0, 0},
    };
    buffer_write(*gpu_, frame_data_[frame.slot], &data, sizeof(data));

    // book-begin: passes
    const VkPipelineStageFlags2 depth_stages =
        VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    image_barrier(frame.cmd, depth_.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                  depth_stages, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, depth_stages,
                  VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                  VK_IMAGE_ASPECT_DEPTH_BIT);
    // The previous frame's tone mapping must have finished reading.
    image_barrier(frame.cmd, hdr_.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                  VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                  VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);

    uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "geometry");
    draw_geometry(frame, buffer_address(*gpu_, frame_data_[frame.slot]));
    gpu_timer_end(frame.timers, frame.cmd, timer);

    image_barrier(frame.cmd, hdr_.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                  VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                  VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                  VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    timer = gpu_timer_begin(frame.timers, frame.cmd, "tonemap");
    tonemap_draw(tonemap_, frame.cmd, hdr_.view, frame.target, frame.extent, exposure_,
                 static_cast<ToneMapper>(tonemapper_));
    gpu_timer_end(frame.timers, frame.cmd, timer);
    // book-end: passes
}

void ModelScene::draw_geometry(const SceneFrame& frame, VkDeviceAddress frame_data)
{
    const VkRenderingAttachmentInfo color = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = hdr_.view,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,   // the sky fills what the model leaves open
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
    };
    const VkRenderingAttachmentInfo depth = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = depth_.view,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .clearValue = {.depthStencil = {.depth = 0.0f}},
    };
    const VkRenderingInfo rendering = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, frame.extent},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color,
        .pDepthAttachment = &depth,
    };
    vkCmdBeginRendering(frame.cmd, &rendering);
    set_viewport_scissor(frame.cmd, frame.extent);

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
    for (const ModelDraw& draw : model_.draws) {
        if (culling_ && !frustum_sees_box(frustum, draw.min, draw.max)) continue;
        ++drawn_;
        const VkPipeline pipeline = draw.masked ? masked_ : opaque_;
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
    }
    // book-end: draw-loop

    if (frame.index == 0) log_info("drawing {} of {} objects", drawn_, model_.draws.size());

    // Last, so that it is only shaded where nothing covers it.
    vkCmdBindPipeline(frame.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, sky_);
    vkCmdSetCullMode(frame.cmd, VK_CULL_MODE_NONE);
    vkCmdSetFrontFace(frame.cmd, VK_FRONT_FACE_COUNTER_CLOCKWISE);
    const Push push = {.frame = frame_data, .vertices = vertices, .instance = instances, .material = materials};
    vkCmdPushConstants(frame.cmd, layout_, stages, 0, sizeof(push), &push);
    vkCmdDraw(frame.cmd, 3, 1, 0, 0);
    vkCmdEndRendering(frame.cmd);
}

void ModelScene::ui()
{
    ImGui::Text("%u of %zu objects drawn", drawn_, model_.draws.size());
    ImGui::Checkbox("skip objects out of view", &culling_);
    ImGui::SliderFloat("exposure", &exposure_, -6.0f, 6.0f, "%.1f stops");
    ImGui::Combo("tone mapper", &tonemapper_, "neutral\0ACES\0none\0");
    ImGui::Combo("view", &view_, "lit\0base colour\0normals\0roughness\0metalness\0occlusion\0");
    ImGui::SliderFloat("sun azimuth", &sun_azimuth_, -180.0f, 180.0f, "%.0f deg");
    ImGui::SliderFloat("sun elevation", &sun_elevation_, 0.0f, 90.0f, "%.0f deg");
    ImGui::SliderFloat("sun strength", &sun_strength_, 0.0f, 20.0f, "%.1f");
}

bool ModelScene::set(std::string_view name, float value)
{
    if (name == "exposure") exposure_ = value;
    else if (name == "tonemapper") tonemapper_ = std::clamp(static_cast<int>(value), 0, 2);
    else if (name == "view") view_ = std::clamp(static_cast<int>(value), 0, 5);
    else if (name == "culling") culling_ = value != 0.0f;
    else if (name == "sun_azimuth") sun_azimuth_ = value;
    else if (name == "sun_elevation") sun_elevation_ = value;
    else if (name == "sun_strength") sun_strength_ = value;
    else return false;
    return true;
}

void ModelScene::destroy(Gpu& gpu)
{
    for (VkPipeline* pipeline : {&opaque_, &masked_, &sky_}) {
        if (*pipeline) vkDestroyPipeline(gpu.device, *pipeline, nullptr);
        *pipeline = VK_NULL_HANDLE;
    }
    if (layout_) vkDestroyPipelineLayout(gpu.device, layout_, nullptr);
    layout_ = VK_NULL_HANDLE;
    tonemap_destroy(gpu, tonemap_);
    image_destroy(gpu, hdr_);
    image_destroy(gpu, depth_);
    for (GpuBuffer& buffer : frame_data_) buffer_destroy(gpu, buffer);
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
