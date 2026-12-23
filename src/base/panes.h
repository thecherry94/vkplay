// Where thin glass is: on the screen, for the passes that look for the panes one
// sees, and in the world, for light that has to get through them
// (shaders/realtime_paths.slang).
#pragma once

#include "base/model.h"

#include <span>
#include <vector>

constexpr size_t kMaxPaneAreas = 8;

// Rectangles that hold every pane in view, no two of them with a pixel in
// common, at most kMaxPaneAreas. Their corners lie on multiples of 8 pixels,
// but for the picture's own edges.
std::vector<VkRect2D> pane_areas(std::span<const ModelDraw> draws, const glm::mat4& view_proj, VkExtent2D picture);
// The one of a single box. False: none of it is in the picture.
bool pane_area(glm::vec3 min, glm::vec3 max, const glm::mat4& view_proj, VkExtent2D picture, VkRect2D& out);

// book-begin: pane-sheets
// For light, the panes of a scene are a short list of flat sheets:
// parallelograms, or halves of some. To meet them takes a shader a few dot
// products each, and no ray (shaders/pane_sheets.slang).
constexpr size_t kMaxPaneSheets = 16;       // MOST_SHEETS there

// One as it is given to the shader. The first three carry a point (x, y, z, 1)
// into the sheet's own space, where the sheet is the square from 0 to 1.
struct PaneSheet {
    glm::vec4 across, up;           // how far along its two edges
    glm::vec4 off;                  // how many metres off its plane
    glm::vec4 picture;              // xy: texture coordinate where both edges begin, z: number of its material,
                                    // w: 1 if it is only the triangle where across + up < 1
    glm::vec4 edges;                // how much that coordinate changes along the one edge and along the other
};
struct PaneSheets {                 // must match PaneSheets in pane_sheets.slang
    glm::uvec4 count = {};          // in x
    PaneSheet sheets[kMaxPaneSheets] = {};
};
// book-end: pane-sheets

// The same as it is in the model: a corner and the edges that begin there.
struct PaneShape {
    glm::vec3 corner, edge1, edge2;     // in the world; if it moves, before its object's transform
    glm::vec4 picture, edges;           // as above
    uint32_t moving = UINT32_MAX;       // the number of its part among those that can move
};
// Of every triangle and parallelogram that is thin glass, the largest
// kMaxPaneSheets. Says once which panes light will pass as if they were not
// there: those beyond that number, and those that a skin bends.
std::vector<PaneShape> pane_shapes(const ModelData& data);
// Where it is now. moving: the parts that can move, where they are.
struct PaneInWorld {
    glm::dvec3 corner, edge1, edge2;
};
PaneInWorld pane_in_world(const PaneShape& shape, std::span<const GpuInstance> moving);

// Deliberate mistakes (--set break=N): every sheet is taken for half of one; those of things that move stay where the file has them.
constexpr uint32_t kBreakHalfSheets = 198, kBreakSheetsStay = 199;
// For one frame. moving: the parts that can move, where they are in it.
PaneSheets pane_sheets(std::span<const PaneShape> shapes, std::span<const GpuInstance> moving, uint32_t mistake = 0);
