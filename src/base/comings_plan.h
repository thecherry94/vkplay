// Things that come and go while the scene runs: who gets which number, and when the tables are changed. No GPU involved.
//
// Places are reserved when a scene is loaded, in runs: so many for things at rest, so many for what sways in the wind, so many for what moves. Every table of the renderer
// has a row for each of them from the start, and an empty place has no structure, which Vulkan allows. So nothing ever moves up, and a number means the same thing for as long
// as it is there.
#pragma once

#include "base/gpu.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <deque>
#include <map>
#include <vector>

// Whoever has one can ask for its thing. turn: how often the place has been given out; an old handle finds nobody.
struct Handle {
    uint32_t number = 0, turn = 0;          // turn 0: nothing
    explicit operator bool() const { return turn != 0; }
    bool operator==(const Handle&) const = default;
};

// book-begin: places
// The places of one run. A place that has been left rests until no frame can be reading its rows any more.
class ComingPlaces {
public:
    ComingPlaces() = default;
    explicit ComingPlaces(uint32_t count);
    Handle take(uint64_t frame);                        // the lowest free one; nothing: all are taken, or still rest
    bool leave(Handle handle);                          // from now on its handle finds nobody. False: that was so before
    void emptied(uint32_t number, uint64_t frame);      // and in this frame the tables were changed: only now its rest begins
    bool has(Handle handle) const;
    uint32_t count() const { return static_cast<uint32_t>(turns_.size()); }
    uint32_t taken() const { return taken_; }

private:
    std::vector<uint32_t> turns_;                       // of each place; odd: somebody is there
    std::vector<uint32_t> free_;                        // a heap: the lowest first
    struct Left {
        uint32_t number;
        uint64_t frame;
    };
    std::deque<Left> resting_;
    uint32_t taken_ = 0;
};
// Changed in frame n for one frame slot and in n + 1 for the other. Whoever was drawn in n + 1 has the new rows, and that frame may still be running in n + 2.
constexpr uint64_t kPlaceRests = kFramesInFlight + 1;
// book-end: places

// book-begin: collecting
// Everybody hands in what they want whenever they like. The tables change for all of them together, since a new top level costs what the whole scene costs, not what has changed.
constexpr double kBetweenChanges = 0.1;     // seconds

// What a place is to become. Only the last word about it counts.
struct ComingChange {
    bool there = false;                     // false: it becomes empty
    uint32_t mesh = 0;                      // among those of its run
    glm::mat4 world = glm::mat4(1);
    float sways = 0;                        // Kind::Sways: how far it gives way to the wind
};
class ComingChanges {
public:
    void want(uint32_t place, const ComingChange& change, bool now);        // place: counted over all runs
    // What this frame has to change: everything that has been handed in, or nothing yet. seconds: a clock that never goes back.
    std::map<uint32_t, ComingChange> take(double seconds);
    size_t waiting() const { return waiting_.size(); }
    uint32_t in_a_row() const { return in_a_row_; }     // frames that have all changed something

private:
    std::map<uint32_t, ComingChange> waiting_;
    double last_ = -1e30;
    bool now_ = false;
    uint32_t in_a_row_ = 0;
};
// book-end: collecting
