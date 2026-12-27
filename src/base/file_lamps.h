// The lamps without triangles of a model (LampData in model_data.h) as free lamps: they go where their nodes go. Pure, without Vulkan.
#pragma once

#include "base/free_lamps.h"
#include "base/model_data.h"

#include <span>
#include <vector>

struct FileLamps {
    std::vector<LampData> lamps;
    std::vector<Handle> there;          // of each of them, while they are on
};
// How they are now. nodes: the places in the world of ModelData::animation's nodes (animation_worlds); on: false: all of them are off.
void file_lamps_play(FileLamps& file, std::span<const glm::mat4> nodes, bool on, FreeLamps& lamps);
