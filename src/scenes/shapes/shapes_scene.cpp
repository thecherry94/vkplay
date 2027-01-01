#include "scenes/shapes/shapes_scene.h"

#include "base/assets.h"
#include "base/buffer.h"
#include "base/image.h"
#include "base/log.h"
#include "base/mesh.h"
#include "base/pipeline.h"
#include "base/ui.h"
#include "base/ui_light.h"
#include "base/vk_util.h"
#include "scenes/shapes/sample_display.h"

#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

#include <cmath>

#include <vector>

namespace {

constexpr VkFormat kDepthFormat = VK_FORMAT_D32_SFLOAT;
constexpr VkClearColorValue kSky = {{0.25f, 0.45f, 0.80f, 1.0f}};   // linear

// Where things are. check_shapes.cpp asserts against these.
const glm::vec3 kCubePosition = {0.0f, 0.5f, 0.0f};
const glm::vec3 kSpherePosition = {0.6f, 0.5f, -1.0f};
const glm::vec3 kToSun = glm::normalize(glm::vec3(0.5f, 1.0f, 0.8f));
constexpr float kAmbient = 0.2f;
constexpr float kSunStrength = 0.8f;

// book-begin: frame-data
// Uniform data for one frame. Must match FrameData in shapes.slang.
struct FrameData {
    glm::mat4 view_proj;
    glm::vec4 sun_direction;
    glm::vec4 light;
};
// book-end: frame-data

struct Object {
    const Mesh* mesh = nullptr;
    const GpuImage* texture = nullptr;
    glm::mat4 model = glm::mat4(1.0f);
};

// 2 x 2 squares, light and dark grey.
std::vector<uint8_t> checker_pixels(uint32_t size)
{
    std::vector<uint8_t> pixels(static_cast<size_t>(size) * size * 4);
    const uint32_t half = size / 2;
    for (uint32_t y = 0; y < size; ++y) {
        for (uint32_t x = 0; x < size; ++x) {
            const uint8_t value = ((x / half + y / half) % 2 == 0) ? 200 : 80;
            uint8_t* p = &pixels[(static_cast<size_t>(y) * size + x) * 4];
            p[0] = p[1] = p[2] = value;
            p[3] = 255;
        }
    }
    return pixels;
}

class ShapesScene final : public Scene {
public:
    bool create(Gpu& gpu, const SceneInit& init) override;
    bool resize(Gpu& gpu, VkExtent2D extent) override;
    bool draw(const SceneFrame& frame) override;
    void ui() override;
    bool set(std::string_view name, float value) override;
    CameraPose start_pose() const override;
    void destroy(Gpu& gpu) override;

private:
    VkDescriptorSetLayout set_layout_ = VK_NULL_HANDLE;
    VkPipelineLayout layout_ = VK_NULL_HANDLE;
    VkPipeline pipeline_ = VK_NULL_HANDLE;
    VkSampler sampler_ = VK_NULL_HANDLE;

    Mesh ground_, cube_, sphere_;
    GpuImage checker_, grid_, red_;
    GpuImage depth_;
    GpuBuffer frame_data_[kFramesInFlight];   // one per frame in flight
    Gpu* gpu_ = nullptr;                      // for writing uniform data while drawing

    std::vector<Object> objects_;

    // What the panel can change. The sun's direction as two angles: azimuth
    // from +Z towards +X, elevation above the horizon.
    float sun_azimuth_ = glm::degrees(std::atan2(kToSun.x, kToSun.z));
    float sun_elevation_ = glm::degrees(std::asin(kToSun.y));
    bool show_normals_ = false;
    int display_ = 0;                         // a display over the picture, and its light (base/ui_light.h)
    UiLight light_;
};

bool ShapesScene::create(Gpu& gpu, const SceneInit& init)
{
    gpu_ = &gpu;

    // book-begin: layout
    // What the shaders expect to be bound: set 0 with the per-frame uniform
    // buffer and one texture, plus 64 bytes of push constants. The set is a
    // push descriptor set: its contents are written straight into the
    // command buffer when drawing, so there are no descriptor pools or sets
    // to allocate and keep alive.
    const VkDescriptorSetLayoutBinding bindings[] = {
        {
            .binding = 0,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
        },
        {
            .binding = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        },
    };
    const VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = 2,
        .pBindings = bindings,
    };
    if (vkCreateDescriptorSetLayout(gpu.device, &set_info, nullptr, &set_layout_) != VK_SUCCESS) {
        log_error("cannot create the shapes descriptor set layout");
        return false;
    }
    const VkPushConstantRange push_range = {
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
        .offset = 0,
        .size = sizeof(glm::mat4),
    };
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &set_layout_,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &push_range,
    };
    if (vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &layout_) != VK_SUCCESS) {
        log_error("cannot create the shapes pipeline layout");
        return false;
    }
    // book-end: layout

    if (!graphics_pipeline_create(gpu,
                                  {
                                      .shader_file = "shapes.spv",
                                      .vertex = mesh_vertex_layout(),
                                      .color_format = init.target_format,
                                      .depth_format = kDepthFormat,
                                      .layout = layout_,
                                  },
                                  pipeline_)) {
        return false;
    }

    // Meshes. The ground's texture repeats 10 times over 20 m and holds
    // 2 x 2 squares, so one square is one metre.
    if (!mesh_upload(gpu, mesh_plane(20.0f, 10.0f), ground_) || !mesh_upload(gpu, mesh_cube(1.0f), cube_) ||
        !mesh_upload(gpu, mesh_sphere(0.5f, 48, 24), sphere_)) {
        return false;
    }

    // Textures: one made in code, one from a file, one single pixel.
    const std::vector<uint8_t> checker = checker_pixels(128);
    const uint8_t red[4] = {220, 60, 40, 255};
    std::filesystem::path grid_file;
    if (!texture_create(gpu, checker.data(), 128, 128, checker_) ||
        !asset_path(init.assets, "textures/uv_grid.png", grid_file) || !texture_load(gpu, grid_file, grid_) ||
        !texture_create(gpu, red, 1, 1, red_) || !sampler_create(gpu, sampler_)) {
        return false;
    }

    for (GpuBuffer& buffer : frame_data_) {
        if (!buffer_create(gpu, sizeof(FrameData), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true, buffer)) return false;
    }

    objects_ = {
        {&ground_, &checker_, glm::mat4(1.0f)},
        {&cube_, &grid_, glm::translate(glm::mat4(1.0f), kCubePosition)},
        {&sphere_, &red_, glm::translate(glm::mat4(1.0f), kSpherePosition)},
    };
    return true;
}

// book-begin: depth-create
bool ShapesScene::resize(Gpu& gpu, VkExtent2D extent)
{
    // The depth buffer must have the size of the image drawn into.
    image_destroy(gpu, depth_);
    return image_create(gpu,
                        {
                            .extent = extent,
                            .format = kDepthFormat,
                            .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                            .aspect = VK_IMAGE_ASPECT_DEPTH_BIT,
                        },
                        depth_);
}
// book-end: depth-create

bool ShapesScene::draw(const SceneFrame& frame)
{
    // book-begin: frame-data-write
    // This frame's uniform data goes into this frame slot's buffer: the GPU
    // may still be reading the other slot's buffer for the previous frame.
    GpuBuffer& frame_buffer = frame_data_[frame.slot];
    const float azimuth = glm::radians(sun_azimuth_), elevation = glm::radians(sun_elevation_);
    const glm::vec3 to_sun = {std::sin(azimuth) * std::cos(elevation), std::sin(elevation),
                              std::cos(azimuth) * std::cos(elevation)};
    const FrameData data = {
        .view_proj = frame.view_proj,
        .sun_direction = glm::vec4(to_sun, 0.0f),
        .light = glm::vec4(kAmbient, kSunStrength, show_normals_ ? 1.0f : 0.0f, 0.0f),
    };
    buffer_write(*gpu_, frame_buffer, &data, sizeof(data));
    // book-end: frame-data-write

    // book-begin: depth-use
    // Last frame's depth values are not needed (UNDEFINED), but last frame's
    // writes to the image must have finished.
    const VkPipelineStageFlags2 depth_stages =
        VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    image_barrier(frame.cmd, depth_.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                  depth_stages, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, depth_stages,
                  VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                  VK_IMAGE_ASPECT_DEPTH_BIT);

    const VkRenderingAttachmentInfo color = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = frame.target,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.color = kSky},
    };
    // Reversed depth: 0 is infinitely far, so that is what "empty" means.
    // Nothing reads the depth buffer after the frame: no need to store it.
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
    // book-end: depth-use

    set_viewport_scissor(frame.cmd, frame.extent);
    vkCmdBindPipeline(frame.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_);

    // book-begin: draw-objects
    const VkDescriptorBufferInfo buffer_info = {.buffer = frame_buffer.buffer, .offset = 0, .range = sizeof(FrameData)};
    for (const Object& object : objects_) {
        const VkDescriptorImageInfo image_info = {
            .sampler = sampler_,
            .imageView = object.texture->view,
            .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        };
        const VkWriteDescriptorSet writes[] = {
            {
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                .dstBinding = 0,
                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                .pBufferInfo = &buffer_info,
            },
            {
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                .dstBinding = 1,
                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                .pImageInfo = &image_info,
            },
        };
        vkCmdPushDescriptorSet(frame.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout_, 0, 2, writes);
        vkCmdPushConstants(frame.cmd, layout_, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(glm::mat4), &object.model);
        mesh_draw(frame.cmd, *object.mesh);
    }
    // book-end: draw-objects

    vkCmdEndRendering(frame.cmd);
    return true;
}

void ShapesScene::ui()
{
    ImGui::SliderFloat("sun azimuth", &sun_azimuth_, -180.0f, 180.0f, "%.0f deg");
    ImGui::SliderFloat("sun elevation", &sun_elevation_, 0.0f, 90.0f, "%.0f deg");
    ImGui::Checkbox("show normals", &show_normals_);
    ImGui::Combo("a display", &display_, "none\0beside the picture\0over all of it\0");
    if (display_ == 0) return;
    ImGui::SliderFloat("its glow", &light_.glow, 0, 1);
    ImGui::Checkbox("the picture behind it", &light_.backdrop);
    ui_light_want(light_);
    const glm::vec2 size = ui_size();
    sample_display(*ImGui::GetBackgroundDrawList(), {size.x, size.y}, ui_backdrop(), display_ == 2);
}

bool ShapesScene::set(std::string_view name, float value)
{
    if (name == "display") display_ = value >= 2 ? 2 : value >= 1 ? 1 : 0;
    else if (name == "glow") light_.glow = value;
    else if (name == "backdrop") light_.backdrop = value != 0;
    else return false;
    return true;
}

CameraPose ShapesScene::start_pose() const
{
    // In front of the cube, a little above it, looking slightly down.
    // SHAPES_START_POSE in CMakeLists.txt must say the same.
    return {.position = {0.0f, 1.5f, 4.0f}, .yaw = 0.0f, .pitch = -12.0f, .fov_y = 60.0f};
}

void ShapesScene::destroy(Gpu& gpu)
{
    for (GpuBuffer& buffer : frame_data_) buffer_destroy(gpu, buffer);
    image_destroy(gpu, depth_);
    image_destroy(gpu, checker_);
    image_destroy(gpu, grid_);
    image_destroy(gpu, red_);
    mesh_destroy(gpu, ground_);
    mesh_destroy(gpu, cube_);
    mesh_destroy(gpu, sphere_);
    if (sampler_) vkDestroySampler(gpu.device, sampler_, nullptr);
    if (pipeline_) vkDestroyPipeline(gpu.device, pipeline_, nullptr);
    if (layout_) vkDestroyPipelineLayout(gpu.device, layout_, nullptr);
    if (set_layout_) vkDestroyDescriptorSetLayout(gpu.device, set_layout_, nullptr);
    sampler_ = VK_NULL_HANDLE;
    pipeline_ = VK_NULL_HANDLE;
    layout_ = VK_NULL_HANDLE;
    set_layout_ = VK_NULL_HANDLE;
    objects_.clear();
}

}   // namespace

std::unique_ptr<Scene> make_shapes_scene()
{
    return std::make_unique<ShapesScene>();
}
