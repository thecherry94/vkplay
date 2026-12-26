// One table holding every texture. Shaders pick a texture by its number, so
// nothing needs to be bound per object, and a ray can reach the textures of
// whatever it hits.
#pragma once

#include "base/gpu.h"

struct TextureTable {
    static constexpr uint32_t kCapacity = 4096;

    VkDescriptorSetLayout layout = VK_NULL_HANDLE;   // set with one binding: 0, Sampler2D[]
    VkDescriptorPool pool = VK_NULL_HANDLE;
    VkDescriptorSet sets[kFramesInFlight] = {};      // one for each frame in flight, so that an entry can be exchanged while the frame before reads the old one
    uint32_t count = 0;
};

// Usable from the vertex, fragment and compute stages.
bool texture_table_create(Gpu& gpu, TextureTable& out);
void texture_table_destroy(Gpu& gpu, TextureTable& table);

// Adds a texture (in SHADER_READ_ONLY_OPTIMAL) and returns its number, or
// UINT32_MAX if the table is full. May be called while the table is in use.
uint32_t texture_table_add(Gpu& gpu, TextureTable& table, VkImageView view, VkSampler sampler);

// Another texture for a number that is taken, for the frames of one slot. None of them may be running.
void texture_table_set(Gpu& gpu, TextureTable& table, uint32_t slot, uint32_t number, VkImageView view, VkSampler sampler);
