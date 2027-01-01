// How the displays look. Three looks, chosen by Philipp on 2027-01-01 out of nine pictures: "All three are good. Build all of them and make it easily switchable." (docs/superpowers/research/ui-2027-01-01/drafts)
//
//   Ice     one cold blue in strengths, holograms in the air, the chosen row white
//   Ember   brass and amber, lit from behind; limits are round gauges; the chosen row solid amber
//   Signal  white and grey, one orange for what is chosen; one very large number on a screen
//
// A screen never names a colour or a typeface: it says what something means (DisplayLook::value, danger) and what part it plays (DisplayLook::Type::heading), and leaves the drawing to Pen (pen.h). A new look is a row here
// and a case in those few functions of Pen that ask for the kind.
#pragma once

#include "base/ui.h"

#include <imgui.h>

#include <cstdint>

enum class LookKind : uint8_t { Ice, Ember, Signal, kCount };

// What the drafts give in pixels of a picture with 1440 lines, as a share of its height.
constexpr float px(float pixels) { return pixels / 1440.0f; }

struct Letters {
    UiFace face = UiFace::Saira;
    float high = px(30);            // as a typesetter counts, share of the picture's height
    float gap = 0;                  // between letters, in sizes of them
    bool capitals = false;
};

struct DisplayLook {
    LookKind kind;
    const char* name;

    // Words and numbers. quiet: something that is not there, or cannot be had.
    ImU32 title, value, text, label, quiet;
    // Light: lit is a line or a bar that shines; line divides parts of a screen, hair the rows of a table.
    ImU32 lit, line, hair;
    // The row that the keys move, from its left to its right end, and words on it. open: the place one came from, at the left, while the keys are at the right.
    ImU32 chosen, chosen_end, on_chosen, open, open_end, on_open;
    // The one button.
    ImU32 button, button_end, on_button;
    // By meaning, and nothing else has these. added: what the chosen thing would add to a bar.
    ImU32 own, friends, danger, goal, added, used;
    // Under a screen lies the picture, out of focus; this over it. air: the dark patch behind what hangs in the open.
    ImU32 ground, ground_thin, air;
    float glow;                     // UiLight::glow

    // heading: the name of a screen; name: of a thing; number: in a table; figure: a large one; huge: the one that matters most; label: small, beside or above a number; group: over some rows.
    struct Type { Letters heading, name, number, figure, huge, sentence, label, group, button, key; } type;
};

const DisplayLook& look_of(LookKind kind);
const DisplayLook& look();                     // the one in use
void look_use(LookKind kind);
LookKind look_next(LookKind kind);      // the one after it, round and round
