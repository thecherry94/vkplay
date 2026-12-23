#include "base/denoiser.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/log.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

static_assert(sizeof(DenoiseFrame) == 2 * sizeof(ViewRays) + 64);

// Must match Push in shaders/denoise.slang.
struct Push {
    VkDeviceAddress frame;
    int32_t spacing;
    uint32_t unused;
};

// Bindings as in shaders/denoise.slang.
constexpr uint32_t kMotion = 6, kNoisyDiffuse = 7, kNoisySpecular = 8, kNoisySun = 9, kGuide = 10, kInDiffuse = 11, kInSpecular = 12,
                   kInSpread = 13, kInQuick = 14, kPastGuide = 15, kPastDiffuse = 16, kPastSpecular = 17, kPastSpread = 18, kPastQuick = 19,
                   kOutGuide = 20, kOutDiffuse = 21, kOutSpecular = 22, kOutSpread = 23, kOutQuick = 24, kKeepDiffuse = 25,
                   kKeepSpecular = 26, kOutSun = 27, kMirrorPlace = 28, kMirrorNormals = 29, kPastMirrorPlace = 30, kPastMirrorNormals = 31,
                   kMoved = kInQuick, kMirrorCame = kInSpread;    // the first pass needs the one, all later ones the other
static_assert(kPastMirrorNormals < kMostPushDescriptors);

template <typename Use>
void for_each_image(Denoiser& d, Use use)
{
    for (Denoiser::Memory& m : d.memory) {
        for (GpuImage* image : {&m.guide, &m.diffuse, &m.specular, &m.spread, &m.quick}) use(*image);
    }
    for (GpuImage* image : {&d.diffuse[0], &d.diffuse[1], &d.specular[0], &d.specular[1], &d.sun_visibility}) use(*image);
}

}   // namespace

DenoiserSettings denoiser_settings_checked(DenoiserSettings s)
{
    const auto within = [](float x, float least, float most, float otherwise) { return std::isfinite(x) ? std::clamp(x, least, most) : otherwise; };
    s.stages &= kAllDenoiseStages;
    s.most_frames = std::clamp(s.most_frames, 1u, kMaxDenoiserFrames);
    s.passes = std::min(s.passes, kMaxFilterPasses);
    s.difference = within(s.difference, 0.0f, 100.0f, 2.0f);
    s.old_light = within(s.old_light, 0.1f, 100.0f, 3.0f);
    return s;
}

bool denoiser_create(Gpu& gpu, Denoiser& out)
{
    std::vector<VkDescriptorSetLayoutBinding> bindings;
    for (uint32_t i = kMotion; i <= kPastMirrorNormals; ++i) {
        bindings.push_back({
            .binding = i,
            .descriptorType = i >= kOutGuide && i <= kOutSun ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        });
    }
    // The G-buffer is always set 1; nothing is needed from set 0.
    const VkDescriptorSetLayoutCreateInfo empty = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    if (vkCreateDescriptorSetLayout(gpu.device, &empty, nullptr, &out.empty_layout) != VK_SUCCESS) {
        log_error("cannot create the denoiser's descriptor layout");
        return false;
    }
    if (!gbuffer_set_layout_create(gpu, out.set_layout, bindings) ||
        !pass_layout_create(gpu, out.empty_layout, out.set_layout, sizeof(Push), out.layout)) {
        return false;
    }
    for (GpuBuffer& buffer : out.frames) {
        if (!buffer_create(gpu, sizeof(DenoiseFrame), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, true, buffer)) {
            return false;
        }
    }
    return compute_pipeline_create(gpu, "denoise.spv", "cs_accumulate", out.layout, out.accumulate) &&
           compute_pipeline_create(gpu, "denoise.spv", "cs_repair", out.layout, out.repair) &&
           compute_pipeline_create(gpu, "denoise.spv", "cs_filter", out.layout, out.filter) &&
           compute_pipeline_create(gpu, "denoise.spv", "cs_sun", out.layout, out.sun);
}

bool denoiser_resize(Gpu& gpu, VkExtent2D extent, Denoiser& denoiser)
{
    bool ok = true;
    for_each_image(denoiser, [&](GpuImage& image) {
        image_destroy(gpu, image);
        const VkFormat format = &image == &denoiser.sun_visibility ? VK_FORMAT_R32_SFLOAT : VK_FORMAT_R16G16B16A16_SFLOAT;
        if (extent.width > 0) ok = ok && image_create(gpu, {.extent = extent, .format = format, .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT}, image);
    });
    denoiser.newest = 0;
    denoiser.past = {};
    return ok;
}

void denoiser_destroy(Gpu& gpu, Denoiser& denoiser)
{
    for (VkPipeline pipeline : {denoiser.accumulate, denoiser.repair, denoiser.filter, denoiser.sun}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (denoiser.layout) vkDestroyPipelineLayout(gpu.device, denoiser.layout, nullptr);
    for (VkDescriptorSetLayout set : {denoiser.set_layout, denoiser.empty_layout}) {
        if (set) vkDestroyDescriptorSetLayout(gpu.device, set, nullptr);
    }
    for (GpuBuffer& buffer : denoiser.frames) buffer_destroy(gpu, buffer);
    for_each_image(denoiser, [&](GpuImage& image) { image_destroy(gpu, image); });
    denoiser = {};
}

bool denoiser_remembers(const DenoiserPast& past, const DenoiserNow& now)
{
    return past.exists && !now.reset && now.frame == past.frame + 1 && now.mirrors == past.mirrors;
}

DenoiseFrame denoise_frame(const DenoiserSettings& s, const DenoiserPast& past, const DenoiserNow& now, bool things_move)
{
    const ViewRays& before = past.exists ? past.view : now.view;
    return {
        .view = now.view,
        .previous = before,
        .moved = glm::vec4(glm::vec3(now.view.camera) - glm::vec3(before.camera), things_move ? 1.0f : 0.0f),
        .jitter = {now.jitter, past.jitter},
        .options = {denoiser_remembers(past, now) ? 1u : 0u, s.most_frames, s.mistake, s.stages},
        .strength = {s.difference, s.old_light, now.sun_radius, now.mirrors ? 1.0f : now.panes ? 0.5f : 0.0f},
    };
}

// book-begin: denoise
FilteredLight denoise(Gpu& gpu, Denoiser& d, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers,
                      const DenoiserInputs& in, const DenoiserSettings& settings)
{
    const DenoiserSettings s = denoiser_settings_checked(settings);
    const VkExtent2D extent = d.sun_visibility.extent;
    const Denoiser::Memory &past = d.memory[d.newest], &now = d.memory[1 - d.newest];
    const DenoiseFrame data = denoise_frame(s, d.past, in.now, in.gbuffer->moved.image != VK_NULL_HANDLE);
    buffer_write(gpu, d.frames[slot], &data, sizeof(data));

    if (!d.past.exists) for_each_image(d, [&](const GpuImage& image) { image_to_general(cmd, image); });
    // The previous frame's passes must be done with the images written now.
    compute_barrier(cmd);

    gbuffer_push(cmd, d.layout, 1, *in.gbuffer, *in.hdr);
    const VkDescriptorImageInfo motion_info = {.imageView = in.gbuffer->motion.view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    // Something has to be bound; where nothing moves, nobody reads it.
    const VkDescriptorImageInfo moved_info = {.imageView = (in.gbuffer->moved.image ? in.gbuffer->moved : in.gbuffer->motion).view,
                                              .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet motion[2];
    for (uint32_t i = 0; i < 2; ++i) {
        motion[i] = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = i == 0 ? kMotion : kMoved, .descriptorCount = 1,
                     .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = i == 0 ? &motion_info : &moved_info};
    }
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, d.layout, 1, 2, motion);

    // One pass over the picture. Images bound for an earlier pass stay bound.
    const auto pass = [&](const char* name, VkPipeline pipeline, int32_t spacing, std::initializer_list<PassImage> images) {
        const uint32_t timer = gpu_timer_begin(timers, cmd, name);
        pass_images_push(cmd, d.layout, images);
        const Push push = {buffer_address(gpu, d.frames[slot]), spacing, 0};
        vkCmdPushConstants(cmd, d.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdDispatch(cmd, (extent.width + 7) / 8, (extent.height + 7) / 8, 1);
        compute_barrier(cmd);
        gpu_timer_end(timers, cmd, timer);
    };

    pass("history", d.accumulate, 0,
         {{kNoisyDiffuse, &in.signals->diffuse_light}, {kNoisySpecular, &in.signals->specular_light}, {kNoisySun, &in.signals->sun_visibility},
          {kPastGuide, &past.guide}, {kPastDiffuse, &past.diffuse}, {kPastSpecular, &past.specular}, {kPastSpread, &past.spread},
          {kPastQuick, &past.quick}, {kMirrorPlace, &in.signals->mirror_place}, {kMirrorNormals, &in.signals->mirror_normals},
          {kPastMirrorPlace, &in.signals->past_mirror_place}, {kPastMirrorNormals, &in.signals->past_mirror_normals},
          {kMirrorCame, in.signals->mirror_came.image ? &in.signals->mirror_came : &in.signals->mirror_place}, {kOutGuide, &now.guide, true}, {kOutDiffuse, &d.diffuse[0], true},
          {kOutSpecular, &d.specular[0], true}, {kOutSpread, &now.spread, true}, {kOutQuick, &now.quick, true}});
    pass("repair", d.repair, 0,
         {{kGuide, &now.guide}, {kInDiffuse, &d.diffuse[0]}, {kInSpecular, &d.specular[0]}, {kInSpread, &now.spread}, {kInQuick, &now.quick},
          {kKeepDiffuse, &now.diffuse, true}, {kKeepSpecular, &now.specular, true}, {kOutDiffuse, &d.diffuse[1], true},
          {kOutSpecular, &d.specular[1], true}});
    uint32_t newest = 1;
    if (s.stages & kFilterNeighbours) {
        const uint32_t timer = gpu_timer_begin(timers, cmd, "filter");
        for (uint32_t i = 0; i < s.passes; ++i, newest = 1 - newest) {
            pass(i == 0 ? "filter 1" : i == 1 ? "filter 2" : i == 2 ? "filter 4" : "filter wide", d.filter, 1 << i,
                 {{kInDiffuse, &d.diffuse[newest]}, {kInSpecular, &d.specular[newest]}, {kOutDiffuse, &d.diffuse[1 - newest], true},
                  {kOutSpecular, &d.specular[1 - newest], true}});
        }
        gpu_timer_end(timers, cmd, timer);
    }
    if (in.now.sun_radius > 0) pass("sun filter", d.sun, 0, {{kOutSun, &d.sun_visibility, true}});

    d.newest = 1 - d.newest;
    d.past = {true, in.now.frame, in.now.view, in.now.jitter, in.now.mirrors};
    return {&d.diffuse[newest], &d.specular[newest], in.now.sun_radius > 0 ? &d.sun_visibility : &in.signals->sun_visibility, &now.diffuse};
}
// book-end: denoise
