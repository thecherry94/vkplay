// The same model many times beside each other: a yardstick for what grows when a
// world grows, not a town (--set copies=N). No GPU involved.
#pragma once

#include "base/model_data.h"

#include <string>

// The copies lie in a square of rows and columns, and the model itself, where it
// has always been, in the middle of them: a camera sees it from the same place
// with 1 copy and with 64. They share its meshes, textures and materials; only
// nodes and instances are repeated.
//   What moves in place, like a lamp in the wind, hangs still in the copies.
//   What leaves its place, or is bent by a skin, is only there once.
// The order of ModelData stays: what stands still first, what bends last.
// `copies` 1: nothing changes. False, with the reason in the log and `data` as it
// was, if a table could not number them all.
bool model_copies(ModelData& data, uint32_t copies, uint32_t mistake = 0);

// The reason; empty = they fit.
std::string model_copies_problem(const ModelData& data, uint32_t copies);

// How far it is from one copy to the next, along x and z: whole metres.
glm::vec2 model_copies_step(const ModelData& data);

// A shadow ray starts a millimetre or two beside its surface. Farther from the
// origin than this, neighbouring floats are half a millimetre apart.
constexpr float kFarthestCopy = 4096.0f;

// A deliberate mistake (--set break=360): the rasterizer and the lamps get each
// copy where its neighbour is, rays find it where it belongs.
constexpr uint32_t kBreakCopyBeside = 360;
