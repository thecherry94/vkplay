// The last step of a frame: HDR light values, which have no upper limit, to
// the 0..1 a display can show.
#pragma once

#include "base/gpu.h"

// What scenes render into: linear light, 16-bit float per channel.
constexpr VkFormat kHdrFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

enum class ToneMapper : uint32_t {
    Neutral,   // Khronos PBR Neutral: base colours stay as authored, only highlights are compressed
    Aces,      // film-like contrast (Narkowicz' fit)
    None,      // cut off at 1
};

struct Tonemap {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
};

bool tonemap_create(Gpu& gpu, VkFormat target_format, Tonemap& out);
void tonemap_destroy(Gpu& gpu, Tonemap& tonemap);

// Fills `target` (COLOR_ATTACHMENT_OPTIMAL, sRGB format: the GPU encodes)
// from `hdr` (SHADER_READ_ONLY_OPTIMAL, same size). Each stop of exposure
// doubles the light. Broken pixels (NaN, negative) come out black.
void tonemap_draw(Tonemap& tonemap, VkCommandBuffer cmd, VkImageView hdr, VkImageView target, VkExtent2D extent,
                  float exposure_stops, ToneMapper mapper);
