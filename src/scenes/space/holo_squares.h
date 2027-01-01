// Holograms that were drawn beforehand (tools/space/holo_pictures.py): which square of assets/ui/holo.png is what, and the same pictures at smaller sizes. No card involved.
#pragma once

#include "scenes/space/holo.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

struct System;

struct HoloSquare {
    HoloThing thing = HoloThing::Ship;
    std::string name;                       // as `holo_name` makes it
    uint32_t column = 0, row = 0;
};
struct HoloSquares {
    uint32_t size = 0;                      // of each, in pixels
    std::vector<HoloSquare> all;
    const HoloSquare* find(HoloThing thing, std::string_view name) const;       // large or small letters, blanks or not: all the same
};
std::string holo_name(std::string_view name);           // "Rail gun": rail_gun
// From holo.txt, of which nothing is believed. columns, rows: of the picture, in squares. Returns what is wrong, or nothing; then `out` is whole.
std::string holo_squares_read(std::string_view text, uint32_t width, uint32_t height, HoloSquares& out);
// The same picture at half the size, as cs_half in hologram_lines.slang makes it: its lines stay bright.
std::vector<uint8_t> holo_half(const std::vector<uint8_t>& finer, uint32_t width, uint32_t height);

// Everything of which the displays may want a picture, by the game's own tables: what shoots, what is carried, every station of a system, and every ship that can be bought.
std::vector<std::pair<HoloThing, std::string>> holo_wanted(const System& system);
