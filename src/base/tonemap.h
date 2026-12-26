// The last step of a frame: HDR light values, which have no upper limit, to
// the 0..1 a display can show.
#pragma once

#include "base/gpu.h"
#include "base/image.h"

// What scenes render into: linear light, 16-bit float per channel.
constexpr VkFormat kHdrFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

enum class ToneMapper : uint32_t {
    Neutral,   // Khronos PBR Neutral: base colours stay as authored, only highlights are compressed
    Aces,      // film-like contrast (Narkowicz' fit)
    None,      // cut off at 1
    Warm,      // Neutral, but half of a bright colour is bent channel by channel: orange lamps turn yellow, not pink
    GranTurismo,   // that of Gran Turismo 7: warmer still in lamps, less colour in shadows (gt7_tone.slang)
};

struct Tonemap {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkSampler sampler = VK_NULL_HANDLE;
};

// What a camera does to the light before the film sees it. All optional.
struct LensLight {
    const GpuImage* glow = nullptr;   // bloom_draw's; layout GENERAL
    float glow_share = 0.0f;          // BloomSettings::share
    bool glow_added = false;          // the deliberate mistake kBreakBloomAdds
    VkDeviceAddress exposure = 0;     // auto_exposure_draw's: a factor on top of the stops
    VkDeviceAddress white = 0;        // exposure_white: three factors, for red, green and blue
    const GpuImage* areas = nullptr;  // local_tone_draw's: how much lighter or darker each area gets; layout GENERAL
};

bool tonemap_create(Gpu& gpu, VkFormat target_format, Tonemap& out);
void tonemap_destroy(Gpu& gpu, Tonemap& tonemap);

// Fills `target` (COLOR_ATTACHMENT_OPTIMAL, sRGB format: the GPU encodes)
// from `hdr` (SHADER_READ_ONLY_OPTIMAL, same size). Each stop of exposure
// doubles the light. Broken pixels (NaN, negative) come out black.
void tonemap_draw(Tonemap& tonemap, VkCommandBuffer cmd, VkImageView hdr, VkImageView target, VkExtent2D extent,
                  float exposure_stops, ToneMapper mapper, const LensLight& lens = {});
