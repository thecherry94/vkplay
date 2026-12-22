// Unit tests for the scripted camera.
#include "base/camera_path.h"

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

static bool close(glm::vec3 a, glm::vec3 b)
{
    return glm::length(a - b) < 1e-4f;
}

int main()
{
    const CameraPose start = {.position = {1, 2, 3}, .yaw = 90, .pitch = 0, .fov_y = 50};
    CameraPath p;
    CHECK(close(camera_path_pose(p, start, 7).position, start.position));   // none: stands still

    CHECK(parse_camera_path("move:0.5,0,-1", p));
    CHECK(close(camera_path_pose(p, start, 0).position, {1, 2, 3}));
    CHECK(close(camera_path_pose(p, start, 4).position, {3, 2, -1}));
    CHECK(camera_path_pose(p, start, 4).yaw == 90);
    CHECK(!camera_path_cuts(p, 0) && !camera_path_cuts(p, 4));

    CHECK(parse_camera_path("turn:-2.5", p));
    CHECK(camera_path_pose(p, start, 10).yaw == 65);
    CHECK(close(camera_path_pose(p, start, 10).position, start.position));

    // Looking along -X; the centre is 4 m ahead at (-3, 2, 3). A quarter turn
    // to the left looks along +Z, from 4 m on the other side.
    CHECK(parse_camera_path("orbit:9,4", p));
    CHECK(close(camera_path_pose(p, start, 0).position, start.position));
    CHECK(close(camera_path_pose(p, start, 10).position, {-3, 2, -1}));
    CHECK(close(camera_forward(camera_path_pose(p, start, 10)), {0, 0, 1}));
    CHECK(parse_camera_path("orbit:1", p) && p.distance == 5);

    CHECK(parse_camera_path("cut:3,7,8,9,10,-20", p));
    CHECK(camera_path_pose(p, start, 2).position == start.position && !camera_path_cuts(p, 2));
    CHECK(camera_path_pose(p, start, 3).position == glm::vec3(7, 8, 9) && camera_path_cuts(p, 3));
    CHECK(camera_path_pose(p, start, 9).pitch == -20 && !camera_path_cuts(p, 9));
    CHECK(camera_path_pose(p, start, 9).fov_y == 50);

    const CameraPath kept = p;
    for (const char* bad : {"", "move", "move:", "move:1,2", "move:1,2,3,4", "move:1,2,x", "move:1,2,nan", "move:1,2,1e9", "turn:",
                            "turn:1,2", "orbit:1,0", "orbit:1,-2", "orbit:1,2,3", "fly:1", "cut:1", "cut:0,1,2,3,4,5",
                            "cut:-1,1,2,3,4,5", "cut:2,1,2,3,4,95", "cut:2,1,2,3,4", "cut:,1,2,3,4,5", "turn:1 "}) {
        CHECK(!parse_camera_path(bad, p));
        CHECK(p.kind == kept.kind && p.frame == kept.frame);
    }
    if (g_failures == 0) std::printf("all camera path tests passed\n");
    return g_failures;
}
