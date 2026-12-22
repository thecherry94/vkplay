// The showcase scene's pictures. See make_showcase.cpp.
#pragma once

#include <filesystem>

// Paints our own textures and prepares the downloaded ones (`sources`, see
// scripts/showcase.sha256): `out` receives JPEG and PNG files.
bool write_showcase_textures(const std::filesystem::path& sources, const std::filesystem::path& out);
