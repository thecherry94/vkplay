#include "base/app.h"

#include "base/assets.h"
#include "base/camera.h"
#include "base/display_image.h"
#include "base/gpu.h"
#include "base/image_io.h"
#include "base/log.h"
#include "base/presenter.h"
#include "base/selftest.h"
#include "base/ui.h"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

constexpr double kFixedTimeStep = 1.0 / 60.0;

// Fly camera controls.
constexpr float kLookDegreesPerPixel = 0.1f;
constexpr float kStartFlySpeed = 3.0f;                         // metres per second
constexpr float kMinFlySpeed = 0.1f, kMaxFlySpeed = 100.0f;
constexpr float kSpeedStepPerNotch = 1.2f;                     // one notch of the mouse wheel
constexpr double kStatsInterval = 0.5;                         // seconds the shown frame time is averaged over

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

    Ui ui;
    float fly_speed = kStartFlySpeed;
    double wheel = 0.0;          // mouse wheel notches since the last frame
    bool looking = false;        // right mouse button held: the mouse turns the camera
    double look_x = 0.0, look_y = 0.0;

    float frame_ms = static_cast<float>(kFixedTimeStep * 1000.0);   // shown in the panel
    double stats_start = 0.0;
    int stats_frames = 0;
};

void on_key(GLFWwindow* window, int key, int, int action, int)
{
    if (action != GLFW_PRESS) return;
    if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window, GLFW_TRUE);
    if (key == GLFW_KEY_F1) {
        App* app = static_cast<App*>(glfwGetWindowUserPointer(window));
        app->ui.visible = !app->ui.visible;
    }
}

void on_scroll(GLFWwindow* window, double, double y)
{
    static_cast<App*>(glfwGetWindowUserPointer(window))->wheel += y;
}

// book-begin: fly-input
// Turns this frame's mouse and keyboard state into what the fly camera
// understands. The UI goes first: while it is using the mouse or keyboard,
// the camera does not react to them.
FlyInput read_fly_input(App& app)
{
    FlyInput input;
    GLFWwindow* window = app.window;

    // Hold the right mouse button to look around. The cursor is hidden and
    // locked meanwhile, so the mouse can travel without leaving the window.
    const bool button = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
    if (button && !app.looking && !ui_wants_mouse(app.ui)) {
        app.looking = true;
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        if (glfwRawMouseMotionSupported()) glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
        glfwGetCursorPos(window, &app.look_x, &app.look_y);
    } else if (!button && app.looking) {
        app.looking = false;
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }
    if (app.looking) {
        double x = 0.0, y = 0.0;
        glfwGetCursorPos(window, &x, &y);
        // Mouse right = turn right = negative yaw; mouse up (smaller y) = look up.
        input.look = {static_cast<float>(app.look_x - x) * kLookDegreesPerPixel,
                      static_cast<float>(app.look_y - y) * kLookDegreesPerPixel};
        app.look_x = x;
        app.look_y = y;
    }

    if (!ui_wants_keyboard(app.ui)) {
        auto held = [&](int key) { return glfwGetKey(window, key) == GLFW_PRESS ? 1.0f : 0.0f; };
        input.move = {held(GLFW_KEY_D) - held(GLFW_KEY_A), held(GLFW_KEY_E) - held(GLFW_KEY_Q),
                      held(GLFW_KEY_W) - held(GLFW_KEY_S)};
        input.fast = held(GLFW_KEY_LEFT_SHIFT) + held(GLFW_KEY_RIGHT_SHIFT) > 0.0f;
    }

    // The wheel changes the speed in equal ratios, so it works as well for
    // a room as for a landscape.
    if (app.wheel != 0.0 && !ui_wants_mouse(app.ui)) {
        const float factor = std::pow(kSpeedStepPerNotch, static_cast<float>(app.wheel));
        app.fly_speed = std::clamp(app.fly_speed * factor, kMinFlySpeed, kMaxFlySpeed);
    }
    app.wheel = 0.0;
    return input;
}
// book-end: fly-input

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
    // Before the UI is created: it installs its own callbacks and passes
    // every event on to these.
    glfwSetWindowUserPointer(app.window, &app);
    glfwSetKeyCallback(app.window, on_key);
    glfwSetScrollCallback(app.window, on_scroll);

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
        if (app.options.selftest &&
            !selftest.step(app.window, presenter.presented, presenter.swapchain.extent, &app.ui)) {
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

        // Only a person at the controls moves the camera; scripted runs keep
        // the pose they were started with.
        if (!scripted) {
            fly_camera_update(app.camera, read_fly_input(app), app.fly_speed, dt);

            // The frame time shown is the real one, averaged so it is readable.
            ++app.stats_frames;
            if (now - app.stats_start >= kStatsInterval) {
                app.frame_ms = static_cast<float>((now - app.stats_start) * 1000.0 / app.stats_frames);
                app.stats_start = now;
                app.stats_frames = 0;
            }
        }

        const VkExtent2D extent = app.display.extent;
        const float aspect = static_cast<float>(extent.width) / static_cast<float>(extent.height);
        const glm::mat4 view = camera_view(app.camera);
        const glm::mat4 proj = camera_projection(app.camera.fov_y, aspect);

        // The UI is built before the frame is recorded and drawn after the scene.
        const bool ui_on = app.ui.created && app.ui.visible;
        bool recorded = false;
        if (ui_on) {
            ui_begin_frame(app.ui, extent, dt);
            ui_begin_panel(app.ui, {
                                       .gpu_name = app.gpu.name,
                                       .extent = extent,
                                       .frame_ms = app.frame_ms,
                                       .camera = format_camera_pose(app.camera),
                                       .fly_speed = app.fly_speed,
                                   });
            scene.ui();
            ui_end_panel();
        } else if (app.ui.created) {
            // Hidden with F1: nothing is built or drawn, but the UI must
            // still take in the mouse and key events the window keeps
            // sending. Left unprocessed they pile up, and the panel replays
            // them all when it is shown again.
            ui_begin_frame(app.ui, extent, dt);
            ui_cancel_frame();
        }

        const FrameResult result = presenter_frame(
            app.gpu, presenter, app.display.image, extent, [&](VkCommandBuffer cmd) {
                recorded = true;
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
                if (ui_on) ui_render(app.ui, cmd, app.display.view_ui, extent);
                display_image_end_frame(app.display, cmd);
            });
        if (ui_on && !recorded) ui_cancel_frame();   // the frame was abandoned before recording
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

    // The UI is shown in a window, and in a screenshot only when asked for,
    // so image tests see the scene alone. In a screenshot it gets no input
    // and no DPI scaling, so the picture does not depend on the machine. The
    // self-test's window is a real one and runs the UI the way a person
    // would get it.
    const bool screenshot = !options.screenshot_path.empty();
    const bool want_ui = !screenshot || options.ui;
    const bool with_input = !screenshot;

    const bool ok = assets_resolve(options.assets, app.assets) && create_window(app) &&
                    presenter_create(gpu, app.surface, app.presenter) &&
                    display_image_create(gpu, {options.width, options.height}, app.display) &&
                    (!want_ui || ui_create(gpu, app.window, with_input, app.ui)) &&
                    scene.create(gpu, {.target_format = kDisplayFormat, .assets = app.assets}) &&
                    scene.resize(gpu, app.display.extent) && main_loop(app);

    // Every destroy tolerates things that were never created.
    vkDeviceWaitIdle(gpu.device);
    ui_destroy(gpu, app.ui);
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
