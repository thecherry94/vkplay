// How a texture gets to the card a little in every frame: which rows of which level go when. No GPU involved.
#pragma once

#include "base/texture_image.h"

#include <cstdint>
#include <vector>

// book-begin: stream-steps
// One exchange on its way. Pure bookkeeping: which bytes go when. A frame takes up to `most` bytes, whole rows of blocks, the coarsest level first.
struct TextureExchange {
    uint32_t texture = 0;
    uint8_t first = 0;                      // its finest level, counted in the whole texture
    TextureImage data;                      // that level and all below it, as read
    uint32_t level = 0, row = 0;            // what comes next: a level of `data`, a row of blocks in it. From the last level to 0
    bool begun = false;
};
struct TextureCopy {
    uint32_t level = 0;                     // of the new image
    uint32_t y = 0, width = 0, height = 0;  // in texels
    size_t from = 0, size = 0;              // in data.bytes
    size_t to = 0;                          // in the staging memory of this frame
};
// Appends copies until `space` (of which `used` is taken) is full or the texture complete. True: that was the last of it.
bool texture_exchange_step(TextureExchange& exchange, size_t space, size_t& used, std::vector<TextureCopy>& copies);
// book-end: stream-steps

