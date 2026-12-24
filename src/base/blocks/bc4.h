// Block compression of a single number per texel, as occlusion has it (BC4), or x and y
// of a normal, each by itself (BC5). The same result, to the byte, as encode_bc4_hq in Rich
// Geldreich's rgbcx.cpp, in a third of the time.
#pragma once

#include <cstdint>

// 4 x 4 texels to 8 bytes.
void bc4_encode(const uint8_t texels[16], uint8_t block[8]);
