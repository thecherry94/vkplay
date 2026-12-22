// A camera that moves by a rule, for pictures and measurements in motion:
// the same frame number always gives the same pose. Pure maths.
#pragma once

#include "base/camera.h"

#include <cstdint>
#include <string_view>

struct CameraPath {
    enum class Kind { None, Move, Turn, Orbit, Cut };
    Kind kind = Kind::None;
    glm::vec3 step = {};        // Move: metres per frame
    float degrees = 0.0f;       // Turn, Orbit: to the left, per frame
    float distance = 5.0f;      // Orbit: the centre is this far ahead of the start
    uint64_t frame = 0;         // Cut: the first frame at `pose`
    CameraPose pose;
};

// "move:x,y,z", "turn:degrees", "orbit:degrees" or "orbit:degrees,distance",
// "cut:frame,x,y,z,yaw,pitch". Returns false, leaving path untouched, for
// anything else.
bool parse_camera_path(std::string_view text, CameraPath& path);

// Where the camera is in this frame; frame 0 is at `start`. Calculated from
// the start each time, so errors do not add up.
CameraPose camera_path_pose(const CameraPath& path, const CameraPose& start, uint64_t frame);

// Whether the camera jumps to this frame's pose instead of moving there.
bool camera_path_cuts(const CameraPath& path, uint64_t frame);
