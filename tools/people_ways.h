// Where the people of a people.txt stand and walk, as lines on the ground: for whoever puts things into a street, and for the check that nothing stands in their way.
#pragma once

#include "base/people.h"
#include "base/platform.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <filesystem>
#include <string_view>
#include <vector>

struct PeopleWay {
    glm::vec2 from, to;                 // x and z; the same for somebody who stands
};
// False: the file is there and cannot be read as one.
inline bool ways_of_people(const std::filesystem::path& file, std::vector<PeopleWay>& ways)
{
    if (!std::filesystem::exists(file)) return true;
    std::vector<uint8_t> bytes;
    PeopleLines lines;
    uint32_t wrong = 0;
    if (!read_file(file, bytes) || !parse_people({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, lines, wrong)) return false;
    const auto flat = [](glm::vec3 p) { return glm::vec2(p.x, p.z); };
    for (const PersonLine& p : lines.people) {
        for (size_t i = 0; i < p.round.size(); ++i) ways.push_back({flat(p.round[i]), flat(p.round[(i + 1) % p.round.size()])});
        if (!p.round.empty()) continue;
        glm::vec2 at = flat(p.from);
        ways.push_back({at, at});
        for (const ActLine& act : p.acts) for (const glm::vec3& next : act.through) ways.push_back({at, flat(next)}), at = flat(next);
    }
    return true;
}
inline float distance_to(const PeopleWay& way, glm::vec2 p)
{
    const glm::vec2 along = way.to - way.from;
    const float length2 = glm::dot(along, along);
    return glm::distance(p, way.from + along * (length2 > 0 ? std::clamp(glm::dot(p - way.from, along) / length2, 0.0f, 1.0f) : 0.0f));
}
