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
