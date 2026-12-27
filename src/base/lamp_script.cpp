#include "base/lamp_script.h"

#include "base/log.h"
#include "base/platform.h"
#include "base/text_lines.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <string>
#include <utility>

namespace {

glm::vec3 towards(float yaw, float pitch)
{
    const float y = glm::radians(yaw), p = glm::radians(pitch);
    return {-std::sin(y) * std::cos(p), std::sin(p), -std::cos(y) * std::cos(p)};
}

bool read_line(std::string_view rest, LampScript& out, size_t& moments)
{
    const std::string_view first = next_word(rest);
    if (first.empty()) return true;
    uint32_t number = 0;
    const auto [end, error] = std::from_chars(first.data(), first.data() + first.size(), number);
    if (error != std::errc() || end != first.data() + first.size()) return false;
    LampScript::Lamp& lamp = out.lamps[number];

    std::string_view after = rest;
    const bool held = next_word(after) == "held";
    if (!lamp.moments.empty() && (held || lamp.held)) return false;     // a hand has one lamp of a number, and none that is elsewhere, too
    lamp.held = held;
    std::array<float, 12> v = {};
    size_t count = 0;
    std::span<float> all = v;
    if (!next_numbers(held ? after : rest, 1e6f, held ? all.subspan(1) : all, count)) return false;
    if (!held) --count;                                                  // the seconds
    if (count != 9 && count != 11) return false;
    LampScript::Moment m = {.seconds = v[0], .lamp = {.place = {v[1], v[2], v[3]}, .radius = v[9], .light = {v[6], v[7], v[8]}, .cone = v[10], .edge = v[11]}, .yaw = v[4], .pitch = v[5]};
    if (!free_lamp_problem(m.lamp).empty() || ++moments > kMostLampMoments) return false;
    if (!lamp.moments.empty() && !(m.seconds > lamp.moments.back().seconds)) return false;
    // From one to the next a lamp never becomes one through a cone: there is nothing between the two.
    if (!lamp.moments.empty() && (lamp.moments.back().lamp.cone > 0) != (m.lamp.cone > 0)) return false;
    lamp.moments.push_back(m);
    return true;
}

}   // namespace

bool parse_lamp_script(std::string_view text, LampScript& out, uint32_t& line)
{
    LampScript read;
    size_t moments = 0;
    if (!each_line(text, line, [&](std::string_view rest) { return read_line(rest, read, moments); })) return false;
    out = std::move(read);
    return true;
}

FreeLamp torch_in_hand(const glm::mat4& view, float light)
{
    // In the right hand, a forearm before the eye; its middle meets that of the picture some six metres ahead.
    const glm::vec3 hand(0.2f, -0.28f, -0.25f), aim(0.0f, 0.0f, -6.0f);
    const glm::mat4 world = glm::inverse(view);
    return {.place = glm::vec3(world * glm::vec4(hand, 1)), .radius = 0.02f, .light = light * glm::vec3(1.0f, 0.93f, 0.82f), .ahead = glm::mat3(world) * glm::normalize(aim - hand), .cone = 32, .edge = 3};
}

bool read_lamp_script(const std::filesystem::path& file, LampScript& out)
{
    std::vector<uint8_t> bytes;
    if (!read_file(file, bytes)) {
        log_error("cannot read '{}'", path_text(file));
        return false;
    }
    uint32_t line = 0;
    if (!parse_lamp_script(std::string(bytes.begin(), bytes.end()), out, line)) {
        log_error("line {} of '{}' is not `number seconds x y z yaw pitch r g b radius [cone edge]` or the same with `held` for the seconds, comes before the one above it, or is no lamp", line, path_text(file));
        return false;
    }
    log_info("{} lamps that come and go", out.lamps.size());
    return true;
}

void lamp_script_play(LampScript& script, double seconds, const glm::mat4& view, FreeLamps& lamps)
{
    const glm::mat4 world = glm::inverse(view);
    for (const auto& [number, its] : script.lamps) {
        Handle& handle = script.there[number];
        if (its.moments.empty() || (!its.held && (seconds < its.moments.front().seconds || seconds > its.moments.back().seconds))) {
            lamp_remove(lamps, handle);
            handle = {};
            continue;
        }
        LampScript::Moment now = its.moments.front();
        if (!its.held) {
            const auto after = std::upper_bound(its.moments.begin(), its.moments.end(), seconds, [](double t, const LampScript::Moment& m) { return t < m.seconds; });
            now = *(after - 1);
            if (after != its.moments.end()) {
                const LampScript::Moment& b = *after;
                const float t = static_cast<float>((seconds - now.seconds) / (b.seconds - now.seconds));
                const auto mixed = [&](auto from, auto to) { return from + t * (to - from); };
                now.lamp = {.place = mixed(now.lamp.place, b.lamp.place), .radius = mixed(now.lamp.radius, b.lamp.radius), .light = mixed(now.lamp.light, b.lamp.light),
                            .cone = mixed(now.lamp.cone, b.lamp.cone), .edge = mixed(now.lamp.edge, b.lamp.edge)};
                now.yaw = mixed(now.yaw, b.yaw);
                now.pitch = mixed(now.pitch, b.pitch);
            }
        }
        now.lamp.ahead = towards(now.yaw, now.pitch);
        if (its.held) {
            now.lamp.place = glm::vec3(world * glm::vec4(now.lamp.place, 1));
            now.lamp.ahead = glm::mat3(world) * now.lamp.ahead;
        }
        if (!lamp_change(lamps, handle, now.lamp)) handle = lamp_add(lamps, now.lamp);
    }
}
