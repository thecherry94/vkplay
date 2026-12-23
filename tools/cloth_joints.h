// Joints for something that has none: given where every point of a mesh is at
// many moments, finds a few stiff pieces and how much each point hangs on up to
// four of them, so that a skin (skin.slang) moves the mesh nearly as it moved.
// "Smooth skinning decomposition with rigid bones", Le and Deng 2012.
#pragma once

#include "model_file.h"   // Hold

#include <glm/glm.hpp>

#include <vector>

struct JointFit {
    std::vector<std::vector<glm::mat4>> joints;   // [moment][joint]: takes a point of `rest` to its place, a rotation and a shift
    std::vector<Hold> holds;                      // for each point
    float off = 0, worst = 0;                     // metres: root of the mean square, and the worst point at its worst moment
};

using Moments = std::vector<std::vector<glm::vec3>>;   // [moment][point]

// `rest`: the points in the pose that the mesh is stored in. `rounds`: how often weights and joints improve each other.
// `mistake` 324, for the test: joints only shift and never turn.
JointFit fit_joints(const std::vector<glm::vec3>& rest, const Moments& moments, int joints, int rounds = 10, uint32_t mistake = 0);

// Weights for further points on joints that are there already: for each point of `rest` where it should be at each moment.
// `from`: only from among these joints, at most kMostTried; empty: from those that come closest.
constexpr int kMostTried = 12;
std::vector<Hold> hold_to(const std::vector<glm::vec3>& rest, const Moments& moments, const std::vector<std::vector<glm::mat4>>& joints, const std::vector<std::vector<int>>& from = {});

glm::vec3 held(const Hold& hold, const std::vector<glm::mat4>& joints, glm::vec3 rest);
