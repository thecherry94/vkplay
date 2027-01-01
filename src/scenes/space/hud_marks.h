// The marks in the world: whom he fights, where to aim, where he goes, and what else has a name. They lie below all displays, and no name is written over anything that is written already (Taken).
#pragma once

#include "scenes/space/hud_parts.h"

#include <optional>

// Where marks may stand: below lies the dashboard, or what is shown at the lower edge. Whatever is outside of it gets an arrow.
struct MarkRoom {
    glm::vec2 low = {}, high = {};
};
struct SeenBox {
    glm::vec2 low = {}, high = {};
    glm::vec2 middle() const { return 0.5f * (low + high); }
};
// The corners around a ship as he sees it, with some air; nothing: it is outside of the room.
std::optional<SeenBox> box_of(const HudFacts::Other& ship, const Pen& pen, const MarkRoom& room);
std::optional<SeenBox> target_box(const HudFacts& facts, const Pen& pen, const MarkRoom& room);

void hud_marks(const HudFacts& facts, Pen& pen, const MarkRoom& room, Taken& taken);
// What his hands do: where the ship will turn to, where its weapons shoot, and how it is with them.
void hud_sight(const HudFacts& facts, Pen& pen);
