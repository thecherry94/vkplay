// Things that come and go while the scene runs: who gets which number, and when the tables are changed. No GPU involved.
//
// Places are reserved when a scene is loaded, in runs: so many for things at rest, so many for what sways in the wind, so many for what moves. Every table of the renderer
// has a row for each of them from the start, and an empty place is one that no ray sees. So nothing ever moves up, and a number means the same thing for as long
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
// Everybody hands in what they want whenever they like. The tables change for all of them together: one copy and one barrier, however many there are.
constexpr double kBetweenChanges = 0.1;     // seconds

// The top level is a tree of boxes, and a refit only moves them: whoever were neighbours when it was built stay so. A place that is given to somebody far away stretches the box it
// shares with its neighbours over all that lies between. So such a thing is a stranger to the tree, and a few of them do no harm. Measured with 14,000 plants around somebody who
// walks (RTX 3080, 2560x1440): each stranger costs the paths 0.005 ms in every frame until the next build, and a build 0.9 ms once, in the frame of each slot. So 32 of them may cost
// 0.16 ms, which nobody notices, for up to 240 frames; hundreds would soon cost more than all the builds. Without this rule the paths went from 3 to 6 ms, and to 36 while driving.
constexpr float kStrangersComeFrom = 2.0f;      // metres; whoever comes closer to where his place was before is none
constexpr uint32_t kMostStrangers = 32;         // since the last build. With one more the tree is built anew
bool comes_as_stranger(const glm::mat4& was, const glm::mat4& is);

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
