// What goes on in a raiders' nest: their ships on the decks, lamps in the caves, a reactor that flickers, sunlight that falls in through a shaft, somebody who floats home, music from a bar. Whatever
// stands still of it is in the file that Den (game/sim/den.h) belongs to, and where the rest goes stands in that.
#pragma once

#include "game/nest.h"

// 1 as long as the reactor runs; when it goes the light dies in a second and a half, in jerks.
float nest_power(const Nest& nest);
