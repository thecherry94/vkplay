#include "base/app.h"

#include "base/assets.h"
#include "base/camera.h"
#include "base/display_image.h"
#include "base/gpu.h"
#include "base/image_io.h"
#include "base/log.h"
#include "base/presenter.h"
#include "base/selftest.h"

#include <GLFW/glfw3.h>

#include <vector>

namespace {

constexpr double kFixedTimeStep = 1.0 / 60.0;

struct App {
    const Options& options;
    Gpu& gpu;
    Scene& scene;
    GLFWwindow* window = nullptr;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    Presenter presenter;
    DisplayImage display;
    std::filesystem::path assets;
    CameraPose camera;
    double scene_time = 0.0;   // seconds
};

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

// book-begin: screenshot
bool save_screenshot(App& app)
{
    std::vector<uint8_t> pixels;
    if (!display_image_read_pixels(app.gpu, app.display, pixels)) return false;
    const VkExtent2D size = app.display.extent;
    if (!write_png(app.options.screenshot_path, size.width, size.height, pixels.data())) return false;
    log_info("wrote {} ({}x{})", app.options.screenshot_path, size.width, size.height);
    return true;
}
// book-end: screenshot

bool main_loop(App& app)
{
    const bool screenshot = !app.options.screenshot_path.empty();
    const bool scripted = screenshot || app.options.selftest;
    Presenter& presenter = app.presenter;
    SelfTest selftest;
    double last_time = glfwGetTime();
    Scene& scene = app.scene;

    // book-begin: main-loop
    while (!glfwWindowShouldClose(app.window)) {
        glfwPollEvents();
        if (app.options.selftest && !selftest.step(app.window, presenter.presented, presenter.swapchain.extent)) {
            return false;
        }

        int width = 0, height = 0;
        glfwGetFramebufferSize(app.window, &width, &height);
        if (width == 0 || height == 0) {
            glfwWaitEventsTimeout(0.05);   // minimised: render nothing, do not spin
            continue;
        }
        if (!presenter_prepare(app.gpu, presenter, width, height)) return false;
        if (presenter.stale) continue;   // became minimised meanwhile

        // In a window the display image follows the window size. A screenshot
        // keeps the requested --size whatever the hidden window ended up as.
        if (!screenshot) {
            const VkExtent2D before = app.display.extent;
            if (!display_image_resize(app.gpu, app.display, presenter.swapchain.extent)) return false;
            const bool resized = before.width != app.display.extent.width || before.height != app.display.extent.height;
            if (resized && !scene.resize(app.gpu, app.display.extent)) return false;
        }

        // Scripted runs use a fixed time step so their images are reproducible.
        // Otherwise the step is the real time since the last frame, clamped
        // so that a pause does not turn into a jump.
        const double now = glfwGetTime();
        const float dt = scripted ? static_cast<float>(kFixedTimeStep) : clamp_time_step(now - last_time);
        last_time = now;

        const VkExtent2D extent = app.display.extent;
        const float aspect = static_cast<float>(extent.width) / static_cast<float>(extent.height);
        const glm::mat4 view = camera_view(app.camera);
        const glm::mat4 proj = camera_projection(app.camera.fov_y, aspect);

        const FrameResult result = presenter_frame(
            app.gpu, presenter, app.display.image, extent, [&](VkCommandBuffer cmd) {
                display_image_begin_frame(app.display, cmd);
                scene.draw({
                    .cmd = cmd,
                    .target = app.display.view,
                    .extent = extent,
                    .time = app.scene_time,
                    .dt = dt,
                    .index = presenter.presented,
                    .slot = presenter.frame_index,
                    .view = view,
                    .proj = proj,
                    .view_proj = proj * view,
                    .camera_position = app.camera.position,
                });
                display_image_end_frame(app.display, cmd);
            });
        if (result == FrameResult::Failed) return false;
        if (result == FrameResult::Skipped) continue;
        app.scene_time += dt;

        if (screenshot && presenter.presented >= app.options.frames) return save_screenshot(app);
    }
    // book-end: main-loop

    if (app.options.selftest) {
        if (!selftest.passed(presenter.presented)) {
            log_error("self-test incomplete: phase {}, {} of {} frames presented", static_cast<int>(selftest.phase),
                      presenter.presented, SelfTest::kExpectedFrames);
            return false;
        }
        log_info("self-test passed: {} frames presented", presenter.presented);
    }
    return true;
}

bool run_windowed(const Options& options, Gpu& gpu, Scene& scene)
{
    App app = {.options = options, .gpu = gpu, .scene = scene};

    // The scene says where the camera starts; --camera overrides position
    // and angles (already checked by the option parser).
    app.camera = scene.start_pose();
    if (!options.camera.empty()) parse_camera_pose(options.camera, app.camera);

    const bool ok = assets_resolve(options.assets, app.assets) && create_window(app) &&
                    presenter_create(gpu, app.surface, app.presenter) &&
                    display_image_create(gpu, {options.width, options.height}, app.display) &&
                    scene.create(gpu, {.target_format = kDisplayFormat, .assets = app.assets}) &&
                    scene.resize(gpu, app.display.extent) && main_loop(app);

    // Every destroy tolerates things that were never created.
    vkDeviceWaitIdle(gpu.device);
    scene.destroy(gpu);
    display_image_destroy(gpu, app.display);
    presenter_destroy(gpu, app.presenter);
    if (app.surface) vkDestroySurfaceKHR(gpu.instance, app.surface, nullptr);
    if (app.window) glfwDestroyWindow(app.window);
    return ok;
}

}   // namespace

int app_run(const Options& options, Scene& scene)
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
        if (!options.list_gpus) ok = run_windowed(options, gpu, scene);
        gpu_destroy(gpu);
    }
    glfwTerminate();

    // book-begin: exit-codes
    if (!ok) return 1;
    if (validation_error_count() > 0) {
        log_error("{} validation error(s) were reported", validation_error_count());
        return 3;
    }
    return 0;
    // book-end: exit-codes
}
