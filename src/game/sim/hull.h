// The real shape of a kind of ship, or of a place such as a mine, for whatever hits it: how far any place is from its hull. Measured from its own file by tools/space/hulls.py, so that
// one hits what one sees. Everything here is in the ship's own frame: x to the right, y up, the nose along -z.
//
//     hulls_load(assets / "game/hulls", tuning.hulls);                          // without them a ship is three balls in a row, and its shield is one large ball
//     const double free = way_to_hull(shape, from, way, kShieldAbove, normal);  // the share of `way` after which it touches the shield, 2: never
#pragma once

#include "game/sim/parts.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

struct HullBall {
    glm::vec3 place = {};
    float radius = 0;
};
constexpr size_t kMostHullBalls = 32;
constexpr double kShieldAbove = 1.2;     // metres: a shield lies so far above the hull, everywhere

struct HullShape {
    glm::ivec3 cells = {};
    float cell = 1;                      // metres
    glm::vec3 low = {};                  // the middle of the first cell
    float step = 1;                      // the metres that 1 of the stored numbers means
    std::vector<int8_t> far;             // the distances, negative inside; 127: that much or more. x first, then y, then z
    std::vector<HullBall> balls;         // that fill a ship: what touches rocks and others. A place has none
    float reach = 0;                     // metres from the middle to the farthest point of any ball; without balls, to the farthest corner
};

struct HullMount {
    glm::vec3 place = {}, out = {0, 1, 0};
    bool operator==(const HullMount&) const = default;
};
// Where a gun sits on a ship, how large it may be, and what fits in there. A place of 0 0 0: as if it were in the middle.
struct GunMount {
    glm::vec3 place = {};
    uint8_t size = 0;                    // 0 to 3: S, M, L, H
    bool light = true, shells = true;    // what shines; what throws something
    bool operator==(const GunMount&) const = default;
};
// Lines of `ship x y z size what`: S, M, L or H; and light, shells or any. At most kMostGuns for a ship.
std::string guns_read(std::string_view text, std::array<std::vector<GunMount>, kPartShips>& out);
// A lamp on a hull that lights the plates around it: tools/space writes them.
struct HullLamp {
    glm::vec3 place = {}, ahead = {};   // ahead 0: to all sides
    float cone = 0;                     // degrees from there to where its light ends
    glm::vec3 light = {};               // a metre away
    bool operator==(const HullLamp&) const = default;
};
constexpr size_t kMostHullLamps = 40;
// Lines of `ship x y z  x y z  cone  r g b`.
std::string lamps_read(std::string_view text, std::array<std::vector<HullLamp>, kPartShips>& out);
constexpr size_t kMostMounts = 32;
// Lines of `ship x y z  x y z`: the place, and which way is out. Says what is wrong, or nothing; then `out` is whole.
std::string mounts_read(std::string_view text, std::array<std::vector<HullMount>, kPartShips>& out);

constexpr size_t kWreckHulls = 10;       // hulls that break into pieces, by wreck_hull
// One for each kind of ship. The same ones as long as nobody loads others.
struct Hulls {
    std::array<std::shared_ptr<const HullShape>, kPartShips> of;
    std::array<ShipParts, kPartShips> parts;             // what lies in them: parts.txt in the same folder
    std::array<std::vector<HullMount>, kPartShips> mounts;       // where turrets sit on them: mounts.txt
    std::array<std::vector<GunMount>, kPartShips> guns;          // and the guns that the pilot fires: guns.txt
    std::array<std::vector<HullLamp>, kPartShips> lamps;         // lamps.txt
    std::array<std::array<glm::vec3, 8>, kWreckHulls> pieces = {};         // where the eight pieces of each hull that breaks were in it: wrecks.txt
    bool operator==(const Hulls&) const = default;
};
// Lines of `fighter|skua|marabou x y z`, eight of each.
std::string pieces_read(std::string_view text, std::array<std::array<glm::vec3, 8>, kWreckHulls>& out);

// From the bytes of such a file, which comes from outside: nothing in it is believed. Returns what is wrong, or nothing; then `out` is whole.
std::string hull_read(std::span<const uint8_t> bytes, HullShape& out);
std::string hull_load(const std::filesystem::path& file, HullShape& out);
// fighter.hull, heavy.hull and all the others of a folder, one for each ShipKind. What is wrong is returned; `out` changes only if all is well.
std::string hulls_load(const std::filesystem::path& folder, Hulls& out);

// Metres, negative inside. Beyond the measured box it is no more than the true distance.
double hull_distance(const HullShape& shape, const glm::dvec3& at);
// The same, and how it changes from there, of length 1 as a rule: quicker than hull_normal, but not as smooth.
double hull_distance(const HullShape& shape, const glm::dvec3& at, glm::dvec3& slope);
// Which way the hull looks there, of length 1.
glm::dvec3 hull_normal(const HullShape& shape, const glm::dvec3& at);

// A point goes from `from` by `way`: after which share of it is it `above` metres away from the hull? 2: not on this way. 0: it is that close already, and gets closer.
double way_to_hull(const HullShape& shape, const glm::dvec3& from, const glm::dvec3& way, double above);
