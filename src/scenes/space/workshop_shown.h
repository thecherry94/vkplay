// The hall of the workshop as one sees it: where its lamps hang, and an eye that goes from place to place on the ship.
#pragma once

#include "game/life/workshop.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

constexpr float shop_stands(ShipKind kind) { return kind == ShipKind::Harrier ? 5.1f : kind == ShipKind::Buzzard ? 5.0f : kind == ShipKind::Shrike || kind == ShipKind::Gyrfalcon ? 4.7f : 3.4f; }         // metres from the hall's floor to the middle of the ship that stands in it (tools/space/workshop.py)

// It looks from `from` to `to`, both in the ship's own frame, round its long axis: so it never comes through the ship on its way from one side to the other.
struct WorkshopEye {
    float turned = 0, away = 14, high = 3;  // radians from ahead towards the right, and metres
    glm::vec3 to = {};
    float fov = 45;
    double clock = 0;
    bool fresh = true;                      // begins where it wants to be
};
struct WorkshopLook {
    glm::vec3 from, to;
    float fov;
};
WorkshopLook workshop_look(int bay, ShipKind kind = ShipKind::Sparrow);        // what it wants; any other number: all of the ship
WorkshopLook workshop_wants(const Workshop& workshop);      // all of it as long as he chooses a part, and that part once he has gone into it
// Where the parts of his ship are, in its own frame, so that a line can lead from a name to its place: "so the player knows which weapon/hardpoint slot is where" (Philipp, 2026-12-30). The second one: at the other side.
struct ShopSlot { int bay; glm::vec3 at[2]; int many; };
const ShopSlot* shop_slots(ShipKind kind);              // kShopSlotsMany of them
constexpr int kShopSlotsMany = 8;
void workshop_eye_step(WorkshopEye& eye, const Workshop& workshop, float dt);
WorkshopLook workshop_eye(const WorkshopEye& eye);
