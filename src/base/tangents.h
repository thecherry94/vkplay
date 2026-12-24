// Tangents for normal maps, where a file gives none. Plain CPU code.
#pragma once

#include "base/model_data.h"

#include <cstdint>
#include <span>
#include <vector>

// How much work MikkTSpace may cause, in steps. Its time grows with the
// square of the number of triangles that meet in one place, so a small file
// with all of them in one place could keep it busy for hours.
constexpr uint64_t kTangentBudget = 1ull << 29;

// The tangents normal maps are made for: MikkTSpace, as glTF asks. A vertex
// whose triangles disagree (where the texture is mirrored, say) is split:
// the first tangent stays in its place, the others go to new vertices at
// the end, and `indices` follow. Unless the result is Done nothing changes:
// there was nothing to compute from, or the work would have exceeded
// `budget`, from which it is taken.
enum class TangentResult { Done, NoTextureCoordinates, TooExpensive };
TangentResult tangents_mikktspace(std::vector<ModelVertex>& vertices, std::vector<uint32_t>& indices, uint64_t& budget);
// The steps it would take from the budget: for whoever has to share one budget among several threads.
// 0: there is nothing to compute from; UINT64_MAX: more than any budget.
uint64_t tangents_steps(const std::vector<ModelVertex>& vertices, const std::vector<uint32_t>& indices);

// The average over the triangles at each vertex. Never splits, always
// works: without texture coordinates any direction along the surface.
void tangents_average(std::span<ModelVertex> vertices, std::span<const uint32_t> indices);

// A tangent that can be used: unit length and perpendicular to `n`. Any
// such direction when `t` is not a direction at all.
glm::vec3 usable_tangent(glm::vec3 n, glm::vec3 t);
