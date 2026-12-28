// The camera: where it is, which way it looks, and the two matrices every
// renderer needs from it. Pure maths: no Vulkan, no window.
//
// Conventions (the same as glTF, so loaded scenes need no conversion):
//   - right-handed world, +Y up, distances in metres
//   - at yaw 0 and pitch 0 the camera looks along -Z
//   - positive yaw turns left, positive pitch looks up; angles in degrees
#pragma once

#include <glm/glm.hpp>

#include <string>
#include <string_view>

struct CameraPose {
    glm::vec3 position = {0.0f, 1.5f, 4.0f};
    float yaw = 0.0f;
    float pitch = 0.0f;     // -90 (straight down) .. 90 (straight up)
    float fov_y = 60.0f;    // vertical field of view
};

// Unit vector the camera looks along.
glm::vec3 camera_forward(const CameraPose& pose);

// World space -> view space (camera at the origin, looking along -Z, +Y up).
glm::mat4 camera_view(const CameraPose& pose);

// View space -> Vulkan clip space. Reversed depth (near plane = 1, infinitely
// far = 0), no far plane, and Y flipped so that +Y in the world is towards
// the top of the image. aspect = width / height.
glm::mat4 camera_projection(float fov_y_degrees, float aspect, float near_plane = 0.1f);

// The camera of one frame, as the frame loop remembers it for the next.
struct CameraState {
    glm::mat4 view = glm::mat4(1.0f);
    glm::mat4 proj = glm::mat4(1.0f);
    glm::vec3 position = {};
};
// The same camera, after everything in the world has been moved by `by`: what it saw stays where it was in its picture.
CameraState camera_shifted(const CameraState& camera, glm::vec3 by);

// "x,y,z,yaw,pitch", as --camera takes it and as the UI shows it. fov_y is
// not part of it and is left as it is. Returns false, leaving pose untouched,
// for anything else, including a pitch outside -90..90.
bool parse_camera_pose(std::string_view text, CameraPose& pose);
std::string format_camera_pose(const CameraPose& pose);

// What the person at the controls asked for during one frame.
struct FlyInput {
    glm::vec3 move = {};    // x: right, y: up (world), z: forward; each -1..1
    glm::vec2 look = {};    // degrees: x turns left, y looks up
    bool fast = false;      // 4x speed; on foot: running
    bool jump = false, kneel = false;       // on foot only: these keys are held (base/walker.h)
};

// Turns the head by input.look.
void turn_camera(CameraPose& pose, const FlyInput& input);

// Free-flight camera: turn, then move at `speed` metres per second for `dt`
// seconds. Pitch stops at +-89 degrees so the view never flips over.
void fly_camera_update(CameraPose& pose, const FlyInput& input, float speed, float dt);

// Evens out mouse movement. A mouse reports 125 times a second, a screen
// shows 60 pictures: two reports fall into most frames, one or three into
// some, and the camera would turn in uneven steps. Movement is collected and
// handed out over a few frames; nothing is lost.
struct LookSmoother {
    glm::vec2 waiting = {};
};
glm::vec2 smooth_look(LookSmoother& smoother, glm::vec2 moved, float dt);

// The step to move things by: the mean of the last eight frames. The display
// shows pictures at even intervals even when the program gets to draw them
// at uneven ones. A long frame (a pause) starts the mean anew.
struct StepSmoother {
    static constexpr int kCount = 8;
    float steps[kCount] = {};
    int count = 0, next = 0;
};
float smooth_step(StepSmoother& smoother, float dt);

// A frame's duration as game logic may use it: never negative, never more
// than 0.1 s, so a pause (window drag, breakpoint) does not become a jump.
float clamp_time_step(double seconds);
