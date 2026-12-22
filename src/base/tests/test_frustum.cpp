// Unit tests for view culling.
#include "base/camera.h"
#include "base/frustum.h"

#include <cstdio>
#include <random>

static int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

int main()
{
    // At the origin, looking along -Z; 90 degrees high, twice as wide.
    CameraPose pose;
    pose.position = {0, 0, 0};
    const glm::mat4 vp = camera_projection(90, 2.0f) * camera_view(pose);
    const Frustum f = frustum_from(vp);
    const auto sees = [&](glm::vec3 centre, float half = 0.5f) {
        return frustum_sees_box(f, centre - glm::vec3(half), centre + glm::vec3(half));
    };
    CHECK(sees({0, 0, -5}));
    CHECK(!sees({0, 0, 5}));            // behind
    CHECK(!sees({0, 8, -5}));           // above
    CHECK(!sees({0, -8, -5}));
    CHECK(!sees({14, 0, -5}));          // right
    CHECK(!sees({-14, 0, -5}));
    CHECK(sees({8, 0, -5}));            // inside only because the image is wide
    CHECK(sees({10, 0, -5}, 1.0f));     // straddles the right edge
    CHECK(sees({0, 0, 0}));             // the camera is inside the box
    CHECK(sees({0, 0, -100000}));       // no far limit
    CHECK(!sees({0, 0, 0}, 0.02f));     // closer than the near plane

    // Whatever is visible must never be dropped: any box holding a point
    // that lands in the image is seen, from random poses.
    std::mt19937 random(1);
    std::uniform_real_distribution<float> unit(-1, 1);
    int in_view = 0, dropped = 0;
    for (int i = 0; i < 20000; ++i) {
        pose.position = glm::vec3(unit(random), unit(random), unit(random)) * 10.0f;
        pose.yaw = unit(random) * 180;
        pose.pitch = unit(random) * 90;
        const glm::mat4 m = camera_projection(60, 1.5f) * camera_view(pose);
        const glm::vec3 p = glm::vec3(unit(random), unit(random), unit(random)) * 20.0f;
        const glm::vec4 c = m * glm::vec4(p, 1);
        const glm::vec3 half = glm::abs(glm::vec3(unit(random), unit(random), unit(random)));
        const bool seen = frustum_sees_box(frustum_from(m), p - half, p + half);
        if (c.w > 0.1f && std::abs(c.x) <= c.w && std::abs(c.y) <= c.w) {
            ++in_view;
            if (!seen) ++g_failures;
        } else if (!seen) {
            ++dropped;
        }
    }
    std::printf("%d points in view, %d boxes out of view dropped\n", in_view, dropped);
    CHECK(in_view > 1000 && dropped > 5000);

    if (g_failures == 0) std::printf("all culling tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
