#include "bodies.h"

#include <algorithm>

using glm::mat3, glm::mat4, glm::vec3;

// book-begin: on-child
JointPlaces on_child(const Person& adult, const Person& child, const JointPlaces& pose, uint32_t mistake)
{
    const float shorter = child.joints[0].bind[3].y / adult.joints[0].bind[3].y;
    // A joint as it is seen from the one it hangs on.
    const auto seen = [](const Person& p, const auto& at, size_t j) { const int above = p.joints[j].above; return above < 0 ? at(j) : glm::inverse(at(static_cast<size_t>(above))) * at(j); };
    const auto rest = [&](size_t j) { return adult.joints[j].bind; };
    const auto made = [&](size_t j) { return child.joints[j].bind; };
    const auto now_at = [&](size_t j) { return pose[j]; };
    JointPlaces out;
    for (size_t j = 0; j < pose.size(); ++j) {
        const mat4 now = seen(adult, now_at, j), was = seen(adult, rest, j), own = seen(child, made, j);
        const int above = child.joints[j].above;
        if (above < 0) {
            mat4 at = now;
            at[3] = glm::vec4(vec3(now[3]) * shorter, 1);
            out.push_back(at);
            continue;
        }
        // A face is one of its own: only what changes in it is taken over.
        const bool face = child.joints[static_cast<size_t>(above)].name.ends_with("Head");
        mat4 at = face ? mat4(mat3(now) * glm::transpose(mat3(was)) * mat3(own)) : mat4(mat3(now));
        at[3] = mistake == kBreakGrownUpBones ? now[3] : glm::vec4(vec3(own[3]) + (vec3(now[3]) - vec3(was[3])) * shorter, 1);
        out.push_back(out[static_cast<size_t>(above)] * at);
    }
    return out;
}
// book-end: on-child

float bend_soles(const Person& person, PersonPart& part, const std::vector<JointPlaces>& steps, float deepest, uint32_t mistake)
{
    constexpr float kSole = 0.05f;           // metres: whatever is higher than that is not under a foot
    float most = 0;
    for (size_t v = 0; v < part.mesh.vertices.size() && mistake != kBreakFlatSoles; ++v) {
        vec3& at = part.mesh.vertices[v].position;
        const std::string& on = person.joints[static_cast<size_t>(part.holds[v].joints[0])].name;
        if (at.y > kSole || (!on.ends_with("Foot") && !on.ends_with("Toe0"))) continue;
        const float was = at.y;
        for (int round = 0; round < 3; ++round) {      // where the foot is bent, up is not quite up
            float lowest = 0;
            for (const JointPlaces& step : steps) lowest = std::min(lowest, bent(person, step, part.holds[v], at).y);
            at.y += std::max(-deepest - lowest, 0.0f);
        }
        most = std::max(most, at.y - was);
    }
    return most;
}
