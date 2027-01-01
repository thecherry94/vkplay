// What everything a pilot reads is drawn with. The upper half is the old one way to look, glass with two corners off, and goes when nothing uses it any more; the lower half is the kit of the three looks (look.h).
// hud*.cpp say what is written and where.
//
// Everything is counted in shares of the picture's height, so it looks alike at 1080 and at 1440 lines.
#pragma once

#include "base/ui.h"
#include "scenes/space/holo.h"
#include "scenes/space/look.h"

#include <imgui.h>

#include <glm/glm.hpp>

#include <functional>
#include <string>
#include <vector>

constexpr ImU32 kPlain = IM_COL32(217, 239, 255, 245), kSoft = IM_COL32(150, 188, 212, 235);
constexpr ImU32 kLabel = IM_COL32(127, 169, 196, 255);          // on glass, for what stands over a number
constexpr ImU32 kCyan = IM_COL32(94, 196, 255, 255), kAmber = IM_COL32(255, 181, 71, 255), kPale = IM_COL32(255, 207, 134, 255);
constexpr ImU32 kTheirs = IM_COL32(255, 120, 60, 240), kWarn = IM_COL32(255, 82, 60, 255), kGood = IM_COL32(111, 224, 168, 245);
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

    // ---- The kit of the looks. Places are pixels. Words: m is the middle of the height of their capitals, at their beginning (align 0), middle or end (1).
    ImTextureID out_of_focus = {};          // the picture behind, ui_backdrop(); none: only dark
    void write(glm::vec2 m, const Letters& type, ImU32 c, const std::string& words, float align = 0);
    void figures(glm::vec2 m, const Letters& type, ImU32 c, const std::string& number, float align = 1);     // every figure as wide as a zero, so that columns stand straight
    float wide(const std::string& words, const Letters& type) const;
    std::vector<std::string> lines(const std::string& words, const Letters& type, float room) const;
    float paragraph(glm::vec2 from, const Letters& type, ImU32 c, const std::string& words, float room, float step = 1.40f);       // from: of its first line; returns where the next one would be

    void behind();                                                      // a whole screen: the picture out of focus, and dark
    void behind(glm::vec2 a, glm::vec2 b, float soft);                  // only there, and it ends softly over so many pixels: whatever lies beside it stays sharp
    void air(glm::vec2 a, glm::vec2 b, float share = 1);                // in flight: dark enough below words that they can be read before a planet; it has no edge
    void hair(glm::vec2 from, float to, bool strong = false);           // a line across a screen, or between two rows

    enum class Row : uint8_t { Plain, Open, Chosen, Lit };              // Open: the place one came from; Chosen: the one the keys move; Lit: the pointer is on it
    void row(glm::vec2 a, glm::vec2 b, Row is);
    static ImU32 ink(Row is, ImU32 plain);                              // of words on it
    // The head of every screen: the way back, its name, whose it is, and at the right what one always wants to know (money, room in the hold). Returns where the screen begins below it, pixels. Its sides are kSide.
    struct Head { std::string name, about, note; std::string_view sign; std::vector<std::pair<std::string, std::string>> has; bool back = true, lit = false; };
    float head(const Head& is);
    static constexpr float kSide = 120.0f / 1440, kFoot = 1364.0f / 1440;      // where screens begin and end at left and right, and the line of keys at their foot, in shares of the height
    float group(glm::vec2 from, float to, const std::string& words, const std::string& right = {});        // the heading over some rows; returns where the first of them begins
    void press(glm::vec2 a, glm::vec2 b, const std::string& words, const char* key, bool lit = false, bool can = true);       // the one button of a screen. can: false, it is there and does nothing yet
    float tap(glm::vec2 m, const std::string& key, float size = 1);     // a key of the keyboard; returns where it ends
    float hint(glm::vec2 m, std::initializer_list<const char*> keys, const std::string& does);       // keys and what they do; returns where the next one begins

    void emblem(glm::vec2 m, float size, std::string_view name, ImU32 c);       // one of emblems(), `size` pixels wide
    void holo(const HoloPicture& picture, glm::vec2 m, float size, ImU32 c);
    void meter(glm::vec2 a, float wide, float share, ImU32 c, float added = 0);                // a straight limit: a bar, a scale or ticks; added: so much more the chosen thing would take
    void dial(glm::vec2 m, float r, float share, ImU32 c, float added = 0, float warns = 0.9f);       // a round one, open below; warns: from there on it is red
    struct Limit { std::string name; float now = 0, with = 0, most = 1; std::string unit, note; };
    void limit(glm::vec2 a, glm::vec2 b, const Limit& is);              // a budget of the ship, with its name and numbers, as the look shows it
    struct Against { std::string name, value, than; float better = 0; };      // better: -1 to 1, 0 the same; than: "33 % more"
    void against(glm::vec2 a, float wide, const Against& is);           // one line of a comparison with his own part
    void ring(glm::vec2 m, glm::vec2 r, float share, ImU32 c, int half = 0);            // a shield around a thing, lying in perspective; half: 1 the far one, -1 the near one, 0 both
    void emblem(glm::vec2 m, float size, std::string_view name, ImU32 c, float thick);         // thick: pixels; for a large one, which would otherwise be all line
    void card(glm::vec2 a, glm::vec2 b, Row is);                        // the ground of a large one, one of a few side by side
    Letters fitted(const std::string& words, Letters type, float room, float least) const;     // smaller, until they fit into so many pixels, but never below `least`
    void other(glm::vec2 a, glm::vec2 b, const std::string& words, const char* key, bool lit = false);        // a button beside the one button: what else one could do, and seldom does

    // For lists of parts, and the thing that they belong to (hud_workshop.cpp).
    float against_head(glm::vec2 a, float wide, const std::string& words, const std::string& shorter);      // over lines of `against`: with what it is compared, and which side is better; returns the middle of the first of them
    void steps(glm::vec2 end, int full, int of, ImU32 c);                // how far something is built, or how hard it is: a few small signs that end there
    void either(glm::vec2 a, glm::vec2 b, const std::string& words, bool is, bool lit);        // one of two ways: this is the one, or it can be chosen
    enum class Spot : uint8_t { Plain, Lit, Chosen };
    void spot(glm::vec2 m, glm::vec2 r, Spot is, float share = 1);       // where something is on a thing in the picture. r: of the thing, for a look that puts it into brackets
    void lead(std::vector<glm::vec2> way, float before, float share = 1);       // a line from a row to such a spot, along these points; it ends so many pixels before the last one

    // ---- In the open, before whatever there is, be it a bright planet: everything gets a dark edge.
    void open(glm::vec2 m, const Letters& type, ImU32 c, const std::string& words, float align = 0);
    void stroke(glm::vec2 a, glm::vec2 b, ImU32 c, float thick);                        // thick: pixels at 1440 lines, as px counts
    void stroke(std::initializer_list<glm::vec2> points, ImU32 c, float thick, bool closed = false);
    void curve(glm::vec2 m, float r, float from, float to, ImU32 c, float thick);       // in turns: 0 above, 0.25 at the right, so that 0 to 1 is all of it
    float figures_wide(const std::string& number, const Letters& type) const;
    // A number and what it counts, on one line: "64 %". m: as for write, of the number. Returns where it ends.
    float quantity(glm::vec2 m, const Letters& type, ImU32 c, const std::string& number, const std::string& unit, const Letters& small, ImU32 quiet, float align = 0);
    // A sentence of the game with keys in it, "tap J: cruise   G: next goal", with a key drawn for each. In the open.
    float sentence(glm::vec2 m, const Letters& type, ImU32 c, const std::string& words, float align = 0);
};
Letters sized(Letters type, float pixels);           // the same letters, so many pixels high at 1440 lines

// While it lives, what is drawn with this pen lands on a surface in the world instead of on the picture: place says where a pixel of the drawing lies.
struct Onto {
    Pen& pen;
    std::function<glm::vec3(glm::vec2)> place;
    int from;
    size_t words_from;
    Onto(Pen& pen, std::function<glm::vec3(glm::vec2)> place);
    ~Onto();
    Onto(const Onto&) = delete;
};
// For tests: every line of words that is written, by whatever function of Pen, and where in the picture it has landed. nullptr, as in the game: nobody keeps it.
//
//     std::vector<PenWords> written;
//     pen_words = &written, hud_draw(...), pen_words = nullptr;
struct PenWords {
    std::string words;
    glm::vec2 corners[4] = {};              // of their box, from the tops of the capitals to a little below the line: upper left, upper right, lower right, lower left; pixels
    float high = 0;                         // their size as a typesetter counts, pixels
    int drawn = -1;                         // how many letters ImGui has made of them: it leaves out what lies outside of the picture; -1: not counted
};
inline std::vector<PenWords>* pen_words = nullptr;

// Where "Esc back" stands in the look that is in use: from, to, pixels. hud_screens.cpp asks it for clicks.
std::pair<glm::vec2, glm::vec2> way_back_at(glm::vec2 size);
float head_ends_at(glm::vec2 size, bool back = true);      // where the screen begins below Pen::head, which returns the same
std::vector<std::string_view> emblems();
struct HudFacts;
void hud_workshop(const HudFacts& facts, Pen& pen);       // hud_workshop.cpp
// A pane that floats in the cockpit. corner: of what is going to be drawn, pixels; to: where that corner shall be, in shares of the picture's height as the eyes see it looking ahead; side: 1 left, -1 right.
Onto hologram(const HudFacts& facts, Pen& pen, glm::vec2 corner, glm::vec2 to, float side);
