#include "game/sim/hull.h"

#include "base/platform.h"
#include "game/sim/tuning.h"
#include "game/sim/world.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <locale>
#include <sstream>

std::string hull_read(std::span<const uint8_t> bytes, HullShape& out)
{
    constexpr std::string_view kEnd = "\ncells\n";
    const std::string_view all(reinterpret_cast<const char*>(bytes.data()), std::min<size_t>(bytes.size(), 8192));
    const size_t end = all.find(kEnd);
    if (end == std::string_view::npos) return "it is no hull";
    std::istringstream head{std::string(all.substr(0, end))};
    head.imbue(std::locale::classic());
    HullShape s;
    std::string word;
    int version = 0;
    size_t balls = 0;
    head >> word >> version >> s.cells.x >> s.cells.y >> s.cells.z >> s.cell >> s.low.x >> s.low.y >> s.low.z >> s.step >> balls;
    if (!head || word != "hull" || version != 1) return "it is no hull";
    const auto within = [](float x, float least, float most) { return x >= least && x <= most; };       // false for a NaN
    for (int k = 0; k < 3; ++k)
        if (s.cells[k] < 2 || s.cells[k] > 320 || !within(s.low[k], -5000, 5000)) return "a box that no ship has";
    if (!within(s.cell, 0.01f, 10) || !within(s.step, 0.0001f, 1) || balls > kMostHullBalls) return "cells or balls that no ship has";
    for (size_t i = 0; i < balls; ++i) {
        HullBall b;
        head >> b.place.x >> b.place.y >> b.place.z >> b.radius;
        if (!head || !within(b.radius, 0.01f, 100) || !within(b.place.x, -1000, 1000) || !within(b.place.y, -1000, 1000) || !within(b.place.z, -1000, 1000)) return "a ball that no ship has";
        s.balls.push_back(b);
        s.reach = std::max(s.reach, glm::length(b.place) + b.radius);
    }
    const glm::vec3 high = s.low + glm::vec3(s.cells - 1) * s.cell;
    if (balls == 0) s.reach = glm::length(glm::max(glm::abs(s.low), glm::abs(high)));
    if (head >> word) return "more in front of the cells than belongs there";
    const size_t begin = end + kEnd.size(), many = static_cast<size_t>(s.cells.x) * static_cast<size_t>(s.cells.y) * static_cast<size_t>(s.cells.z);
    if (bytes.size() - begin != many) return "too many cells, or too few";
    s.far.resize(many);
    std::transform(bytes.begin() + static_cast<std::ptrdiff_t>(begin), bytes.end(), s.far.begin(), [](uint8_t b) { return static_cast<int8_t>(b); });
    out = std::move(s);
    return {};
}

std::string hull_load(const std::filesystem::path& file, HullShape& out)
{
    std::vector<uint8_t> bytes;
    return read_file(file, bytes) ? hull_read(bytes, out) : "it cannot be read";
}

std::string hulls_load(const std::filesystem::path& folder, Hulls& out)
{
    Hulls all;
    constexpr const char* kFiles[] = {"fighter.hull", "heavy.hull", "light.hull", "turret.hull", "reactor.hull", "dish.hull", "shuttle.hull", "courier.hull", "hauler.hull", "freighter.hull", "tanker.hull", "digger.hull", "liner.hull", "cutter.hull", "ferry.hull", "yacht.hull", "frigate.hull", "caracara.hull", "mounted.hull", "goshawk.hull", "goshawk.hull", "fighter.hull", "lancer.hull", "gnat.hull", "bulwark.hull", "harrier.hull", "shrike.hull", "gyrfalcon.hull", "buzzard.hull", "gnat.hull", "meridian.hull", "stranger.hull", "great_mouth.hull", "shielder.hull"};
    static_assert(std::size(kFiles) == kPartShips);      // by ShipKind; the last is the same hull in other paint
    for (size_t i = 0; i < all.of.size(); ++i) {
        auto shape = std::make_shared<HullShape>();
        if (const std::string wrong = hull_load(folder / kFiles[i], *shape); !wrong.empty()) return std::string(kFiles[i]) + ": " + wrong;
        if (shape->balls.empty()) return std::string(kFiles[i]) + ": a ship without balls touches nothing";
        all.of[i] = std::move(shape);
    }
    std::vector<uint8_t> bytes;
    if (!read_file(folder / "parts.txt", bytes)) return "parts.txt: it cannot be read";
    if (const std::string wrong = parts_read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, all.parts); !wrong.empty()) return "parts.txt, " + wrong;
    if (!read_file(folder / "mounts.txt", bytes)) return "mounts.txt: it cannot be read";
    if (const std::string wrong = mounts_read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, all.mounts); !wrong.empty()) return "mounts.txt, " + wrong;
    if (!read_file(folder / "guns.txt", bytes)) return "guns.txt: it cannot be read";
    if (const std::string wrong = guns_read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, all.guns); !wrong.empty()) return "guns.txt, " + wrong;
    if (!read_file(folder / "lamps.txt", bytes)) return "lamps.txt: it cannot be read";
    if (const std::string wrong = lamps_read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, all.lamps); !wrong.empty()) return "lamps.txt, " + wrong;
    if (!read_file(folder / "wrecks.txt", bytes)) return "wrecks.txt: it cannot be read";
    if (const std::string wrong = pieces_read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, all.pieces); !wrong.empty()) return "wrecks.txt, " + wrong;
    out = std::move(all);
    return {};
}

std::string pieces_read(std::string_view text, std::array<std::array<glm::vec3, 8>, kWreckHulls>& out)
{
    constexpr std::array<std::string_view, kWreckHulls> kNames = {"fighter", "skua", "marabou", "shrike", "gyrfalcon", "buzzard", "harrier", "lancer", "bulwark", "gnat"};       // by wreck_hull
    std::array<std::array<glm::vec3, 8>, kWreckHulls> all = {};
    std::array<size_t, kWreckHulls> many = {};
    std::istringstream lines{std::string(text)};
    std::string line;
    for (int number = 1; std::getline(lines, line); ++number) {
        std::istringstream words(line.substr(0, line.find('#')));
        words.imbue(std::locale::classic());
        std::string hull, more;
        if (!(words >> hull)) continue;
        glm::vec3 at;
        const auto which = static_cast<size_t>(std::ranges::find(kNames, hull) - kNames.begin());
        if (which == kNames.size() || !(words >> at.x >> at.y >> at.z) || words >> more || !(glm::length(at) < 100) || many[which] == 8) return std::format("line {}: a hull and three numbers, eight times for each", number);
        all[which][many[which]++] = at;
    }
    if (std::ranges::any_of(many, [](size_t n) { return n != 8; })) return "eight pieces of each hull";
    out = all;
    return {};
}

std::string guns_read(std::string_view text, std::array<std::vector<GunMount>, kPartShips>& out)
{
    std::array<std::vector<GunMount>, kPartShips> all;
    std::istringstream lines{std::string(text)};
    std::string line;
    for (int number = 1; std::getline(lines, line); ++number) {
        std::istringstream words(line.substr(0, line.find('#')));
        words.imbue(std::locale::classic());
        std::string ship, size, what, more;
        if (!(words >> ship)) continue;
        const auto wrong = [&](const char* why) { return std::format("line {}: {}", number, why); };
        GunMount m;
        if (!(words >> m.place.x >> m.place.y >> m.place.z >> size >> what) || words >> more) return wrong("a ship, three numbers, a size and what fits");
        size_t whose = 0;
        while (whose < kPartShips && ship != ship_word(whose)) ++whose;
        if (whose == kPartShips) return wrong("no ship has that name");
        const size_t which = std::string_view("SMLH").find(size);
        if (size.size() != 1 || which == std::string_view::npos) return wrong("a size is S, M, L or H");
        if (what != "light" && what != "shells" && what != "any") return wrong("light, shells or any");
        if (!(glm::length(m.place) < 5000)) return wrong("no gun sits there");
        m.size = static_cast<uint8_t>(which), m.light = what != "shells", m.shells = what != "light";
        if (all[whose].size() == kMostGuns) return wrong("more guns than a ship may have");
        all[whose].push_back(m);
    }
    out = std::move(all);
    return {};
}

std::string lamps_read(std::string_view text, std::array<std::vector<HullLamp>, kPartShips>& out)
{
    std::array<std::vector<HullLamp>, kPartShips> all;
    std::istringstream lines{std::string(text)};
    std::string line;
    for (int number = 1; std::getline(lines, line); ++number) {
        std::istringstream words(line.substr(0, line.find('#')));
        words.imbue(std::locale::classic());
        std::string ship, more;
        if (!(words >> ship)) continue;
        const auto wrong = [&](const char* why) { return std::format("line {}: {}", number, why); };
        HullLamp l;
        if (!(words >> l.place.x >> l.place.y >> l.place.z >> l.ahead.x >> l.ahead.y >> l.ahead.z >> l.cone >> l.light.r >> l.light.g >> l.light.b) || words >> more) return wrong("a ship and ten numbers");
        size_t whose = 0;
        while (whose < kPartShips && ship != ship_word(whose)) ++whose;
        if (whose == kPartShips) return wrong("no ship has that name");
        const float length = glm::length(l.ahead);
        const bool aims = length > 0;
        if (!(glm::length(l.place) < 5000) || (aims && !(length > 0.5f && length < 2)) || !(l.cone >= 0 && l.cone < 90) || aims != (l.cone > 0)) return wrong("numbers that no lamp has");
        if (!(glm::min(l.light.r, glm::min(l.light.g, l.light.b)) >= 0 && glm::length(l.light) < 1000)) return wrong("no such light");
        if (aims) l.ahead /= length;
        if (all[whose].size() == kMostHullLamps) return wrong("more lamps than a ship may have");
        all[whose].push_back(l);
    }
    out = std::move(all);
    return {};
}

std::string mounts_read(std::string_view text, std::array<std::vector<HullMount>, kPartShips>& out)
{
    std::array<std::vector<HullMount>, kPartShips> all;
    std::istringstream lines{std::string(text)};
    std::string line;
    for (int number = 1; std::getline(lines, line); ++number) {
        std::istringstream words(line.substr(0, line.find('#')));
        words.imbue(std::locale::classic());
        std::string ship, more;
        if (!(words >> ship)) continue;
        const auto wrong = [&](const char* why) { return std::format("line {}: {}", number, why); };
        HullMount m;
        if (!(words >> m.place.x >> m.place.y >> m.place.z >> m.out.x >> m.out.y >> m.out.z) || words >> more) return wrong("a ship and six numbers");
        size_t whose = 0;
        while (whose < kPartShips && ship != ship_word(whose)) ++whose;
        if (whose == kPartShips) return wrong("no ship has that name");
        const float length = glm::length(m.out);
        if (!(glm::length(m.place) < 5000) || !(length > 0.5f && length < 2)) return wrong("numbers that no mount has");
        m.out /= length;
        if (all[whose].size() == kMostMounts) return wrong("more turrets than a ship may have");
        all[whose].push_back(m);
    }
    out = std::move(all);
    return {};
}

double hull_distance(const HullShape& s, const glm::dvec3& at, glm::dvec3& slope)
{
    const glm::dvec3 p = (at - glm::dvec3(s.low)) / static_cast<double>(s.cell), most = glm::dvec3(s.cells - 1), in = glm::clamp(p, glm::dvec3(0), most);
    const glm::ivec3 c = glm::min(glm::ivec3(in), s.cells - 2);
    const glm::dvec3 f = in - glm::dvec3(c);
    double v[8];                                        // the eight cells around it: bit 0 is x, bit 1 y, bit 2 z
    for (int i = 0; i < 8; ++i)
        v[i] = static_cast<double>(s.far[static_cast<size_t>(c.x + (i & 1)) + static_cast<size_t>(s.cells.x) * (static_cast<size_t>(c.y + (i >> 1 & 1)) + static_cast<size_t>(s.cells.y) * static_cast<size_t>(c.z + (i >> 2)))]) * static_cast<double>(s.step);
    const double x00 = glm::mix(v[0], v[1], f.x), x10 = glm::mix(v[2], v[3], f.x), x01 = glm::mix(v[4], v[5], f.x), x11 = glm::mix(v[6], v[7], f.x);
    const double y0 = glm::mix(x00, x10, f.y), y1 = glm::mix(x01, x11, f.y), inside = glm::mix(y0, y1, f.z);
    const glm::dvec3 out = (p - in) * static_cast<double>(s.cell);
    const double outside = glm::length(out);
    if (outside > 0) {
        // The way to the box's edge and the way on from there never meet at less than a right angle, since the hull lies in the box.
        slope = out / outside;
        return std::sqrt(outside * outside + inside * inside);
    }
    slope = glm::dvec3(glm::mix(glm::mix(v[1] - v[0], v[3] - v[2], f.y), glm::mix(v[5] - v[4], v[7] - v[6], f.y), f.z), glm::mix(x10 - x00, x11 - x01, f.z), y1 - y0) / static_cast<double>(s.cell);
    return inside;
}

double hull_distance(const HullShape& shape, const glm::dvec3& at)
{
    glm::dvec3 slope;
    return hull_distance(shape, at, slope);
}

glm::dvec3 hull_normal(const HullShape& s, const glm::dvec3& at)
{
    const double h = 0.6 * static_cast<double>(s.cell);
    const auto slope = [&](const glm::dvec3& to) { return hull_distance(s, at + h * to) - hull_distance(s, at - h * to); };
    const glm::dvec3 n = {slope({1, 0, 0}), slope({0, 1, 0}), slope({0, 0, 1})};
    const double length = glm::length(n);
    return length > 1e-9 ? n / length : glm::length(at) > 1e-9 ? glm::normalize(at) : glm::dvec3(0, 1, 0);
}

// book-begin: way-to-hull
double way_to_hull(const HullShape& s, const glm::dvec3& from, const glm::dvec3& way, double above)
{
    const double length = glm::length(way);
    if (!(length > 0)) return 2;
    // Most ways pass far from the ship: whatever does not touch the ball around it does not touch it.
    const double around = static_cast<double>(s.reach) + 2 + above;
    if (const double t = std::clamp(-glm::dot(from, way) / (length * length), 0.0, 1.0); glm::length(from + way * t) > around) return 2;
    double gone = 0, d = hull_distance(s, from) - above;
    if (d <= 0) return glm::dot(hull_normal(s, from), way) < 0 ? 0 : 2;
    // As far as nothing can be in the way, and again.
    for (int i = 0; i < 400; ++i) {
        gone += std::max(d, 0.02);
        if (gone > length) return 2;
        d = hull_distance(s, from + way * (gone / length)) - above;
        if (d <= 0.01) return gone / length;
    }
    return 2;
}
// book-end: way-to-hull
