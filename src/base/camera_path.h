// A camera that moves by a rule, for pictures and measurements in motion:
// the same frame number always gives the same pose. Pure maths.
#pragma once

#include "base/camera.h"

#include <cstdint>
#include <string_view>
#include <vector>

struct CameraPath {
    enum class Kind { None, Move, Turn, Orbit, Cut, Walk };
    Kind kind = Kind::None;
    glm::vec3 step = {};        // Move: metres per frame. Walk: keys, x to the right and z forward, -1..1
    float degrees = 0.0f;       // Turn, Orbit, Walk: to the left, per frame
    bool fast = false;          // Walk: running
    float distance = 5.0f;      // Orbit: the centre is this far ahead of the start
    uint64_t frame = 0;         // Cut: the first frame at `pose`
    CameraPose pose;
};

// "move:x,y,z", "turn:degrees", "orbit:degrees" or "orbit:degrees,distance",
// "cut:frame,x,y,z,yaw,pitch", "walk:right,forward" or "walk:right,forward,degrees",
// "run:" likewise. Returns false, leaving path untouched, for anything else.
bool parse_camera_path(std::string_view text, CameraPath& path);

// Where the camera is in this frame; frame 0 is at `start`. Calculated from
// the start each time, so errors do not add up. Not for Walk: where that leads
// depends on what stands in the way (walker.h).
CameraPose camera_path_pose(const CameraPath& path, const CameraPose& start, uint64_t frame);

// Whether the camera jumps to this frame's pose instead of moving there.
bool camera_path_cuts(const CameraPath& path, uint64_t frame);

// A flight: the camera is at these places at these times, and in between
// follows one smooth curve through all of them.
struct CameraKey {
    float seconds = 0;
    CameraPose pose;
};

// One line per key, in order of time, from 0: seconds x y z yaw pitch, with
// blanks or commas between them. "#" starts a comment. At least two keys.
// Returns false, leaving `keys` untouched, for anything else; `line` is then
// the number of the bad line, or 0 if there are too few.
bool parse_camera_flight(std::string_view text, std::vector<CameraKey>& keys, uint32_t& line);

// Before the first and after the last key the camera stands still. It turns
// the short way round. fov_y is the first key's.
CameraPose camera_flight_pose(const std::vector<CameraKey>& keys, float seconds);
