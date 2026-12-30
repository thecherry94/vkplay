// What every scene implements. The foundation owns the window, the
// swapchain, synchronisation, the camera, the UI and screenshots; a scene
// owns its pipelines and resources and records its own Vulkan draw calls.
#pragma once

#include "base/camera.h"
#include "base/controls.h"
#include "base/gpu.h"
#include "base/gpu_timers.h"
#include "base/pfm.h"
#include "base/world_ray.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>

// Handed to a scene once, when it is created.
struct SceneInit {
    VkFormat target_format = VK_FORMAT_UNDEFINED;   // format of the image the scene draws into
    std::filesystem::path assets;                   // assets folder; empty if none was found (see base/assets.h)
    std::filesystem::path things;                   // --things: a script of what comes and goes; empty: nothing does
    std::filesystem::path textures;                 // --textures: where compressed textures are kept; empty: where they always are
    std::filesystem::path model;                    // --model; empty if not given
    std::filesystem::path environment;              // --environment: photograph (.hdr) that lights the scene; or empty
    std::filesystem::path lamps;                    // --lamps: a script of lamps that come and go; or empty
    // Somebody sits in front of it. Otherwise it is a screenshot, a benchmark
    // or a script, whose results must not depend on what is comfortable.
    bool interactive = false;
    // Call it between the steps of a long `create`, or while waiting: the window then says what is being done.
    std::function<void(const std::string& doing)> tell = [](const std::string&) {};
};

// Handed to a scene once per frame.
struct SceneFrame {
    VkCommandBuffer cmd = VK_NULL_HANDLE;   // record into this
    // The display image: already in COLOR_ATTACHMENT_OPTIMAL, contents
    // undefined. The scene must fill all of it and leave the layout as is.
    VkImageView target = VK_NULL_HANDLE;
    VkExtent2D extent = {};                 // size of the target; resize() was called if it changed
    double time = 0.0;                      // seconds; the sum of all dt so far
    float dt = 0.0f;                        // seconds since the previous frame, at most 0.1; exactly 1/60 in scripted runs
    uint64_t index = 0;                     // frames presented so far
    // Which of the kFramesInFlight frame slots this frame uses. Data the GPU
    // reads during the frame (uniform buffers) must exist once per slot,
    // because the previous frame may still be executing.
    uint32_t slot = 0;

    // For timing the scene's own passes: gpu_timer_begin(frame.timers, ...).
    GpuTimers* timers = nullptr;

    // The camera, see base/camera.h. view_proj = proj * view.
    glm::mat4 view = glm::mat4(1.0f);
    glm::mat4 proj = glm::mat4(1.0f);
    glm::mat4 view_proj = glm::mat4(1.0f);
    glm::vec3 camera_position = {};

    // The same camera in the previous frame. In the first frame, and when
    // the camera jumped, `cut` is set and this is the current camera: nothing
    // from earlier frames may show.
    CameraState previous;
    bool cut = true;

    // What the program wants to know about the scene, such as where a walker's ground is: at most kMostWorldRays
    // (world_rays.h). Usually none. Scene::answers has the answers when this frame is done.
    std::span<const WorldRay> rays;
};

// book-begin: scene-view
// Where a scene that drives itself looks from in the coming frame.
struct SceneView {
    glm::mat4 view = glm::mat4(1.0f);       // any orientation
    glm::vec3 position = {};
    float fov_y = 60.0f;                    // degrees
    // Everything in the world has been moved by this much since the last frame, the camera too. Nobody sees that: what is remembered of the frame before moves along.
    glm::vec3 shifted = {};
    bool cut = false;                       // the last picture has nothing to do with this one
};
// book-end: scene-view

class Scene {
public:
    virtual ~Scene() = default;

    // Create pipelines and resources. Log the reason and return false on
    // failure; destroy() is still called afterwards.
    virtual bool create(Gpu& gpu, const SceneInit& init) = 0;

    // The target's size: called once after create() and again whenever it
    // changes, always with the GPU idle. The place to (re)create images that
    // must match it, such as a depth buffer.
    virtual bool resize(Gpu& gpu, VkExtent2D extent)
    {
        (void)gpu;
        (void)extent;
        return true;
    }

    // Record one frame. False: it cannot be drawn, and nothing was recorded.
    // The frame is black then, and the next one is asked for all the same: a
    // window goes on, so that a setting can be taken back.
    virtual bool draw(const SceneFrame& frame) = 0;

    // The scene's own controls: ImGui widgets, placed inside the base's panel.
    virtual void ui() {}

    // Changes one setting by name (--set name=value). Called before create(),
    // so that a setting can decide how the scene is made. Returns false if
    // there is no such setting.
    virtual bool set(std::string_view name, float value)
    {
        (void)name;
        (void)value;
        return false;
    }

    // Somebody has pressed a letter that the program itself has no use for ('A' to 'Z').
    virtual void pressed(char letter) { (void)letter; }

    // Whether it takes keys and mouse itself, as a game does. Always the same answer, also before create(). Then fly camera, walker, --camera and
    // flights rest; F1 and F11 stay with the program, and so does Esc unless it means "back" just now.
    virtual bool drives() const { return false; }
    // Esc went down. True: the scene has gone back a step, and the window stays open.
    virtual bool goes_back() { return false; }
    // Then, once before each draw(): what somebody does, and where the scene looks from now. dt as in SceneFrame.
    virtual SceneView drive(const Controls& controls, float dt)
    {
        (void)controls;
        (void)dt;
        return {};
    }
    // And after that: lines and words over the finished picture, by Dear ImGui's draw lists. size: of the picture, in ImGui's units.
    // The panel has nothing to do with it: F1 leaves it alone, and screenshots show it.
    virtual void hud(glm::vec2 size) { (void)size; }

    // How many frames a screenshot takes at least; asked after resize(). For
    // scenes whose picture gets better over several frames.
    virtual uint32_t least_frames() const { return 1; }
    // The light of the last frame as numbers, before tone mapping, for a
    // screenshot into a .pfm file. The GPU is idle.
    virtual bool read_light(Gpu&, FloatImage&) { return false; }

    // Whether it answers SceneFrame::rays. Only then can one walk there.
    virtual bool answers_rays() const { return false; }
    // The answers to the last frame in this slot, one per ray, once the GPU has finished it; empty if it had none.
    virtual std::span<const WorldHit> answers(uint32_t slot)
    {
        (void)slot;
        return {};
    }

    // Where the camera starts unless --camera says otherwise. Asked after create().
    virtual CameraPose start_pose() const { return {}; }

    // Release everything create() and resize() made. The GPU is idle when
    // this is called.
    virtual void destroy(Gpu& gpu) = 0;
};
