// Which places are on the card. A system may have any number of them, but only two at a time have their large bodies there: the one where somebody is or to which he flies, and the last friendly
// station, where he begins again when he is lost. A third berth is for the smaller stations around one of them. Everything else of a place, its pictures and the small things that fly about there, stays.
//
// It only decides; who brings meshes is a PlaceDoor, which is a Stage in the game and played by a test.
#pragma once

#include "base/handle.h"
#include "game/journey.h"

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

constexpr uint32_t kBerths = 3, kPlacesThere = 2;

// What there is to be brought of a place: a file beside the ships', and objects in it. The first is the place itself. Empty: rubble, a wreck, a call; that is made of what is there.
struct PlaceBody {
    std::string file;
    std::vector<std::string> objects;
};
PlaceBody place_body(const Place& place);
// The smaller stations around it, all of one file; empty where there are none.
PlaceBody place_around(const System& system, size_t place);

// The places whose bodies should be on the card now, the most wanted first, at most kPlacesThere of them, none with the same body twice.
std::vector<size_t> places_wanted(const Journey& journey);

struct PlaceDoor {
    enum class Far : uint8_t { Comes, Ready, Never };
    std::function<Handle(const std::string& file, const std::string& object, uint32_t berth)> arrives;
    std::function<Far(Handle)> how_far;
    std::function<bool(Handle)> leaves;     // false: something of it still stands somewhere
};

class PlaceLoader {
public:
    // Once in a frame. Somebody else sees to it that nothing of a place stands there any more that is not wanted.
    void step(const PlaceDoor& door, std::span<const PlaceBody> wanted);
    PlaceDoor::Far how_far(const PlaceBody& body) const;      // Ready also for whatever has no body
    Handle mesh(const PlaceBody& body, std::string_view object) const;
    struct Facts {
        uint32_t came = 0, went = 0;
    };
    const Facts& facts() const { return facts_; }

private:
    struct Berth {
        PlaceBody body;                     // without a file: it is free
        std::vector<Handle> meshes;
        PlaceDoor::Far far = PlaceDoor::Far::Comes;
        bool leaves = false;
    };
    std::array<Berth, kBerths> berths_;
    Facts facts_;
};
