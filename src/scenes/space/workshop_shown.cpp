#include "scenes/space/workshop_shown.h"

#include "game/journey.h"
#include "game/sim/hull.h"
#include "scenes/space/fight_shown.h"
#include "scenes/space/hud.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>

using glm::vec3;

// book-begin: workshop-looks
WorkshopLook workshop_look(int bay, ShipKind kind)
{
    if (kind == ShipKind::Shrike) {
        switch (static_cast<Bay>(bay)) {
        case Bay::Laser: return {{-10.8f, 5.6f, -11.0f}, {-4.0f, 1.7f, -4.3f}, 34};
        case Bay::Gun: return {{-3.4f, 0.9f, -17.2f}, {0.0f, -0.5f, -9.6f}, 40};
        case Bay::Missiles: return {{-10.4f, -3.5f, -9.6f}, {-4.2f, -1.6f, -4.0f}, 40};
        case Bay::Engines: return {{-9.6f, 3.4f, 18.4f}, {-2.8f, 0.0f, 10.6f}, 46};
        case Bay::Shields: return {{6.4f, 6.4f, 9.4f}, {0, 1.2f, 4.0f}, 42};
        case Bay::Racks: return {{10.6f, -3.4f, -9.8f}, {4.2f, -1.6f, -3.6f}, 42};
        case Bay::Tank: return {{7.4f, 5.6f, -6.4f}, {0, 1.8f, 0.4f}, 42};
        case Bay::Hold: return {{-6.0f, -3.4f, 14.5f}, {0, -1.6f, 3.6f}, 46};
        default: return {{12.6f, 4.6f, -16.6f}, {0, 0.0f, -1.0f}, 56};
        }
    }
    if (kind == ShipKind::Gyrfalcon) {
        switch (static_cast<Bay>(bay)) {
        case Bay::Laser: return {{-9.2f, 5.8f, -5.6f}, {-2.8f, 1.8f, 0.5f}, 34};
        case Bay::Gun: return {{-8.6f, -3.6f, -8.8f}, {-2.6f, -2.0f, -2.2f}, 40};
        case Bay::Missiles: return {{-6.8f, -3.7f, -5.2f}, {0.0f, -2.0f, 1.8f}, 40};
        case Bay::Engines: return {{-8.0f, 3.2f, 20.6f}, {-1.6f, 0.2f, 13.6f}, 44};
        case Bay::Shields: return {{6.0f, 6.0f, 7.6f}, {0, 1.6f, 2.2f}, 42};
        case Bay::Racks: return {{6.8f, -3.7f, -4.8f}, {0.0f, -2.0f, 2.2f}, 42};
        case Bay::Tank: return {{6.6f, 5.8f, -9.0f}, {0, 2.0f, -2.6f}, 42};
        case Bay::Hold: return {{-6.2f, -3.4f, 15.0f}, {0, -1.4f, 6.0f}, 46};
        default: return {{13.4f, 4.8f, -17.4f}, {0, 0.0f, -0.6f}, 60};
        }
    }
    if (kind == ShipKind::Buzzard) {
        switch (static_cast<Bay>(bay)) {
        case Bay::Laser: return {{-15.4f, 6.6f, -5.4f}, {-9.9f, 2.4f, 2.8f}, 38};
        case Bay::Gun: return {{9.6f, 8.0f, -10.8f}, {3.0f, 4.2f, -3.0f}, 40};
        case Bay::Missiles: return {{-14.6f, -3.4f, -0.4f}, {-9.9f, -1.0f, 6.2f}, 42};
        case Bay::Engines: return {{-14.6f, 3.6f, 19.8f}, {-6.6f, 0.2f, 11.6f}, 50};
        case Bay::Shields: return {{5.2f, 7.6f, 12.6f}, {0, 2.4f, 5.0f}, 42};
        case Bay::Racks: return {{14.8f, -3.2f, 0.4f}, {9.9f, -1.0f, 6.8f}, 42};
        case Bay::Tank: return {{4.6f, 8.4f, -6.4f}, {-2.6f, 3.2f, 0.8f}, 42};
        case Bay::Hold: return {{-5.6f, -3.9f, 16.0f}, {0, -2.2f, 5.0f}, 46};
        default: return {{13.4f, 5.4f, -17.6f}, {0, 0.4f, -0.4f}, 60};
        }
    }
    if (kind == ShipKind::Harrier) {
        switch (static_cast<Bay>(bay)) {
        case Bay::Laser: return {{-11.6f, 5.4f, -14.0f}, {-5.1f, 1.5f, -6.6f}, 38};
        case Bay::Gun: return {{6.6f, -4.1f, -15.0f}, {0.0f, -2.9f, -7.6f}, 42};
        case Bay::Missiles: return {{-8.8f, -4.5f, 1.2f}, {-6.9f, -3.6f, 6.8f}, 44};
        case Bay::Engines: return {{-13.6f, 2.6f, 20.4f}, {-5.4f, -1.0f, 12.0f}, 48};
        case Bay::Shields: return {{5.6f, 7.4f, 14.4f}, {0, 1.8f, 7.0f}, 42};
        case Bay::Racks: return {{8.8f, -4.5f, 1.4f}, {6.9f, -3.6f, 7.0f}, 44};
        case Bay::Tank: return {{7.6f, 7.4f, -7.2f}, {0, 2.8f, 0.2f}, 42};
        case Bay::Hold: return {{-5.4f, -3.9f, 15.4f}, {0, -1.9f, 4.6f}, 46};
        default: return {{13.2f, 4.9f, -17.6f}, {0, 0.1f, -0.6f}, 60};
        }
    }
    if (is_gnat(kind)) {
        switch (static_cast<Bay>(bay)) {
        case Bay::Laser: return {{-5.4f, 2.9f, -4.8f}, {-1.9f, 0.7f, -0.8f}, 34};
        case Bay::Gun: return {{5.2f, 2.6f, -4.8f}, {1.7f, 0.3f, -0.9f}, 34};
        case Bay::Engines: return {{-4.4f, 2.0f, 8.2f}, {-0.9f, 0.1f, 2.6f}, 40};
        case Bay::Shields: return {{-3.4f, 4.0f, 3.4f}, {-0.9f, 0.9f, 0.2f}, 40};
        case Bay::Tank: return {{3.2f, 3.4f, 4.4f}, {0.8f, 0.2f, 1.2f}, 40};
        case Bay::Hold: return {{2.6f, 1.0f, 7.4f}, {0.5f, 0.0f, 2.0f}, 40};
        default: return {{6.2f, 2.9f, -8.2f}, {0, 0.0f, -0.3f}, 46};
        }
    }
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

namespace {
const ShopSlot kSlots[kShopSlotsMany] = {{static_cast<int>(Bay::Laser), {{2.3f, 0.95f, 0.0f}, {-2.3f, 0.95f, 0.0f}}, 2}, {static_cast<int>(Bay::Gun), {{0, -1.10f, -2.4f}, {}}, 1}, {static_cast<int>(Bay::Missiles), {{3.9f, -0.95f, 1.2f}, {-3.9f, -0.95f, 1.2f}}, 2},
    {static_cast<int>(Bay::Engines), {{2.3f, 0.3f, 6.2f}, {-2.3f, 0.3f, 6.2f}}, 2}, {static_cast<int>(Bay::Shields), {{0, 1.0f, 2.4f}, {}}, 1}, {static_cast<int>(Bay::Racks), {{3.9f, -0.75f, 3.4f}, {-3.9f, -0.75f, 3.4f}}, 2},
    {static_cast<int>(Bay::Tank), {{0, 1.05f, -0.2f}, {}}, 1}, {static_cast<int>(Bay::Hold), {{0, -0.9f, 3.0f}, {}}, 1}};
const ShopSlot kHarrierSlots[kShopSlotsMany] = {{static_cast<int>(Bay::Laser), {{5.05f, 1.15f, -6.0f}, {-5.05f, 1.15f, -6.0f}}, 2}, {static_cast<int>(Bay::Gun), {{0, -2.7f, -7.6f}, {}}, 1}, {static_cast<int>(Bay::Missiles), {{6.85f, -3.2f, 6.6f}, {-6.85f, -3.2f, 6.6f}}, 2},
    {static_cast<int>(Bay::Engines), {{7.5f, -1.2f, 13.4f}, {-7.5f, -1.2f, 13.4f}}, 2}, {static_cast<int>(Bay::Shields), {{0, 2.3f, 7.0f}, {}}, 1}, {static_cast<int>(Bay::Racks), {{6.85f, -3.2f, 8.6f}, {-6.85f, -3.2f, 8.6f}}, 2},
    {static_cast<int>(Bay::Tank), {{0, 3.6f, 0.0f}, {}}, 1}, {static_cast<int>(Bay::Hold), {{0, -2.1f, 4.0f}, {}}, 1}};
const ShopSlot kShrikeSlots[kShopSlotsMany] = {{static_cast<int>(Bay::Laser), {{4.0f, 1.6f, -4.3f}, {-4.0f, 1.6f, -4.3f}}, 2}, {static_cast<int>(Bay::Gun), {{0, -0.6f, -9.4f}, {}}, 1}, {static_cast<int>(Bay::Missiles), {{4.15f, -1.7f, -4.6f}, {-4.15f, -1.7f, -4.6f}}, 2},
    {static_cast<int>(Bay::Engines), {{4.35f, 0.2f, 12.2f}, {-4.35f, 0.2f, 12.2f}}, 2}, {static_cast<int>(Bay::Shields), {{0, 1.3f, 5.6f}, {}}, 1}, {static_cast<int>(Bay::Racks), {{4.15f, -1.8f, -3.0f}, {-4.15f, -1.8f, -3.0f}}, 2},
    {static_cast<int>(Bay::Tank), {{0, 2.6f, 0.2f}, {}}, 1}, {static_cast<int>(Bay::Hold), {{0, -2.0f, 3.6f}, {}}, 1}};
const ShopSlot kGyrfalconSlots[kShopSlotsMany] = {{static_cast<int>(Bay::Laser), {{2.76f, 1.7f, 0.5f}, {-2.76f, 1.7f, 0.5f}}, 2}, {static_cast<int>(Bay::Gun), {{3.05f, -1.9f, -2.0f}, {-3.05f, -1.9f, -2.0f}}, 2}, {static_cast<int>(Bay::Missiles), {{0, -1.9f, 1.6f}, {}}, 1},
    {static_cast<int>(Bay::Engines), {{2.0f, 0.2f, 15.2f}, {-2.0f, 0.2f, 15.2f}}, 2}, {static_cast<int>(Bay::Shields), {{0, 2.6f, 3.0f}, {}}, 1}, {static_cast<int>(Bay::Racks), {{0, -1.9f, 3.4f}, {}}, 1},
    {static_cast<int>(Bay::Tank), {{0, 2.7f, -3.0f}, {}}, 1}, {static_cast<int>(Bay::Hold), {{0, -1.6f, 7.0f}, {}}, 1}};
const ShopSlot kBuzzardSlots[kShopSlotsMany] = {{static_cast<int>(Bay::Laser), {{9.96f, 2.05f, 3.6f}, {-9.96f, 2.05f, 3.6f}}, 2}, {static_cast<int>(Bay::Gun), {{3.06f, 4.0f, -2.6f}, {}}, 1}, {static_cast<int>(Bay::Missiles), {{9.96f, -1.15f, 5.4f}, {-9.96f, -1.15f, 5.4f}}, 2},
    {static_cast<int>(Bay::Engines), {{9.96f, 0.5f, 12.6f}, {-9.96f, 0.5f, 12.6f}}, 2}, {static_cast<int>(Bay::Shields), {{0, 3.3f, 6.4f}, {}}, 1}, {static_cast<int>(Bay::Racks), {{9.96f, -1.15f, 7.6f}, {-9.96f, -1.15f, 7.6f}}, 2},
    {static_cast<int>(Bay::Tank), {{-3.3f, 4.0f, 1.0f}, {}}, 1}, {static_cast<int>(Bay::Hold), {{0, -2.7f, 4.6f}, {}}, 1}};
// No hatch for missiles and no racks: those two are never asked for (has_bay).
const ShopSlot kGnatSlots[kShopSlotsMany] = {{static_cast<int>(Bay::Laser), {{-2.02f, 0.88f, -0.42f}, {}}, 1}, {static_cast<int>(Bay::Gun), {{1.80f, 0.35f, -0.29f}, {}}, 1}, {static_cast<int>(Bay::Missiles), {{}, {}}, 1},
    {static_cast<int>(Bay::Engines), {{-1.08f, 0.9f, 2.9f}, {}}, 1}, {static_cast<int>(Bay::Shields), {{-1.0f, 1.15f, -0.9f}, {}}, 1}, {static_cast<int>(Bay::Racks), {{}, {}}, 1},
    {static_cast<int>(Bay::Tank), {{0.84f, 0.45f, 1.3f}, {}}, 1}, {static_cast<int>(Bay::Hold), {{0.60f, 0.1f, 2.3f}, {}}, 1}};
}
const ShopSlot* shop_slots(ShipKind kind) { return kind == ShipKind::Harrier ? kHarrierSlots : kind == ShipKind::Shrike ? kShrikeSlots : kind == ShipKind::Gyrfalcon ? kGyrfalconSlots : kind == ShipKind::Buzzard ? kBuzzardSlots : is_gnat(kind) ? kGnatSlots : kSlots; }
// How much of a place on the hull one sees from `eye`: 1, and less the more of the ship lies before it. Softly, since the eye moves. What a place itself is sunk into does not count.
static float seen_from(const HullShape& hull, const vec3& place, const vec3& eye)
{
    constexpr float kStep_ = 0.3f, kSunk = 1.5f, kFar = 16;
    const float all = glm::distance(place, eye);
    const vec3 way = (eye - place) / std::max(all, 1e-3f);
    float inside = 0;
    for (float s = kSunk; s < std::min(all, kFar); s += kStep_) if (hull_distance(hull, glm::dvec3(place + s * way)) < -0.1) inside += kStep_;
    return 1 - glm::smoothstep(0.3f, 1.8f, inside);
}
HudFacts::Shop shop_facts(const Journey& j, const glm::mat4& view_proj)
{
    const Workshop& w = j.workshop;
    HudFacts::Shop s;
    s.dark = j.docking.state == Docking::State::Docked ? workshop_dark(w) : 0.0f, s.on = in_workshop(w) || s.dark > 0;
    if (!in_workshop(w)) return s;
    s.ready = w.state == Workshop::State::There && w.since > kComesDown - 0.6, s.inside = w.inside, s.card = w.card, s.bay = w.bay, s.offer = w.offer;
    s.where = j.traffic.life->posts[j.docking.post].name, s.seen = workshop_seen(j), s.says = w.said > 0 ? w.says : s.seen.warns, s.good = w.said > 0 && w.good;
    if (room_of(w.bay) != ShopRoom::Fit) return s;
    s.view_proj = view_proj;
    // The eye is where x, y and w of the picture are all 0.
    const glm::mat4 rows = glm::transpose(view_proj);
    const vec3 eye = glm::inverse(glm::transpose(glm::mat3(vec3(rows[0]), vec3(rows[1]), vec3(rows[3])))) * -vec3(rows[0].w, rows[1].w, rows[3].w);
    const auto& hull = j.fight.tuning.hulls.of[static_cast<size_t>(w.ship)];
    for (const ShopSlot& slot : std::span(shop_slots(w.ship), kShopSlotsMany)) {
        if (!has_bay(j.purse, slot.bay)) continue;
        HudFacts::Shop::Mark& mark = s.marks.emplace_back(HudFacts::Shop::Mark{slot.bay, slot.many, {slot.at[0], slot.at[1]}});
        for (int i = 0; i < slot.many && hull; ++i) mark.seen[i] = seen_from(*hull, slot.at[i], eye);
    }
    return s;
}
WorkshopLook workshop_wants(const Workshop& w)
{
    if (room_of(w.bay) == ShopRoom::Fit && !w.inside) return w.ship == ShipKind::Harrier || w.ship == ShipKind::Shrike || w.ship == ShipKind::Gyrfalcon || w.ship == ShipKind::Buzzard ? WorkshopLook{{7.8f, 3.0f, -20.0f}, {2.6f, 0.2f, -1.0f}, 64} : is_gnat(w.ship) ? WorkshopLook{{4.6f, 1.6f, -8.6f}, {0.4f, 0.0f, -0.5f}, 52} : WorkshopLook{{8.6f, 1.3f, -16.0f}, {0.6f, -0.1f, -1.0f}, 58};
    return workshop_look(w.bay, w.ship);
}
constexpr float kAside = 0.17f;      // of the height of the picture
void workshop_eye_step(WorkshopEye& eye, const Workshop& w, float dt)
{
    eye.clock += static_cast<double>(dt);
    const bool lowered = w.state == Workshop::State::There && w.since > kComesDown - 0.9;
    WorkshopLook look = lowered ? workshop_wants(w) : workshop_look(-1, w.ship);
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
        if (hall_) stage.remove(kWorkshopRun, hall_, true), stage.remove(kMounts6Run, arms_, true), hall_ = arms_ = {};
        return;
    }
    // It stands still while the ship comes down in it.
    const float still = static_cast<float>(kBelow + workshop_place(*v.workshop, {0, 1, 0}).y);
    const glm::mat4 hall = glm::translate(ship, vec3(0, -shop_stands(v.workshop->ship) - still, 0));
    if (hall_) stage.move(kWorkshopRun, hall_, hall);
    else hall_ = stage.spawn(kWorkshopRun, stage.mesh("workshop"), hall, true);
    const bool wide = v.workshop->ship == ShipKind::Harrier || v.workshop->ship == ShipKind::Shrike || v.workshop->ship == ShipKind::Gyrfalcon || v.workshop->ship == ShipKind::Buzzard;
    if (arms_ && std::exchange(arms_wide_, wide) != wide) stage.remove(kMounts6Run, arms_, true), arms_ = {};
    if (arms_) stage.move(kMounts6Run, arms_, hall);
    else arms_ = stage.spawn(kMounts6Run, stage.mesh(wide ? "workshop_arms_wide" : "workshop_arms"), hall, true), arms_wide_ = wide;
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
    wanted.push_back({.place = eye + 1.9f * side + vec3(ship * glm::vec4(0, 1.3f, 0, 0)), .radius = 0.25f, .light = (workshop_wants(*v.workshop).from.y < 0 ? v.workshop->ship == ShipKind::Gyrfalcon || v.workshop->ship == ShipKind::Harrier ? 44.0f : 16.0f : v.workshop->ship == ShipKind::Gyrfalcon ? 13.0f : 46.0f) * white});
    if (looks.y < eye.y + 1.2f && workshop_wants(*v.workshop).from.y < 0)            // under the ship it is dark. These stand close to what he looks at: from farther away as much light would make the air grey before it
        wanted.push_back({.place = looks - 0.35f * to - 1.3f * side - vec3(ship * glm::vec4(0, 0.9f, 0, 0)), .radius = 0.12f, .light = 15.0f * white}), wanted.push_back({.place = looks + 0.25f * to + 1.6f * side - vec3(ship * glm::vec4(0, 1.0f, 0, 0)), .radius = 0.12f, .light = 11.0f * cool});
    air_ = true, stage.air(at({0, 6.5f, 0}), 21, vec3(ship * glm::vec4(0, 0, 1, 0)), 22.6f, 0.0022f, 0.4f);
}
