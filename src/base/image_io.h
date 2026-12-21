#pragma once

#include <cstdint>
#include <filesystem>

// Writes tightly packed 8-bit RGBA pixels as a PNG. Logs and returns false
// if the file cannot be written.
bool write_png(const std::filesystem::path& file, uint32_t width, uint32_t height, const uint8_t* rgba);
