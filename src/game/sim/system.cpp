#include "game/sim/system.h"

#include "base/platform.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <limits>

namespace {

std::string_view word(std::string_view& line)
{
    const size_t begin = std::min(line.find_first_not_of(" \t\r"), line.size()), end = std::min(line.find_first_of(" \t\r", begin), line.size());
    const std::string_view out = line.substr(begin, end - begin);
    line.remove_prefix(end);
    return out;
}
bool number(std::string_view text, double least, double most, double& out)
{
    double x = 0;
    const auto [end, wrong] = std::from_chars(text.data(), text.data() + text.size(), x);
    if (wrong != std::errc() || end != text.data() + text.size() || !(x >= least && x <= most)) return false;
    out = x;
    return true;
}
bool three(std::string_view text, double most, glm::dvec3& out)
{
    glm::dvec3 v;
    for (int k = 0; k < 3; ++k) {
        const size_t comma = k < 2 ? text.find(',') : text.size();
        if (comma == std::string_view::npos || !number(text.substr(0, comma), -most, most, v[k])) return false;
        text.remove_prefix(std::min(comma + 1, text.size()));
    }
    out = v;
    return true;
}
bool plain(std::string_view name) { return !name.empty() && name.size() <= 40 && std::ranges::all_of(name, [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; }); }

constexpr double kFarthest = 1e10;      // kilometres
constexpr size_t kMost = 100;           // of each

// One line. Returns what is wrong with it.
std::string line_read(std::string_view line, System& s)
{
    line = line.substr(0, line.find('#'));
    const std::string_view kind = word(line);
    if (kind.empty()) return {};
    if (kind == "lane") {
        size_t ends[2] = {};
        for (size_t& end : ends) {
            const std::string_view name = word(line);
            const auto found = std::ranges::find(s.places, name, &Place::name);
            if (found == s.places.end()) return std::format("there is no place '{}' yet", name);
            end = static_cast<size_t>(found - s.places.begin());
        }
        if (!word(line).empty() || ends[0] == ends[1]) return "a lane has two ends, and nothing else";
        if (s.lanes.size() >= kMost) return "too many of them";
        if (const auto body = in_the_way(s, s.places[ends[0]].place, s.places[ends[1]].place, 1.05)) return std::format("{} stands in its way", s.bodies[*body].name);
        s.lanes.push_back({ends[0], ends[1]});
        return {};
    }
    if (kind == "post") {
        SmallStation p;
        p.name = word(line);
        if (!plain(p.name) || std::ranges::find(s.posts, p.name, &SmallStation::name) != s.posts.end() || std::ranges::find(s.places, p.name, &Place::name) != s.places.end()) return "a post needs a name of its own";
        bool has_near = false, has_at = false;
        for (std::string_view one = word(line); !one.empty(); one = word(line)) {
            const size_t is = one.find('=');
            const std::string_view what = one.substr(0, is), value = is == std::string_view::npos ? std::string_view() : one.substr(is + 1);
            bool good = false;
            if (what == "near") {
                const auto found = std::ranges::find(s.places, value, &Place::name);
                good = has_near = found != s.places.end(), p.near = good ? static_cast<size_t>(found - s.places.begin()) : 0;
            } else if (what == "at") good = has_at = three(value, 100, p.place);
            else if (what == "file") good = plain(value), p.file = value;
            else if (what == "kind") good = value == "habitat" || value == "smelter" || value == "farm" || value == "depot" || value == "store" || value == "shabby" || value == "watch" || value == "power" || value == "quay" || value == "harbour", p.kind = value;
            else if (what == "looks") good = three(value, 1, p.looks) && glm::length(p.looks) > 0.1 && std::abs(p.looks.y) < 0.9;
            if (!good) return std::format("'{}' cannot be", one);
        }
        if (!has_near || !has_at || p.file.empty() || p.kind.empty()) return "a post needs near=, at=, file= and kind=";
        if (s.posts.size() >= kMost) return "too many of them";
        p.place = s.places[p.near].place + 1000.0 * p.place, p.looks = glm::normalize(p.looks);
        s.posts.push_back(std::move(p));
        return {};
    }
    const bool sun = kind == "sun", place = kind == "place";
    if (!sun && !place && kind != "planet" && kind != "moon") return std::format("what is '{}'?", kind);
    if (sun != s.bodies.empty()) return "the sun comes first, and there is one";
    const std::string_view name = word(line);
    if (!plain(name)) return "a name is made of letters, digits, - and _";
    const auto of_name = [&](std::string_view n) { return std::ranges::find(s.bodies, n, &Body::name); };
    if (of_name(name) != s.bodies.end() || std::ranges::find(s.places, name, &Place::name) != s.places.end()) return std::format("there is a '{}' already", name);
    if ((place ? s.places.size() : s.bodies.size()) >= kMost) return "too many of them";

    Body b;
    glm::dvec3 looks = {0, 0, 1};
    b.name = name, b.ground = sun ? Body::Ground::Sun : Body::Ground::Rock;
    std::string file;
    size_t of = 0;
    bool has_of = sun, has_at = sun, raiders = false;
    int danger = 0;
    for (std::string_view one = word(line); !one.empty(); one = word(line)) {
        const size_t is = one.find('=');
        if (is == std::string_view::npos) return std::format("'{}' says nothing", one);
        const std::string_view what = one.substr(0, is), value = one.substr(is + 1);
        bool good = true;
        if (what == "of" && !sun) {
            const auto found = of_name(value);
            if (found == s.bodies.end()) return std::format("there is no '{}' yet", value);
            of = static_cast<size_t>(found - s.bodies.begin()), has_of = true;
        } else if (what == "at" && !sun) good = three(value, kFarthest, b.place), has_at = true;
        else if (what == "file" && place) good = plain(value), file = value;
        else if (what == "raiders" && place) good = value == "1", raiders = true;
        else if (what == "danger" && place) good = value.size() == 1 && value[0] >= '0' && value[0] <= '2', danger = good ? value[0] - '0' : 0;
        else if (what == "looks" && place) good = three(value, 1, looks) && glm::length(looks) > 0.1 && std::abs(looks.y) < 0.99 * glm::length(looks);
        else if (what == "radius" && !place) good = number(value, 1, 1e7, b.radius);
        else if (what == "seed" && !place) good = number(value, 0, 1000, b.seed);
        else if (what == "ring" && !place) good = number(value, 0, 1, b.ring);
        else if (what == "air" && !place) good = number(value, 0, 10, b.air);
        else if (what == "axis" && !place) good = three(value, 1, b.axis) && glm::length(b.axis) > 0.1;
        else if (what == "tint" && !place) good = three(value, 10, b.tint) && std::min({b.tint.x, b.tint.y, b.tint.z}) >= 0;
        else if (what == "ground" && !place && !sun) {
            constexpr std::string_view kGrounds[] = {"seas", "rock", "gas", "ice"};
            const auto found = std::ranges::find(kGrounds, value);
            good = found != std::end(kGrounds), b.ground = good ? static_cast<Body::Ground>(found - std::begin(kGrounds)) : b.ground;
        } else return std::format("a {} has no '{}'", kind, what);
        if (!good) return std::format("'{}' cannot be", one);
    }
    if (!has_of || !has_at) return "it needs of= and at=";
    b.place = b.place * 1000.0 + (sun ? glm::dvec3(0) : s.bodies[of].place);
    b.radius *= 1000, b.axis = glm::normalize(b.axis);
    if (place) {
        if (file.empty()) return "a place needs file=";
        if (const Near near = nearest_ground(s, b.place); near.above < kLowestPlace) return std::format("it is {:.0f} km above {}, and nothing is lower than {:.0f}", near.above / 1000, s.bodies[near.body].name, kLowestPlace / 1000);
        s.places.push_back({.name = b.name, .file = file, .body = of, .place = b.place, .looks = glm::normalize(looks), .danger = danger, .raiders = raiders});
        return {};
    }
    if (!(b.radius > 0)) return "it needs radius=";
    for (const Body& other : s.bodies)
        if (glm::distance(other.place, b.place) < other.radius + b.radius) return std::format("it touches {}", other.name);
    s.bodies.push_back(b);
    return {};
}

}   // namespace

std::string system_read(std::string_view text, System& out)
{
    System read;
    for (int n = 1;; ++n) {
        const size_t end = text.find('\n');
        if (const std::string wrong = line_read(text.substr(0, end), read); !wrong.empty()) return std::format("line {}: {}", n, wrong);
        if (end == std::string_view::npos) break;
        text.remove_prefix(end + 1);
    }
    if (read.places.empty()) return "there is no place to begin at";
    out = std::move(read);
    return {};
}

std::string system_load(const std::filesystem::path& file, System& out)
{
    std::vector<uint8_t> bytes;
    if (!read_file(file, bytes)) return "it cannot be read";
    System read;
    if (std::string wrong = system_read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, read); !wrong.empty()) return wrong;
    for (Place& place : read.places) {
        const std::filesystem::path solid = file.parent_path() / "places" / (place.file + ".hull");
        if (std::error_code none; !std::filesystem::exists(solid, none)) continue;
        auto shape = std::make_shared<HullShape>();
        if (const std::string wrong = hull_load(solid, *shape); !wrong.empty()) return std::format("{}.hull: {}", place.file, wrong);
        place.shape = std::move(shape);
        if (!place.raiders) continue;
        auto den = std::make_shared<Den>();
        if (!read_file(file.parent_path() / "places" / (place.file + ".den"), bytes)) return std::format("{}.den cannot be read", place.file);
        if (const std::string wrong = den_read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, *den); !wrong.empty()) return std::format("{}.den: {}", place.file, wrong);
        place.den = std::move(den);
    }
    for (SmallStation& post : read.posts) {
        const std::filesystem::path folder = file.parent_path() / "places";
        auto shape = std::make_shared<HullShape>();
        if (const std::string wrong = hull_load(folder / (post.file + ".hull"), *shape); !wrong.empty()) return std::format("{}.hull: {}", post.file, wrong);
        post.shape = std::move(shape);
        if (!read_file(folder / (post.file + ".docks"), bytes)) return std::format("{}.docks cannot be read", post.file);
        std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        for (int n = 1; !text.empty(); ++n) {
            const size_t end = std::min(text.find('\n'), text.size());
            std::string_view line = text.substr(0, end);
            text.remove_prefix(std::min(end + 1, text.size()));
            line = line.substr(0, line.find('#'));
            if (word(line).empty()) continue;
            double v[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0};
            bool good = true;
            for (int k = 0; k < 7; ++k) good = good && number(word(line), -5000, 5000, v[k]);
            if (const std::string_view more = word(line); !more.empty()) good = good && number(more, 0, 5000, v[7]);
            if (const std::string_view more = word(line); !more.empty()) {                  // it stands on a wall
                good = good && number(more, 0, 1000, v[8]);
                for (int k = 9; k < 12; ++k) good = good && number(word(line), -1, 1, v[k]);
                good = good && std::abs(glm::length(glm::dvec3(v[9], v[10], v[11])) - 1) < 0.01;
            }
            const glm::dvec3 out(v[3], v[4], v[5]);
            if (!good || !(glm::length(out) > 0.1) || !(v[6] > 0) || post.docks.size() >= kMost) return std::format("{}.docks, line {}: a dock is x y z, a way out, how long a ship may be, how far it goes straight on, how far it rises before, and which way that is", post.file, n);
            post.docks.push_back({glm::dvec3(v[0], v[1], v[2]), glm::normalize(out), static_cast<float>(v[6]), static_cast<float>(v[8]), glm::normalize(glm::dvec3(v[9], v[10], v[11])), static_cast<float>(v[7])});
        }
        if (post.docks.empty()) return std::format("{}.docks names none", post.file);
    }
    out = std::move(read);
    return {};
}

Near nearest_ground(const System& s, const glm::dvec3& at)
{
    Near near = {.above = std::numeric_limits<double>::infinity()};
    for (size_t i = 0; i < s.bodies.size(); ++i)
        if (const double above = glm::distance(at, s.bodies[i].place) - s.bodies[i].radius; above < near.above) near = {i, above};
    return near;
}

std::optional<size_t> in_the_way(const System& s, const glm::dvec3& from, const glm::dvec3& to, double room)
{
    const glm::dvec3 way = to - from;
    const double length = glm::length(way);
    std::optional<size_t> first;
    double soonest = 1;
    for (size_t i = 0; i < s.bodies.size() && length > 0; ++i) {
        const double t = glm::dot(s.bodies[i].place - from, way) / (length * length);
        if (t <= 0 || t >= soonest || glm::distance(from + way * t, s.bodies[i].place) >= room * s.bodies[i].radius) continue;
        first = i, soonest = t;
    }
    return first;
}
