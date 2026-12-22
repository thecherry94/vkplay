#include "base/camera_path.h"

#include <charconv>
#include <cmath>
#include <vector>

namespace {

constexpr float kMaxStep = 1000.0f;   // metres or degrees per frame

// "1,2.5,-3" -> numbers; empty if any of them is not one.
std::vector<float> numbers(std::string_view text)
{
    std::vector<float> out;
    while (true) {
        const size_t comma = text.find(',');
        const std::string_view part = text.substr(0, comma);
        float value = 0;
        const auto [ptr, ec] = std::from_chars(part.data(), part.data() + part.size(), value);
        if (part.empty() || ec != std::errc() || ptr != part.data() + part.size() || !std::isfinite(value)) return {};
        out.push_back(value);
        if (comma == std::string_view::npos) return out;
        text.remove_prefix(comma + 1);
    }
}

}   // namespace

bool parse_camera_path(std::string_view text, CameraPath& path)
{
    const size_t colon = text.find(':');
    if (colon == std::string_view::npos) return false;
    const std::string_view name = text.substr(0, colon), rest = text.substr(colon + 1);
    CameraPath out;
    if (name == "cut") {
        const size_t comma = rest.find(',');
        if (comma == std::string_view::npos) return false;
        const auto [ptr, ec] = std::from_chars(rest.data(), rest.data() + comma, out.frame);
        if (ec != std::errc() || ptr != rest.data() + comma || out.frame == 0) return false;
        out.kind = CameraPath::Kind::Cut;
        if (!parse_camera_pose(rest.substr(comma + 1), out.pose)) return false;
        path = out;
        return true;
    }
    const std::vector<float> v = numbers(rest);
    for (float value : v) {
        if (std::abs(value) > kMaxStep) return false;
    }
    if (name == "move" && v.size() == 3) {
        out.kind = CameraPath::Kind::Move;
        out.step = {v[0], v[1], v[2]};
    } else if (name == "turn" && v.size() == 1) {
        out.kind = CameraPath::Kind::Turn;
        out.degrees = v[0];
    } else if (name == "orbit" && (v.size() == 1 || (v.size() == 2 && v[1] > 0))) {
        out.kind = CameraPath::Kind::Orbit;
        out.degrees = v[0];
        if (v.size() == 2) out.distance = v[1];
    } else {
        return false;
    }
    path = out;
    return true;
}

CameraPose camera_path_pose(const CameraPath& path, const CameraPose& start, uint64_t frame)
{
    CameraPose pose = start;
    const float n = static_cast<float>(frame);
    const float turned = std::fmod(path.degrees * n, 360.0f);
    switch (path.kind) {
        case CameraPath::Kind::None: break;
        case CameraPath::Kind::Move: pose.position += path.step * n; break;
        case CameraPath::Kind::Turn: pose.yaw += turned; break;
        case CameraPath::Kind::Orbit: {
            // Around the vertical axis through the centre, looking at it.
            const glm::vec3 centre = start.position + camera_forward(start) * path.distance;
            pose.yaw += turned;
            pose.position = centre - camera_forward(pose) * path.distance;
            break;
        }
        case CameraPath::Kind::Cut:
            if (frame >= path.frame) {
                pose = path.pose;
                pose.fov_y = start.fov_y;
            }
            break;
    }
    return pose;
}

bool camera_path_cuts(const CameraPath& path, uint64_t frame)
{
    return path.kind == CameraPath::Kind::Cut && frame == path.frame;
}
