// Holograms on the displays: ships and things as lines of light with faint faces. A screen asks for a picture while it is being drawn and lays it down in the colour that it likes:
//
//     if (const HoloPicture p = facts.holo ? facts.holo->ship(kind, 0, turned) : HoloPicture{}) list.AddImage(p.id, from, to, {p.from.x, p.from.y}, {p.to.x, p.to.y}, colour);
#pragma once

#include "game/sim/world.h"

#include <glm/glm.hpp>
#include <imgui.h>

#include <cstdint>
#include <string_view>

struct HoloPicture { ImTextureID id = {}; glm::vec2 from = {0, 0}, to = {1, 1}; explicit operator bool() const { return id != ImTextureID{}; } };   // white; how much of the line, and a little of the faces, in alpha. Square
enum class HoloThing : uint8_t { Ship, Weapon, Ware, Place };
struct HoloSource {                                             // what the displays ask; the scene has one, tests and a frame without the card have another
    virtual ~HoloSource() = default;
    virtual HoloPicture ship(ShipKind kind, int which, const glm::mat3& turned) = 0;       // which: 0 his own, 1 the target; turned: the ship's own axes as the eye sees them (x right, y up, z towards it)
    virtual HoloPicture picture(HoloThing thing, std::string_view name) = 0;             // "lance", "plates", "Wren"; none: empty
};
