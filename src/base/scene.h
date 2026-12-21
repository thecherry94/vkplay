// What every scene implements. The foundation owns the window, the
// swapchain, synchronisation and screenshots; a scene owns its pipelines and
// resources and records its own Vulkan draw calls.
#pragma once

#include "base/gpu.h"

#include <cstdint>

// Handed to a scene once per frame.
struct SceneFrame {
    VkCommandBuffer cmd = VK_NULL_HANDLE;   // record into this
    // The display image: already in COLOR_ATTACHMENT_OPTIMAL, contents
    // undefined. The scene must fill all of it and leave the layout as is.
    VkImageView target = VK_NULL_HANDLE;
    VkExtent2D extent = {};                 // size of the target; may change between frames
    double time = 0.0;                      // seconds; advances by exactly 1/60 s in scripted runs
    uint64_t index = 0;                     // frames presented so far
};

class Scene {
public:
    virtual ~Scene() = default;

    // Create pipelines and resources. target_format is the format of the
    // image the scene will draw into. Log the reason and return false on
    // failure; destroy() is still called afterwards.
    virtual bool create(Gpu& gpu, VkFormat target_format) = 0;

    // Record one frame.
    virtual void draw(const SceneFrame& frame) = 0;

    // Release everything create() made. The GPU is idle when this is called.
    virtual void destroy(Gpu& gpu) = 0;
};
