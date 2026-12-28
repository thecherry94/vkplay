// The piece of a shield that glows where it is hit. It lies on the shield's own surface, and that follows the ship (game/sim/hull.h).
#pragma once

#include "base/effects.h"
#include "game/sim/hull.h"

// In the ship's own frame, around `at`, which lies on the shield. Its light, its strength and its ring are still to be said.
EffectPatch shield_spot(const HullShape& shape, const glm::vec3& at, float radius);
// The same where the ship is.
EffectPatch spot_in_world(const EffectPatch& spot, const glm::vec3& place, const glm::quat& facing);
