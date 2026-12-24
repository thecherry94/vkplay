// NVIDIA's NGX library, which runs DLSS: what Super Resolution (dlss.cpp) and
// Ray Reconstruction (dlss_rr.cpp) have in common. For these two only, and
// empty in builds without the SDK.
#pragma once

#if VKPLAY_HAS_DLSS

#include "base/gpu.h"
#include "base/image.h"
#include "base/upscaler.h"

// These headers use Vulkan's types without including them.
#include <nvsdk_ngx_helpers_vk.h>

#include <string>
#include <vector>

// How NGX names one of its features.
struct NgxFeature {
    const char* name;      // for our messages
    NVSDK_NGX_Feature id;
    const char* library;   // the file next to the program that contains it
    bool Gpu::*extensions;  // whether what it asked for is enabled on the device
    // Names of parameters.
    const char *available, *init_result, *needs_driver, *driver_major, *driver_minor, *optimal_size;
};

// One feature on one device: started, asked for sizes, set up, shut down.
// Several may exist at a time on the same device; NGX itself is started for
// the first and stopped after the last.
class NgxSession {
public:
    NgxSession(Gpu& gpu, const NgxFeature& feature) : gpu_(gpu), feature_(feature) {}
    ~NgxSession();
    NgxSession(const NgxSession&) = delete;
    NgxSession& operator=(const NgxSession&) = delete;

    // On false, why_not says in a sentence for people why there is none here.
    bool start(std::string& why_not, bool verbose);

    // 0x0: this mode is not offered.
    VkExtent2D render_size(VkExtent2D output, UpscalerQuality quality);

    // Frees what was set up, once the GPU is idle. Does nothing if nothing was.
    void release();

    NVSDK_NGX_Parameter* capabilities = nullptr;   // filled in by NGX: what there is, and the size query
    NVSDK_NGX_Parameter* parameters = nullptr;     // ours, for creating and evaluating
    NVSDK_NGX_Handle* handle = nullptr;            // the feature, set up for one pair of sizes

private:
    std::string unsupported(const std::string& otherwise) const;
    bool extensions_known(std::string& why_not) const;

    Gpu& gpu_;
    const NgxFeature& feature_;
    bool started_ = false;
};

// For gpu_create, without what Vulkan 1.4 rules out. Empty when the library
// is not there or the GPU is not NVIDIA's.
std::vector<std::string> ngx_device_extensions(const NgxFeature& feature, VkPhysicalDevice device);

std::string ngx_result_text(NVSDK_NGX_Result result);
NVSDK_NGX_PerfQuality_Value ngx_quality(UpscalerQuality quality);
NVSDK_NGX_Resource_VK ngx_resource(const GpuImage& image, VkImageAspectFlags aspect, bool writable);

// In which pipeline stage NGX does its work is not documented, so this waits
// for everything. At a place where the whole picture is finished anyway that
// costs next to nothing.
void ngx_wait_for_everything(VkCommandBuffer cmd);

inline bool same_size(VkExtent2D a, VkExtent2D b)
{
    return a.width == b.width && a.height == b.height;
}

#endif
