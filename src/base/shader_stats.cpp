#include "base/shader_stats.h"

#include <format>
#include <vector>

namespace {

std::string value_text(const VkPipelineExecutableStatisticKHR& s)
{
    switch (s.format) {
    case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_BOOL32_KHR: return s.value.b32 ? "yes" : "no";
    case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_INT64_KHR: return std::to_string(s.value.i64);
    case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_UINT64_KHR: return std::to_string(s.value.u64);
    case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_FLOAT64_KHR: return std::format("{:.2f}", s.value.f64);
    default: return "?";
    }
}

}   // namespace

// book-begin: stats
std::string shader_stats(Gpu& gpu, VkPipeline pipeline)
{
    const VkPipelineInfoKHR which = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INFO_KHR, .pipeline = pipeline};
    uint32_t parts = 0;     // a compute pipeline has one
    vkGetPipelineExecutablePropertiesKHR(gpu.device, &which, &parts, nullptr);
    std::string text;
    for (uint32_t part = 0; part < parts; ++part) {
        const VkPipelineExecutableInfoKHR info = {.sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_INFO_KHR, .pipeline = pipeline, .executableIndex = part};
        uint32_t count = 0;
        vkGetPipelineExecutableStatisticsKHR(gpu.device, &info, &count, nullptr);
        std::vector<VkPipelineExecutableStatisticKHR> stats(count, {.sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_STATISTIC_KHR});
        vkGetPipelineExecutableStatisticsKHR(gpu.device, &info, &count, stats.data());
        for (const VkPipelineExecutableStatisticKHR& s : stats) text += std::format("{}{} {}", text.empty() ? "" : ", ", s.name, value_text(s));
    }
    return text;
}
// book-end: stats
