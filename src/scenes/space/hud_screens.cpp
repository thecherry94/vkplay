// The parts of the display that are read rather than glanced at: somebody who talks, what one answers him, and the screen of a station.
#include "scenes/space/hud.h"

#include "scenes/space/pen.h"

#include <algorithm>
#include <cmath>
#include <format>

// book-begin: radio
namespace {

// Whoever talks: his voice, as it sounds in this moment, in the shape of the sign for a radio. The loudest is in the middle, and it runs outwards.
void voice(const HudFacts::Radio& r, Pen& pen, glm::vec2 middle, float a)
{
    const DisplayLook& l = look();
    constexpr int kBars = 9;
    for (int i = 0; i < kBars; ++i) {
        const auto back = static_cast<size_t>(std::abs(i - kBars / 2)) * 2;              // moments ago
        const float loud = r.loud.size() > back ? r.loud[r.loud.size() - 1 - back] : 0, half = pen.unit(px(3 + 25 * loud * (1 - 0.06f * static_cast<float>(back)))), x = middle.x + static_cast<float>(i - kBars / 2) * pen.unit(px(8));
        pen.list.AddRectFilled({x - pen.unit(px(1.8f)), middle.y - half}, {x + pen.unit(px(1.8f)), middle.y + half}, faded(r.civil ? l.lit : l.danger, a));
    }
}
// All lines have their places from the start, so that nothing jumps while the words come.
void words(const HudFacts::Radio& r, Pen& pen, glm::vec2 at, const std::vector<std::string>& lines, const Letters& type, float step, float a)
{
    auto left = static_cast<size_t>(std::ceil(r.typed * static_cast<float>(r.words.size())));
    for (size_t i = 0; i < lines.size() && left > 0; ++i, at.y += step) pen.write(at, type, faded(look().title, a), lines[i].substr(0, left)), left -= std::min(left, lines[i].size() + 1);
}
// What is read sentence by sentence needs more dark below it than a number.
void dark(Pen& pen, glm::vec2 a, glm::vec2 b, float share) { pen.air(a, b, share), pen.air(a, b, 0.7f * share); }
ImU32 feels_ink(int feels) { const DisplayLook& l = look(); return feels < 2 ? l.danger : feels == 2 ? l.label : l.friends; }

}   // namespace

// Small: it is read once, at the edge of what one looks at.
void hud_radio(const HudFacts& f, Pen& pen)
{
    const HudFacts::Radio& r = f.radio;
    if (r.fades <= 0 || !f.choices.empty()) return;
    const DisplayLook& l = look();
    const float u = pen.unit(px(1)), a = r.fades, x = 92 * u, step = 42 * u;
    const glm::vec2 at = glm::vec2(0.040f, 0.110f) * pen.size.y;
    Letters type = l.type.sentence;
    type.high = px(32);
    const std::vector<std::string> lines = pen.lines(r.words, type, 560 * u);
    float wide = std::max(pen.wide(r.who, l.type.label), 200 * u);
    for (const std::string& line : lines) wide = std::max(wide, pen.wide(line, type));
    dark(pen, at - glm::vec2(36, 40) * u, at + glm::vec2(x + wide + 60 * u, 78 * u + step * static_cast<float>(lines.size())), a);
    voice(r, pen, at + glm::vec2(40, 42) * u, a);
    pen.write(at + glm::vec2(x, 18 * u), l.type.label, faded(r.civil ? l.label : l.danger, a), r.who);
    if (r.cut && r.typed >= 1) pen.write(at + glm::vec2(x + pen.wide(r.who, l.type.label) + 20 * u, 18 * u), l.type.label, faded(l.label, a), "signal lost");
    words(r, pen, at + glm::vec2(x, 60 * u), lines, type, step, a);
}
// book-end: radio

// book-begin: talk
// Whom he talks to, what that one says, and what he can answer: a line for each. It hangs above the bars of the own ship and grows upwards, so the answers are always at the same place for the eye.
// Once the words have been read only the answers are left, and while one flies into a berth they lie side by side.
void hud_talk(const HudFacts& f, Pen& pen)
{
    if (f.choices.empty()) return;
    const HudFacts::Radio& r = f.radio;
    const DisplayLook& l = look();
    const float u = pen.unit(px(1)), left = pen.unit(0.040f), low = pen.size.y - pen.unit(0.130f);
    if (f.dock.on && r.fades <= 0) {                            // he has a berth and looks at it
        float x = left;
        for (const std::string& words : f.choices) x += 42 * u + 14 * u + pen.wide(words, l.type.label) + 46 * u;
        // On a picture that is not so wide they would run under the dial of his speed (from_behind in hud.cpp): there they stand below each other after all.
        const bool above = l.kind == LookKind::Ember && !f.seated && x > 0.5f * pen.size.x - 520 * pen.size.y / 1440;
        const float y = low - 30 * u, step = above ? 50 * u : 0;
        dark(pen, {left - 40 * u, y - 58 * u - step * static_cast<float>(f.choices.size() - 1)}, {(above ? left + 420 * u : x) + 10 * u, y + 58 * u}, 1);
        x = left;
        for (size_t i = 0; i < f.choices.size(); ++i) {
            const float end = pen.hint({x, y - step * static_cast<float>(f.choices.size() - 1 - i)}, {std::format("{}", i + 1).c_str()}, f.choices[i]);
            if (!above) x = end;
        }
        return;
    }
    const float step = 54 * u, line_step = 42 * u;
    const bool speaks = r.fades > 0 && !r.words.empty();
    const std::vector<std::string> lines = speaks ? pen.lines(r.words, l.type.sentence, 600 * u) : std::vector<std::string>{};
    const float said = speaks ? line_step * static_cast<float>(lines.size()) + 18 * u : 0, high = 76 * u + said + step * static_cast<float>(f.choices.size()), top = low - high;
    const bool feels = f.talk.feels >= 0;
    const float voice_x = left + 34 * u, name_x = speaks ? left + 84 * u : left, name = pen.wide(f.talk.who, l.type.name);
    float wide = name_x - left + name + (feels ? 18 * u + pen.wide(kFeelsWords[f.talk.feels], l.type.label) : 0);
    for (const std::string& line : lines) wide = std::max(wide, pen.wide(line, l.type.sentence));
    for (const std::string& line : f.choices) wide = std::max(wide, 60 * u + pen.wide(line, l.type.sentence));
    dark(pen, {left - 40 * u, top - 36 * u}, {left + wide + 60 * u, low + 40 * u}, 1);
    const float y = top + 24 * u;
    if (speaks) voice(r, pen, {voice_x, y}, r.fades);
    pen.write({name_x, y}, l.type.name, l.title, f.talk.who);
    if (feels) pen.write({name_x + name + 18 * u, y + 3 * u}, l.type.label, feels_ink(f.talk.feels), kFeelsWords[f.talk.feels]);
    words(r, pen, {left, top + 76 * u}, lines, l.type.sentence, line_step, 1);
    for (size_t i = 0; i < f.choices.size(); ++i) {
        const float middle = top + 76 * u + said + step * (static_cast<float>(i) + 0.3f), end = pen.tap({left, middle}, std::format("{}", i + 1));
        pen.write({end + 18 * u, middle}, l.type.sentence, l.value, f.choices[i]);
    }
}
// book-end: talk

// ---- What all screens of a station have in common --------------------------------------------------------------------
// book-begin: cards
namespace {
bool within(glm::vec2 p, glm::vec2 a, glm::vec2 b) { return p.x >= a.x && p.y >= a.y && p.x < b.x && p.y < b.y; }
struct CardPlaces {
    static constexpr float kGap = px(24), kTop = px(1010), kHigh = px(262), kWidest = px(540);
    float unit, wide;
    CardPlaces(size_t many, glm::vec2 size) : unit(size.y)
    {
        const float n = static_cast<float>(std::max<size_t>(many, 1)), room = size.x / unit - 2 * Pen::kSide;
        wide = std::min((room - (n - 1) * kGap) / n, kWidest);
    }
    glm::vec2 from(size_t i) const { return glm::vec2(Pen::kSide + (wide + kGap) * static_cast<float>(i), kTop) * unit; }
    glm::vec2 to(size_t i) const { return from(i) + glm::vec2(wide, kHigh) * unit; }
};
// What a card is called is what it shows.
std::string_view sign_of_card(std::string_view name)
{
    constexpr std::pair<std::string_view, std::string_view> kSigns[] = {{"Jobs", "credits"}, {"Trade", "hold"}, {"Bar", "person"}, {"Hangar", "fitting"}, {"Take off", "leave"}, {"Workshop", "fitting"}, {"Weapons", "gun"}, {"Ships", "ship"}, {"Training", "target"}, {"Your ships", "ship"}};
    for (const auto& [card, sign] : kSigns) if (card == name) return sign;
    return {};
}
}   // namespace

int card_at(size_t many, glm::vec2 size, glm::vec2 pointer)
{
    const CardPlaces p(many, size);
    for (size_t i = 0; i < many; ++i) if (within(pointer, p.from(i), p.to(i))) return static_cast<int>(i);
    return -1;
}

void hud_cards(Pen& pen, const std::vector<Card>& cards, int chosen, int under, const char* goes)
{
    const DisplayLook& l = look();
    const CardPlaces p(cards.size(), pen.size);
    const float side = pen.unit(Pen::kSide);
    pen.behind({0, pen.unit(px(846))}, pen.size, pen.unit(px(130)));          // the world stays as sharp as it is above them
    pen.group({side, pen.unit(px(968))}, pen.size.x - side, "Where to?");
    for (size_t i = 0; i < cards.size(); ++i) {
        const glm::vec2 a = p.from(i), b = p.to(i);
        const float x = a.x + pen.unit(px(32));
        const Pen::Row is = static_cast<int>(i) == chosen ? Pen::Row::Chosen : static_cast<int>(i) == under ? Pen::Row::Lit : Pen::Row::Plain;
        pen.card(a, b, is);
        pen.emblem({x + pen.unit(px(32)), a.y + pen.unit(px(66))}, pen.unit(px(68)), sign_of_card(cards[i].name), is == Pen::Row::Chosen && l.kind == LookKind::Signal ? l.button : Pen::ink(is, l.lit));
        Letters name = l.type.name;
        name.high = px(46);
        pen.write({x, a.y + pen.unit(px(156))}, name, Pen::ink(is, l.title), cards[i].name);
        pen.write({x, a.y + pen.unit(px(212))}, pen.fitted(cards[i].says, l.type.sentence, b.x - x - pen.unit(px(16)), px(24)), Pen::ink(is, l.text), cards[i].says);
    }
    hud_hints(pen, {{"A D", "choose"}, {"Enter", goes}});
}
// book-end: cards

bool on_way_back(glm::vec2 size, glm::vec2 pointer) { const auto [from, to] = way_back_at(size); return within(pointer, from, to); }
void hud_hints(Pen& pen, std::initializer_list<std::pair<const char*, const char*>> keys)
{
    // "W S" are two keys.
    glm::vec2 at = glm::vec2(Pen::kSide, Pen::kFoot) * pen.size.y;
    for (const auto& [names, does] : keys) {
        const std::string all = names;
        for (size_t i = 0, end = 0; i <= all.size(); i = end + 1) end = std::min(all.find(' ', i), all.size()), at.x = pen.tap(at, all.substr(i, end - i)) + pen.unit(px(8));
        at.x = pen.hint(at, {}, does);
    }
}
void hud_pointer(Pen& pen, glm::vec2 at)
{
    // Dark around, so that one sees it on a bright row as well.
    const ImVec2 m = pen.at(at);
    pen.list.AddCircle(m, pen.unit(px(11)), IM_COL32(0, 0, 0, 150), 0, pen.unit(px(6))), pen.list.AddCircle(m, pen.unit(px(11)), look().title, 0, pen.unit(px(2.6f)));
    pen.list.AddCircleFilled(m, pen.unit(px(3)), look().title);
}
