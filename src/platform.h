// The few things that need the operating system directly.
#pragma once

#include <filesystem>

// Directory containing the running executable. Shaders live in its
// "shaders" subdirectory, so the working directory does not matter.
std::filesystem::path executable_dir();
