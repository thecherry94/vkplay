#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <filesystem>
#include <vector>

// Reads a PNG or JPEG as tightly packed 8-bit RGBA, top row first. Logs and
// returns false if the file is missing or not an image.
bool read_image(const std::filesystem::path& file, uint32_t& width, uint32_t& height, std::vector<uint8_t>& rgba);

// The same from a file already in memory. `name` is for the error message.
bool read_image_memory(const uint8_t* data, size_t size, const char* name, uint32_t& width, uint32_t& height,
                       std::vector<uint8_t>& rgba);

// How many pixels it has, without unpacking it. 0: not a PNG or JPEG that we read.
uint64_t image_pixels_memory(const uint8_t* data, size_t size);

// Reads a Radiance .hdr file as linear light, top row first. Logs and returns
// false if it is missing, damaged, cut off, or wider or higher than max_size.
bool read_hdr(const std::filesystem::path& file, uint32_t max_size, uint32_t& width, uint32_t& height,
              std::vector<glm::vec3>& light);

// The same from a file already in memory. `name` is for the error message.
bool read_hdr_memory(const uint8_t* data, size_t size, const char* name, uint32_t max_size, uint32_t& width,
                     uint32_t& height, std::vector<glm::vec3>& light);

// Writes tightly packed 8-bit RGBA pixels as a PNG. Logs and returns false
// if the file cannot be written.
bool write_png(const std::filesystem::path& file, uint32_t width, uint32_t height, const uint8_t* rgba);

// The same without compression and without alpha (a binary .ppm). Large, but
// written in a hundredth of the time: for films, whose frames are soon deleted.
bool write_ppm(const std::filesystem::path& file, uint32_t width, uint32_t height, const uint8_t* rgba);
