#include "base/animation.h"

#include "base/people.h"

#include <algorithm>
#include <span>
#include <cmath>
#include <format>

namespace {

constexpr float kMaxNumber = 1e9f;    // as the loader's limit for coordinates

bool sensible(const glm::vec4& v)     // NaN is not
{
    return std::abs(v.x) <= kMaxNumber && std::abs(v.y) <= kMaxNumber && std::abs(v.z) <= kMaxNumber && std::abs(v.w) <= kMaxNumber;
}

// book-begin: slerp
// From one rotation to another at an even speed, the shorter way round. A
// rotation has two quaternions, q and -q; if the two given lie on opposite
// sides, one is swapped for its twin.
glm::vec4 turn_between(glm::vec4 a, glm::vec4 b, float share)
{
    float cosine = glm::dot(a, b);
    if (cosine < 0.0f) {
        b = -b;
        cosine = -cosine;
    }
    // Nearly the same: a straight line is as good, and the sine below is
    // nearly zero.
    if (cosine > 0.9995f) return glm::normalize(glm::mix(a, b, share));
    const float angle = std::acos(cosine);
    return (a * std::sin((1.0f - share) * angle) + b * std::sin(share * angle)) / std::sin(angle);
}
// book-end: slerp

float clip_time(double time, float length)
{
    if (!(length > 0.0f) || !std::isfinite(time)) return 0.0f;
    const double left = std::fmod(time, static_cast<double>(length));
    return static_cast<float>(left < 0.0 ? left + length : left);
}

}   // namespace

// book-begin: animation-problem
// A small file can name the same million keys in thousands of channels. So each
// number is looked at once, and what is wrong is counted up to every place;
// for a channel, two of these counts tell whether anything lies between them.
std::string animation_problem(const AnimationData& data)
{
    const auto count_up = [](size_t size, size_t step, const auto& is_wrong) {
        std::vector<uint32_t> before(size + step);
        for (size_t i = 0; i < size; ++i) before[i + step] = before[i] + (is_wrong(i) ? 1 : 0);
        return before;
    };
    const std::vector<float>& t = data.times;
    const std::vector<uint32_t> odd_times = count_up(t.size(), 1, [&](size_t i) { return !(std::abs(t[i]) <= kMaxNumber); });
    const std::vector<uint32_t> steps_back = count_up(t.size(), 1, [&](size_t i) { return i > 0 && !(t[i - 1] <= t[i]); });
    const std::vector<uint32_t> odd_values = count_up(data.values.size(), 1, [&](size_t i) { return !sensible(data.values[i]); });
    // Of a cubic spline every third number is a rotation; between them are slopes.
    const auto no_direction = [&](size_t i) { return !(glm::length(data.values[i]) > 1e-3f); };
    const std::vector<uint32_t> still = count_up(data.values.size(), 1, no_direction), still_of_three = count_up(data.values.size(), 3, no_direction);

    for (const AnimationClip& clip : data.clips) {
        if (!(clip.length >= 0.0f && clip.length <= kMaxNumber)) return "an animation has an impossible length";
        for (const AnimationChannel& c : clip.channels) {
            if (c.pose >= data.rest.size()) return "an animation moves a node that does not exist";
            const uint64_t per_key = c.step == KeyStep::Cubic ? 3 : 1;
            if (c.key_count == 0 || uint64_t{c.first_key} + c.key_count > data.times.size() ||
                uint64_t{c.first_value} + per_key * c.key_count > data.values.size()) {
                return "an animation refers to keys that do not exist";
            }
            const size_t first = c.first_key, end = first + c.key_count, value = c.first_value, value_end = value + per_key * c.key_count;
            if (odd_times[end] != odd_times[first] || steps_back[end] != steps_back[first + 1]) return "an animation's keys are not in the order of time";
            if (odd_values[value_end] != odd_values[value]) return "an animation has an impossible value (infinite, undefined or huge)";
            if (c.target != KeyTarget::Rotation) continue;
            const bool turns = per_key == 1 ? still[value_end] == still[value] : still_of_three[value_end + 1] == still_of_three[value + 1];
            if (!turns) return "an animation has a rotation with no direction";
        }
    }
    for (size_t i = 0; i < data.nodes.size(); ++i) {
        const MovingNode& node = data.nodes[i];
        if (node.pose != kNoNode && node.pose >= data.rest.size()) return "a moving object refers to a node that does not exist";
        if (node.parent != kNoNode && node.parent >= i) return "a moving object stands before its parent";
        for (int c = 0; c < 4; ++c) {
            if (!sensible(node.fixed[c])) return "a moving object has an impossible place";
        }
    }
    for (const NodePose& pose : data.rest) {
        const glm::vec4 r(pose.rotation.x, pose.rotation.y, pose.rotation.z, pose.rotation.w);
        if (!sensible(glm::vec4(pose.translation, 0)) || !sensible(glm::vec4(pose.scale, 0)) || !sensible(r)) return "a moving object has an impossible place";
    }
    return {};
}
// book-end: animation-problem

// book-begin: animation-value
glm::vec4 animation_value(const AnimationData& data, const AnimationChannel& c, float time)
{
    const float* times = data.times.data() + c.first_key;
    const glm::vec4* values = data.values.data() + c.first_value;
    const bool cubic = c.step == KeyStep::Cubic, rotation = c.target == KeyTarget::Rotation;
    const auto value = [&](size_t key) { return values[cubic ? 3 * key + 1 : key]; };

    // The first key that is still to come; so of several at one moment the
    // last counts, and the two around `time` never lie at the same moment.
    const size_t next = static_cast<size_t>(std::upper_bound(times, times + c.key_count, time) - times);
    if (next == 0 || std::isnan(time)) return value(0);
    if (next == c.key_count || c.step == KeyStep::Step) return value(next - 1);

    const float duration = times[next] - times[next - 1];
    const float s = (time - times[next - 1]) / duration;
    if (c.step == KeyStep::Linear) {
        return rotation ? turn_between(value(next - 1), value(next), s) : glm::mix(value(next - 1), value(next), s);
    }
    // Cubic: the only curve of third degree with these two values and slopes.
    const glm::vec4 slope_out = values[3 * (next - 1) + 2] * duration, slope_in = values[3 * next] * duration;
    const float s2 = s * s, s3 = s2 * s;
    const glm::vec4 v = (2 * s3 - 3 * s2 + 1) * value(next - 1) + (s3 - 2 * s2 + s) * slope_out +
                        (3 * s2 - 2 * s3) * value(next) + (s3 - s2) * slope_in;
    if (!rotation) return v;
    const float length = glm::length(v);
    return length > 1e-6f ? v / length : value(next - 1);
}
// book-end: animation-value

glm::mat4 pose_matrix(const NodePose& pose)
{
    glm::mat4 m = glm::mat4_cast(pose.rotation);
    for (int axis = 0; axis < 3; ++axis) m[axis] *= pose.scale[axis];
    m[3] = glm::vec4(pose.translation, 1.0f);
    return m;
}

// book-begin: animation-worlds
void animation_worlds(const AnimationData& data, double time, std::vector<NodePose>& poses, std::vector<glm::mat4>& worlds, const std::vector<Going>* goings)
{
    poses = data.rest;
    for (const AnimationClip& clip : data.clips) {
        const float t = clip_time(time, clip.length);
        for (const AnimationChannel& channel : clip.channels) {
            const glm::vec4 v = animation_value(data, channel, t);
            NodePose& pose = poses[channel.pose];
            switch (channel.target) {
            case KeyTarget::Translation: pose.translation = v; break;
            case KeyTarget::Rotation: pose.rotation = glm::quat(v.w, v.x, v.y, v.z); break;
            case KeyTarget::Scale: pose.scale = v; break;
            }
        }
    }
    if (data.people) people_poses(*data.people, data.nodes, time, poses, goings ? std::span<const Going>(*goings) : std::span<const Going>());
    worlds.resize(data.nodes.size());
    for (size_t i = 0; i < data.nodes.size(); ++i) {     // parents come first
        const MovingNode& node = data.nodes[i];
        worlds[i] = node.parent == kNoNode ? node.fixed : worlds[node.parent] * node.fixed;
        if (node.pose != kNoNode) worlds[i] = worlds[i] * pose_matrix(poses[node.pose]);
    }
}
// book-end: animation-worlds
