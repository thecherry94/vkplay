#include "scenes/space/workshop_shown.h"

#include "scenes/space/fight_shown.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

using glm::vec3;

// book-begin: workshop-looks
WorkshopLook workshop_look(int bay)
{
    switch (static_cast<Bay>(bay)) {
    case Bay::Laser: return {{-7.0f, 3.5f, -6.2f}, {-2.15f, 1.05f, -0.2f}, 34};
    case Bay::Gun: return {{-5.3f, -1.75f, -6.3f}, {0.0f, -1.2f, -2.75f}, 34};
    case Bay::Missiles: return {{-7.3f, -2.3f, -4.7f}, {-4.0f, -1.1f, 1.2f}, 34};
    case Bay::Engines: return {{-5.4f, 2.5f, 13.0f}, {-0.6f, 0.1f, 6.0f}, 40};
    case Bay::Shields: return {{4.4f, 5.0f, 5.6f}, {0, 0.5f, 1.4f}, 38};
    case Bay::Racks: return {{8.8f, -2.1f, -2.8f}, {3.9f, -1.0f, 1.7f}, 38};
    case Bay::Tank: return {{4.8f, 4.2f, -4.2f}, {0, 0.5f, 0.4f}, 38};
    case Bay::Hold: return {{-3.0f, -2.2f, 12.0f}, {0, -0.7f, 2.0f}, 44};
    case Bay::Practice: case Bay::kCount: break;
    }
    return {{8.6f, 3.0f, -13.0f}, {0, -0.3f, -0.4f}, 48};
}

const ShopSlot kShopSlots[8] = {{static_cast<int>(Bay::Laser), {{2.3f, 0.95f, 0.0f}, {-2.3f, 0.95f, 0.0f}}, 2}, {static_cast<int>(Bay::Gun), {{0, -1.10f, -2.4f}, {}}, 1}, {static_cast<int>(Bay::Missiles), {{3.9f, -0.95f, 1.2f}, {-3.9f, -0.95f, 1.2f}}, 2},
    {static_cast<int>(Bay::Engines), {{2.3f, 0.3f, 6.2f}, {-2.3f, 0.3f, 6.2f}}, 2}, {static_cast<int>(Bay::Shields), {{0, 1.0f, 2.4f}, {}}, 1}, {static_cast<int>(Bay::Racks), {{3.9f, -0.75f, 3.4f}, {-3.9f, -0.75f, 3.4f}}, 2},
    {static_cast<int>(Bay::Tank), {{0, 1.05f, -0.2f}, {}}, 1}, {static_cast<int>(Bay::Hold), {{0, -0.9f, 3.0f}, {}}, 1}};
WorkshopLook workshop_wants(const Workshop& w)
{
    if (room_of(w.bay) == ShopRoom::Fit && !w.inside) return {{8.6f, 1.3f, -16.0f}, {0.6f, -0.1f, -1.0f}, 58};
    return workshop_look(w.bay);
}
constexpr float kAside = 0.17f;      // of the height of the picture
void workshop_eye_step(WorkshopEye& eye, const Workshop& w, float dt)
{
    eye.clock += static_cast<double>(dt);
    const bool lowered = w.state == Workshop::State::There && w.since > kComesDown - 0.9;
    WorkshopLook look = lowered ? workshop_wants(w) : workshop_look(-1);
    if (room_of(w.bay) != ShopRoom::Home && lowered) {
        // The panel at the right is the wider one: the middle between them lies left of that of the picture, and what one buys must not be hidden.
        const vec3 ahead = look.to - look.from, right = glm::normalize(glm::cross(ahead, vec3(0, 1, 0)));
        look.fov *= 1.10f, look.to += right * (kAside * 2 * glm::length(ahead) * std::tan(glm::radians(look.fov / 2)));
    }
    const float turned = std::atan2(look.from.x, -look.from.z), away = std::hypot(look.from.x, look.from.z);
    const float round = turned - eye.turned, nearer = round - 6.2831853f * std::round(round / 6.2831853f);
    // Half of the way in a third of a second, and never with a jerk: it is a heavy arm that carries the eye.
    const float share = std::exchange(eye.fresh, false) ? 1.0f : 1 - std::exp(-2.3f * dt);
    eye.turned += (nearer * (share == 1 ? 1.0f : std::min(1.0f, share))), eye.away += (away - eye.away) * share, eye.high += (look.from.y - eye.high) * share;
    eye.to += (look.to - eye.to) * share, eye.fov += (look.fov - eye.fov) * share;
}
// book-end: workshop-looks
WorkshopLook workshop_eye(const WorkshopEye& e)
{
    const float breathes = 0.055f * static_cast<float>(std::sin(0.31 * e.clock)), a = e.turned + breathes;
    return {{std::sin(a) * e.away, e.high + 0.12f * static_cast<float>(std::sin(0.23 * e.clock + 1)), -std::cos(a) * e.away}, e.to, e.fov};
}

// The hall around the ship, with its lamps: those of tools/space/workshop.py, since what arrives or is a pattern is no lamp by itself.
void FightShown::workshop_shows(Stage& stage, const FightView& v, const glm::mat4& ship, std::vector<FreeLamp>& wanted)
{
    const bool there = v.workshop && (v.workshop->state == Workshop::State::There || v.workshop->state == Workshop::State::Rises);
    if (!there) {
        if (hall_) stage.remove(kWorkshopRun, hall_, true), hall_ = {};
        return;
    }
    // It stands still while the ship comes down in it.
    const float still = static_cast<float>(kBelow + workshop_place(*v.workshop, {0, 1, 0}).y);
    const glm::mat4 hall = glm::translate(ship, vec3(0, -kShopStands - still, 0));
    if (hall_) stage.move(kWorkshopRun, hall_, hall);
    else hall_ = stage.spawn(kWorkshopRun, stage.mesh("workshop"), hall, true);
    const auto at = [&](const vec3& p) { return vec3(hall * glm::vec4(p, 1)); };
    const vec3 white = {1, 0.94f, 0.85f}, cool = {0.78f, 0.90f, 1}, warm = {1, 0.72f, 0.44f};
    for (const float s : {-1.0f, 1.0f}) {
        for (int k = 0; k < 5; ++k) wanted.push_back({.place = at({s * 9.0f, 11.7f, -18.4f + 9.2f * static_cast<float>(k)}), .radius = 0.5f, .light = 95.0f * white});
        for (const float z : {-14.4f, 8.6f}) wanted.push_back({.place = at({s * 16.0f, 2.6f, z}), .radius = 0.12f, .light = 9.0f * white});     // over the benches
        wanted.push_back({.place = at({0, 9.3f, s * 21.2f}), .radius = 0.8f, .light = 34.0f * warm});                     // the room behind glass
        for (const float z : {-11.5f, 0.0f, 11.5f}) wanted.push_back({.place = at({s * 15.9f, 4.4f, z}), .radius = 0.15f, .light = 6.0f * cool});
    }
    // A work lamp that follows the eye, from over its shoulder: whatever he looks at is lit.
    const vec3 eye = vec3(v.eye - v.origin), looks = vec3(ship * glm::vec4(workshop_wants(*v.workshop).to, 1));
    const vec3 to = looks - eye, side = glm::normalize(glm::cross(to, vec3(ship * glm::vec4(0, 1, 0, 0))));
    wanted.push_back({.place = eye + 1.9f * side + vec3(ship * glm::vec4(0, 1.3f, 0, 0)), .radius = 0.25f, .light = (workshop_wants(*v.workshop).from.y < 0 ? 16.0f : 46.0f) * white});
    if (looks.y < eye.y + 1.2f && workshop_wants(*v.workshop).from.y < 0)            // under the ship it is dark. These stand close to what he looks at: from farther away as much light would make the air grey before it
        wanted.push_back({.place = looks - 0.35f * to - 1.3f * side - vec3(ship * glm::vec4(0, 0.9f, 0, 0)), .radius = 0.12f, .light = 15.0f * white}), wanted.push_back({.place = looks + 0.25f * to + 1.6f * side - vec3(ship * glm::vec4(0, 1.0f, 0, 0)), .radius = 0.12f, .light = 11.0f * cool});
    air_ = true, stage.air(at({0, 6.5f, 0}), 21, vec3(ship * glm::vec4(0, 0, 1, 0)), 22.6f, 0.0022f, 0.4f);
}
