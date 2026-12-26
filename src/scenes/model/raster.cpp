#include "scenes/model/raster.h"

#include "base/frustum.h"
#include "base/gbuffer.h"
#include "base/layouts.h"
#include "base/pipeline.h"

#include <algorithm>
#include <vector>

namespace {

// Must match Push in model.slang.
struct Push {
    VkDeviceAddress frame, vertices, instance, material, movement, own_way;
    uint32_t number, unused;
};

constexpr uint32_t kBreakDrawOrder = 170;   // a deliberate mistake: still parts with holes drawn after what moves

}   // namespace

bool raster_create(Gpu& gpu, VkDescriptorSetLayout textures, bool moves, bool bends, bool old, Raster& out)
{
    if (!pipeline_layout_create(gpu, {&textures, 1}, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(Push), out.layout)) return false;
    GraphicsPipelineDesc desc = {
        .shader_file = "model.spv",
        .color_formats = gbuffer_color_formats(moves),
        .depth_format = kGBufferDepthFormat,
        .written_colors = kGBufferStillColors,
        .fragment_constant = old ? 1u : 0u,
        .dynamic_culling = true,
        .layout = out.layout,
    };
    if (!graphics_pipeline_create(gpu, desc, out.opaque)) return false;
    desc.depth_only = true;
    if (!graphics_pipeline_create(gpu, desc, out.depth)) return false;
    desc.depth_only = false;
    desc.fragment_entry = "fs_masked";
    if (!graphics_pipeline_create(gpu, desc, out.masked)) return false;
    if (!moves) return true;
    // Objects that move leave one number more behind: how far they have come.
    desc.vertex_entry = "vs_moving";
    desc.fragment_entry = "fs_moving";
    desc.written_colors = UINT32_MAX;
    if (!graphics_pipeline_create(gpu, desc, out.moving_opaque)) return false;
    desc.fragment_entry = "fs_moving_masked";
    if (!graphics_pipeline_create(gpu, desc, out.moving_masked)) return false;
    if (!bends) return true;
    desc.vertex_entry = "vs_bent";
    if (!graphics_pipeline_create(gpu, desc, out.bent_masked)) return false;
    desc.fragment_entry = "fs_moving";
    return graphics_pipeline_create(gpu, desc, out.bent_opaque);
}

void raster_destroy(Gpu& gpu, Raster& raster)
{
    for (VkPipeline pipeline : {raster.depth, raster.opaque, raster.masked, raster.moving_opaque, raster.moving_masked, raster.bent_opaque, raster.bent_masked}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (raster.layout) vkDestroyPipelineLayout(gpu.device, raster.layout, nullptr);
    raster = {};
}

uint32_t raster_draw(const Raster& raster, VkCommandBuffer cmd, VkDeviceAddress frame, const glm::mat4& view_proj, const RasterScene& scene, const RasterChoice& choice)
{
    const Model& model = scene.model;
    const MovingScene& moving = scene.moving;
    // book-begin: draw-loop
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, raster.layout, 0, 1, &scene.textures, 0, nullptr);
    vkCmdBindIndexBuffer(cmd, model.indices.buffer, 0, VK_INDEX_TYPE_UINT32);
    const VkDeviceAddress vertices = model.vertices.address;
    const VkDeviceAddress instances = model.instances.address;
    const VkDeviceAddress materials = model.materials.address;
    const VkShaderStageFlags stages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    // How far things have come lies behind the instances, see moving.h.
    const VkDeviceAddress movement = instances + movement_offset(moving.first_instance + moving.instances.size());
    const uint32_t first_moving = moving.first_instance - moving.swaying;
    const auto is_moving = [&](const ModelDraw& draw) { return scene.moves && draw.instance >= first_moving; };
    const auto own_way = [&](const ModelDraw& draw) { return is_moving(draw) ? skinning_ways(scene.skinning, draw.instance - first_moving, scene.sway.turns) : 0; };
    const auto is_bent = [&](const ModelDraw& draw) { return own_way(draw) != 0; };

    const Frustum frustum = frustum_from(view_proj);
    VkPipeline bound = VK_NULL_HANDLE;
    const auto draw_one = [&](const ModelDraw& draw, VkPipeline pipeline) {
        if (pipeline != bound) vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        bound = pipeline;
        vkCmdSetCullMode(cmd, draw.double_sided ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT);
        vkCmdSetFrontFace(cmd, draw.mirrored ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE);
        const Push push = {
            .frame = frame,
            .vertices = vertices,
            .instance = instances + draw.instance * sizeof(GpuInstance),
            .material = materials + draw.material * sizeof(GpuMaterial),
            .movement = is_moving(draw) ? movement + (draw.instance - first_moving) * sizeof(GpuMovement) : 0,
            .own_way = own_way(draw),
            .number = draw.instance,
        };
        vkCmdPushConstants(cmd, raster.layout, stages, 0, sizeof(push), &push);
        vkCmdDrawIndexed(cmd, draw.index_count, 1, draw.first_index, 0, 0);
    };
    std::vector<const ModelDraw*> visible;
    for (const ModelDraw& draw : model.draws) {
        if (draw.pane && !choice.panes) continue;
        if (!draw.hidden && (!choice.culling || frustum_sees_box(frustum, draw.min, draw.max))) visible.push_back(&draw);
    }
    if (choice.mistake == kBreakDrawOrder) std::ranges::stable_partition(visible, [](const ModelDraw* d) { return !d->masked; });

    // Depth first: cheap, without any material. The second time round only
    // the nearest surface of each pixel passes the depth test, and textures
    // are read for nothing that is hidden. Parts with holes need their
    // texture to know where they are, so they come only once.
    if (choice.depth_first) {
        for (const ModelDraw* draw : visible) {
            if (!draw->masked) draw_one(*draw, raster.depth);
        }
    }
    for (const ModelDraw* draw : visible) {
        if (is_bent(*draw)) draw_one(*draw, draw->masked ? raster.bent_masked : raster.bent_opaque);
        else if (is_moving(*draw)) draw_one(*draw, draw->masked ? raster.moving_masked : raster.moving_opaque);
        else draw_one(*draw, draw->masked ? raster.masked : raster.opaque);
    }
    // book-end: draw-loop
    return static_cast<uint32_t>(visible.size());
}
