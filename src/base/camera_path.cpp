#include "base/camera_path.h"

#include <charconv>
#include <algorithm>
#include <cmath>
#include <utility>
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
    } else if ((name == "walk" || name == "run") && (v.size() == 2 || v.size() == 3) && std::abs(v[0]) <= 1 && std::abs(v[1]) <= 1) {
        out.kind = CameraPath::Kind::Walk;
        out.step = {v[0], 0, v[1]};
        if (v.size() == 3) out.degrees = v[2];
        out.fast = name == "run";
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
        case CameraPath::Kind::None:
        case CameraPath::Kind::Walk: break;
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

// book-begin: flight
bool parse_camera_flight(std::string_view text, std::vector<CameraKey>& keys, uint32_t& line)
{
    std::vector<CameraKey> out;
    line = 0;
    for (uint32_t number = 1; !text.empty(); ++number) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view rest = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        rest = rest.substr(0, rest.find('#'));
        float v[6] = {};
        size_t count = 0;
        while (true) {
            const size_t start = rest.find_first_not_of(" \t\r,");
            if (start == std::string_view::npos) break;
            rest.remove_prefix(start);
            const std::string_view word = rest.substr(0, rest.find_first_of(" \t\r,"));
            float value = 0;
            const auto [ptr, ec] = std::from_chars(word.data(), word.data() + word.size(), value);
            line = number;
            if (count == 6 || ec != std::errc() || ptr != word.data() + word.size() || !(std::abs(value) <= 1e5f)) return false;
            v[count++] = value;
            rest.remove_prefix(word.size());
        }
        if (count == 0) continue;
        const bool in_order = out.empty() ? v[0] == 0 : v[0] > out.back().seconds;
        if (count != 6 || !in_order || std::abs(v[5]) > 90) return false;
        out.push_back({v[0], {.position = {v[1], v[2], v[3]}, .yaw = v[4], .pitch = v[5]}});
        // The short way round from the key before.
        if (out.size() > 1) out.back().pose.yaw = out[out.size() - 2].pose.yaw + std::remainder(v[4] - out[out.size() - 2].pose.yaw, 360.0f);
    }
    line = 0;
    if (out.size() < 2) return false;
    keys = std::move(out);
    return true;
}

// Between two keys a curve of the third degree (Hermite), which has the right
// place and the right speed at both ends. The speed at a key is the mean one
// from the key before to the key after, so that nothing jerks there.
CameraPose camera_flight_pose(const std::vector<CameraKey>& keys, float seconds)
{
    if (seconds <= keys.front().seconds) return keys.front().pose;
    if (seconds >= keys.back().seconds) return keys.back().pose;
    size_t i = 1;
    while (keys[i].seconds < seconds) ++i;
    struct Values {
        glm::vec3 position;
        glm::vec2 angles;
    };
    const auto at = [&](size_t k) { return Values{keys[k].pose.position, {keys[k].pose.yaw, keys[k].pose.pitch}}; };
    const auto speed = [&](size_t k) {
        if (k == 0 || k + 1 == keys.size()) return Values{{}, {}};
        const Values a = at(k - 1), b = at(k + 1);
        const float time = keys[k + 1].seconds - keys[k - 1].seconds;
        return Values{(b.position - a.position) / time, (b.angles - a.angles) / time};
    };
    const float time = keys[i].seconds - keys[i - 1].seconds, t = (seconds - keys[i - 1].seconds) / time;
    const float t2 = t * t, t3 = t2 * t;
    const float from = 2 * t3 - 3 * t2 + 1, to = 3 * t2 - 2 * t3, leaving = (t3 - 2 * t2 + t) * time, arriving = (t3 - t2) * time;
    const Values a = at(i - 1), b = at(i), out = speed(i - 1), in = speed(i);
    CameraPose pose = keys.front().pose;
    pose.position = from * a.position + to * b.position + leaving * out.position + arriving * in.position;
    const glm::vec2 angles = from * a.angles + to * b.angles + leaving * out.angles + arriving * in.angles;
    pose.yaw = angles.x;
    pose.pitch = glm::clamp(angles.y, -90.0f, 90.0f);
    return pose;
}
// book-end: flight

bool camera_path_cuts(const CameraPath& path, uint64_t frame)
{
    return path.kind == CameraPath::Kind::Cut && frame == path.frame;
}
