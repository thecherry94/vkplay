#include "base/moving.h"

#include "base/accel_plan.h"   // accel_usable
#include "base/log.h"
#include "base/vk_util.h"

#include <cfloat>
#include <cstring>
#include <utility>

namespace {

// Whether any joint is elsewhere than before.
bool bend(MovingScene& scene, int mistake)
{
    bool changed = false;
    scene.joints_before = scene.joints;
    std::vector<JointMatrix> now;
    for (const MovingScene::Skin& skin : scene.skins) {
        now.clear();
        bool usable = true;
        for (size_t i = 0; i < skin.nodes.size(); ++i) {
            now.push_back(joint_matrix(scene.nodes[skin.nodes[i]], mistake == kBreakNoInverse ? glm::mat4(1.0f) : skin.inverse_bind[i]));
            usable = usable && joint_usable(now.back());
        }
        // Keeps its last pose, so that no useless number ever reaches the GPU:
        // a vertex that is nowhere would make a triangle vanish from a
        // structure that is only refitted, which Vulkan forbids.
        if (!usable) continue;
        JointMatrix* to = scene.joints.data() + skin.first_joint;
        changed = changed || std::memcmp(to, now.data(), now.size() * sizeof(JointMatrix)) != 0;
        std::copy(now.begin(), now.end(), to);
    }
    return changed;
}

}   // namespace

MovingScene moving_scene(ModelData& data, std::vector<GpuInstance> instances, const std::vector<ModelDraw>& draws)
{
    MovingScene scene;
    scene.first_instance = static_cast<uint32_t>(data.instances.size()) - data.moving_instances;
    scene.swaying = data.swaying_instances;
    if (data.moving_instances == 0) return scene;
    scene.glances = glances_find(data);
    scene.animation = std::move(data.animation);
    if (data.travelling_instances > 0) scene.first_traveller = static_cast<uint32_t>(data.instances.size()) - data.travelling_instances;
    for (const NodeData& node : data.nodes) {
        if (node.moving == kNoNode) continue;
        if (node.reserved) {
            if (scene.by_hand.empty()) scene.first_by_hand = static_cast<uint32_t>(scene.objects.size());
            scene.by_hand.emplace_back();
        }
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
    for (const SkinData& skin : data.skins) {
        scene.skins.push_back({skin.joints, skin.inverse_bind, static_cast<uint32_t>(scene.joints.size())});
        scene.joints.resize(scene.joints.size() + skin.joints.size());
    }
    if (!data.skinned.empty()) scene.first_deformed = static_cast<uint32_t>(scene.parts.size() - data.skinned.size());
    // Where in `used` a joint's box is. Only what a part's vertices name is
    // looked at and cleared again: a skin may have thousands of joints.
    std::vector<uint32_t> box_of(scene.joints.size(), UINT32_MAX);
    for (const SkinnedPart& part : data.skinned) {
        std::vector<MovingScene::JointBox> used;
        const uint32_t first_joint = scene.skins[part.skin].first_joint;
        for (uint32_t v = 0; v < data.primitives[part.primitive].vertex_count; ++v) {
            const SkinWeights& w = data.weights[part.first_rest + v];
            for (int k = 0; k < 4; ++k) {
                if (w.weights[k] == 0) continue;
                uint32_t& number = box_of[first_joint + w.joints[k]];
                if (number == UINT32_MAX) {
                    number = static_cast<uint32_t>(used.size());
                    used.push_back({first_joint + w.joints[k], glm::vec3(1e30f), glm::vec3(-1e30f)});
                }
                MovingScene::JointBox& box = used[number];
                box.min = glm::min(box.min, data.rest[part.first_rest + v].position);
                box.max = glm::max(box.max, data.rest[part.first_rest + v].position);
            }
        }
        for (const MovingScene::JointBox& box : used) box_of[box.joint] = UINT32_MAX;
        scene.boxes.push_back(std::move(used));
    }
    // From the start they are matrices, whatever the first keys may be.
    if (!scene.skins.empty()) {
        animation_worlds(scene.animation, 0.0, scene.poses, scene.nodes);
        bend(scene, 0);
    }
    while (scene.first_bent < scene.objects.size() && scene.objects[scene.first_bent].first < scene.first_deformed) ++scene.first_bent;
    scene.bending.assign(scene.objects.size() - scene.first_bent, Bending::Follows);
    scene.lies.resize(scene.bending.size());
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
    // Down to the flames, which stand first and belong to no instance.
    while (scene.first_lamp > list.unseen && list.lights[scene.first_lamp - 1].instance >= scene.first_instance) --scene.first_lamp;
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
void moving_step(MovingScene& scene, double time, bool cut, int mistake, const std::function<glm::mat4(const glm::mat4&)>& afloat, const Visitor& visitor)
{
    const People* people = visitor.makes_way ? scene.animation.people.get() : nullptr;
    if (people) {
        if (scene.going.each.empty()) scene.going = going_round(*people);
        glm::vec3 below(0);
        going_round_step(scene.going, *people, time, visitor_below(*people, visitor.eyes, below) ? &below : nullptr, static_cast<uint32_t>(mistake));
    }
    animation_worlds(scene.animation, time, scene.poses, scene.nodes, people ? &scene.going.each : nullptr);
    if (visitor.looked_at) glances_step(scene.glances, time, visitor.eyes, scene.nodes, static_cast<uint32_t>(mistake));
    const bool from_here = cut || !scene.started || mistake == kBreakNothingCame;
    bool changed = !scene.started;
    for (size_t i = 0; i < scene.objects.size(); ++i) {
        const MovingObject& object = scene.objects[i];
        MovingScene::ByHand* hand = i - scene.first_by_hand < scene.by_hand.size() ? &scene.by_hand[i - scene.first_by_hand] : nullptr;
        const glm::mat4 now = hand ? hand->world : afloat ? afloat(scene.nodes[object.node]) : scene.nodes[object.node];
        const glm::mat4 before = hand && std::exchange(hand->fresh, false) ? now : scene.worlds[i];
        const uint8_t shown = accel_usable(now) && (!hand || hand->there);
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
    if (bend(scene, mistake)) {
        ++scene.bent;
        changed = true;
    }
    if (mistake != kBreakMovingLamps) moving_lamps_step(scene);
    scene.started = true;
    if (changed) ++scene.version;
}
// book-end: moving-step

// book-begin: deformed-box
void deformed_box(const MovingScene& scene, uint32_t part, glm::vec3& min, glm::vec3& max)
{
    min = glm::vec3(1e30f);
    max = glm::vec3(-1e30f);
    for (const MovingScene::JointBox& box : scene.boxes[part]) {
        glm::mat4 rows(1.0f);
        for (int row = 0; row < 3; ++row) rows[row] = scene.joints[box.joint].rows[row];
        glm::vec3 low, high;
        world_box(glm::transpose(rows), box.min, box.max, low, high);
        min = glm::min(min, low);
        max = glm::max(max, high);
    }
    // Weights are rounded to 1/65535, and so is the place between the joints.
    const glm::vec3 margin = (max - min) * 1e-4f + 1e-5f;
    min -= margin;
    max += margin;
}
// book-end: deformed-box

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
            if (k >= scene.first_deformed) {
                if (mistake != kBreakBoxesAtRest) deformed_box(scene, k - scene.first_deformed, draw.min, draw.max);
            } else if (mistake != kBreakOldBoxes) {
                world_box(scene.worlds[i], part.min, part.max, draw.min, draw.max);
            }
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
    if (scene.instances.empty()) return true;
    if (scene.instances.size() != scene.movement.size() || scene.first_instance * sizeof(GpuInstance) + scene.swaying * sizeof(GpuMovement) + bytes > model.instances.size) {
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
    buffers.instances.clear(), buffers.movement.clear();
}

// book-begin: moving-upload
bool moving_upload(Gpu& gpu, MovingBuffers& buffers, VkCommandBuffer cmd, uint32_t slot, const MovingScene& scene, const Model& model,
                   const LightList& lights)
{
    if (scene.instances.empty()) return true;
    GpuBuffer &upload = buffers.upload[slot], &lamps = buffers.lamps[slot];
    const bool with_lamps = lamps.buffer != VK_NULL_HANDLE;
    // Most places are empty most of the time, and what stands in them does not change: in a game in space 14,000 of them took 0.2 ms in every frame.
    const VkDeviceSize all = scene.first_instance + scene.instances.size();
    constexpr uint32_t kAllAgain = 256;
    if (++buffers.since_all >= kAllAgain) buffers.since_all = 0, buffers.instances.clear(), buffers.movement.clear();
    std::vector<VkBufferCopy> regions;
    const auto send = [&](const auto& now, auto& has, VkDeviceSize from, VkDeviceSize to) {
        using Entry = typename std::remove_cvref_t<decltype(now)>::value_type;
        for (const Run& run : changed_runs(std::span<const Entry>(now), has)) {
            const VkDeviceSize at = run.first * sizeof(Entry), bytes = run.count * sizeof(Entry);
            if (!buffer_write(gpu, upload, now.data() + run.first, bytes, from + at)) return false;
            regions.push_back({.srcOffset = from + at, .dstOffset = to + at, .size = bytes});
        }
        return true;
    };
    if (!send(scene.instances, buffers.instances, 0, scene.first_instance * sizeof(GpuInstance)) ||
        !send(scene.movement, buffers.movement, instance_bytes(scene), movement_offset(all) + scene.swaying * sizeof(GpuMovement)) ||
        (with_lamps && !buffer_write(gpu, lamps, scene.lamps.data(), lamp_bytes(scene)))) {
        buffers.instances.clear(), buffers.movement.clear();            // nothing of this frame gets to the card, so the next one sends all of it
        return false;
    }
    // The previous frame may still be reading the tables. It keeps its own
    // numbers: only when its last ray is done are they overwritten.
    const VkPipelineStageFlags2 readers = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    memory_barrier(cmd, readers, 0, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    if (!regions.empty()) vkCmdCopyBuffer(cmd, upload.buffer, model.instances.buffer, static_cast<uint32_t>(regions.size()), regions.data());
    if (with_lamps) {
        const VkBufferCopy last_part = {.dstOffset = scene.first_lamp * sizeof(LightTriangle), .size = lamps.size};
        vkCmdCopyBuffer(cmd, lamps.buffer, lights.lights.buffer, 1, &last_part);
    }
    memory_barrier(cmd, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, readers, VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
    return true;
}
// book-end: moving-upload
