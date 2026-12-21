#include "app.h"

#include "gpu.h"
#include "image_io.h"
#include "log.h"
#include "renderer.h"
#include "swapchain.h"

#include <GLFW/glfw3.h>

#include <vector>

namespace {

constexpr uint32_t kFramesInFlight = 2;
constexpr double kFixedTimeStep = 1.0 / 60.0;

// What one frame in flight needs for itself.
struct Frame {
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    VkSemaphore acquired = VK_NULL_HANDLE;   // signalled when the swapchain image is ours
    VkFence done = VK_NULL_HANDLE;           // signalled when the GPU finished the frame
};

struct App {
    const Options& options;
    Gpu& gpu;
    GLFWwindow* window = nullptr;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    Swapchain swapchain;
    std::vector<VkSemaphore> present_ready;   // one per swapchain image
    Renderer renderer;
    Frame frames[kFramesInFlight];
    uint32_t frame_index = 0;
    uint64_t presented = 0;
    double scene_time = 0.0;        // seconds; nothing animates yet
    bool fixed_size = false;        // screenshot mode: display image keeps --size
    bool swapchain_stale = true;    // must be (re)created before the next frame
    int built_for_width = 0, built_for_height = 0;   // framebuffer size at the last (re)creation
};

enum class FrameResult { Presented, Skipped, Failed };

bool create_frames(App& app)
{
    for (Frame& f : app.frames) {
        const VkCommandPoolCreateInfo pool_info = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
            .queueFamilyIndex = app.gpu.queue_family,
        };
        const VkSemaphoreCreateInfo semaphore_info = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        const VkFenceCreateInfo fence_info = {
            .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
            .flags = VK_FENCE_CREATE_SIGNALED_BIT,   // the first wait must not block
        };
        if (vkCreateCommandPool(app.gpu.device, &pool_info, nullptr, &f.pool) != VK_SUCCESS ||
            vkCreateSemaphore(app.gpu.device, &semaphore_info, nullptr, &f.acquired) != VK_SUCCESS ||
            vkCreateFence(app.gpu.device, &fence_info, nullptr, &f.done) != VK_SUCCESS) {
            log_error("cannot create per-frame resources");
            return false;
        }
        const VkCommandBufferAllocateInfo alloc_info = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            .commandPool = f.pool,
            .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
            .commandBufferCount = 1,
        };
        if (vkAllocateCommandBuffers(app.gpu.device, &alloc_info, &f.cmd) != VK_SUCCESS) return false;
    }
    return true;
}

void destroy_present_semaphores(App& app)
{
    for (VkSemaphore s : app.present_ready) vkDestroySemaphore(app.gpu.device, s, nullptr);
    app.present_ready.clear();
}

// (Re)creates the swapchain for the current framebuffer size, and everything
// that depends on it. Leaves swapchain_stale set while the window is minimised.
bool rebuild_swapchain(App& app, int width, int height)
{
    vkDeviceWaitIdle(app.gpu.device);
    const VkExtent2D desired = {static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
    if (!swapchain_create(app.gpu, app.surface, desired, app.swapchain)) return false;
    if (app.swapchain.extent.width == 0) return true;   // minimised

    destroy_present_semaphores(app);
    for (size_t i = 0; i < app.swapchain.images.size(); ++i) {
        const VkSemaphoreCreateInfo info = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VkSemaphore semaphore = VK_NULL_HANDLE;
        if (vkCreateSemaphore(app.gpu.device, &info, nullptr, &semaphore) != VK_SUCCESS) return false;
        app.present_ready.push_back(semaphore);
    }

    if (!app.fixed_size && !renderer_resize(app.gpu, app.renderer, app.swapchain.extent)) return false;

    app.built_for_width = width;
    app.built_for_height = height;
    app.swapchain_stale = false;
    return true;
}

// Scales the display image onto the swapchain image and makes it presentable.
void record_blit_to_swapchain(App& app, VkCommandBuffer cmd, VkImage target)
{
    image_barrier(cmd, target, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                  VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, 0, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                  VK_ACCESS_2_TRANSFER_WRITE_BIT);

    const VkExtent2D src = app.renderer.extent;
    const VkExtent2D dst = app.swapchain.extent;
    const VkImageBlit2 region = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_BLIT_2,
        .srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .srcOffsets = {{0, 0, 0}, {static_cast<int32_t>(src.width), static_cast<int32_t>(src.height), 1}},
        .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .dstOffsets = {{0, 0, 0}, {static_cast<int32_t>(dst.width), static_cast<int32_t>(dst.height), 1}},
    };
    const VkBlitImageInfo2 blit = {
        .sType = VK_STRUCTURE_TYPE_BLIT_IMAGE_INFO_2,
        .srcImage = app.renderer.image,
        .srcImageLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        .dstImage = target,
        .dstImageLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .regionCount = 1,
        .pRegions = &region,
        .filter = VK_FILTER_LINEAR,
    };
    vkCmdBlitImage2(cmd, &blit);

    image_barrier(cmd, target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                  VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_NONE, 0);
}

// Acquire -> draw -> blit -> present.
FrameResult draw_frame(App& app)
{
    Gpu& gpu = app.gpu;
    Frame& frame = app.frames[app.frame_index];

    vkWaitForFences(gpu.device, 1, &frame.done, VK_TRUE, UINT64_MAX);

    uint32_t image_index = 0;
    VkResult result = vkAcquireNextImageKHR(gpu.device, app.swapchain.handle, UINT64_MAX, frame.acquired,
                                            VK_NULL_HANDLE, &image_index);
    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        app.swapchain_stale = true;
        return FrameResult::Skipped;
    }
    if (result == VK_SUBOPTIMAL_KHR) {
        app.swapchain_stale = true;   // still usable for this frame
    } else if (result != VK_SUCCESS) {
        log_error("cannot acquire a swapchain image (VkResult {})", static_cast<int>(result));
        return FrameResult::Failed;
    }

    vkResetFences(gpu.device, 1, &frame.done);
    vkResetCommandPool(gpu.device, frame.pool, 0);

    const VkCommandBufferBeginInfo begin = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    vkBeginCommandBuffer(frame.cmd, &begin);
    renderer_draw(app.renderer, frame.cmd);
    record_blit_to_swapchain(app, frame.cmd, app.swapchain.images[image_index]);
    vkEndCommandBuffer(frame.cmd);

    const VkSemaphoreSubmitInfo wait = {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = frame.acquired,
        .stageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,   // first use of the swapchain image
    };
    const VkSemaphoreSubmitInfo signal = {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = app.present_ready[image_index],
        .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
    };
    const VkCommandBufferSubmitInfo cmd_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .commandBuffer = frame.cmd,
    };
    const VkSubmitInfo2 submit = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = 1,
        .pWaitSemaphoreInfos = &wait,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &cmd_info,
        .signalSemaphoreInfoCount = 1,
        .pSignalSemaphoreInfos = &signal,
    };
    result = vkQueueSubmit2(gpu.queue, 1, &submit, frame.done);
    if (result != VK_SUCCESS) {
        log_error("cannot submit the frame (VkResult {})", static_cast<int>(result));
        return FrameResult::Failed;
    }

    const VkPresentInfoKHR present = {
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &app.present_ready[image_index],
        .swapchainCount = 1,
        .pSwapchains = &app.swapchain.handle,
        .pImageIndices = &image_index,
    };
    result = vkQueuePresentKHR(gpu.queue, &present);
    app.frame_index = (app.frame_index + 1) % kFramesInFlight;

    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        app.swapchain_stale = true;
        return FrameResult::Skipped;
    }
    if (result == VK_SUBOPTIMAL_KHR) {
        app.swapchain_stale = true;
    } else if (result != VK_SUCCESS) {
        log_error("cannot present (VkResult {})", static_cast<int>(result));
        return FrameResult::Failed;
    }
    ++app.presented;
    return FrameResult::Presented;
}

// --selftest: drives the window through resize, minimise, restore and close,
// so the swapchain recreation path is exercised without a person.
struct SelfTest {
    enum Phase { Initial, Smaller, Larger, Minimised, Restored, Done };
    static constexpr uint64_t kFramesPerPhase = 30;
    static constexpr double kMinimisedSeconds = 0.5;
    static constexpr double kTimeoutSeconds = 30.0;

    Phase phase = Initial;
    uint64_t phase_start = 0;       // app.presented when the phase began
    double minimised_at = 0.0;

    // Returns false if the script got stuck.
    bool step(App& app)
    {
        if (phase == Done) return true;
        if (glfwGetTime() > kTimeoutSeconds) {
            log_error("self-test stuck in phase {} after {} frames", static_cast<int>(phase), app.presented);
            return false;
        }
        const bool frames_done = app.presented >= phase_start + kFramesPerPhase;
        switch (phase) {
        case Initial:
            if (frames_done) advance(app, Smaller), glfwSetWindowSize(app.window, 800, 600);
            break;
        case Smaller:
            if (frames_done) advance(app, Larger), glfwSetWindowSize(app.window, 1600, 900);
            break;
        case Larger:
            if (frames_done) {
                advance(app, Minimised);
                minimised_at = glfwGetTime();
                glfwIconifyWindow(app.window);
            }
            break;
        case Minimised:
            if (glfwGetTime() - minimised_at >= kMinimisedSeconds) {
                advance(app, Restored);
                glfwRestoreWindow(app.window);
            }
            break;
        case Restored:
            if (frames_done) advance(app, Done), glfwSetWindowShouldClose(app.window, GLFW_TRUE);
            break;
        case Done: break;
        }
        return true;
    }

    void advance(App& app, Phase next)
    {
        log_info("self-test: phase {} after {} frames, swapchain {}x{}", static_cast<int>(next), app.presented,
                 app.swapchain.extent.width, app.swapchain.extent.height);
        phase = next;
        phase_start = app.presented;
    }
};

bool save_screenshot(App& app)
{
    std::vector<uint8_t> pixels;
    if (!renderer_read_pixels(app.gpu, app.renderer, pixels)) return false;
    const VkExtent2D size = app.renderer.extent;
    if (!write_png(app.options.screenshot_path, size.width, size.height, pixels.data())) return false;
    log_info("wrote {} ({}x{})", app.options.screenshot_path, size.width, size.height);
    return true;
}

bool main_loop(App& app)
{
    const bool screenshot = !app.options.screenshot_path.empty();
    const bool scripted = screenshot || app.options.selftest;
    SelfTest selftest;
    double last_time = glfwGetTime();

    while (!glfwWindowShouldClose(app.window)) {
        glfwPollEvents();
        if (app.options.selftest && !selftest.step(app)) return false;

        int width = 0, height = 0;
        glfwGetFramebufferSize(app.window, &width, &height);
        if (width == 0 || height == 0) {
            glfwWaitEventsTimeout(0.05);   // minimised: render nothing, do not spin
            continue;
        }
        if (app.swapchain_stale || width != app.built_for_width || height != app.built_for_height) {
            if (!rebuild_swapchain(app, width, height)) return false;
            if (app.swapchain_stale) continue;   // became minimised meanwhile
        }

        const FrameResult result = draw_frame(app);
        if (result == FrameResult::Failed) return false;
        if (result == FrameResult::Skipped) continue;

        // Scripted runs use a fixed time step so their images are reproducible.
        const double now = glfwGetTime();
        app.scene_time += scripted ? kFixedTimeStep : now - last_time;
        last_time = now;

        if (screenshot && app.presented >= app.options.frames) return save_screenshot(app);
    }

    if (app.options.selftest) {
        const uint64_t expected = 4 * SelfTest::kFramesPerPhase;
        if (selftest.phase != SelfTest::Done || app.presented < expected) {
            log_error("self-test incomplete: phase {}, {} of {} frames presented", static_cast<int>(selftest.phase),
                      app.presented, expected);
            return false;
        }
        log_info("self-test passed: {} frames presented", app.presented);
    }
    return true;
}

void on_key(GLFWwindow* window, int key, int, int action, int)
{
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) glfwSetWindowShouldClose(window, GLFW_TRUE);
}

bool create_window(App& app)
{
    const bool hidden = !app.options.screenshot_path.empty();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);   // no OpenGL context
    glfwWindowHint(GLFW_VISIBLE, hidden ? GLFW_FALSE : GLFW_TRUE);
    const std::string title = "vkplay - " + app.gpu.name;
    app.window = glfwCreateWindow(static_cast<int>(app.options.width), static_cast<int>(app.options.height),
                                  title.c_str(), nullptr, nullptr);
    if (!app.window) {
        log_error("cannot create the window");
        return false;
    }
    glfwSetKeyCallback(app.window, on_key);

    if (glfwCreateWindowSurface(app.gpu.instance, app.window, nullptr, &app.surface) != VK_SUCCESS) {
        log_error("cannot create the window surface");
        return false;
    }
    VkBool32 supported = VK_FALSE;
    vkGetPhysicalDeviceSurfaceSupportKHR(app.gpu.physical, app.gpu.queue_family, app.surface, &supported);
    if (!supported) {
        log_error("{} cannot present to this window", app.gpu.name);
        return false;
    }
    return true;
}

bool run_windowed(const Options& options, Gpu& gpu)
{
    App app = {.options = options, .gpu = gpu};
    app.fixed_size = !options.screenshot_path.empty();

    const bool ok = create_window(app) && create_frames(app) &&
                    renderer_create(gpu, {options.width, options.height}, app.renderer) && main_loop(app);

    vkDeviceWaitIdle(gpu.device);
    renderer_destroy(gpu, app.renderer);
    for (Frame& f : app.frames) {
        if (f.done) vkDestroyFence(gpu.device, f.done, nullptr);
        if (f.acquired) vkDestroySemaphore(gpu.device, f.acquired, nullptr);
        if (f.pool) vkDestroyCommandPool(gpu.device, f.pool, nullptr);
    }
    destroy_present_semaphores(app);
    swapchain_destroy(gpu, app.swapchain);
    if (app.surface) vkDestroySurfaceKHR(gpu.instance, app.surface, nullptr);
    if (app.window) glfwDestroyWindow(app.window);
    return ok;
}

}   // namespace

int app_run(const Options& options)
{
    log_open("vkplay.log");
    if (!glfwInit()) {
        log_error("GLFW could not be initialised");
        return 1;
    }

#ifdef NDEBUG
    const bool debug_build = false;
#else
    const bool debug_build = true;
#endif
    const GpuDesc desc = {
        .validate = options.validate || debug_build,
        .validate_required = options.validate,
        .selector = options.gpu,
    };
    Gpu gpu;
    bool ok = gpu_create(desc, gpu);
    if (ok) {
        if (!options.inject_error.empty()) gpu_inject_error(gpu, options.inject_error);
        if (!options.list_gpus) ok = run_windowed(options, gpu);
        gpu_destroy(gpu);
    }
    glfwTerminate();

    if (!ok) return 1;
    if (validation_error_count() > 0) {
        log_error("{} validation error(s) were reported", validation_error_count());
        return 3;
    }
    return 0;
}
