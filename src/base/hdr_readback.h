// Copies a floating-point image from the GPU to the CPU, for tests that
// judge light instead of colours on a screen.
#pragma once

#include "base/image.h"
#include "base/pfm.h"

// The image must be R16G16B16A16_SFLOAT, R32G32B32A32_SFLOAT, B10G11R11_UFLOAT or R16G16_SFLOAT (whose blue is 0), created with
// VK_IMAGE_USAGE_TRANSFER_SRC_BIT, and must not be in use by the GPU. `layout`
// is the one it is in; it is put back. Blocks until done.
bool hdr_read_back(Gpu& gpu, const GpuImage& image, VkImageLayout layout, FloatImage& out,
                   std::vector<float>* fourth = nullptr);   // the fourth channel, if wanted
