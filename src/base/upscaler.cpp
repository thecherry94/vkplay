#include "base/upscaler.h"

#include <algorithm>
#include <cmath>

namespace {

// DLSS Programming Guide 310.9.16, section 3.7.1.1, "Scaling Ratio".
constexpr double kRatios[kUpscalerQualityCount] = {1.0, 1.5, 1.724, 2.0, 3.0};

}   // namespace

const char* upscaler_quality_name(UpscalerQuality quality)
{
    switch (quality) {
    case UpscalerQuality::Dlaa: return "DLAA";
    case UpscalerQuality::Quality: return "quality";
    case UpscalerQuality::Balanced: return "balanced";
    case UpscalerQuality::Performance: return "performance";
    case UpscalerQuality::UltraPerformance: return "ultra performance";
    }
    return "?";
}

VkExtent2D upscaler_render_size(VkExtent2D output, UpscalerQuality quality)
{
    const double ratio = kRatios[static_cast<uint32_t>(quality)];
    const auto scaled = [&](uint32_t size) {
        return std::max(static_cast<uint32_t>(std::lround(size / ratio)), 1u);
    };
    return {scaled(output.width), scaled(output.height)};
}

VkExtent2D upscaler_size_of_lines(VkExtent2D output, uint32_t lines)
{
    if (lines >= output.height) return output;
    const double share = static_cast<double>(lines) / output.height;
    return {std::max(static_cast<uint32_t>(std::lround(output.width * share)), 1u), std::max(lines, 1u)};
}

uint32_t upscaler_jitter_phases(VkExtent2D render, VkExtent2D output)
{
    // Section 3.7.1.1: 8 * (target / render)^2, here as the ratio of areas.
    // Rounded up, except for what is only the rounding of the render size.
    const double ratio = static_cast<double>(output.width) * output.height /
                         (static_cast<double>(std::max(render.width, 1u)) * std::max(render.height, 1u));
    return std::max(static_cast<uint32_t>(std::ceil(8.0 * ratio - 0.05)), 8u);
}

float upscaler_mip_bias(VkExtent2D render, VkExtent2D output)
{
    // Section 3.5: log2(render / output) - 1. The -1 makes textures sharper
    // than at output size without an upscaler; that is meant for the extra
    // samples the jitter collects.
    return std::log2(static_cast<float>(std::max(render.width, 1u)) / static_cast<float>(std::max(output.width, 1u))) -
           1.0f;
}
