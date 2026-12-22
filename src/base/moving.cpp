#include "base/moving.h"

#include "base/accel_plan.h"   // accel_usable
#include "base/log.h"

#include <cfloat>
#include <utility>

MovingScene moving_scene(ModelData& data, std::vector<GpuInstance> instances, const std::vector<ModelDraw>& draws)
{
    MovingScene scene;
    if (data.moving_instances == 0) return scene;
    scene.animation = std::move(data.animation);
    scene.first_instance = static_cast<uint32_t>(data.instances.size()) - data.moving_instances;
    for (const NodeData& node : data.nodes) {
        if (node.moving == kNoNode) continue;
        scene.objects.push_back({node.moving, node.first_instance - scene.first_instance, data.meshes[node.mesh].primitive_count});
        scene.worlds.push_back(node.world);
    }
    scene.shown.assign(scene.objects.size(), 1);
    for (size_t i = scene.first_instance; i < data.instances.size(); ++i) {
        const Primitive& p = data.primitives[data.instances[i].primitive];
        scene.parts.push_back({p.min, p.max});
    }
    for (size_t i = 0; i < draws.size(); ++i) {
        if (draws[i].instance >= scene.first_instance) scene.parts[draws[i].instance - scene.first_instance].draw = static_cast<uint32_t>(i);
    }
    scene.instances = std::move(instances);
    scene.movement.resize(scene.parts.size());
    return scene;
}

void moving_lamps(MovingScene& scene, const ModelData& data, const LightListData& list)
{
    std::vector<uint32_t> object_of(scene.parts.size());
    for (uint32_t i = 0; i < scene.objects.size(); ++i) {
        for (uint32_t k = 0; k < scene.objects[i].count; ++k) object_of[scene.objects[i].first + k] = i;
    }
    scene.lamps.clear();
    scene.lamp_shapes.clear();
    scene.first_lamp = static_cast<uint32_t>(list.lights.size());
    if (scene.objects.empty()) return;
    while (scene.first_lamp > 0 && list.lights[scene.first_lamp - 1].instance >= scene.first_instance) --scene.first_lamp;
    scene.lamps.assign(list.lights.begin() + scene.first_lamp, list.lights.end());
    for (const LightTriangle& l : scene.lamps) {
        const Primitive& p = data.primitives[data.instances[l.instance].primitive];
        const auto corner = [&](uint32_t k) { return data.vertices[p.first_vertex + data.indices[p.first_index + 3 * l.triangle + k]].position; };
        scene.lamp_shapes.push_back({corner(0), corner(1) - corner(0), corner(2) - corner(0),
                                     l.density * 0.5f * glm::length(glm::cross(l.edge1, l.edge2)), object_of[l.instance - scene.first_instance]});
    }
}

// book-begin: moving-lamps-step
void moving_lamps_step(MovingScene& scene)
{
    uint32_t object = kNoNode;
    glm::mat3 turn(1.0f);
    glm::vec3 place(0.0f);
    uint32_t mirrored = 0;
    for (size_t i = 0; i < scene.lamps.size(); ++i) {
        const MovingScene::LampShape& shape = scene.lamp_shapes[i];
        if (shape.object != object) {      // the triangles of one object follow each other
            object = shape.object;
            const glm::mat4& world = scene.worlds[object];
            turn = glm::mat3(world);
            place = glm::vec3(world[3]);
            mirrored = is_mirrored(world) ? kLightMirrored : 0u;
        }
        LightTriangle& l = scene.lamps[i];
        l.corner = turn * shape.corner + place;
        l.edge1 = turn * shape.edge1;
        l.edge2 = turn * shape.edge2;
        l.flags = (l.flags & ~uint32_t{kLightMirrored}) | mirrored;
        // The table chooses it as often as ever. If it has grown, that is
        // spread over more square metres. With 0 nobody takes it: it is not
        // there, or has no size.
        const float density = shape.chance / (0.5f * glm::length(glm::cross(l.edge1, l.edge2)));
        l.density = scene.shown[object] && density >= FLT_MIN && density <= FLT_MAX ? density : 0.0f;
    }
}
// book-end: moving-lamps-step

// book-begin: moving-step
void moving_step(MovingScene& scene, double time, bool cut, int mistake)
{
    animation_worlds(scene.animation, time, scene.poses, scene.nodes);
    const bool from_here = cut || !scene.started || mistake == kBreakNothingCame;
    bool changed = !scene.started;
    for (size_t i = 0; i < scene.objects.size(); ++i) {
        const MovingObject& object = scene.objects[i];
        const glm::mat4 before = scene.worlds[i], &now = scene.nodes[object.node];
        const uint8_t shown = accel_usable(now);
        changed = changed || shown != scene.shown[i] || (shown && now != before);
        scene.shown[i] = shown;
        // What is not shown keeps the last place that could be, so that no
        // useless number ever reaches the GPU.
        if (shown) scene.worlds[i] = now;

        const glm::mat4 rows = glm::transpose(scene.worlds[i]);
        const float times = mistake == kBreakCameTwice ? 2.0f : 1.0f;
        const glm::mat4 came = glm::transpose(from_here ? glm::mat4(0.0f) : (scene.worlds[i] - before) * times);
        const uint32_t mirrored = is_mirrored(scene.worlds[i]) ? kInstanceMirrored << 24 : 0u;
        for (uint32_t k = object.first; k < object.first + object.count; ++k) {
            GpuInstance& instance = scene.instances[k];
            for (int row = 0; row < 3; ++row) {
                instance.world[row] = rows[row];
                scene.movement[k].rows[row] = came[row];
            }
            instance.material_flags = (instance.material_flags & ~(kInstanceMirrored << 24)) | mirrored;
        }
    }
    if (mistake != kBreakMovingLamps) moving_lamps_step(scene);
    scene.started = true;
    if (changed) ++scene.version;
}
// book-end: moving-step

void moving_draws(const MovingScene& scene, std::vector<ModelDraw>& draws, int mistake)
{
    for (size_t i = 0; i < scene.objects.size(); ++i) {
        const MovingObject& object = scene.objects[i];
        const bool mirrored = is_mirrored(scene.worlds[i]);
        for (uint32_t k = object.first; k < object.first + object.count; ++k) {
            const MovingScene::Part& part = scene.parts[k];
            ModelDraw& draw = draws[part.draw];
            draw.mirrored = mirrored;
            draw.hidden = !scene.shown[i];
            if (mistake != kBreakOldBoxes) world_box(scene.worlds[i], part.min, part.max, draw.min, draw.max);
        }
    }
}

// ---- On the GPU --------------------------------------------------------------

namespace {

VkDeviceSize instance_bytes(const MovingScene& scene) { return scene.instances.size() * sizeof(GpuInstance); }
VkDeviceSize movement_bytes(const MovingScene& scene) { return scene.movement.size() * sizeof(GpuMovement); }
VkDeviceSize lamp_bytes(const MovingScene& scene) { return scene.lamps.size() * sizeof(LightTriangle); }

}   // namespace

bool moving_create(Gpu& gpu, const MovingScene& scene, const Model& model, MovingBuffers& out)
{
    const VkDeviceSize bytes = instance_bytes(scene) + movement_bytes(scene);
    if (scene.instances.size() != scene.movement.size() || scene.first_instance * sizeof(GpuInstance) + bytes > model.instances.size) {
        log_error("moving objects: the table of instances has no room for them");
        return false;
    }
    for (GpuBuffer& buffer : out.upload) {
        if (!buffer_create(gpu, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, buffer)) return false;
    }
    return true;
}

bool moving_lamps_create(Gpu& gpu, const MovingScene& scene, const LightList& lights, MovingBuffers& out)
{
    if (scene.lamps.empty()) return true;
    if (scene.first_lamp + scene.lamps.size() != lights.count || lights.count * sizeof(LightTriangle) > lights.lights.size) {
        log_error("moving objects: the list of lamps is not the one they belong to");
        return false;
    }
    for (GpuBuffer& buffer : out.lamps) {
        if (!buffer_create(gpu, lamp_bytes(scene), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, buffer)) return false;
    }
    log_info("{} of the glowing triangles can move", scene.lamps.size());
    return true;
}

void moving_destroy(Gpu& gpu, MovingBuffers& buffers)
{
    for (GpuBuffer& buffer : buffers.upload) buffer_destroy(gpu, buffer);
    for (GpuBuffer& buffer : buffers.lamps) buffer_destroy(gpu, buffer);
}

// book-begin: moving-upload
bool moving_upload(Gpu& gpu, MovingBuffers& buffers, VkCommandBuffer cmd, uint32_t slot, const MovingScene& scene, const Model& model,
                   const LightList& lights)
{
    GpuBuffer &upload = buffers.upload[slot], &lamps = buffers.lamps[slot];
    const bool with_lamps = lamps.buffer != VK_NULL_HANDLE;
    if (!buffer_write(gpu, upload, scene.instances.data(), instance_bytes(scene)) ||
        !buffer_write(gpu, upload, scene.movement.data(), movement_bytes(scene), instance_bytes(scene)) ||
        (with_lamps && !buffer_write(gpu, lamps, scene.lamps.data(), lamp_bytes(scene)))) {
        return false;
    }
    const auto barrier = [&](VkPipelineStageFlags2 from, VkAccessFlags2 written, VkPipelineStageFlags2 to, VkAccessFlags2 access) {
        const VkMemoryBarrier2 memory = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
            .srcStageMask = from,
            .srcAccessMask = written,
            .dstStageMask = to,
            .dstAccessMask = access,
        };
        const VkDependencyInfo info = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &memory};
        vkCmdPipelineBarrier2(cmd, &info);
    };
    // The previous frame may still be reading the tables. It keeps its own
    // numbers: only when its last ray is done are they overwritten.
    const VkPipelineStageFlags2 readers = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    barrier(readers, 0, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    const VkBufferCopy region = {.dstOffset = scene.first_instance * sizeof(GpuInstance), .size = upload.size};
    vkCmdCopyBuffer(cmd, upload.buffer, model.instances.buffer, 1, &region);
    if (with_lamps) {
        const VkBufferCopy last_part = {.dstOffset = scene.first_lamp * sizeof(LightTriangle), .size = lamps.size};
        vkCmdCopyBuffer(cmd, lamps.buffer, lights.lights.buffer, 1, &last_part);
    }
    barrier(VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, readers, VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
    return true;
}
// book-end: moving-upload
