// The look of everything a pilot reads: glass panels with two corners off, thin lines of light, amber for whatever is chosen. Philipp chose it on 2026-12-29 among three drafts
// (docs/superpowers/research/ui-2026-12-29). hud.cpp and hud_screens.cpp say what is written and where.
//
// Everything is counted in shares of the picture's height, so it looks alike at 1080 and at 1440 lines.
#pragma once

#include "base/ui.h"

#include <imgui.h>

#include <glm/glm.hpp>

#include <functional>
#include <string>
#include <vector>

constexpr ImU32 kPlain = IM_COL32(217, 239, 255, 245), kDim = IM_COL32(140, 180, 208, 150), kSoft = IM_COL32(150, 188, 212, 235);
constexpr ImU32 kLabel = IM_COL32(127, 169, 196, 255);          // on glass, for what stands over a number
constexpr ImU32 kCyan = IM_COL32(94, 196, 255, 255), kAmber = IM_COL32(255, 181, 71, 255), kPale = IM_COL32(255, 207, 134, 255);
constexpr ImU32 kOurs = IM_COL32(94, 196, 255, 230), kTheirs = IM_COL32(255, 120, 60, 240), kWarn = IM_COL32(255, 82, 60, 255), kGood = IM_COL32(111, 224, 168, 245);
constexpr ImU32 kNobodysInk = IM_COL32(225, 232, 215, 240);       // somebody who only has his own business
constexpr ImU32 kLane = kCyan;
constexpr ImU32 kGoal = kAmber;                                 // nothing else has this colour: neither friend nor enemy, and it is found before a planet and before rocks
constexpr ImU32 kTask = IM_COL32(255, 135, 235, 215);          // nor has this one: what is to be broken in a raiders' nest
ImU32 faded(ImU32 colour, float share);

// As in life/standing.h.
constexpr const char* kFeelsWords[] = {"hostile", "unfriendly", "neutral", "friendly", "trusted"};
ImU32 feels_colour(int feels);
std::string how_fast(double speed);
std::string capitals(std::string words);

struct Pen {
    ImDrawList& list;
    glm::vec2 size;
    glm::mat4 view_proj;
    float unit(float share) const { return share * size.y; }
    ImVec2 at(glm::vec2 p) const { return {p.x, p.y}; }
    float thin() const { return std::max(1.0f, unit(0.0014f)); }

    void line(glm::vec2 a, glm::vec2 b, ImU32 c, float thick = 1) { list.AddLine(at(a), at(b), c, thick * thin()); }
    void ring(glm::vec2 m, float r, ImU32 c, float thick = 1) { list.AddCircle(at(m), r, c, 0, thick * thin()); }
    void corners(glm::vec2 m, float r, ImU32 c, float thick = 1);

    // Letters: `high` is their size, as a share of the picture's height; m: at the middle of the line, `align` 0: its beginning, 1: its end.
    void text(glm::vec2 m, float high, ImU32 c, const std::string& words, float align = 0.5f, UiFace face = UiFace::SemiBold);
    void spaced(glm::vec2 m, float high, ImU32 c, const std::string& words, float gap, UiFace face = UiFace::SemiBold);      // from its beginning, with room between the letters
    float width(const std::string& words, float high, UiFace face = UiFace::SemiBold) const;                                 // pixels
    std::vector<std::string> wrapped(const std::string& words, float high, float room, UiFace face = UiFace::Medium) const;  // room: pixels
    // A line in the open, on a soft dark band, so that it can be read before a planet.
    void banner(glm::vec2 m, float high, ImU32 c, const std::string& words, UiFace face = UiFace::SemiBold);

    // Marks lie below all glass, whatever is drawn first (two channels of the list, hud_draw).
    void above(bool glass) { list.ChannelsSetCurrent(glass ? 1 : 0); }
    void shade(glm::vec2 from, glm::vec2 to);           // only dark enough that words can be read before a planet; it has no edge
    // Glass: from, to in pixels. The right upper corner and the left lower one are off.
    void panel(glm::vec2 from, glm::vec2 to, float share = 1, float cut = 0.030f, ImU32 edge = kCyan);
    void tint(glm::vec2 from, glm::vec2 to, float cut, ImU32 colour);                     // over such a panel: that it is chosen
    void row(glm::vec2 from, glm::vec2 to, bool chosen, bool lit = false);
    float key(glm::vec2 from_middle, const std::string& name, float high = 0.0215f);        // a key of the keyboard; returns where it ends, in pixels
    void button(glm::vec2 from, glm::vec2 to, const std::string& words, bool first, bool lit);
    void bar(glm::vec2 from, glm::vec2 wide, float share, ImU32 c);                       // leaning, as in flight
    void charges(glm::vec2 from, float high, float have, int most, bool burning);         // a chevron for each burst; high: pixels
    // Where the power goes: three columns with four cells each and their names below. size: of all of it, pixels; lit: 0 to 1, brighter while one changes it.
    void powers(glm::vec2 from, glm::vec2 size, const float (&units)[3], float letters, float lit, int to);
    void icon(glm::vec2 middle, float r, char what, ImU32 c);                              // h: a load, p: a person, r: raiders, n: a nest, s: something without papers, w: a ware, f: a fitting, g: a guest, l: the way out
};

// While it lives, what is drawn with this pen lands on a surface in the world instead of on the picture: place says where a pixel of the drawing lies.
struct Onto {
    Pen& pen;
    std::function<glm::vec3(glm::vec2)> place;
    int from;
    Onto(Pen& pen, std::function<glm::vec3(glm::vec2)> place);
    ~Onto();
    Onto(const Onto&) = delete;
};
struct HudFacts;
void hud_workshop(const HudFacts& facts, Pen& pen);       // hud_workshop.cpp
// A pane that floats in the cockpit. corner: of what is going to be drawn, pixels; to: where that corner shall be, in shares of the picture's height as the eyes see it looking ahead; side: 1 left, -1 right.
Onto hologram(const HudFacts& facts, Pen& pen, glm::vec2 corner, glm::vec2 to, float side);
