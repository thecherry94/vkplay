// What is heard on the radio around a station while nothing happens: who comes, who goes, and which berth he gets. All of it is true (life/life.h).
#pragma once

#include "game/chatter.h"

// Somebody near has something to say just now. Asked when nobody else has talked for a while.
std::optional<Said> traffic_says(Chatter& chatter, const Journey& journey);
// About a raid: j.said has just told of it.
std::optional<Said> raid_says(Chatter& chatter, const Journey& journey);
