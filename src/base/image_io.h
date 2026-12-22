#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

// Reads a PNG or JPEG as tightly packed 8-bit RGBA, top row first. Logs and
// returns false if the file is missing or not an image.
bool read_image(const std::filesystem::path& file, uint32_t& width, uint32_t& height, std::vector<uint8_t>& rgba);

// The same from a file already in memory. `name` is for the error message.
bool read_image_memory(const uint8_t* data, size_t size, const char* name, uint32_t& width, uint32_t& height,
                       std::vector<uint8_t>& rgba);

// Writes tightly packed 8-bit RGBA pixels as a PNG. Logs and returns false
// if the file cannot be written.
bool write_png(const std::filesystem::path& file, uint32_t width, uint32_t height, const uint8_t* rgba);
