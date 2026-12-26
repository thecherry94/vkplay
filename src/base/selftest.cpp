#include "base/selftest.h"

#include "base/log.h"
#include "base/ui.h"

#include <GLFW/glfw3.h>

namespace {
constexpr double kMinimisedSeconds = 0.5;
constexpr double kTimeoutSeconds = 30.0;
}   // namespace

bool SelfTest::step(GLFWwindow* window, uint64_t presented, VkExtent2D swapchain_extent, Ui* ui)
{
    if (phase == Done) return true;
    if (began < 0) began = glfwGetTime();      // with the first frame: loading may take its time
    if (glfwGetTime() - began > kTimeoutSeconds) {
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
            advance(PanelHidden);
            if (ui) ui->visible = false;   // what F1 does
        }
        break;
    case PanelHidden:
        // While the panel is hidden the window keeps sending mouse events.
        // They must be consumed as they come: if they pile up, the panel
        // replays seconds of stale input when it is shown again.
        if (ui && ui->created) {
            ui_inject_mouse_move(static_cast<float>(presented % 100), 50.0f);
            if (frames_done && ui_pending_input_events() > 2) {
                log_error("self-test: {} input events piled up while the UI panel was hidden",
                          ui_pending_input_events());
                return false;
            }
        }
        if (frames_done) {
            if (ui) ui->visible = true;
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
        if (frames_done && glfwGetPlatform() == GLFW_PLATFORM_WAYLAND) {
            // There a program can minimise its window but not bring it back.
            log_info("self-test: minimising is left out on Wayland");
            advance(Restored);
        } else if (frames_done) {
            advance(Minimised);
            minimised_at = glfwGetTime();
            glfwIconifyWindow(window);
        }
        break;
    case Minimised:
        // Nobody sees it, so nothing is drawn, as soon as the system has said so. (Where nobody manages the windows, no system says so.)
        if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) && presented_then == 0) presented_then = presented;
        if (presented_then > 0 && presented > presented_then + 1) {
            log_error("self-test: {} frames were drawn for a minimised window", presented - presented_then);
            return false;
        }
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
