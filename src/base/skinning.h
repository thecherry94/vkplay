// Bends meshes with skins on the GPU: shaders/skin.slang, once per frame,
// before anything reads a vertex. The arithmetic and the checks are in skin.h.
#pragma once

#include "base/model.h"
#include "base/moving.h"
#include "base/presenter.h"   // kFramesInFlight

struct Skinning {
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    GpuBuffer ways;                        // how far each bent vertex has come since the last frame: 3 floats
    GpuBuffer first_way;                   // for rays: where in it each part of Model::skins begins, uint32_t
    GpuBuffer joints[kFramesInFlight];     // JointMatrix, written by the CPU: those of this frame, then those of the last
    uint32_t bent = 0;                     // MovingScene::bent when the vertices were last written
    bool written = false;                  // they were written at all
    bool resting = false;                  // and in the last frame nothing had come from anywhere
};

// Does nothing if nothing bends.
bool skinning_create(Gpu& gpu, const MovingScene& scene, const Model& model, Skinning& out);
void skinning_destroy(Gpu& gpu, Skinning& skinning);

// Not while rendering. Whoever stays as they are (MovingScene::bending) is left out. `fresh`: there is no last frame to compare with.
// `changed` tells whether vertices are elsewhere now, so that structures must
// follow. If nothing has moved, and nothing had before, nothing is recorded.
// The slot's last frame must have finished.
bool skinning_record(Gpu& gpu, Skinning& skinning, VkCommandBuffer cmd, uint32_t slot, const MovingScene& scene, const Model& model, bool fresh,
                     uint32_t mistake, bool& changed);

// Where the ways of a bent instance begin: part `number` of Model::skins.
VkDeviceAddress skinning_ways(Gpu& gpu, const Skinning& skinning, const Model& model, uint32_t number);
