// Light for the user interface: what shines in it, such as letters, lines and a chosen row, spills a little over what is around it; and the
// picture without the UI, out of focus, can be drawn behind a screen. Whoever builds the UI asks for it anew in every frame. In frames
// in which nobody does, the UI is drawn as ever, bit for bit, and nothing of this costs anything.
#pragma once

#include <imgui.h>
#include <volk.h>

#include <cstdint>

// glow: how strongly what shines spills, 0 to 1. backdrop: ui_backdrop is going to be drawn in this frame.
struct UiLight {
    float glow = 0;
    bool backdrop = false;
};
void ui_light_want(const UiLight& light);       // in a frame, before ui_render; without it none of both. Said twice, the later one counts

// The picture as it is without the UI, out of focus: for ImDrawList::AddImage and its kin, uv 0 to 1 over all of it. 0 while there is none
// (not asked for, no memory, or a window whose shaders are still being made, for some frames after the first wish): draw a plain ground then.
ImTextureID ui_backdrop();

// ---- For ui.cpp alone ----------------------------------------------------------------------------------------------------------
struct DisplayImage;
struct Gpu;
struct GpuTimers;

// Makes nothing yet. patient: shaders are made in the frame that needs them first; otherwise on another thread meanwhile.
void ui_light_create(Gpu& gpu, bool patient);
void ui_light_destroy();                        // the GPU must be idle, and ImGui still there
void ui_light_begin(VkExtent2D extent);         // a frame of this size is begun; nobody wants anything yet
// Around the drawing of the UI. Before: the backdrop, if it is wanted. Returns the layer for what shines, a second image to draw into,
// already a colour attachment, to be cleared to 0; or null: draw as ever. Then ui_light_pipeline draws into both.
VkImageView ui_light_before(VkCommandBuffer cmd, const DisplayImage& display, ImDrawData& data, GpuTimers* timers);
VkPipeline ui_light_pipeline();
void ui_light_after(VkCommandBuffer cmd, const DisplayImage& display, GpuTimers* timers);      // the glow, if there was a layer

// For tests: a deliberate mistake, before the first frame. 1031 to 1034 and 1038 are in shaders/ui_light.slang.
void ui_light_break(uint32_t mistake);
constexpr uint32_t kBreakUiAllShines = 1030;        // dark things glow as well
constexpr uint32_t kBreakUiBackdropLight = 1035;    // the backdrop is blurred light, but shown as if it were colours
constexpr uint32_t kBreakUiBackdropLate = 1036;     // it is made when the UI is already in the picture
constexpr uint32_t kBreakUiBackdropShines = 1037;   // and taken for a lamp
