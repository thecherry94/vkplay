// The few things that need the operating system directly.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

// Directory containing the running executable. Shaders live in its
// "shaders" subdirectory, so the working directory does not matter.
std::filesystem::path executable_dir();

// A path as UTF-8 text, for messages. (path::string() throws on Windows when
// a name does not fit the system's code page.)
std::string path_text(const std::filesystem::path& path);

// The other way round.
std::filesystem::path path_from_text(std::string_view utf8);

// The whole file. False if it cannot be opened or read.
bool read_file(const std::filesystem::path& file, std::vector<uint8_t>& out);

// Milliseconds of the processor that this thread has been given so far. Beside a clock it says whether somebody worked or waited.
double thread_worked_ms();

// From now on this thread only gets what the others leave of the processor.
void thread_steps_back();
