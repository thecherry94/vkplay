// A star system: a sun, planets, moons, and the places one can go to. All at their real distances, in metres from the middle of the sun; nothing of it moves.
#pragma once

#include "game/sim/den.h"
#include "game/sim/hull.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct Body {
    enum class Ground : uint8_t { Seas, Rock, Gas, Ice, Sun } ground = Ground::Rock;       // the first four as in base/space_bodies.h
    std::string name;
    glm::dvec3 place = {};
    double radius = 0;
    double seed = 0, ring = 0, air = 0;
    glm::dvec3 axis = {0, 1, 0}, tint = {1, 1, 1};
};
// Somewhere to go to: a station, a wreck, a belt.
struct Place {
    std::string name, file;             // file: what stands there, of assets/game/places
    size_t body = 0;                    // near which one
    glm::dvec3 place = {};
    glm::dvec3 looks = {0, 0, 1};       // where its bay, its pit or whatever it has is open to, of length 1
    bool held = true;                   // the drive minds it: it slows down there and lets go. Not so what is only there for a while
    bool signal = false;                // a sign beside the way: the drive minds it only for whoever flies at it
    int danger = 0;                     // 0 to 2: what raiders around there are like (raiders.h)
    bool raiders = false;               // it is theirs: nobody is mended there, and nobody begins there again (nest.h)
    bool gone = false;                  // it was there for a while
    std::shared_ptr<const HullShape> shape = nullptr;     // what is solid of it, if there is <file>.hull; system_load reads it
    std::shared_ptr<const Den> den = nullptr;             // and <file>.den, if it is the raiders'
};
struct Dock {
    glm::dvec3 at = {}, out = {0, 0, 1};       // where a craft stands, and which way is out, of length 1
    float room = 200;                          // metres: the longest craft that fits
    float lift = 0;                            // metres that one rises from the pad first, before one goes out; 0: straight on
    glm::dvec3 up = {0, 1, 0};                 // and which way that is, of length 1: whoever stands there has his back that way
    float clear = 0;                           // metres straight on before anybody may turn, as in a hall; 0: as usual
};
// A smaller station near a place. It comes and goes together with that; who works there is life/life.h.
struct SmallStation {
    std::string name, file, kind;       // kind: habitat, smelter, farm, depot, store, watch, power; harbour: a part of the large station, which has its docks
    size_t near = 0;                    // which place
    glm::dvec3 place = {}, looks = {0, 0, 1};
    std::shared_ptr<const HullShape> shape = nullptr;
    std::vector<Dock> docks = {};       // of <file>.docks, in its own space
};
struct Lane {                           // a fast one, between two places: sim/lane.h
    size_t a = 0, b = 0;
};
struct System {
    std::vector<Body> bodies;           // the first is the sun
    std::vector<Place> places;          // the first is where one begins
    std::vector<Lane> lanes;
    std::vector<SmallStation> posts;
};
constexpr double kLowestPlace = 1e6;    // metres above a ground

// Lines such as
//     sun    Halden  radius=696000
//     planet Aster   of=Halden at=1000,0,-149600000 radius=6400 ground=seas air=1 ring=1
//     place  Kestrel of=Aster at=8000,2000,-9000 file=kestrel looks=0.8,0.1,0.5
//     place  Shrike  of=Halden at=1,2,3 file=nest raiders=1
//     lane   Kestrel Mine
//     post   Wren    near=Kestrel at=10.5,2.6,0.5 file=wren kind=habitat looks=1,0,0
// in kilometres, `at` counted from the middle of whatever it belongs to, and comments behind a #. Returns what is wrong and in which line, or nothing; `out` changes only if all is well.
std::string system_read(std::string_view text, System& out);
// The same from a file, and with the shapes in the folder `places` beside it.
std::string system_load(const std::filesystem::path& file, System& out);

struct Near {
    size_t body = 0;
    double above = 0;                   // metres above its ground; negative: inside
};
Near nearest_ground(const System& system, const glm::dvec3& at);
// Which body stands in the way from one place to another, if any does. room: so many of its radii one keeps from its middle.
std::optional<size_t> in_the_way(const System& system, const glm::dvec3& from, const glm::dvec3& to, double room = 1);
