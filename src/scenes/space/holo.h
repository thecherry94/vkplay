// Things as lines of light, for the displays (docs/superpowers/specs/2027-01-01-three-looks-design.md).
#pragma once

#include "game/sim/world.h"

#include <imgui.h>

#include <glm/glm.hpp>

#include <string_view>

struct HoloPicture {                    // white; how much of the line, and a little of the faces, in alpha. Square
    ImTextureID id = {};
    glm::vec2 from = {0, 0}, to = {1, 1};
    explicit operator bool() const { return id != ImTextureID{}; }
};
enum class HoloThing : uint8_t { Ship, Weapon, Ware, Place };

struct HoloSource {                     // what the displays ask; the scene has one, tests and a frame without the card have another
    virtual ~HoloSource() = default;
    virtual HoloPicture ship(ShipKind kind, int which, const glm::mat3& turned) = 0;       // which: 0 his own, 1 the target; turned: the ship's own axes as the eye sees them (x right, y up, z towards it)
    virtual HoloPicture picture(HoloThing thing, std::string_view name) = 0;             // "lance", "plates", "Wren"; none: empty
};
