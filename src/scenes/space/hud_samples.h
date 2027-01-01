// What the displays could be told, for previews and tests of them (hud_preview.cpp, test_hud.cpp).
#pragma once

#include "scenes/space/hud.h"
#include "scenes/space/holo.h"

#include <imgui.h>

#include <string>
#include <vector>

enum class HudSample : uint8_t { Plain, Long, Empty };
std::vector<std::string> hud_sample_names();
HudFacts hud_sample(const std::string& screen, HudSample how);
// Those of a station, out of the game itself (hud_samples_station.cpp); hud_sample knows them as well.
std::vector<std::string> station_sample_names();
HudFacts station_sample(const std::string& screen, HudSample how);
// Draws that screen in the look that is in use. behind: the picture out of focus; holo: nullptr, none.
void hud_sample_draw(const std::string& screen, HudSample how, ImDrawList& list, glm::vec2 size, ImTextureID behind, HoloSource* holo);
