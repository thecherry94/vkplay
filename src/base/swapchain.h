// The images the window shows. Recreated whenever the window changes size.
#pragma once

#include "base/gpu.h"

#include <vector>

struct Swapchain {
    VkSwapchainKHR handle = VK_NULL_HANDLE;
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkPresentModeKHR wanted_mode = VK_PRESENT_MODE_FIFO_KHR;   // used if the window offers it
    VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;          // in use
    VkExtent2D extent = {};
    std::vector<VkImage> images;
    std::vector<VkImageView> views;
};

// Creates the swapchain, or replaces sc with a new one (the old handle is
// reused as oldSwapchain and then destroyed; the GPU is waited idle first).
//
// A minimised window has a 0x0 surface and cannot have a swapchain: in that
// case nothing is created, sc.extent is set to 0x0 and the call still
// returns true. Returns false only on a real error.
bool swapchain_create(Gpu& gpu, VkSurfaceKHR surface, VkExtent2D desired, Swapchain& sc);
void swapchain_destroy(Gpu& gpu, Swapchain& sc);
