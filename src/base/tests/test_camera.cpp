// Unit tests for the camera maths. Plain executable: returns the failure count.
#include "base/camera.h"
#include "base/presenter.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

static int g_failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

static bool alike(float a, float b, float eps = 1e-4f)
{
    return std::fabs(a - b) <= eps;
}

static bool alike(glm::vec3 a, glm::vec3 b, float eps = 1e-4f)
{
    return alike(a.x, b.x, eps) && alike(a.y, b.y, eps) && alike(a.z, b.z, eps);
}

static CameraPose pose_at(glm::vec3 position, float yaw, float pitch)
{
    CameraPose p;
    p.position = position;
    p.yaw = yaw;
    p.pitch = pitch;
    return p;
}

// Clip space -> normalised device coordinates.
static glm::vec3 ndc(const glm::mat4& proj, glm::vec3 view_point)
{
    const glm::vec4 clip = proj * glm::vec4(view_point, 1.0f);
    return glm::vec3(clip) / clip.w;
}

static void forward_follows_yaw_and_pitch()
{
    CHECK(alike(camera_forward(pose_at({}, 0, 0)), {0, 0, -1}));
    CHECK(alike(camera_forward(pose_at({}, 90, 0)), {-1, 0, 0}));    // positive yaw turns left
    CHECK(alike(camera_forward(pose_at({}, 0, 90)), {0, 1, 0}));     // positive pitch looks up
    CHECK(alike(camera_forward(pose_at({}, 180, 0)), {0, 0, 1}));
}

static void view_moves_world_opposite()
{
    const glm::mat4 view = camera_view(pose_at({1, 2, 3}, 0, 0));
    CHECK(alike(glm::vec3(view * glm::vec4(1, 2, 2, 1)), {0, 0, -1}));

    // Whatever the pose, the point one metre ahead lands on the view's -Z axis.
    const CameraPose p = pose_at({-4, 1.5f, 2}, 37, -20);
    const glm::vec3 ahead = p.position + camera_forward(p);
    CHECK(alike(glm::vec3(camera_view(p) * glm::vec4(ahead, 1)), {0, 0, -1}));

    // Looking straight down is a valid pose.
    const CameraPose down = pose_at({0, 200, 0}, 0, -90);
    CHECK(alike(glm::vec3(camera_view(down) * glm::vec4(0, 0, 0, 1)), {0, 0, -200}, 1e-2f));
}

static void projection_is_reversed_and_infinite()
{
    const glm::mat4 proj = camera_projection(60, 16.0f / 9.0f, 0.1f);
    CHECK(alike(ndc(proj, {0, 0, -0.1f}).z, 1.0f));            // near plane -> 1
    const float far_z = ndc(proj, {0, 0, -1e6f}).z;
    CHECK(far_z > 0.0f && far_z <= 1e-6f);                    // far away -> towards 0, never behind
    CHECK(ndc(proj, {0, 0, -1}).z > ndc(proj, {0, 0, -2}).z); // nearer = larger
    const glm::vec4 clip = proj * glm::vec4(0, 0, -5, 1);
    CHECK(alike(clip.w, 5.0f));                                // w = distance along the view axis
}

static void projection_flips_y()
{
    const glm::mat4 proj = camera_projection(60, 1.0f, 0.1f);
    CHECK(ndc(proj, {0, 0.5f, -1}).y < 0.0f);   // up in the world is towards the top row
    CHECK(ndc(proj, {0.5f, 0, -1}).x > 0.0f);
}

static void projection_respects_aspect()
{
    const glm::mat4 proj = camera_projection(90, 2.0f, 0.1f);
    const glm::vec3 p = ndc(proj, {2, 1, -1});
    CHECK(alike(p.x, 1.0f));
    CHECK(alike(p.y, -1.0f));
}

static void pose_round_trips()
{
    const CameraPose p = pose_at({-1.25f, 0.5f, 7}, 135, -30);
    CameraPose q;
    q.fov_y = 45;   // must be left alone
    CHECK(parse_camera_pose(format_camera_pose(p), q));
    CHECK(alike(q.position, p.position));
    CHECK(alike(q.yaw, p.yaw));
    CHECK(alike(q.pitch, p.pitch));
    CHECK(alike(q.fov_y, 45));

    CameraPose r;
    CHECK(parse_camera_pose("0,1.5,-5,180,-12", r));
    CHECK(alike(r.position, {0, 1.5f, -5}));
    CHECK(alike(r.yaw, 180));
    CHECK(alike(r.pitch, -12));
}

static void parse_rejects_malformed_text()
{
    CameraPose p;
    CHECK(!parse_camera_pose("1,2,3,4", p));
    CHECK(!parse_camera_pose("1,2,3,4,5,6", p));
    CHECK(!parse_camera_pose("a,b,c,d,e", p));
    CHECK(!parse_camera_pose("1,2,3,0,91", p));
    CHECK(!parse_camera_pose("1,2,3,0,-90.5", p));
    CHECK(!parse_camera_pose("", p));
    CHECK(!parse_camera_pose("1,2,3,0,5 ", p));
    CHECK(!parse_camera_pose("1,2,3,0,5x", p));
    CHECK(!parse_camera_pose("1,,3,0,5", p));
    CHECK(!parse_camera_pose("1,2,3,0,nan", p));
    CHECK(!parse_camera_pose("inf,2,3,0,0", p));
    CHECK(parse_camera_pose("1,2,3,0,90", p));    // straight up is allowed
    CHECK(parse_camera_pose("1,2,3,0,-90", p));
}

static void fly_moves_along_view()
{
    CameraPose p = pose_at({0, 0, 0}, 90, 0);
    FlyInput in;
    in.move = {0, 0, 1};
    fly_camera_update(p, in, 2.0f, 0.5f);
    CHECK(alike(p.position, {-1, 0, 0}));

    p = pose_at({0, 0, 0}, 0, 0);
    in.move = {1, 0, 0};                 // strafe right
    fly_camera_update(p, in, 2.0f, 0.5f);
    CHECK(alike(p.position, {1, 0, 0}));

    p = pose_at({0, 0, 0}, 0, -45);
    in.move = {0, 1, 0};                 // up is world up, whatever the pitch
    fly_camera_update(p, in, 2.0f, 0.5f);
    CHECK(alike(p.position, {0, 1, 0}));
}

static void fly_fast_is_4x()
{
    CameraPose p = pose_at({0, 0, 0}, 0, 0);
    FlyInput in;
    in.move = {0, 0, 1};
    in.fast = true;
    fly_camera_update(p, in, 2.0f, 0.5f);
    CHECK(alike(p.position, {0, 0, -4}));
}

static void fly_diagonal_is_not_faster()
{
    CameraPose p = pose_at({0, 0, 0}, 0, 0);
    FlyInput in;
    in.move = {1, 0, 1};
    fly_camera_update(p, in, 1.0f, 1.0f);
    CHECK(alike(glm::length(p.position), 1.0f));
}

static void fly_look_turns_and_pitch_is_clamped()
{
    CameraPose p = pose_at({0, 0, 0}, 10, 0);
    FlyInput in;
    in.look = {20, 500};
    fly_camera_update(p, in, 1.0f, 0.016f);
    CHECK(alike(p.yaw, 30));
    CHECK(alike(p.pitch, 89));
    in.look = {0, -1000};
    fly_camera_update(p, in, 1.0f, 0.016f);
    CHECK(alike(p.pitch, -89));
}

static void mouse_movement_is_evened_out()
{
    // As recorded: 2 degrees per report, mostly two reports per frame.
    const int reports[] = {2, 2, 2, 3, 2, 1, 2, 2, 3, 1, 2, 2, 2, 2, 1, 3, 2, 2, 2, 2};
    LookSmoother smoother;
    float total = 0, given = 0, lowest = 100, highest = 0;
    for (int round = 0; round < 5; ++round) {
        for (int n : reports) {
            total += 2.0f * n;
            const float step = smooth_look(smoother, {2.0f * n, 0}, 1 / 60.0f).x;
            given += step;
            if (round > 0) {
                lowest = std::min(lowest, step);
                highest = std::max(highest, step);
            }
        }
    }
    std::printf("steps of 2 to 6 degrees become %.2f to %.2f\n", lowest, highest);
    CHECK(lowest > 2.7f && highest < 5.3f);
    // Afterwards the rest arrives, quickly, and then the camera stands still.
    int frames = 0;
    for (; frames < 30 && smoother.waiting.x != 0; ++frames) given += smooth_look(smoother, {0, 0}, 1 / 60.0f).x;
    CHECK(alike(given, total, 1e-2f));
    CHECK(frames < 25);
    // After a pause everything collected is handed out at once.
    CHECK(alike(smooth_look(smoother, {5, -3}, 1.0f).x, 5) && alike(smoother.waiting.y, 0));
}

static void uneven_frames_give_even_steps()
{
    // Frames drawn in pairs, as measured.
    StepSmoother s;
    for (int i = 0; i < 8; ++i) smooth_step(s, i % 2 ? 0.032f : 0.0013f);
    for (int i = 0; i < 20; ++i) CHECK(alike(smooth_step(s, i % 2 ? 0.032f : 0.0013f), 0.01665f, 1e-5f));
    CHECK(alike(smooth_step(s, 0.1f), 0.1f));       // after a pause
    CHECK(alike(smooth_step(s, 0.0166f), 0.0166f)); // which is not carried into the next steps
}

// A frame of the lane at 1920x1080 takes 5.9 ms: on a screen of 60 Hz it can wait for the picture before it, on one of 170 Hz it cannot.
static void a_fast_screen_gets_a_line()
{
    CHECK(pictures_in_line(5.9, 1000.0 / 60) == 0 && pictures_in_line(5.9, 1000.0 / 170) == 1);
    CHECK(pictures_in_line(10, 1000.0 / 60) == 1 && pictures_in_line(2, 1000.0 / 170) == 0);
}

static void time_step_is_clamped()
{
    CHECK(alike(clamp_time_step(5.0), 0.1f));
    CHECK(alike(clamp_time_step(-1.0), 0.0f));
    CHECK(alike(clamp_time_step(0.016), 0.016f));
}

int main()
{
    forward_follows_yaw_and_pitch();
    view_moves_world_opposite();
    projection_is_reversed_and_infinite();
    projection_flips_y();
    projection_respects_aspect();
    pose_round_trips();
    parse_rejects_malformed_text();
    fly_moves_along_view();
    fly_fast_is_4x();
    fly_diagonal_is_not_faster();
    fly_look_turns_and_pitch_is_clamped();
    mouse_movement_is_evened_out();
    uneven_frames_give_even_steps();
    a_fast_screen_gets_a_line();
    time_step_is_clamped();

    if (g_failures == 0) std::printf("all camera tests passed\n");
    return g_failures;
}
