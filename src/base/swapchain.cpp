#include "base/swapchain.h"

#include "base/log.h"

#include <algorithm>

namespace {

// Prefer 8-bit sRGB so the blit from the sRGB display image is a plain copy.
VkSurfaceFormatKHR choose_format(Gpu& gpu, VkSurfaceKHR surface)
{
    uint32_t count = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(gpu.physical, surface, &count, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(count);
    vkGetPhysicalDeviceSurfaceFormatsKHR(gpu.physical, surface, &count, formats.data());
    for (const VkSurfaceFormatKHR& f : formats) {
        const bool srgb8 = f.format == VK_FORMAT_B8G8R8A8_SRGB || f.format == VK_FORMAT_R8G8B8A8_SRGB;
        if (srgb8 && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) return f;
    }
    return formats.empty() ? VkSurfaceFormatKHR{} : formats[0];
}

// FIFO is the one mode that always exists.
VkPresentModeKHR choose_mode(Gpu& gpu, VkSurfaceKHR surface, VkPresentModeKHR wanted)
{
    uint32_t count = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(gpu.physical, surface, &count, nullptr);
    std::vector<VkPresentModeKHR> modes(count);
    vkGetPhysicalDeviceSurfacePresentModesKHR(gpu.physical, surface, &count, modes.data());
    return std::find(modes.begin(), modes.end(), wanted) != modes.end() ? wanted : VK_PRESENT_MODE_FIFO_KHR;
}

void destroy_views(Gpu& gpu, Swapchain& sc)
{
    for (VkImageView view : sc.views) vkDestroyImageView(gpu.device, view, nullptr);
    sc.views.clear();
    sc.images.clear();
}

}   // namespace

bool swapchain_create(Gpu& gpu, VkSurfaceKHR surface, VkExtent2D desired, Swapchain& sc)
{
    VkSurfaceCapabilitiesKHR caps = {};
    VkResult result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu.physical, surface, &caps);
    if (result != VK_SUCCESS) {
        log_error("cannot query the window surface (VkResult {})", static_cast<int>(result));
        return false;
    }

    // book-begin: extent
    // On Windows the surface dictates the size; elsewhere we may choose.
    VkExtent2D extent = caps.currentExtent;
    if (extent.width == UINT32_MAX) {
        extent.width = std::clamp(desired.width, caps.minImageExtent.width, caps.maxImageExtent.width);
        extent.height = std::clamp(desired.height, caps.minImageExtent.height, caps.maxImageExtent.height);
    }
    if (extent.width == 0 || extent.height == 0) {
        sc.extent = {};   // minimised: try again later
        return true;
    }
    // book-end: extent

    const VkSurfaceFormatKHR format = choose_format(gpu, surface);
    if (format.format == VK_FORMAT_UNDEFINED) {
        log_error("the window surface offers no image formats");
        return false;
    }

    uint32_t image_count = std::max(caps.minImageCount + 1, 3u);
    if (caps.maxImageCount > 0) image_count = std::min(image_count, caps.maxImageCount);

    // book-begin: create-info
    sc.mode = choose_mode(gpu, surface, sc.wanted_mode);
    const VkSwapchainKHR old = sc.handle;
    const VkSwapchainCreateInfoKHR info = {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = surface,
        .minImageCount = image_count,
        .imageFormat = format.format,
        .imageColorSpace = format.colorSpace,
        .imageExtent = extent,
        .imageArrayLayers = 1,
        // TRANSFER_DST: the display image is blitted into it.
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform = caps.currentTransform,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = sc.mode,
        .clipped = VK_TRUE,
        .oldSwapchain = old,
    };
    // book-end: create-info
    VkSwapchainKHR created = VK_NULL_HANDLE;
    result = vkCreateSwapchainKHR(gpu.device, &info, nullptr, &created);
    if (result != VK_SUCCESS) {
        log_error("cannot create a {}x{} swapchain (VkResult {})", extent.width, extent.height,
                  static_cast<int>(result));
        return false;
    }

    // book-begin: retire-old
    // The old swapchain's images may still be in use by frames in flight.
    vkDeviceWaitIdle(gpu.device);
    destroy_views(gpu, sc);
    if (old) vkDestroySwapchainKHR(gpu.device, old, nullptr);
    // book-end: retire-old

    sc.handle = created;
    sc.format = format.format;
    sc.extent = extent;

    uint32_t count = 0;
    vkGetSwapchainImagesKHR(gpu.device, sc.handle, &count, nullptr);
    sc.images.resize(count);
    vkGetSwapchainImagesKHR(gpu.device, sc.handle, &count, sc.images.data());

    for (VkImage image : sc.images) {
        const VkImageViewCreateInfo view_info = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = image,
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = sc.format,
            .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
        };
        VkImageView view = VK_NULL_HANDLE;
        if (vkCreateImageView(gpu.device, &view_info, nullptr, &view) != VK_SUCCESS) {
            log_error("cannot create a swapchain image view");
            return false;
        }
        sc.views.push_back(view);
    }
    return true;
}

void swapchain_destroy(Gpu& gpu, Swapchain& sc)
{
    if (gpu.device) vkDeviceWaitIdle(gpu.device);
    destroy_views(gpu, sc);
    if (sc.handle) vkDestroySwapchainKHR(gpu.device, sc.handle, nullptr);
    sc = {};
}
