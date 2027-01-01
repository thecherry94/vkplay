// What somebody has chosen and wants to find again the next time: names and words, one to a line, in a text file that may be changed by hand. Not the pilot and what he owns (game/save.h): that belongs to one career,
// this to whoever sits before the screen.
#pragma once

#include <filesystem>
#include <map>
#include <string>

struct KeptSettings {
    std::filesystem::path file;                 // empty: nothing is read or written
    std::map<std::string, std::string> all;
    std::string word(const std::string& name, const std::string& otherwise = {}) const;
    int number(const std::string& name, int otherwise, int most) const;         // 0 to most; anything else counts as not said
    void keep(const std::string& name, const std::string& value);               // and writes the file, if it is something new
};
// What cannot be understood is left out, with a word in the log; no file is no mistake.
KeptSettings kept_settings_read(const std::filesystem::path& file);
