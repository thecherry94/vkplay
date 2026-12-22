// Pictures of light as it is: linear, 32-bit floating point, no upper limit.
// The format is PFM ("portable float map"): a line of text or three, then the
// numbers. Used to hand pictures from the renderer to the tests.
#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

struct FloatImage {
    uint32_t width = 0, height = 0;
    std::vector<float> rgb;   // three per pixel, top row first
};

// Both log the reason and return false on failure. Reading accepts colour
// files of up to 16384 x 16384 pixels.
bool read_pfm(const std::filesystem::path& file, FloatImage& out);
bool write_pfm(const std::filesystem::path& file, const FloatImage& image);
