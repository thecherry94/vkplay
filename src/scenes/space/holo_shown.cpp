#include "scenes/space/holo_shown.h"

HoloPicture Holograms::ship(ShipKind, int, const glm::mat3&) { return {}; }
HoloPicture Holograms::picture(HoloThing, std::string_view) { return {}; }
