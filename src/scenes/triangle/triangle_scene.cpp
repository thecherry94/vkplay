#include "scenes/triangle/triangle_scene.h"

#include "base/log.h"
#include "base/pipeline.h"
#include "base/vk_util.h"

namespace {

// Linear; reads back as roughly (39, 39, 48) after sRGB encoding.
// check_triangle.cpp asserts this colour.
constexpr VkClearColorValue kClearColor = {{0.02f, 0.02f, 0.03f, 1.0f}};

class TriangleScene final : public Scene {
public:
    bool create(Gpu& gpu, const SceneInit& init) override;
    bool draw(const SceneFrame& frame) override;
    void destroy(Gpu& gpu) override;

private:
    VkPipelineLayout layout_ = VK_NULL_HANDLE;
    VkPipeline pipeline_ = VK_NULL_HANDLE;
};

bool TriangleScene::create(Gpu& gpu, const SceneInit& init)
{
    const VkPipelineLayoutCreateInfo layout_info = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    if (vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &layout_) != VK_SUCCESS) {
        log_error("cannot create the triangle pipeline layout");
        return false;
    }

    // book-begin: pipeline
    // No vertex buffer: the vertex shader generates the triangle. No culling:
    // with a single triangle there is no back to hide.
    return graphics_pipeline_create(gpu,
                                    {
                                        .shader_file = "triangle.spv",
                                        .color_format = init.target_format,
                                        .cull = VK_CULL_MODE_NONE,
                                        .layout = layout_,
                                    },
                                    pipeline_);
    // book-end: pipeline
}

// book-begin: draw
bool TriangleScene::draw(const SceneFrame& frame)
{
    const VkRenderingAttachmentInfo color = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = frame.target,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.color = kClearColor},
    };
    const VkRenderingInfo rendering = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, frame.extent},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color,
    };
    vkCmdBeginRendering(frame.cmd, &rendering);

    set_viewport_scissor(frame.cmd, frame.extent);
    vkCmdBindPipeline(frame.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_);
    vkCmdDraw(frame.cmd, 3, 1, 0, 0);

    vkCmdEndRendering(frame.cmd);
    return true;
}
// book-end: draw

void TriangleScene::destroy(Gpu& gpu)
{
    if (pipeline_) vkDestroyPipeline(gpu.device, pipeline_, nullptr);
    if (layout_) vkDestroyPipelineLayout(gpu.device, layout_, nullptr);
    pipeline_ = VK_NULL_HANDLE;
    layout_ = VK_NULL_HANDLE;
}

}   // namespace

std::unique_ptr<Scene> make_triangle_scene()
{
    return std::make_unique<TriangleScene>();
}
