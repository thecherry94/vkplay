// Where on the screen thin glass may be. The passes that look for panes with
// rays (shaders/realtime_paths.slang, cs_panes) run only there.
#pragma once

#include "base/model.h"

#include <span>
#include <vector>

constexpr size_t kMaxPaneAreas = 8;

// Rectangles that hold every pane in view, no two of them with a pixel in
// common, at most kMaxPaneAreas. Their corners lie on multiples of 8 pixels,
// but for the picture's own edges.
std::vector<VkRect2D> pane_areas(std::span<const ModelDraw> draws, const glm::mat4& view_proj, VkExtent2D picture);

// book-begin: pane-boxes
// Where in the world they may be. A ray that crosses none of these boxes meets no
// pane, and a shader finds that out without tracing one (near_pane in
// realtime_paths.slang). Panes that move are where they are in this frame.
constexpr size_t kMaxPaneBoxes = 8;
struct PaneBoxes {
    glm::vec4 lo[kMaxPaneBoxes] = {}, hi[kMaxPaneBoxes] = {};       // lo[0].w: how many there are
};
// book-end: pane-boxes
// always_ask: one box that holds the whole world, for comparing. mistake: 198, the boxes are too small.
constexpr uint32_t kBreakSmallBoxes = 198;
PaneBoxes pane_boxes(std::span<const ModelDraw> draws, bool always_ask = false, uint32_t mistake = 0);
