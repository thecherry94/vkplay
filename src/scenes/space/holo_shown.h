// The holograms of the scene (holo.h).
#pragma once

#include "scenes/space/holo.h"

class Holograms final : public HoloSource {
public:
    HoloPicture ship(ShipKind kind, int which, const glm::mat3& turned) override;
    HoloPicture picture(HoloThing thing, std::string_view name) override;
};
