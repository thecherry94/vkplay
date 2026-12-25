#include "base/unwatched.h"

#include <algorithm>

// book-begin: could-notice
bool could_notice(const Onlooker& who, glm::vec3 min, glm::vec3 max, int mistake)
{
    if (glm::distance(who.place, glm::clamp(who.place, min, max)) < kNoticedWithin) return true;
    // Everything may be a little further on in the picture before: a hand's breadth all around.
    min -= 0.1f, max += 0.1f;
    const float tall = max.y - min.y;
    // The shadow, down to the ground they stand on. With the sun on the horizon it has no end; a hundred metres will do.
    const glm::vec3 falls = who.to_sun.y > 0 && mistake != kBreakShadowsForgotten ? -who.to_sun * std::min(tall / who.to_sun.y, 100.0f) : glm::vec3(0);
    // In a puddle they stand on their heads.
    if (mistake != kBreakPuddlesForgotten) min.y -= tall;
    return frustum_sees_box(who.view, glm::min(min, min + falls), glm::max(max, max + falls));
}
// book-end: could-notice

// book-begin: leave-unwatched
void leave_unwatched(MovingScene& scene, const std::vector<ModelDraw>& draws, const Onlooker* who, int mistake)
{
    for (size_t i = 0; i < scene.bending.size(); ++i) {
        const MovingObject& object = scene.objects[scene.first_bent + i];
        BendBox now = {glm::vec3(1e30f), glm::vec3(-1e30f)};
        for (uint32_t k = object.first; k < object.first + object.count; ++k) {
            const ModelDraw& draw = draws[scene.parts[k].draw];
            now = {glm::min(now.min, draw.min), glm::max(now.max, draw.max)};
        }
        // Two places: where the body should be, and where it was left standing.
        const bool noticed = !who || could_notice(*who, now.min, now.max, mistake) ||
                             (mistake != kBreakStatuesSeen && could_notice(*who, scene.lies[i].min, scene.lies[i].max, mistake));
        Bending& bending = scene.bending[i];
        if (mistake == kBreakNobodyWakes && bending == Bending::Stays) continue;
        bending = !noticed ? Bending::Stays : bending == Bending::Stays ? Bending::Wakes : Bending::Follows;
        if (noticed) scene.lies[i] = now;
    }
}
// book-end: leave-unwatched

std::vector<SkinJob> jobs_now(const MovingScene& scene, const std::vector<SkinJob>& all, uint32_t mistake)
{
    if (scene.bending.empty()) return all;
    std::vector<SkinJob> jobs;
    for (size_t i = 0; i < scene.bending.size(); ++i) {
        if (scene.bending[i] == Bending::Stays) continue;
        const MovingObject& object = scene.objects[scene.first_bent + i];
        for (uint32_t k = object.first; k < object.first + object.count; ++k) {
            jobs.push_back(all[k - scene.first_deformed]);
            if (scene.bending[i] == Bending::Wakes && mistake != kBreakWokenJump) jobs.back().first_before = static_cast<uint32_t>(scene.joints.size()) + jobs.back().first_joint;
        }
    }
    return jobs;
}
