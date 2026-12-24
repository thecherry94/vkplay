// The showcase scene's pictures. See make_showcase.cpp.
#pragma once

#include <filesystem>

// Paints our own textures and prepares the downloaded ones (`sources`, see
// scripts/showcase.sha256): `out` receives JPEG and PNG files.
bool write_showcase_textures(const std::filesystem::path& sources, const std::filesystem::path& out);

// The water's ripples are so flat that 8 bits hold them in four steps, and the pool becomes a mosaic of
// level plates. Its normal map therefore stores slopes this many times steeper; the material's normal_scale takes that back.
constexpr float kWaterSteeper = 40.0f;
