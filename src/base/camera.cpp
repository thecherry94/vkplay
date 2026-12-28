#include "base/camera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>

namespace {

constexpr float kFastFactor = 4.0f;
constexpr float kMaxFlyPitch = 89.0f;
constexpr float kMaxTimeStep = 0.1f;

// Whole string must be one finite number.
bool parse_float(std::string_view text, float& out)
{
    if (text.empty()) return false;
    const char* end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(text.data(), end, out);
    return ec == std::errc() && ptr == end && std::isfinite(out);
}

}   // namespace

// book-begin: forward
glm::vec3 camera_forward(const CameraPose& pose)
{
    const float yaw = glm::radians(pose.yaw);
    const float pitch = glm::radians(pose.pitch);
    return {-std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
}
// book-end: forward

// book-begin: view
glm::mat4 camera_view(const CameraPose& pose)
{
    // The camera's place in the world is: move to position, turn by yaw
    // about Y, tilt by pitch about X. The view matrix is the inverse, so the
    // same steps backwards with opposite signs. Built from rotations rather
    // than a "look at" so that looking straight up or down is no special case.
    glm::mat4 view(1.0f);
    view = glm::rotate(view, glm::radians(-pose.pitch), glm::vec3(1, 0, 0));
    view = glm::rotate(view, glm::radians(-pose.yaw), glm::vec3(0, 1, 0));
    view = glm::translate(view, -pose.position);
    return view;
}
// book-end: view

// book-begin: shifted
CameraState camera_shifted(const CameraState& camera, glm::vec3 by)
{
    CameraState shifted = camera;
    shifted.position += by;
    // From the new place, not on top of the old matrix: there the sum of two large numbers would leave a rough one behind.
    const glm::mat3 turn = glm::mat3(camera.view);
    shifted.view[3] = glm::vec4(-(turn * shifted.position), 1.0f);
    return shifted;
}
// book-end: shifted

// book-begin: projection
glm::mat4 camera_projection(float fov_y_degrees, float aspect, float near_plane)
{
    const float f = 1.0f / std::tan(glm::radians(fov_y_degrees) * 0.5f);

    // GLM matrices are indexed [column][row].
    glm::mat4 m(0.0f);
    m[0][0] = f / aspect;    // x_clip = x * f / aspect
    m[1][1] = -f;            // y_clip = -y * f      (Vulkan's clip space has Y down)
    m[2][3] = -1.0f;         // w_clip = -z          (distance in front of the camera)
    m[3][2] = near_plane;    // z_clip = near        so depth = near / distance: 1 at the near plane, -> 0 far away
    return m;
}
// book-end: projection

bool parse_camera_pose(std::string_view text, CameraPose& pose)
{
    float values[5] = {};
    size_t count = 0;
    while (true) {
        const size_t comma = text.find(',');
        if (count == 5 || !parse_float(text.substr(0, comma), values[count])) return false;
        ++count;
        if (comma == std::string_view::npos) break;
        text.remove_prefix(comma + 1);
    }
    if (count != 5 || values[4] < -90.0f || values[4] > 90.0f) return false;

    pose.position = {values[0], values[1], values[2]};
    pose.yaw = values[3];
    pose.pitch = values[4];
    return true;
}

std::string format_camera_pose(const CameraPose& pose)
{
    return std::format("{:.2f},{:.2f},{:.2f},{:.2f},{:.2f}", pose.position.x, pose.position.y, pose.position.z,
                       pose.yaw, pose.pitch);
}

// book-begin: fly
void turn_camera(CameraPose& pose, const FlyInput& input)
{
    pose.yaw = std::fmod(pose.yaw + input.look.x, 360.0f);
    pose.pitch = std::clamp(pose.pitch + input.look.y, -kMaxFlyPitch, kMaxFlyPitch);
}

void fly_camera_update(CameraPose& pose, const FlyInput& input, float speed, float dt)
{
    turn_camera(pose, input);

    // Forward follows the view, including up and down; sideways stays level;
    // "up" is the world's up, which is what feels right when flying.
    const glm::vec3 forward = camera_forward(pose);
    const glm::vec3 up = {0, 1, 0};
    const glm::vec3 right = glm::normalize(glm::cross(forward, up));

    glm::vec3 direction = forward * input.move.z + right * input.move.x + up * input.move.y;
    const float length = glm::length(direction);
    if (length > 1.0f) direction /= length;   // two keys at once are not faster than one

    pose.position += direction * (speed * (input.fast ? kFastFactor : 1.0f) * dt);
}
// book-end: fly

// book-begin: smooth-look
glm::vec2 smooth_look(LookSmoother& smoother, glm::vec2 moved, float dt)
{
    constexpr float kTime = 0.025f;       // seconds until about two thirds have been handed out
    constexpr float kRest = 0.002f;       // degrees too small to see
    smoother.waiting += moved;
    glm::vec2 now = smoother.waiting * (1.0f - std::exp(-dt / kTime));
    if (glm::length(smoother.waiting - now) < kRest) now = smoother.waiting;
    smoother.waiting -= now;
    return now;
}
// book-end: smooth-look

float smooth_step(StepSmoother& smoother, float dt)
{
    if (dt >= 0.075f) {
        smoother = {};
        return dt;
    }
    smoother.steps[smoother.next] = dt;
    smoother.next = (smoother.next + 1) % StepSmoother::kCount;
    smoother.count = std::min(smoother.count + 1, StepSmoother::kCount);
    float sum = 0;
    for (int i = 0; i < smoother.count; ++i) sum += smoother.steps[i];
    return sum / static_cast<float>(smoother.count);
}

float clamp_time_step(double seconds)
{
    return static_cast<float>(std::clamp(seconds, 0.0, static_cast<double>(kMaxTimeStep)));
}
