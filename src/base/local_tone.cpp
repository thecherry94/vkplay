#include "base/local_tone.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/layouts.h"
#include "base/vk_util.h"

#include <algorithm>
#include <cmath>
#include <iterator>

static_assert(sizeof(LocalTonePush) == 56);

namespace {

constexpr uint32_t kAutomatic = 1, kFinest = 2, kCoarsest = 4, kGlowAdded = 8, kWhite = 16;     // local_tone.slang

// The entries of the set there, in their order.
constexpr VkDescriptorType kEntries[] = {
    VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,                                      // here
    VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,    // the next smaller one
    VK_DESCRIPTOR_TYPE_SAMPLER,
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,                                      // to: eight numbers a pixel,
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,                                      // one, two
};
constexpr uint32_t kHereA = 0, kHereB = 1, kSmallerA = 2, kSmallerB = 3, kSmallerDone = 4, kSampler = 5, kToA = 6, kToB = 7, kToOne = 8, kToTwo = 9;

glm::vec2 as_floats(VkExtent2D size) { return {static_cast<float>(size.width), static_cast<float>(size.height)}; }

}   // namespace

float local_tone_checked(float strength)
{
    return strength > 0.0f ? std::min(strength, kMostLocalTone) : 0.0f;     // NaN becomes 0
}

// ---- How strongly --------------------------------------------------------------

namespace {
float smooth(float x, float from, float to)
{
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
}   // namespace

// book-begin: by-the-sun
// Sky and land are furthest apart in brightness while the sun is low or just gone: it lights the one and hardly the other. High up it lights both,
// and what is bright there is the sunshine itself, which nobody wants to lose. By night there is no bright sky, only lamps, and they are to be bright.
constexpr float kNight = -9.0f, kDusk = -3.0f, kLowSun = 12.0f, kHighSun = 40.0f;     // degrees
constexpr float kByDay = 0.4f;

float local_tone_share(float sun_height)
{
    return smooth(sun_height, kNight, kDusk) * (1.0f - (1.0f - kByDay) * smooth(sun_height, kLowSun, kHighSun));
}
// book-end: by-the-sun

// Our two night skies have 2^-5.9 and 2^-5.1, two photographs of days 2^-0.5 and 2^-0.2.
float sun_height_for(float brightness)
{
    constexpr float kDark = -4.0f, kBright = -1.0f;
    return kNight + (kHighSun - kNight) * std::clamp((brightness - kDark) / (kBright - kDark), 0.0f, 1.0f);
}

// ---- The plan ----------------------------------------------------------------

// book-begin: plan
// Rounded up: at an odd size the last pixel lies half outside the picture. The last image is about 8 to 12 pixels high,
// whatever the size, so that an area is an area on every display.
std::vector<VkExtent2D> local_tone_sizes(VkExtent2D output)
{
    std::vector<VkExtent2D> sizes;
    if (output.width == 0 || output.height == 0) return sizes;
    VkExtent2D size = {(output.width + 3) / 4, (output.height + 3) / 4};
    const double halvings = std::round(std::log2(static_cast<double>(std::min(size.width, size.height)))) - 3;
    const uint32_t count = static_cast<uint32_t>(std::clamp(halvings, 1.0, static_cast<double>(kMaxToneLevels - 1))) + 1;
    sizes.push_back(size);
    while (sizes.size() < count) {
        size = {(size.width + 1) / 2, (size.height + 1) / 2};
        sizes.push_back(size);
    }
    return sizes;
}

std::vector<LocalTonePass> local_tone_passes(VkExtent2D output, const LocalToneSettings& settings, const LocalToneLight& light, VkExtent2D glow)
{
    const std::vector<VkExtent2D> sizes = local_tone_sizes(output);
    std::vector<LocalTonePass> passes;
    if (sizes.empty()) return passes;
    const uint32_t automatic = light.automatic ? kAutomatic : 0u, last = static_cast<uint32_t>(sizes.size()) - 1;
    const auto pass = [&](ToneStep step, uint32_t level, VkExtent2D read, VkExtent2D written, uint32_t options) {
        passes.push_back({step, level,
                          {
                              .eye = light.eye,
                              .from_size = as_floats(read),
                              .glow_size = as_floats(glow),
                              .to_size = {written.width, written.height},
                              .stops = light.stops,
                              .strength = local_tone_checked(settings.strength),
                              .glow_share = light.glow_share,
                              .options = automatic | options,
                              .mistake = settings.mistake,
                              .unused = 0,
                          }});
    };
    pass(ToneStep::Measure, 0, output, sizes[0], (light.glow_added ? kGlowAdded : 0u) | (light.white ? kWhite : 0u));
    for (uint32_t i = 0; i < last; ++i) pass(ToneStep::Shrink, i, sizes[i], sizes[i + 1], i == 0 ? kFinest : 0u);
    for (uint32_t i = last; i-- > 0;) pass(ToneStep::Grow, i, sizes[i + 1], sizes[i], (i == 0 ? kFinest : 0u) | (i + 1 == last ? kCoarsest : 0u));
    pass(ToneStep::Fit, 0, sizes[0], sizes[0], 0);
    return passes;
}
// book-end: plan

// ---- On the GPU ----------------------------------------------------------------

bool local_tone_create(Gpu& gpu, LocalTone& out)
{
    if (!push_set_layout_create(gpu, kEntries, VK_SHADER_STAGE_COMPUTE_BIT, out.set_layout) ||
        !pipeline_layout_create(gpu, {&out.set_layout, 1}, VK_SHADER_STAGE_COMPUTE_BIT, sizeof(LocalTonePush), out.layout) ||
        !picture_sampler_create(gpu, out.sampler)) {
        return false;
    }
    constexpr const char* kSteps[] = {"cs_tone_measure", "cs_tone_shrink", "cs_tone_grow", "cs_tone_fit"};
    for (uint32_t i = 0; i < std::size(kSteps); ++i) {
        if (!compute_pipeline_create(gpu, "local_tone.spv", kSteps[i], out.layout, out.pipelines[i])) return false;
    }
    return true;
}

namespace {

void free_images(Gpu& gpu, LocalTone& tone)
{
    for (LocalTone::Level& level : tone.levels) {
        for (GpuImage* image : {&level.a, &level.b, &level.done}) image_destroy(gpu, *image);
    }
    tone.levels.clear();
    for (GpuImage* image : {&tone.brightness, &tone.answer, &tone.lines}) image_destroy(gpu, *image);
}

}   // namespace

bool local_tone_resize(Gpu& gpu, VkExtent2D output, LocalTone& tone)
{
    free_images(gpu, tone);
    tone.output = output;
    tone.fresh = true;
    // To be copied: only so that a test can look at them.
    constexpr VkImageUsageFlags kUsage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    const auto make = [&](VkExtent2D size, VkFormat format, GpuImage& image) { return image_create(gpu, {.extent = size, .format = format, .usage = kUsage}, image); };
    const std::vector<VkExtent2D> sizes = local_tone_sizes(output);
    tone.levels.resize(sizes.size());
    for (size_t i = 0; i < sizes.size(); ++i) {
        LocalTone::Level& level = tone.levels[i];
        if (i == 0) {
            if (!make(sizes[i], VK_FORMAT_R16_SFLOAT, tone.brightness) || !make(sizes[i], VK_FORMAT_R16G16_SFLOAT, tone.answer) || !make(sizes[i], VK_FORMAT_R16G16_SFLOAT, tone.lines)) return false;
            continue;
        }
        if (!make(sizes[i], VK_FORMAT_R16G16B16A16_SFLOAT, level.a) || !make(sizes[i], VK_FORMAT_R16G16B16A16_SFLOAT, level.b)) return false;
        if (i + 1 < sizes.size() && !make(sizes[i], VK_FORMAT_R16G16_SFLOAT, level.done)) return false;
    }
    return true;
}

void local_tone_destroy(Gpu& gpu, LocalTone& tone)
{
    free_images(gpu, tone);
    for (VkPipeline pipeline : tone.pipelines) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (tone.layout) vkDestroyPipelineLayout(gpu.device, tone.layout, nullptr);
    if (tone.set_layout) vkDestroyDescriptorSetLayout(gpu.device, tone.set_layout, nullptr);
    if (tone.sampler) vkDestroySampler(gpu.device, tone.sampler, nullptr);
    tone = {};
}

// book-begin: draw
const GpuImage& local_tone_draw(LocalTone& tone, VkCommandBuffer cmd, const GpuImage& hdr, const LocalToneSettings& settings, const LocalToneLight& light)
{
    if (tone.fresh) {
        for (const LocalTone::Level& level : tone.levels) {
            for (const GpuImage* image : {&level.a, &level.b, &level.done}) {
                if (image->image) image_to_general(cmd, *image);
            }
        }
        for (const GpuImage* image : {&tone.brightness, &tone.answer, &tone.lines}) image_to_general(cmd, *image);
        tone.fresh = false;
    }
    // The previous frame's tone mapping may still read the lines; what the eye has found and the glow were written just now.
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, fragment = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    memory_barrier(cmd, compute | fragment, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, compute,
                   VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT | VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);

    VkPipeline bound = VK_NULL_HANDLE;
    for (const LocalTonePass& pass : local_tone_passes(tone.output, settings, light, light.glow ? light.glow->extent : VkExtent2D{1, 1})) {
        if (const VkPipeline pipeline = tone.pipelines[static_cast<uint32_t>(pass.step)]; pipeline != bound) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
            bound = pipeline;
        }
        VkDescriptorImageInfo images[std::size(kEntries)];
        VkWriteDescriptorSet writes[std::size(kEntries)];
        uint32_t count = 0;
        const auto give = [&](uint32_t binding, const GpuImage& image, VkImageLayout layout = VK_IMAGE_LAYOUT_GENERAL) {
            images[count] = {.imageView = image.view, .imageLayout = layout};
            writes[count] = image_entry(binding, kEntries[binding], images[count]);
            ++count;
        };
        images[count] = {.sampler = tone.sampler};
        writes[count] = image_entry(kSampler, kEntries[kSampler], images[count]);
        ++count;
        const uint32_t i = pass.level;
        switch (pass.step) {
        case ToneStep::Measure:
            give(kHereA, hdr, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            // Without a glow nobody reads this, but something must be there.
            if (light.glow) give(kHereB, *light.glow);
            else give(kHereB, hdr, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            give(kToOne, tone.brightness);
            break;
        case ToneStep::Shrink:
            give(kHereA, i == 0 ? tone.brightness : tone.levels[i].a);
            give(kHereB, i == 0 ? tone.brightness : tone.levels[i].b);
            give(kToA, tone.levels[i + 1].a);
            give(kToB, tone.levels[i + 1].b);
            break;
        case ToneStep::Grow: {
            const LocalTone::Level& smaller = tone.levels[i + 1];
            give(kHereA, i == 0 ? tone.brightness : tone.levels[i].a);
            give(kHereB, i == 0 ? tone.brightness : tone.levels[i].b);
            give(kSmallerA, smaller.a);
            give(kSmallerB, smaller.b);
            give(kSmallerDone, smaller.done.image ? smaller.done : smaller.b);      // the coarsest: nobody reads it
            give(kToTwo, i == 0 ? tone.answer : tone.levels[i].done);
            break;
        }
        case ToneStep::Fit:
            give(kHereA, tone.answer);
            give(kToTwo, tone.lines);
            break;
        }
        vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, tone.layout, 0, count, writes);
        vkCmdPushConstants(cmd, tone.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(pass.push), &pass.push);
        vkCmdDispatch(cmd, (pass.push.to_size.x + 7) / 8, (pass.push.to_size.y + 7) / 8, 1);
        compute_barrier(cmd);
    }
    memory_barrier(cmd, compute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, fragment, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    return tone.lines;
}
// book-end: draw
