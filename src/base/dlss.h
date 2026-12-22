// NVIDIA DLSS Super Resolution (and DLAA: the same at full size), used
// directly through NVIDIA's NGX library (base/ngx.h). Optional in every respect: builds
// without the SDK, other GPUs, old drivers and a missing library all end in
// "not available" with a reason, never in an error.
#pragma once

#include "base/gpu.h"
#include "base/upscaler.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>
#include <vector>

// Starts DLSS on this device (created with GpuDesc::dlss). Null when it
// cannot be had; `why_not` then says so in a sentence for people. `verbose`
// passes NGX's own messages on to our log. At most one at a time per device.
std::unique_ptr<Upscaler> dlss_create(Gpu& gpu, std::string& why_not, bool verbose = false);

// For gpu_create: what NGX wants enabled. Callable before anything else of
// DLSS. Names that Vulkan 1.4 rules out are already removed; whether the
// rest is offered is the caller's to check. Empty when there is no DLSS.
std::vector<std::string> dlss_instance_extensions();
std::vector<std::string> dlss_device_extensions(VkInstance instance, VkPhysicalDevice device);

// Our conventions to those of DLSS. Pure maths; the derivation is in dlss.cpp.
struct DlssOffsets {
    glm::vec2 jitter;         // InJitterOffsetX/Y
    glm::vec2 motion_scale;   // InMVScaleX/Y: DLSS multiplies the motion image by this
};
DlssOffsets dlss_offsets(glm::vec2 jitter);
