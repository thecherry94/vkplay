// What is said on the radio in the first night: lines that belong to a beat and a second of it, and some for what happens. One at a time; the warning before a beam goes before all others.
#pragma once

#include "game/chatter.h"
#include "game/story/night.h"

#include <optional>
#include <set>

struct NightRadio {
    double busy = 0;                    // seconds that the present line still takes
    std::set<int> said;                 // by their numbers: none twice, but for the warning
    int warned = 0;                     // for so many beams
    Night::Beat beat = Night::Beat::kCount;
};
std::optional<Said> night_says(NightRadio& radio, const Night& night, const World& world, double seconds);
// For its test.
struct NightLine { int beat; double at; const char *who, *words; int when; };
size_t night_lines();
const NightLine& night_line(size_t which);
