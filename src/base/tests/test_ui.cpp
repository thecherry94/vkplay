// The panel lies where the mouse finds it, however the screen is scaled (ui_layout). The window is made up here: under Wayland
// GLFW tells its size and the mouse in units of the screen, the image is made of pixels.
#include "base/ui.h"

#include <cmath>
#include <cstdio>
#include <initializer_list>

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
    // Screens at 100, 125, 150 and 200 %, and one whose two directions differ by rounding.
    for (const glm::vec2 scale : {glm::vec2(1), glm::vec2(1.25f), glm::vec2(1.5f), glm::vec2(2), glm::vec2(1919.0f / 1279.0f, 1080.0f / 719.0f)}) {
        const glm::vec2 window(1280, 720), pixels = glm::round(window * scale);
        const UiLayout layout = ui_layout({static_cast<uint32_t>(pixels.x), static_cast<uint32_t>(pixels.y)}, pixels / window);
        // The mouse at the right edge of the panel, in units of the window: is that where the panel ends in the picture?
        const glm::vec2 mouse = glm::vec2(kPanelX + kPanelWidth, kPanelY), seen_at = mouse * pixels / window;
        const glm::vec2 drawn_at = glm::vec2(kPanelX + kPanelWidth, kPanelY) * layout.density;
        std::printf("scale %.3f: %.1f x %.1f units, the edge drawn at pixel %.1f, the mouse there at %.1f\n", scale.x, layout.size.x, layout.size.y, drawn_at.x, seen_at.x);
        CHECK(glm::distance(drawn_at, seen_at) < 0.01f);
        // And it covers the whole image: the backend draws size times density pixels.
        CHECK(glm::distance(layout.size * layout.density, pixels) < 0.01f);
    }
    // Where a unit is a pixel, not a bit changes. A window that has no size yet tells nonsense.
    for (const glm::vec2 density : {glm::vec2(1), glm::vec2(0), glm::vec2(NAN), glm::vec2(INFINITY, 1), glm::vec2(-1)}) {
        const UiLayout layout = ui_layout({1283, 719}, density);
        CHECK(layout.size == glm::vec2(1283, 719) && layout.density == glm::vec2(1));
    }
    if (g_failures == 0) std::printf("the panel lies where the mouse finds it\n");
    return g_failures ? 1 : 0;
}
