#include "scenes/space/holo_squares.h"

#include "base/text_lines.h"
#include "game/life/purse.h"
#include "game/life/wares.h"
#include "game/sim/system.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <format>

std::string holo_name(std::string_view name)
{
    std::string out(name);
    std::ranges::transform(out, out.begin(), [](unsigned char c) { return c == ' ' ? '_' : static_cast<char>(std::tolower(c)); });
    return out;
}

const HoloSquare* HoloSquares::find(HoloThing thing, std::string_view name) const
{
    const std::string wanted = holo_name(name);
    const auto it = std::ranges::find_if(all, [&](const HoloSquare& s) { return s.thing == thing && s.name == wanted; });
    return it == all.end() ? nullptr : &*it;
}

std::string holo_squares_read(std::string_view text, uint32_t width, uint32_t height, HoloSquares& out)
{
    constexpr std::string_view kThings[] = {"ship", "weapon", "ware", "place"};         // in the order of HoloThing
    HoloSquares read;
    std::string wrong;
    uint32_t line = 0;
    const bool whole = each_line(text, line, [&](std::string_view rest) {
        const std::string_view first = next_word(rest);
        if (first.empty()) return true;
        std::array<float, 2> n = {};
        size_t count = 0;
        if (first == "size") {
            if (read.size != 0 || !next_numbers(rest, 4096, n, count) || count != 1 || n[0] < 16 || n[0] != std::floor(n[0])) return wrong = "a size is one number from 16 to 4096", false;
            read.size = static_cast<uint32_t>(n[0]);
            return read.size % 16 == 0 && width % read.size == 0 && height % read.size == 0 ? true : (wrong = "its squares do not fill the picture", false);
        }
        const auto thing = std::ranges::find(kThings, first);
        const std::string_view name = next_word(rest);
        if (thing == std::end(kThings) || name.empty() || !next_numbers(rest, 4096, n, count) || count != 2 || n[0] < 0 || n[1] < 0 || n[0] != std::floor(n[0]) || n[1] != std::floor(n[1])) return wrong = "a picture is a kind, a name, a column and a row", false;
        const HoloSquare s = {static_cast<HoloThing>(thing - std::begin(kThings)), holo_name(name), static_cast<uint32_t>(n[0]), static_cast<uint32_t>(n[1])};
        if (read.size == 0 || s.column >= width / read.size || s.row >= height / read.size) return wrong = "it lies outside of the picture", false;
        if (read.find(s.thing, s.name)) return wrong = "it is there twice", false;
        read.all.push_back(s);
        return true;
    });
    if (!whole) return std::format("line {}: {}", line, wrong);
    if (read.all.empty()) return "there is nothing in it";
    out = std::move(read);
    return {};
}

std::vector<uint8_t> holo_half(const std::vector<uint8_t>& finer, uint32_t width, uint32_t height)
{
    std::vector<uint8_t> out(size_t{width / 2} * (height / 2));
    for (uint32_t y = 0; y < height / 2; ++y)
        for (uint32_t x = 0; x < width / 2; ++x) {
            const uint8_t* const p = &finer[size_t{2 * y} * width + 2 * x];
            const int a = p[0], b = p[1], c = p[width], d = p[width + 1];
            out[size_t{y} * (width / 2) + x] = static_cast<uint8_t>((a + b + c + d + 4 * std::max({a, b, c, d}) + 4) / 8);
        }
    return out;
}

std::vector<std::pair<HoloThing, std::string>> holo_wanted(const System& system)
{
    std::vector<std::pair<HoloThing, std::string>> all;
    for (const auto& kind : kArmsForSale) for (const ArmForSale& arm : kind) all.emplace_back(HoloThing::Weapon, arm.name);
    for (const OwnShip& ship : kOwn) for (size_t slot = 0; slot < 3; ++slot) if (const Arms arms = arms_built(ship.kind); built_in(arms, slot)) all.emplace_back(HoloThing::Weapon, arm_sold(arms, slot, 0).name);
    for (const char* ware : kWareNames) all.emplace_back(HoloThing::Ware, ware);
    for (const Place& place : system.places) all.emplace_back(HoloThing::Place, place.name);
    for (const SmallStation& post : system.posts) all.emplace_back(HoloThing::Place, post.name);
    for (const OwnShip& ship : kOwn) all.emplace_back(HoloThing::Ship, ship.name);
    all.emplace_back(HoloThing::Ship, "Petrel");        // stands in no table: workshop.cpp
    return all;
}
