// One node of a glTF file that places its mesh many times (EXT_mesh_gpu_instancing): a meadow is
// 50,000 objects, and as text each of them would weigh 150 bytes instead of 30.
//
// The extension knows a place, a turn and a size. Plants need two numbers pairs more, in attributes
// of our own; whoever does not know them sees plants that stand a little too straight:
//   _SLOPE  how far the ground rises per metre towards +X and +Z: feet follow it, and plants stay upright
//   _LEAN   how far they lean towards +X and +Z, in metres per metre of height
// A place is the shear of both, after the turn and the size.
#pragma once

#include <glm/glm.hpp>

#include <string>
#include <vector>

struct cgltf_node;

// Where the node puts its mesh, seen from the node; one matrix each. Returns what is wrong, or nothing.
std::string model_places(const cgltf_node& node, size_t most, std::vector<glm::mat4>& out);
