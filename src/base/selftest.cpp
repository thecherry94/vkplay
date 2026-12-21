#include "base/selftest.h"

#include "base/log.h"

#include <GLFW/glfw3.h>

namespace {
constexpr double kMinimisedSeconds = 0.5;
constexpr double kTimeoutSeconds = 30.0;
}   // namespace

bool SelfTest::step(GLFWwindow* window, uint64_t presented, VkExtent2D swapchain_extent)
{
    if (phase == Done) return true;
    if (glfwGetTime() > kTimeoutSeconds) {
        log_error("self-test stuck in phase {} after {} frames", static_cast<int>(phase), presented);
        return false;
    }

    auto advance = [&](Phase next) {
        log_info("self-test: phase {} after {} frames, swapchain {}x{}", static_cast<int>(next), presented,
                 swapchain_extent.width, swapchain_extent.height);
        phase = next;
        phase_start = presented;
    };

    const bool frames_done = presented >= phase_start + kFramesPerPhase;
    switch (phase) {
    case Initial:
        if (frames_done) {
            advance(Smaller);
            glfwSetWindowSize(window, 800, 600);
        }
        break;
    case Smaller:
        if (frames_done) {
            advance(Larger);
            glfwSetWindowSize(window, 1600, 900);
        }
        break;
    case Larger:
        if (frames_done) {
            advance(Minimised);
            minimised_at = glfwGetTime();
            glfwIconifyWindow(window);
        }
        break;
    case Minimised:
        if (glfwGetTime() - minimised_at >= kMinimisedSeconds) {
            advance(Restored);
            glfwRestoreWindow(window);
        }
        break;
    case Restored:
        if (frames_done) {
            advance(Done);
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        }
        break;
    case Done: break;
    }
    return true;
}
