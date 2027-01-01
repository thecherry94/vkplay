// The instruments of a ship, in all three looks. Seated they lie on the glass of the cockpit or float over it (hud_cockpit.cpp), from behind the ship they stand at the lower edge of the picture (hud.cpp): the same functions draw both.
//
// Places are pixels, as everywhere in Pen; so many pixels at 1440 lines are `one(pen) * so many`.
#pragma once

#include "scenes/space/hud.h"
#include "scenes/space/pen.h"

#include <string>
#include <utility>
#include <vector>

inline float one(const Pen& pen) { return pen.unit(px(1)); }

// What is written already, so that nothing is written over it. Whatever belongs to the ship takes its place first; names of things in the world are written where there is room, or not at all.
struct Taken {
    std::vector<std::pair<glm::vec2, glm::vec2>> all;
    void take(glm::vec2 a, glm::vec2 b) { all.push_back({a, b}); }
    void take_drawn(const Pen& pen, int from);              // all that has been drawn since the list had so many corners
    bool is_free(glm::vec2 a, glm::vec2 b) const;
};

// What kind of thing it is, as a sign: on the radar, beside a name, on an arrow. Each has a form of its own, and not only a colour.
enum class ThingSign : uint8_t { Enemy, Target, Friend, Goal, Task, Station, Nobody };
ImU32 sign_ink(ThingSign sign);
void thing_sign(Pen& pen, glm::vec2 m, float r, ThingSign sign);            // r: pixels

ImU32 shield_ink(const HudFacts& facts);        // as long as all is well: the look's own colours; then that of danger
ImU32 hull_ink(float hull);
struct Doing { std::string words; bool bad = false; };
Doing doing(const HudFacts& facts);             // what the ship does now: "Boost", "Drive out 12 s"; nothing: it flies
const char* missiles_called(const Arms& arms);

// A ship of light in the ring of its shield. m, r: of the ring; large: how wide the picture of it is, 0: only the ring. Without pictures its shape from above lies in the ring.
void ship_in_ring(Pen& pen, glm::vec2 m, glm::vec2 r, float large, const HudFacts& facts, const HudFacts::Body& body, bool own);
void thing_in_ring(Pen& pen, glm::vec2 m, glm::vec2 r, float large, const HoloPicture& picture);       // a station: nothing shields it
// The plan of a ship from above, with all its parts: each a round that is as full as it is whole.
void hud_body(const HudFacts::Body& body, Pen& pen, glm::vec2 from, glm::vec2 to);

// A disc that lies before him: his ship in its middle, ahead is up, and what is above or below him stands on a stem.
void radar(const HudFacts& facts, Pen& pen, glm::vec2 m, glm::vec2 r);
void speed(const HudFacts& facts, Pen& pen, glm::vec2 from, float wide);                    // Ice and Signal: a number with a bar below; 100 high
void speed_dial(const HudFacts& facts, Pen& pen, glm::vec2 m, float r);                     // Ember
void energy_dial(const HudFacts& facts, Pen& pen, glm::vec2 m, float r);                    // Ember: for the weapons, or what is in the tank while they are in the hull
void bursts(const HudFacts& facts, Pen& pen, glm::vec2 right, float scale = 1);             // right: its right end, at the middle of its height
void power_cells(const HudFacts& facts, Pen& pen, glm::vec2 from, float wide, bool stacked);      // where the power goes; stacked: three rows
void ability(const HudFacts& facts, Pen& pen, glm::vec2 m, float align, float letters = 1, float room = 1e9f);       // key B

// letters, here and below: so many times larger than in the open. A screen at the side is seen at a slant, and its inner edge is farther away: there small words have to be larger, or they are not as large as they should be.
constexpr float kAtTheSide = 1.16f;
// Shield and hull with their numbers; `wide` is all they have. Returns how high it is.
float shield_and_hull(Pen& pen, glm::vec2 from, float wide, float shield, ImU32 shield_ink, float hull, ImU32 hull_ink, bool off = false, float letters = 1);
constexpr float kSignalNumbers = 262;           // how wide the two are in Signal, in pixels at 1440 lines
// What is broken, the worst first, in at most so many lines.
void hurt_rows(const HudFacts& facts, Pen& pen, glm::vec2 from, float wide, size_t most, float letters = 1);
// Ice: the list of his weapons at the left, with their keys; also for the view from behind in the other looks.
float weapons(const HudFacts& facts, Pen& pen, glm::vec2 from, float wide, bool draws = true);
// What the right side tells: his target; else the station he has called; else where he goes. from: of its upper left corner, wide: all of it, with the ring at `ring`.
struct Side { glm::vec2 from = {}; float wide = 0, letters = 1; };
void target_words(const HudFacts& facts, Pen& pen, const Side& side);
void course_words(const HudFacts& facts, Pen& pen, const Side& side);
void dock_words(const HudFacts& facts, Pen& pen, const Side& side);
bool has_course(const HudFacts& facts);
HoloPicture course_picture(const HudFacts& facts);

// ---- hud_cockpit.cpp
// Draws as if he looked straight ahead out of this seat, with pixels counted in the picture that he sees then; and there it stays when he turns his head.
Onto ahead(const HudFacts& facts, Pen& pen);
void hud_cockpit(const HudFacts& facts, Pen& pen, Taken& taken);
// Where the dashboard begins, in pixels from above, when he looks ahead.
float hood_at(const HudFacts& facts, const Pen& pen);
