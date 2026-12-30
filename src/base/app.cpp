#include "base/app.h"

#include "base/assets.h"
#include "base/benchmark.h"
#include "base/camera.h"
#include "base/camera_path.h"
#include "base/display_image.h"
#include "base/frame_stamps.h"
#include "base/gpu.h"
#include "base/headless.h"
#include "base/image_io.h"
#include "base/laps.h"
#include "base/log.h"
#include "base/pfm.h"
#include "base/platform.h"
#include "base/presenter.h"
#include "base/selftest.h"
#include "base/ui.h"
#include "base/walker.h"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <bitset>
#include <chrono>
#include <cmath>
#include <format>
#include <fstream>
#include <vector>

namespace {

constexpr double kFixedTimeStep = 1.0 / 60.0;
#ifdef NDEBUG
constexpr bool kDebugBuild = false;
#else
constexpr bool kDebugBuild = true;
#endif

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
    int windowed[4] = {};        // x, y, width and height of the window, while it has all of the screen
    double refresh_ms = 0;       // between two pictures of its screen; 0: to be asked, which takes time, so only after it has moved
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    Presenter presenter;
    DisplayImage display;
    VkExtent2D scene_size = {};  // for which the scene has made its images
    GpuTimers timers;
    std::filesystem::path assets;
    CameraPose camera;
    CameraPath path;             // --path
    std::vector<CameraKey> flight;   // --flight
    float flown = 0;             // seconds of it
    bool flying = false;
    CameraPose path_start;
    bool on_foot = false;        // whoever moves the camera walks; otherwise he flies
    Walker walker;
    std::array<WorldRay, kWalkerRays> questions[kFramesInFlight];   // what the walker asked in the last frame of each slot
    std::vector<CameraKey> way;  // --walk
    bool on_its_way = false;     // and nobody has taken over yet
    SceneView view;              // of the coming frame, by whoever moves the camera
    std::bitset<128> pressed;    // Controls::pressed of the coming frame
    CameraState previous;        // the camera of the frame recorded last
    bool cut = true;             // the camera jumps to the next frame's pose
    double scene_time = 0.0;   // seconds
    bool failed = false;         // something went wrong, but the run goes on; it does not count as a success

    Ui ui;
    float fly_speed = kStartFlySpeed;
    std::ofstream trace;         // --trace
    LookSmoother look_smoother;
    StepSmoother steps;
    double input_at = 0.0;       // when mouse and keys were read for this frame
    std::vector<double> input_ages;   // --pace: from there until the frame was handed over, ms
    int mouse_events = 0;        // since the last frame
    double wheel = 0.0;          // mouse wheel notches since the last frame
    bool looking = false;        // right mouse button held: the mouse turns the camera
    double look_x = 0.0, look_y = 0.0;
    glm::vec2 pointer = {};      // Controls::pointer, of a scene that drives
    int captured = 0;            // and its mouse belongs to the window, for so many frames already

    uint64_t pages = 0;          // frames that said what is being waited for, before the first picture
    std::chrono::steady_clock::time_point page_at = {};      // the last of them
    Laps opening;                // from the start of the program to its first picture
    bool open = false;           // it is there

    float frame_ms = static_cast<float>(kFixedTimeStep * 1000.0);   // shown in the panel
    double stats_start = 0.0;
    int stats_frames = 0;
};

// From flying to walking and back. Walking needs a scene that says where its walls are.
void set_on_foot(App& app, bool on_foot)
{
    if (on_foot && !app.scene.answers_rays()) {
        log_info("this scene has nothing to stand on: the camera flies");
        return;
    }
    app.on_foot = on_foot;
    app.on_its_way = false;
    if (on_foot) app.walker = walker_begin(app.camera);
}

// book-begin: fullscreen
// The screen a window is on. Wayland does not tell a program where its window is: then the one that shows the most pictures a second.
GLFWmonitor* screen_of(GLFWwindow* window)
{
    if (GLFWmonitor* all_of_it = glfwGetWindowMonitor(window)) return all_of_it;
    int x = 0, y = 0, width = 0, height = 0, count = 0;
    const bool knows = glfwGetPlatform() != GLFW_PLATFORM_WAYLAND;
    if (knows) glfwGetWindowPos(window, &x, &y);
    glfwGetWindowSize(window, &width, &height);
    GLFWmonitor** screens = glfwGetMonitors(&count);
    GLFWmonitor* fastest = nullptr;
    int most = 0;
    for (int i = 0; i < count; ++i) {
        const GLFWvidmode* mode = glfwGetVideoMode(screens[i]);
        if (!mode) continue;
        int left = 0, top = 0;
        glfwGetMonitorPos(screens[i], &left, &top);
        const int across = x + width / 2 - left, down = y + height / 2 - top;       // the middle of the window decides
        if (knows && across >= 0 && across < mode->width && down >= 0 && down < mode->height) return screens[i];
        if (!fastest || mode->refreshRate > most) fastest = screens[i], most = mode->refreshRate;
    }
    return fastest;
}

int refresh_rate(GLFWwindow* window)
{
    GLFWmonitor* screen = screen_of(window);
    const GLFWvidmode* mode = screen ? glfwGetVideoMode(screen) : nullptr;
    return mode && mode->refreshRate > 0 ? mode->refreshRate : 60;
}

// All of the screen, in the mode it has: no other program notices. The swapchain follows, as it does with any other size.
void set_fullscreen(App& app, bool on)
{
    if (on == (glfwGetWindowMonitor(app.window) != nullptr)) return;
    app.refresh_ms = 0;
    auto& [x, y, width, height] = app.windowed;
    if (!on) {
        glfwSetWindowMonitor(app.window, nullptr, x, y, width, height, GLFW_DONT_CARE);
        return;
    }
    GLFWmonitor* screen = screen_of(app.window);
    const GLFWvidmode* mode = screen ? glfwGetVideoMode(screen) : nullptr;
    if (!mode) return log_warn("no screen to fill");
    if (glfwGetPlatform() != GLFW_PLATFORM_WAYLAND) glfwGetWindowPos(app.window, &x, &y);
    glfwGetWindowSize(app.window, &width, &height);
    glfwSetWindowMonitor(app.window, screen, 0, 0, mode->width, mode->height, mode->refreshRate);
    log_info("full screen: {}x{} at {} Hz", mode->width, mode->height, mode->refreshRate);
}
// book-end: fullscreen

// Controls::Key; 0: nobody asks for this one.
int key_of(int key)
{
    if ((key >= GLFW_KEY_A && key <= GLFW_KEY_Z) || (key >= GLFW_KEY_0 && key <= GLFW_KEY_9) || key == GLFW_KEY_SPACE) return key;      // as in ASCII
    switch (key) {
    case GLFW_KEY_LEFT_SHIFT: case GLFW_KEY_RIGHT_SHIFT: return Controls::Shift;
    case GLFW_KEY_LEFT_CONTROL: case GLFW_KEY_RIGHT_CONTROL: return Controls::Ctrl;
    case GLFW_KEY_TAB: return Controls::Tab;
    case GLFW_KEY_ENTER: case GLFW_KEY_KP_ENTER: return Controls::Enter;
    case GLFW_KEY_UP: return Controls::Up;
    case GLFW_KEY_DOWN: return Controls::Down;
    case GLFW_KEY_LEFT: return Controls::Left;
    case GLFW_KEY_RIGHT: return Controls::Right;
    default: return 0;
    }
}

void on_key(GLFWwindow* window, int key, int, int action, int)
{
    if (action != GLFW_PRESS) return;
    App& app = *static_cast<App*>(glfwGetWindowUserPointer(window));
    if (const int named = key_of(key); named != 0) app.pressed.set(static_cast<size_t>(named));
    if (key == GLFW_KEY_ESCAPE && !app.scene.goes_back()) glfwSetWindowShouldClose(window, GLFW_TRUE);
    if (key == GLFW_KEY_F1) app.ui.visible = !app.ui.visible;
    if (key == GLFW_KEY_F11) set_fullscreen(app, glfwGetWindowMonitor(window) == nullptr);
    if (app.scene.drives()) return;
    if (key == GLFW_KEY_F && !ui_wants_keyboard(app.ui)) set_on_foot(app, !app.on_foot);
    // GLFW's numbers for letters are those of ASCII.
    if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z && std::string_view("WASDEQCF").find(static_cast<char>(key)) == std::string_view::npos && !ui_wants_keyboard(app.ui)) app.scene.pressed(static_cast<char>(key));
}

void on_mouse_move(GLFWwindow* window, double, double)
{
    ++static_cast<App*>(glfwGetWindowUserPointer(window))->mouse_events;
}

void on_window_move(GLFWwindow* window, int, int) { static_cast<App*>(glfwGetWindowUserPointer(window))->refresh_ms = 0; }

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
        input.jump = held(GLFW_KEY_SPACE) > 0.0f;
        input.kneel = held(GLFW_KEY_C) > 0.0f;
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

// For a scene that drives. The panel goes first here as well.
Controls read_controls(App& app)
{
    Controls c;
    GLFWwindow* window = app.window;
    if (glfwGetWindowAttrib(window, GLFW_FOCUSED)) {        // or a key would stay held that is let go somewhere else
        if (!ui_wants_keyboard(app.ui)) {
            c.pressed = app.pressed;
            for (int key = GLFW_KEY_SPACE; key <= GLFW_KEY_LAST; ++key) {
                if (const int named = key_of(key); named != 0 && glfwGetKey(window, key) == GLFW_PRESS) c.held.set(static_cast<size_t>(named));
            }
        }
        if (!ui_wants_mouse(app.ui)) {
            for (int i = 0; i < 3; ++i) c.buttons[i] = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT + i) == GLFW_PRESS;
            c.wheel = static_cast<float>(app.wheel);
        }
    }
    // The mouse may not leave the window in the middle of a fight, or the next shot is a click on something else. So it is held, and the pointer is one of our own that ends at the
    // edge of the picture. With the panel open (F1) it is an ordinary one.
    const bool capture = !app.ui.visible && glfwGetWindowAttrib(window, GLFW_FOCUSED) != 0;
    if (capture != (app.captured > 0)) glfwSetInputMode(window, GLFW_CURSOR, capture ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    app.captured = capture ? app.captured + 1 : 0;
    const bool settles = capture && app.captured < 6;       // to take the mouse is a movement as well, which is told some frames later
    double x = 0, y = 0;
    int width = 0, height = 0;
    glfwGetCursorPos(window, &x, &y);
    glfwGetWindowSize(window, &width, &height);
    if (width > 0 && height > 0) {
        const float half = static_cast<float>(height) * 0.5f, aspect = static_cast<float>(width) / static_cast<float>(height);
        if (c.buttons[2] && !settles) c.looked = glm::vec2(x - app.look_x, app.look_y - y) / half;
        if (settles || (capture && c.buttons[2])) app.pointer = {};
        else if (capture) app.pointer += glm::vec2(x - app.look_x, app.look_y - y) / half;
        else app.pointer = glm::vec2(x - width * 0.5, height * 0.5 - y) / half;
        app.pointer = glm::clamp(app.pointer, glm::vec2(-0.97f * aspect, -0.97f), glm::vec2(0.97f * aspect, 0.97f));
        app.look_x = x, app.look_y = y;
    }
    c.pointer = app.pointer;
    app.pressed.reset();
    app.wheel = 0;
    return c;
}

// The scene says where it looks from.
void let_scene_drive(App& app, const Controls& controls, float dt)
{
    app.view = app.scene.drive(controls, dt);
    app.cut = app.cut || app.view.cut;
    app.camera.position = app.view.position;       // for the panel and the trace; the angles are its own business
    app.camera.fov_y = app.view.fov_y;
}

bool create_window(App& app)
{
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);   // no OpenGL context
    glfwWindowHint(GLFW_AUTO_ICONIFY, GLFW_FALSE);  // whoever clicks on another screen still wants to see this one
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
    glfwSetCursorPosCallback(app.window, on_mouse_move);
    glfwSetWindowPosCallback(app.window, on_window_move);
    if (app.options.fullscreen) set_fullscreen(app, true);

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
bool save_screenshot(App& app, const std::string& file)
{
    // A .pfm holds the light itself, for tests that calculate with it.
    if (file.ends_with(".pfm")) {
        FloatImage light;
        if (!app.scene.read_light(app.gpu, light)) {
            log_error("this scene cannot save its light as a .pfm file");
            return false;
        }
        if (!write_pfm(path_from_text(file), light)) return false;
        log_info("wrote {}", file);
        return true;
    }
    std::vector<uint8_t> pixels;
    if (!display_image_read_pixels(app.gpu, app.display, pixels)) return false;
    const VkExtent2D size = app.display.extent;
    if (!(file.ends_with(".ppm") ? write_ppm(path_from_text(file), size.width, size.height, pixels.data()) : write_png(file, size.width, size.height, pixels.data()))) return false;
    log_info("wrote {} ({}x{})", file, size.width, size.height);
    return true;
}
// book-end: screenshot

// How long a person has waited, and for what. Called when a frame has been handed over; only the first counts.
void tell_first_picture(App& app)
{
    if (app.open) return;
    app.open = true;
    app.opening.lap("first frame");
    log_info("the first picture came {:.0f} ms after the start: {}", app.opening.all_ms(), app.opening.text());
}

// The scene's images follow the display image, which follows the window. Compared with what the scene was told
// last: the window may also change its size while the scene is still making images for another one, and says what it is waiting for.
bool resize_scene(App& app)
{
    const VkExtent2D size = app.display.extent;
    if (size.width == app.scene_size.width && size.height == app.scene_size.height) return true;
    vkDeviceWaitIdle(app.gpu.device);
    app.scene_size = size;
    log_info("drawing {}x{}", size.width, size.height);
    return app.scene.resize(app.gpu, size);
}

// --inject-error resize: somebody pulls at the window while it says what it is waiting for, and at every page anew.
void pull_at_window(App& app)
{
    int before = 0, width = 0, height = 0;
    glfwGetFramebufferSize(app.window, &before, &height);
    glfwSetWindowSize(app.window, before < 1600 ? before + 16 : static_cast<int>(app.options.width), height);
    for (int i = 0; i < 100 && (width == 0 || width == before); ++i) {       // X11 takes its time
        glfwWaitEventsTimeout(0.01);
        glfwGetFramebufferSize(app.window, &width, &height);
    }
}

// book-begin: page
// The scene is still being made. An empty window looks like a program that has died, so it says
// what is going on. No more than ten times a second: each time may wait for the display.
void show_page(App& app, const std::string& doing)
{
    const auto now = std::chrono::steady_clock::now();
    const bool pulled = app.options.inject_error == "resize";
    if (app.pages > 0 && now - app.page_at < std::chrono::milliseconds(100) && !pulled) return;
    app.page_at = now;
    if (pulled) pull_at_window(app);
    glfwPollEvents();
    int width = 0, height = 0;
    glfwGetFramebufferSize(app.window, &width, &height);
    Presenter& presenter = app.presenter;
    if (width == 0 || height == 0 || !presenter_prepare(app.gpu, presenter, width, height) || presenter.stale ||
        !display_image_resize(app.gpu, app.display, presenter.swapchain.extent) || presenter_acquire(app.gpu, presenter) != FrameResult::Presented) {
        return;     // whatever it is, the main loop will meet it again
    }
    const std::filesystem::path model = path_from_text(app.options.model);
    ui_begin_frame(app.ui, app.display.extent, 0.0f);
    ui_page(app.ui, "opening " + (model.empty() ? app.options.scene : path_text(model.stem())), doing);
    const FrameResult shown = presenter_frame(app.gpu, presenter, app.display.image, app.display.extent, [&](VkCommandBuffer cmd) {
        display_image_begin_frame(app.display, cmd);
        display_image_clear(app.display, cmd);
        ui_render(app.ui, cmd, app.display.view_ui, app.display.extent);
        display_image_end_frame(app.display, cmd);
    });
    if (shown != FrameResult::Presented) return;
    if (app.pages++ == 0) log_info("the window is open; it says what it is waiting for");
}
// book-end: page

// book-begin: frame
// Builds the UI for the coming frame. Returns true if there is one to draw.
bool prepare_ui(App& app, float dt)
{
    if (!app.ui.created) return false;
    const VkExtent2D extent = app.display.extent;
    ui_begin_frame(app.ui, extent, dt);
    const bool drives = app.scene.drives();
    if (drives) app.scene.hud(ui_size());
    if (!app.ui.visible && !drives) {
        // Hidden with F1: nothing is built or drawn, but the UI must still
        // take in the mouse and key events the window keeps sending. Left
        // unprocessed they pile up, and the panel replays them all when it
        // is shown again.
        ui_cancel_frame();
        return false;
    }
    if (drives) ui_hide_pointer(app.ui);
    if (!app.ui.visible) return true;
    ui_begin_panel(app.ui, {
                               .gpu_name = app.gpu.name,
                               .extent = extent,
                               .frame_ms = app.frame_ms,
                               .camera = format_camera_pose(app.camera),
                               .moving = drives ? std::string("the scene drives")
                                         : app.flying    ? app.on_foot ? "a flight, until you walk" : "a flight, until you take over"
                                         : app.on_foot ? std::string("on foot, F: fly")
                                                       : std::format("flying {:.1f} m/s, F: walk", app.fly_speed),
                               .gpu_times = app.window ? std::span<const PassTime>(app.timers.results) : std::span<const PassTime>(),
                           });
    app.scene.ui();
    ui_end_panel();
    return true;
}

bool apply_setting(App& app, const Setting& setting)
{
    if (app.scene.set(setting.name, setting.value)) return true;
    log_error("scene '{}' has no setting '{}'", app.options.scene, setting.name);
    return false;
}

// What the command line wants to happen in the middle of a run, as if
// somebody used the panel: --set name=value@frame, --inject-error memory.
void follow_script(App& app, uint64_t index)
{
    for (const Setting& s : app.options.settings) {
        if (s.frame > 0 && s.frame == index && !apply_setting(app, s)) app.failed = true;
    }
    app.gpu.out_of_memory = app.options.inject_error == "memory" && index >= 3 && index < 6;
}

// Records one frame into the display image. The same for a window and for a
// screenshot; it does not know which of the two it is drawing for.
void record_frame(App& app, VkCommandBuffer cmd, uint32_t slot, uint64_t index, float dt, bool ui_on)
{
    follow_script(app, index);
    const VkExtent2D extent = app.display.extent;
    if (extent.width != app.scene_size.width || extent.height != app.scene_size.height) {
        if (!app.failed) log_error("frame {} is {}x{}, but the scene was told {}x{}", index, extent.width, extent.height, app.scene_size.width, app.scene_size.height);
        app.failed = true;
    }
    const float aspect = static_cast<float>(extent.width) / static_cast<float>(extent.height);
    const bool driven = app.scene.drives();
    const glm::mat4 view = driven ? app.view.view : camera_view(app.camera);
    const glm::mat4 proj = camera_projection(app.camera.fov_y, aspect);
    const CameraState now = {view, proj, app.camera.position};
    const bool cut = app.cut;
    if (cut) app.previous = now;
    else if (driven && app.view.shifted != glm::vec3(0)) app.previous = camera_shifted(app.previous, app.view.shifted);

    const uint32_t frame_timer = gpu_timer_begin(&app.timers, cmd, "frame");
    display_image_begin_frame(app.display, cmd);
    const uint32_t scene_timer = gpu_timer_begin(&app.timers, cmd, "scene");
    const bool drawn = app.scene.draw({
        .cmd = cmd,
        .target = app.display.view,
        .extent = extent,
        .time = app.scene_time,
        .dt = dt,
        .index = index,
        .slot = slot,
        .timers = &app.timers,
        .view = view,
        .proj = proj,
        .view_proj = proj * view,
        .camera_position = app.camera.position,
        .previous = app.previous,
        .cut = cut,
        .rays = app.on_foot && !app.flying ? std::span<const WorldRay>(app.questions[slot]) : std::span<const WorldRay>(),
    });
    if (!drawn) {
        if (!app.failed) log_error("frame {} could not be drawn and stays black", index);
        app.failed = true;
        display_image_clear(app.display, cmd);
    }
    app.previous = now;
    app.cut = false;
    gpu_timer_end(&app.timers, cmd, scene_timer);
    if (ui_on) {
        const uint32_t ui_timer = gpu_timer_begin(&app.timers, cmd, "ui");
        ui_render(app.ui, cmd, app.display.view_ui, extent);
        gpu_timer_end(&app.timers, cmd, ui_timer);
    }
    display_image_end_frame(app.display, cmd);
    gpu_timer_end(&app.timers, cmd, frame_timer);
}
// book-end: frame

// book-begin: on-foot
// One frame on foot. First what the card has found out about the questions of the last frame in this slot, then a
// step, then the next questions. The camera moves in the frame in which a key is read; only what is known of the walls is older.
void go_on_foot(App& app, uint32_t slot, const FlyInput& input, float dt)
{
    walker_learn(app.walker, app.questions[slot], app.scene.answers(slot));
    const WalkerFate fate = walker_step(app.walker, input, app.camera, dt);
    if (fate == WalkerFate::PutBack) app.cut = true;
    if (fate == WalkerFate::NoGround) {
        log_info("there is no ground below: the camera flies");
        app.on_foot = false;
    }
    walker_rays(app.walker, app.questions[slot]);
}
// book-end: on-foot

// --trace: a line for each frame. looked: by the mouse, before that is evened out.
void write_trace(App& app, double now, float dt, const FlyInput& input, glm::vec2 looked)
{
    if (!app.trace.is_open()) return;
    const CameraPose& c = app.camera;
    app.trace << std::format("{:.6f},{:.6f},{},{},{:.4f},{:.4f},{},{},{},{:.4f},{:.4f},{:.4f},{:.4f},{:.4f}\n", now, dt, app.mouse_events, app.looking ? 1 : 0, looked.x, looked.y,
                             input.move.x, input.move.y, input.move.z, c.position.x, c.position.y, c.position.z, c.yaw, c.pitch) << std::flush;      // somebody may be reading along (tests/press_keys.py)
}

// --path, --flight and --walk without a window: puts the camera where it belongs in this frame.
void follow_path(App& app, uint32_t slot, uint64_t index)
{
    const float dt = static_cast<float>(kFixedTimeStep);
    if (app.scene.drives()) return let_scene_drive(app, {}, dt);
    const float seconds = static_cast<float>(static_cast<double>(index) * kFixedTimeStep);
    if (app.on_foot && !app.flying) {
        // The first questions are answered after two frames. Until then nobody walks.
        FlyInput input;
        if (index >= kFramesInFlight && app.on_its_way) input = walker_follow(app.way, seconds, app.camera);
        if (index >= kFramesInFlight && app.path.kind == CameraPath::Kind::Walk) input = {.move = app.path.step, .look = {app.path.degrees, 0}, .fast = app.path.fast};
        go_on_foot(app, slot, input, dt);
        write_trace(app, app.scene_time, dt, input, input.look);
        return;
    }
    if (app.flying) app.camera = camera_flight_pose(app.flight, static_cast<float>(static_cast<double>(index) * kFixedTimeStep));
    if (app.path.kind == CameraPath::Kind::None) return;
    app.camera = camera_path_pose(app.path, app.path_start, index);
    if (camera_path_cuts(app.path, index)) app.cut = true;
}

// --flight in a window: over and over, until somebody takes the controls.
void fly_along(App& app, const FlyInput& input, float dt)
{
    if (glfwGetKey(app.window, GLFW_KEY_F2) == GLFW_PRESS && !app.flight.empty()) app.flying = true;
    if (input.move != glm::vec3(0) || app.looking) app.flying = false;
    if (!app.flying) return;
    app.flown += dt;
    if (app.flown >= app.flight.back().seconds) {
        app.flown = 0;
        app.cut = true;
    }
    app.camera = camera_flight_pose(app.flight, app.flown);
}

// Whoever sits in front of the window moves the camera, or a flight or a walk does until somebody takes over.
void move_camera(App& app, uint32_t slot, FlyInput input, float dt)
{
    const bool flew = app.flying;
    fly_along(app, input, dt);
    if (app.flying) return;
    if (app.on_its_way) {
        app.on_its_way = input.move == glm::vec3(0) && !input.jump && !input.kneel && !app.looking;
        if (app.on_its_way) input = walker_follow(app.way, app.flown, app.camera);
        app.flown += dt;
    } else if (app.on_foot && flew) {
        app.walker = walker_begin(app.camera);
    }
    if (app.on_foot) go_on_foot(app, slot, input, dt);
    else fly_camera_update(app.camera, input, app.fly_speed, dt);
}

bool load_flight(App& app)
{
    const std::string& file = app.options.flight.empty() ? app.options.walk : app.options.flight;
    if (file.empty()) return true;
    std::vector<uint8_t> bytes;
    uint32_t line = 0;
    std::vector<CameraKey> keys;
    if (!read_file(path_from_text(file), bytes) ||
        !parse_camera_flight({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, keys, line)) {
        log_error("cannot use the flight '{}': {}", file,
                  bytes.empty() ? "nothing to read" : line == 0 ? "fewer than two places" : std::format("line {} is not: seconds x y z yaw pitch", line));
        return false;
    }
    if (app.options.flight.empty()) {
        app.camera = keys.front().pose;
        app.way = std::move(keys);
        return true;
    }
    app.flight = std::move(keys);
    app.flying = true;
    return true;
}

// --screenshot: a fixed number of frames with a fixed time step, no window.
bool run_headless(App& app)
{
    const uint32_t frames = std::max(app.options.frames, app.scene.least_frames());
    log_info("rendering {} frame(s) without a window", frames);
    const float dt = static_cast<float>(kFixedTimeStep);
    // book-begin: record
    // --record: before a frame is drawn, the one before it is saved.
    const std::string& file = app.options.screenshot_path;
    const size_t dot = std::min(file.rfind('.'), file.size());
    const auto save = [&](uint64_t frame) {
        return save_screenshot(app, app.options.record == 0 ? file : std::format("{}_{:04}{}", file.substr(0, dot), frame, file.substr(dot)));
    };
    const bool ok = headless_run(app.gpu, frames, [&](VkCommandBuffer cmd, uint32_t slot, uint64_t index) {
        if (index > 0 && index + app.options.record > frames) {
            if (vkDeviceWaitIdle(app.gpu.device) != VK_SUCCESS || !save(index - 1)) app.failed = true;
        }
    // book-end: record
        if (index > 0) tell_first_picture(app);
        gpu_timers_begin_frame(app.timers, cmd, slot);
        follow_path(app, slot, index);
        const bool ui_on = prepare_ui(app, dt);
        record_frame(app, cmd, slot, index, dt, ui_on);
        app.scene_time += dt;
    }, app.options.late);
    if (app.on_foot) log_info("on foot, he {} at {:.4f} {:.4f} {:.4f}", app.walker.stands ? "stands" : "is in the air", app.walker.feet.x, app.walker.feet.y, app.walker.feet.z);
    return ok && save(frames - 1) && !app.failed;
}

// --benchmark: the same frames, as fast as possible, their GPU times kept.
// book-begin: benchmark
bool run_benchmark(App& app)
{
    using Clock = std::chrono::steady_clock;
    const uint32_t total = Benchmark::kWarmupFrames + app.options.frames;
    const float dt = static_cast<float>(kFixedTimeStep);
    log_info("benchmark: {} frames after {} to warm up", app.options.frames, Benchmark::kWarmupFrames);

    // Better now than after the run.
    if (!std::ofstream(app.options.benchmark_path, std::ios::app)) {
        log_error("cannot write '{}'", app.options.benchmark_path);
        return false;
    }
    Benchmark benchmark;
    Clock::time_point start = Clock::now(), last = start;
    std::chrono::duration<double, std::milli> at_work{};        // of the processor
    const bool ok = headless_run(app.gpu, total, [&](VkCommandBuffer cmd, uint32_t slot, uint64_t index) {
        const Clock::time_point begin = Clock::now();
        if (index > 0) tell_first_picture(app);
        if (index == Benchmark::kWarmupFrames) start = begin;
        if (index > Benchmark::kWarmupFrames) benchmark.clock.push_back(std::chrono::duration<double, std::milli>(begin - last).count());
        last = begin;
        if (gpu_timers_begin_frame(app.timers, cmd, slot)) benchmark_add(benchmark, app.timers.results);
        frame_stamp("reading the card's times");
        follow_path(app, slot, index);
        const bool ui_on = prepare_ui(app, dt);
        record_frame(app, cmd, slot, index, dt, ui_on);
        app.scene_time += dt;
        if (index >= Benchmark::kWarmupFrames) at_work += Clock::now() - begin;
        vmaSetCurrentFrameIndex(app.gpu.allocator, static_cast<uint32_t>(index));       // or it would remember older numbers for a while
        frame_stamp("recording");
        benchmark.memory.push_back(static_cast<double>(gpu_memory(app.gpu).taken) / (1024.0 * 1024.0));
        frame_stamp("asking for the card's memory");
    });
    if (!ok || app.failed) return false;
    const std::chrono::duration<double, std::milli> elapsed = Clock::now() - start;

    // The last frames were still in flight when the loop ended.
    for (uint32_t i = 0; i < kFramesInFlight; ++i) {
        if (gpu_timers_collect(app.timers, (total + i) % kFramesInFlight)) benchmark_add(benchmark, app.timers.results);
    }
    return benchmark_report(benchmark,
                            {
                                .gpu = app.gpu.name,
                                .scene = app.options.scene,
                                .camera = format_camera_pose(app.path.kind == CameraPath::Kind::None ? app.camera : app.path_start),
                                .model = path_text(path_from_text(app.options.model).filename()),
                                .settings = benchmark_settings(app.options),
                                .build = std::string(kDebugBuild ? "debug" : "release") + (app.gpu.messenger ? "+validation" : ""),
                                .width = app.options.width,
                                .height = app.options.height,
                                .wall_ms_per_frame = elapsed.count() / app.options.frames,
                                .processor_ms_per_frame = at_work.count() / app.options.frames,
                            },
                            app.options.benchmark_path);
}
// book-end: benchmark

// --pace: how evenly frames followed each other.
bool report_pace(App& app, const std::vector<double>& starts)
{
    std::vector<double> gaps;
    for (size_t i = 1; i < starts.size(); ++i) gaps.push_back((starts[i] - starts[i - 1]) * 1000.0);
    const Summary s = summarize(gaps);
    size_t late = 0;
    for (double gap : gaps) late += gap > s.median * 1.5 + 0.5;
    const Swapchain& sc = app.presenter.swapchain;
    log_info("pace: {:.1f} frames per second on a {} Hz screen, {}x{}{}, present mode {}, {} images",
             1000.0 * static_cast<double>(gaps.size()) / ((starts.back() - starts.front()) * 1000.0),
             refresh_rate(app.window), sc.extent.width, sc.extent.height, glfwGetWindowMonitor(app.window) ? " (all of it)" : "",
             sc.mode == VK_PRESENT_MODE_MAILBOX_KHR     ? "mailbox"
             : sc.mode == VK_PRESENT_MODE_IMMEDIATE_KHR ? "immediate"
                                                        : "fifo",
             sc.images.size());
    log_info("pace: between frames median {:.2f} ms, p95 {:.2f}, min {:.2f}, max {:.2f}; {} of {} late", s.median, s.p95,
             s.min, s.max, late, gaps.size());
    const Summary age = summarize(app.input_ages);
    log_info("pace: mouse and keys were read {:.2f} ms before a frame was handed over (median; p95 {:.2f})", age.median, age.p95);
    return true;
}

bool main_loop(App& app)
{
    const bool scripted = app.options.selftest;
    Presenter& presenter = app.presenter;
    SelfTest selftest;
    double last_time = glfwGetTime();

    // book-begin: main-loop
    std::vector<double> starts;   // --pace: when each frame began
    while (!glfwWindowShouldClose(app.window)) {
        glfwPollEvents();
        if (app.options.pace_frames > 0) {
            // The first second is start-up.
            if (presenter.presented >= 60) starts.push_back(glfwGetTime());
            if (starts.size() > app.options.pace_frames) return report_pace(app, starts);
        }
        if (app.options.selftest &&
            !selftest.step(app.window, presenter.presented, presenter.swapchain.extent, &app.ui)) {
            return false;
        }

        int width = 0, height = 0;
        glfwGetFramebufferSize(app.window, &width, &height);
        // Minimised: render nothing, do not spin. On Windows the area is gone then; X11 keeps the area and says it in words. Wayland does not tell a program: there
        // it goes on, as fast as the desktop takes the pictures of a window that nobody sees.
        if (width == 0 || height == 0 || glfwGetWindowAttrib(app.window, GLFW_ICONIFIED)) {
            glfwWaitEventsTimeout(0.05);
            continue;
        }
        if (!presenter_prepare(app.gpu, presenter, width, height)) return false;
        if (presenter.stale) continue;   // became minimised meanwhile

        // The display image follows the window size.
        if (!display_image_resize(app.gpu, app.display, presenter.swapchain.extent) || !resize_scene(app)) return false;

        // Wait for the display first, and only then look at mouse and keys:
        // the other way round, a movement would be a whole frame old before
        // anything is drawn with it.
        // While the GPU needs little of the time between two pictures, wait
        // for the newest one; otherwise let one queue up.
        double gpu_ms = 0.0;
        for (const PassTime& pass : app.timers.results) gpu_ms = std::max(gpu_ms, pass.ms);
        if (app.refresh_ms == 0) app.refresh_ms = 1000.0 / refresh_rate(app.window);
        presenter_wait_shown(app.gpu, presenter, pictures_in_line(gpu_ms, app.refresh_ms));
        const FrameResult ready = presenter_acquire(app.gpu, presenter);
        if (ready == FrameResult::Failed) return false;
        if (ready == FrameResult::Skipped) continue;
        glfwPollEvents();

        // Scripted runs use a fixed time step so their images are reproducible.
        // Otherwise the step is the real time since the last frame, clamped
        // so that a pause does not turn into a jump.
        const double now = glfwGetTime();
        const float dt = scripted ? static_cast<float>(kFixedTimeStep)
                                  : smooth_step(app.steps, clamp_time_step(now - last_time));
        last_time = now;

        // Only a person at the controls moves the camera; scripted runs keep
        // the pose they were started with.
        if (app.scene.drives()) {
            app.input_at = glfwGetTime();
            const Controls controls = read_controls(app);
            let_scene_drive(app, scripted || app.options.pace_frames > 0 ? Controls{} : controls, dt);
            write_trace(app, now, dt, {}, controls.pointer);
            app.mouse_events = 0;
        } else if (!scripted) {
            app.input_at = glfwGetTime();
            FlyInput input = read_fly_input(app);
            const glm::vec2 raw_look = input.look;
            input.look = smooth_look(app.look_smoother, input.look, dt);
            if (app.options.pace_frames > 0) input = {.look = {app.flying ? 0.0f : 40.0f * dt, 0.0f}};   // turns or flies by itself
            move_camera(app, presenter.frame_index, input, dt);
            write_trace(app, now, dt, input, raw_look);
            app.mouse_events = 0;
        }
        if (!scripted) {
            // The frame time shown is the real one, averaged so it is readable.
            ++app.stats_frames;
            if (now - app.stats_start >= kStatsInterval) {
                app.frame_ms = static_cast<float>((now - app.stats_start) * 1000.0 / app.stats_frames);
                app.stats_start = now;
                app.stats_frames = 0;
            }
        }

        const bool ui_on = prepare_ui(app, dt);
        bool recorded = false;
        const FrameResult result =
            presenter_frame(app.gpu, presenter, app.display.image, app.display.extent, [&](VkCommandBuffer cmd) {
                recorded = true;
                gpu_timers_begin_frame(app.timers, cmd, presenter.frame_index);
                record_frame(app, cmd, presenter.frame_index, presenter.presented - app.pages, dt, ui_on);
            });
        if (ui_on && !recorded) ui_cancel_frame();   // the frame was abandoned before recording
        if (result == FrameResult::Failed) return false;
        if (result == FrameResult::Skipped) continue;
        tell_first_picture(app);
        app.scene_time += dt;
        if (!starts.empty()) app.input_ages.push_back((glfwGetTime() - app.input_at) * 1000.0);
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

// --set, before the scene is created: some settings decide how it is.
bool apply_settings(App& app)
{
    return std::all_of(app.options.settings.begin(), app.options.settings.end(),
                       [&](const Setting& s) { return s.frame > 0 || apply_setting(app, s); });
}

bool place_camera(App& app)
{
    // The scene says where the camera starts; --camera overrides position
    // and angles (already checked by the option parser).
    app.camera = app.scene.start_pose();
    if (!app.options.camera.empty()) parse_camera_pose(app.options.camera, app.camera);
    if (!app.options.path.empty()) parse_camera_path(app.options.path, app.path);
    app.path_start = app.camera;
    if (!app.options.trace_path.empty()) {
        app.trace.open(app.options.trace_path);
        app.trace << "time,dt,mouse_events,looking,look_x,look_y,move_x,move_y,move_z,x,y,z,yaw,pitch\n";
    }
    if (!load_flight(app)) return false;
    const bool walks = !app.way.empty() || app.path.kind == CameraPath::Kind::Walk;
    if (app.options.on_foot || walks) set_on_foot(app, true);
    if (walks && !app.on_foot) return false;
    app.on_its_way = !app.way.empty();
    return true;
}

bool run_scene(const Options& options, Gpu& gpu, Scene& scene, bool headless, const Laps& opening)
{
    App app = {.options = options, .gpu = gpu, .scene = scene};
    app.opening = opening;
    const auto lap = [&](const char* name) { app.opening.lap(name); return true; };
    // A self-test counts its frames, and nobody looks at them.
    const auto tell = [&](const std::string& doing) {
        if (app.window && !options.selftest) show_page(app, doing);
        return true;
    };

    // The UI is shown in a window, and in a screenshot only when asked for,
    // so image tests see the scene alone. Without a window it gets no input
    // and no DPI scaling, so the picture does not depend on the machine.
    const bool want_ui = !headless || options.ui || scene.drives();
    app.ui.visible = options.ui || (!headless && !scene.drives());

    if (options.present == "mailbox") app.presenter.swapchain.wanted_mode = VK_PRESENT_MODE_MAILBOX_KHR;
    if (options.present == "immediate") app.presenter.swapchain.wanted_mode = VK_PRESENT_MODE_IMMEDIATE_KHR;

    const bool ok = assets_resolve(options.assets, app.assets) &&
                    (headless || (create_window(app) && presenter_create(gpu, app.surface, app.presenter))) &&
                    gpu_timers_create(gpu, app.timers) &&
                    display_image_create(gpu, {options.width, options.height}, app.display) &&
                    (!want_ui || ui_create(gpu, app.window, !headless, app.ui)) && tell("reading the model") && lap("window") &&
                    apply_settings(app) &&
                    scene.create(gpu, {.target_format = kDisplayFormat, .assets = app.assets, .things = options.things, .textures = options.textures, .model = options.model,
                                       .environment = options.environment, .lamps = options.lamps,
                                       .interactive = !headless && !options.selftest && options.pace_frames == 0, .tell = tell}) && lap("scene") &&
                    place_camera(app) &&
                    resize_scene(app) && lap("its images") &&
                    (!headless                        ? main_loop(app)
                     : options.benchmark_path.empty() ? run_headless(app)
                                                      : run_benchmark(app));

    // Every destroy tolerates things that were never created.
    vkDeviceWaitIdle(gpu.device);
    ui_destroy(gpu, app.ui);
    scene.destroy(gpu);
    display_image_destroy(gpu, app.display);
    gpu_timers_destroy(gpu, app.timers);
    presenter_destroy(gpu, app.presenter);
    if (app.surface) vkDestroySurfaceKHR(gpu.instance, app.surface, nullptr);
    if (app.window) glfwDestroyWindow(app.window);
    return ok;
}

}   // namespace

int app_run(const Options& options, Scene& scene)
{
    Laps opening;
    log_open("vkplay.log");
    // Only a visible window needs the window system.
    const bool headless = options.list_gpus || !options.screenshot_path.empty() || !options.benchmark_path.empty();
    if (!headless && !glfwInit()) {
        log_error("GLFW could not be initialised");
        return 1;
    }

    const GpuDesc desc = {
        .validate = options.validate || kDebugBuild,
        .validate_required = options.validate,
        .validate_shaders = options.validate_shaders,
        .present = !headless,
        .selector = options.gpu,
        .shader_stats = options.shader_stats,
        .dlss = true,   // enabled where offered; started only when a scene asks for it
    };
    Gpu gpu;
    bool ok = gpu_create(desc, gpu);
    opening.lap("card");
    if (ok) {
        if (!options.inject_error.empty()) gpu_inject_error(gpu, options.inject_error);
        if (!options.list_gpus) ok = run_scene(options, gpu, scene, headless, opening);
        gpu_destroy(gpu);
    }
    if (!headless) glfwTerminate();

    // book-begin: exit-codes
    if (!ok) return 1;
    if (validation_error_count() > 0) {
        log_error("{} validation error(s) were reported", validation_error_count());
        return 3;
    }
    return 0;
    // book-end: exit-codes
}
