// The on-screen panel (Dear ImGui): frame time, GPU, camera pose, and a
// place for each scene's own controls.
//
// The UI is drawn into the display image after the scene, so it is part of
// the finished frame. Scenes add widgets by calling ImGui directly from
// Scene::ui(); include <imgui.h> for that.
#pragma once

#include "base/gpu.h"
#include "base/gpu_timers.h"

#include <glm/glm.hpp>

#include <filesystem>
#include <span>
#include <string>

struct DisplayImage;
struct ImFont;
struct GLFWwindow;

// The panel's place in the image, in pixels (before DPI scaling, which only
// interactive windows apply). The image tests rely on it.
constexpr float kPanelX = 10.0f, kPanelY = 10.0f, kPanelWidth = 360.0f, kPanelHeight = 240.0f;

struct Ui {
    bool created = false;
    bool visible = true;    // F1 toggles
    bool with_input = false;
    float scale = 1.0f;     // DPI scale of the window; 1 without input
};

// What the base's part of the panel shows.
struct UiStats {
    std::string gpu_name;
    VkExtent2D extent = {};
    float frame_ms = 0.0f;
    std::string camera;      // as --camera takes it
    std::string moving;      // how the camera moves, and which key changes that
    std::span<const PassTime> gpu_times;   // empty = not shown (screenshots: they differ on every run)
};

// with_input = false: no mouse or keyboard reaches the UI and nothing about
// it depends on the machine (screenshots). The UI draws into a
// VK_FORMAT_R8G8B8A8_UNORM view of the target (DisplayImage::view_ui).
// The typefaces of the displays in a scene (cmake/Fonts.cmake); without them the UI's own letters. Any size of them may be asked for. Wide, Broad: cut wider than the ordinary ones.
enum class UiFace : unsigned char { Medium, SemiBold, Bold,             // Rajdhani
                                    SairaWideThin, SairaBroadLight, SairaBroadMedium, SairaBroadBold, Saira, SairaMedium,
                                    ArchivoWide, ArchivoBroadSemiBold, ArchivoBroadBold, ArchivoBroadThin, ArchivoThin, ArchivoLight, Archivo, ArchivoMedium, kCount };
ImFont* ui_face(UiFace face);
// In sizes of a letter as a typesetter counts them: what ImGui takes for its size (from the highest to the lowest of all letters), how far the line on which they stand lies below its top, and how high a capital is.
struct UiFaceMeasures { float size = 1.12f, line = 0.90f, capital = 0.70f; };
UiFaceMeasures ui_face_measures(UiFace face);
float ui_face_scale();                  // of Rajdhani
// Takes the typefaces out of that folder into ImGui's context; ui_create does it, and whoever draws without a card.
void ui_faces_load(const std::filesystem::path& folder);

bool ui_create(Gpu& gpu, GLFWwindow* window, bool with_input, Ui& out);
void ui_destroy(Gpu& gpu, Ui& ui);

// In what the panel is laid out: `size` units, each so many pixels of the image wide and high. The mouse comes in the units of the window,
// so they must be the same. They are pixels but on a scaled screen under Wayland. density: pixels per unit as the window says.
struct UiLayout {
    glm::vec2 size = {}, density = {1, 1};
};
UiLayout ui_layout(VkExtent2D image, glm::vec2 density);

// One frame, if ui.visible:
//   ui_begin_frame -> ui_begin_panel -> (scene widgets) -> ui_end_panel -> ui_render
// ui_render must be called while `target` is in COLOR_ATTACHMENT_OPTIMAL and
// no rendering is active; it draws over what is there. What shines spills light, if somebody has asked for it (ui_light.h).
void ui_begin_frame(Ui& ui, VkExtent2D display_extent, float dt);
void ui_begin_panel(Ui& ui, const UiStats& stats);
void ui_end_panel();
// Of the picture that is being drawn, in the units of the layout. And: no arrow over it in this frame, unless it is on the panel.
glm::vec2 ui_size();
void ui_hide_pointer(const Ui& ui);
// Instead of the panel, in the middle of an otherwise empty window: what is being waited for.
void ui_page(const Ui& ui, const std::string& title, const std::string& doing);
void ui_render(Ui& ui, VkCommandBuffer cmd, const DisplayImage& target, GpuTimers* timers = nullptr);
// Instead of ui_render, when a frame that was begun will not be drawn: the
// frame was abandoned, or the panel is hidden and the frame only existed to
// consume input.
void ui_cancel_frame();

// For the self-test: an event as the window would send it, and how many
// events the UI has not processed yet.
void ui_inject_mouse_move(float x, float y);
int ui_pending_input_events();

// True while the UI is using the mouse / the keyboard; the camera must
// leave them alone then.
bool ui_wants_mouse(const Ui& ui);
bool ui_wants_keyboard(const Ui& ui);
