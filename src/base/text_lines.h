// The small text files beside a model (steam.txt, water.txt, particles.txt) and the flights of a camera: one thing in each line, words
// and numbers with blanks or commas between them, and a comment behind a #. Nothing in them is believed.
#pragma once

#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>

// The file of this name beside a model. False if there is none; one that cannot be read is named in the log.
bool text_beside(const std::filesystem::path& model, const char* name, std::string& out);

// Hands over one line after the other, without its comment, until `read` returns false. `line`: the number of that one, from 1 on; else 0.
bool each_line(std::string_view text, uint32_t& line, const std::function<bool(std::string_view)>& read);

// Takes the next word away from the front of `rest`; empty at its end.
std::string_view next_word(std::string_view& rest);

// All that is left must be numbers, at most as many as `out` has room for and none further from 0 than `farthest`.
bool next_numbers(std::string_view rest, float farthest, std::span<float> out, size_t& count);

// False for what is no number, too.
constexpr bool within(float x, float least, float most) { return x >= least && x <= most; }
