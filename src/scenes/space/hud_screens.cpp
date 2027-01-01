// The parts of the display that are read rather than glanced at: somebody who talks, what one answers him, and the screen of a station.
#include "scenes/space/hud.h"

#include "scenes/space/pen.h"

#include <algorithm>
#include <cmath>
#include <format>

// book-begin: radio
// Whoever talks: a helmet, drawn from a number, so everybody has his own. No picture of him is sent, only what a cheap camera makes of it. His visor flickers with his voice.
static void face(const HudFacts& f, Pen& pen, glm::vec2 m, float h, float a)
{
    const HudFacts::Radio& r = f.radio;
    const ImU32 whose = r.civil ? kCyan : kTheirs;
    const float now = r.loud.empty() ? 0 : r.loud.back(), shake = r.cut && r.typed >= 1 ? pen.unit(0.003f) * std::sin(90 * f.since_begin) : 0;
    pen.list.AddRectFilled(pen.at(m - h), pen.at(m + h), faded(r.civil ? IM_COL32(14, 36, 54, 235) : IM_COL32(44, 22, 14, 235), a));
    pen.list.AddRect(pen.at(m - h), pen.at(m + h), faded(whose, 0.45f * a), 0, 0, pen.thin());
    const uint32_t own = r.voice ^ (r.voice >> 13);
    const auto part = [&](int shift, float low, float most) { return low + (most - low) * static_cast<float>(own >> shift & 15) / 15; };
    const glm::vec2 c = m + glm::vec2(shake, h * 0.06f);
    const float round = h * part(0, 0.50f, 0.66f), tall = part(4, 0.95f, 1.25f), eye = h * part(8, 0.12f, 0.26f), slit = round * part(12, 0.62f, 0.90f);
    const ImU32 light = faded(whose, a * (0.6f + 0.4f * now));
    pen.list.PathClear();
    for (int i = 0; i <= 24; ++i) {
        const float t = 3.14159265f * (1 + static_cast<float>(i) / 24);
        pen.list.PathLineTo({c.x + round * std::cos(t), c.y + round * tall * std::sin(t)});
    }
    pen.list.PathLineTo({c.x + round * 0.86f, c.y + round * 0.75f}), pen.list.PathLineTo({c.x - round * 0.86f, c.y + round * 0.75f});
    pen.list.PathStroke(light, ImDrawFlags_Closed, 1.8f * pen.thin());
    if (own >> 16 & 1) pen.list.AddRectFilled({c.x - slit, c.y - eye}, {c.x + slit, c.y + eye * 0.4f}, light, eye * 0.4f);
    else for (const float s : {-1.0f, 1.0f}) pen.list.AddCircleFilled({c.x + s * slit * 0.55f, c.y - eye * 0.3f}, eye * 0.8f, light);
    if (own >> 17 & 1) pen.line(c + glm::vec2(round * 0.5f, -round * tall * 0.8f), c + glm::vec2(round * 0.9f, -h * 0.94f), light, 1.5f);      // an aerial
    if (own >> 18 & 1) pen.line(c + glm::vec2(-round * 0.7f, -round * 0.5f), c + glm::vec2(-round * 0.2f, round * 0.3f), light, 1.5f);          // a scratch
    for (int i = 0; i < 5; ++i) {                              // a grille that moves as he talks
        const float x = (static_cast<float>(i) - 2) * round * 0.22f, open = round * (0.06f + 0.20f * now * (1 - 0.25f * std::abs(static_cast<float>(i) - 2)));
        pen.line(c + glm::vec2(x, round * 0.45f - open), c + glm::vec2(x, round * 0.45f + open), light, 1.6f);
    }
    const float roll = std::fmod(f.since_begin * 0.7f, 1.0f);
    pen.list.AddRectFilled({m.x - h, m.y - h + 2 * h * roll}, {m.x + h, std::min(m.y + h, m.y - h + 2 * h * roll + pen.unit(0.006f))}, faded(whose, 0.12f * a));
}
// His voice, running to the left; `right` is where the newest of it stands.
static void voice(const HudFacts::Radio& r, Pen& pen, glm::vec2 right, float a)
{
    for (size_t i = 0; i < r.loud.size(); ++i) {
        const float x = right.x - static_cast<float>(r.loud.size() - i) * pen.unit(0.0036f), up = pen.unit(0.001f + 0.009f * r.loud[i]);
        pen.line({x, right.y - up}, {x, right.y + up}, faded(r.civil ? kCyan : kTheirs, 0.75f * a), 1.2f);
    }
}
// All lines have their places from the start, so that nothing jumps while the words come.
static void words(const HudFacts::Radio& r, Pen& pen, glm::vec2 at, const std::vector<std::string>& lines, float high, float step, float a)
{
    auto left = static_cast<size_t>(std::ceil(r.typed * static_cast<float>(r.words.size())));
    for (size_t i = 0; i < lines.size() && left > 0; ++i) {
        pen.text({at.x, at.y + pen.unit(step) * static_cast<float>(i)}, high, faded(kPlain, a), lines[i].substr(0, left), 0, UiFace::Medium);
        left -= std::min(left, lines[i].size() + 1);
    }
}

// Small: it is read once, at the edge of what one looks at.
void hud_radio(const HudFacts& f, Pen& pen)
{
    const HudFacts::Radio& r = f.radio;
    if (r.fades <= 0 || !f.choices.empty()) return;
    const float a = r.fades, wide = pen.unit(0.40f), pad = pen.unit(0.010f), half = pen.unit(0.024f), x = 2 * (half + pad);
    const glm::vec2 at = {pen.unit(0.040f), pen.unit(0.110f)};
    const std::vector<std::string> lines = pen.wrapped(r.words, 0.0225f, wide - x - pad);
    const float high = std::max(2 * (half + pad), pen.unit(0.043f + 0.0265f * static_cast<float>(lines.size())));
    pen.panel(at, at + glm::vec2(wide, high), 0.72f * a, 0.014f, r.civil ? kCyan : kTheirs);
    face(f, pen, at + half + pad, half, a);
    pen.text(at + glm::vec2(x, pen.unit(0.019f)), 0.0200f, faded(r.civil ? kCyan : kTheirs, a), r.who, 0, UiFace::Bold);
    voice(r, pen, at + glm::vec2(wide - pen.unit(0.020f), pen.unit(0.019f)), a);
    words(r, pen, at + glm::vec2(x, pen.unit(0.044f)), lines, 0.0225f, 0.0265f, a);
}
// book-end: radio

// book-begin: talk
// Whom he talks to, what that one says, and what he can answer. It hangs above the bars of the own ship and grows upwards, so the answers are always at the same place for the eye.
// What he says, and what one can answer: a line for each. Once the words have been read only the answers are left, and while one flies into a berth they lie side by side.
void hud_talk(const HudFacts& f, Pen& pen)
{
    if (f.choices.empty()) return;
    const HudFacts::Radio& r = f.radio;
    const float pad = pen.unit(0.014f), left = pen.unit(0.040f), low = pen.size.y - pen.unit(0.130f);
    constexpr float kHigh = 0.0225f, kStep = 0.0290f;
    if (f.dock.on && r.fades <= 0) {                            // he has a berth and looks at it
        float x = left + pad;
        for (size_t i = 0; i < f.choices.size(); ++i) x += pen.unit(0.046f) + pen.width(f.choices[i], 0.0200f, UiFace::Medium);
        pen.panel({left, low - pen.unit(0.036f)}, {x, low}, 0.55f, 0.010f);
        x = left + pad;
        for (size_t i = 0; i < f.choices.size(); ++i) {
            x = pen.key({x, low - pen.unit(0.018f)}, std::format("{}", i + 1), 0.0170f) + pen.unit(0.007f);
            pen.text({x, low - pen.unit(0.018f)}, 0.0200f, kSoft, f.choices[i], 0, UiFace::Medium), x += pen.width(f.choices[i], 0.0200f, UiFace::Medium) + pen.unit(0.018f);
        }
        return;
    }
    const float wide = pen.unit(0.430f);
    const bool speaks = r.fades > 0 && !r.words.empty();
    const std::vector<std::string> lines = speaks ? pen.wrapped(r.words, kHigh, wide - 2 * pad) : std::vector<std::string>{};
    const float said = 0.0270f * static_cast<float>(lines.size()) + (speaks ? 0.008f : 0.0f), high = pen.unit(0.046f + said + kStep * static_cast<float>(f.choices.size()) + 0.010f);
    const glm::vec2 a = {left, low - high};
    pen.panel(a, a + glm::vec2(wide, high), 0.80f, 0.014f);
    const float y = a.y + pen.unit(0.022f), name = pen.width(f.talk.who, 0.0250f, UiFace::Bold);
    pen.text({a.x + pad, y}, 0.0250f, kPlain, f.talk.who, 0, UiFace::Bold);
    if (f.talk.feels >= 0) pen.text({a.x + pad + name + pen.unit(0.014f), y}, 0.0195f, f.talk.feels == 2 ? kPale : feels_colour(f.talk.feels), kFeelsWords[f.talk.feels], 0);
    voice(r, pen, {a.x + wide - pad, y}, r.fades);
    words(r, pen, {a.x + pad, a.y + pen.unit(0.054f)}, lines, kHigh, 0.0270f, 1);
    for (size_t i = 0; i < f.choices.size(); ++i) {
        const float middle = a.y + pen.unit(0.046f + said + kStep * (static_cast<float>(i) + 0.5f)), end = pen.key({a.x + pad, middle}, std::format("{}", i + 1), 0.0175f);
        pen.text({end + pen.unit(0.009f), middle}, kHigh, kPlain, f.choices[i], 0, UiFace::Medium);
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
    constexpr std::pair<std::string_view, std::string_view> kSigns[] = {{"Jobs", "credits"}, {"Trade", "hold"}, {"Bar", "person"}, {"Hangar", "fitting"}, {"Take off", "leave"}, {"Workshop", "fitting"}, {"Weapons", "gun"}, {"Ships", "ship"}, {"Training", "target"}};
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
float hud_way_back(Pen& pen, bool lit)
{
    const auto [from, to] = way_back_at(pen.size);
    const float y = (from.y + to.y) * 0.5f, end = pen.tap({pen.unit(Pen::kSide), y}, "Esc") + pen.unit(px(14));
    pen.write({end, y}, look().type.sentence, lit ? look().title : look().text, "back");
    return end + pen.wide("back", look().type.sentence);
}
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
