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

// ---- The screen of a station ----------------------------------------------------------------------------------------
namespace {

// Where everything lies, in shares of the board's unit: the height of the picture, or less where that is narrow.
struct DeskPlaces {
    static constexpr float kWide = 1.60f, kHigh = 0.822f, kTab = 0.120f, kTabs = 0.056f, kRows = 0.132f, kRow = 0.082f, kStep = 0.090f, kList = 0.031f, kListTo = 0.622f, kText = 0.668f, kTextTo = 1.552f, kFoot = 0.768f;
    static constexpr int kShown = 6;
    static constexpr glm::vec2 kButton = {0.170f, 0.058f};
    float unit;
    glm::vec2 from;
    DeskPlaces(glm::vec2 size) : unit(std::min(size.y, size.x / 1.68f)), from((size - glm::vec2(kWide, kHigh) * unit) * 0.5f) {}
    glm::vec2 at(float x, float y) const { return from + glm::vec2(x, y) * unit; }
    float tab(size_t i, size_t many) const { return kTextTo - kTab * static_cast<float>(many - i); }
    // Which rows can be seen: always the chosen one, and the one after it.
    int first(const HudFacts::Desk& d) const { return std::clamp(d.row - (kShown - 2), 0, std::max(static_cast<int>(d.rows.size()) - kShown, 0)); }
};
std::string lower(std::string words) { if (!words.empty() && words[0] >= 'A' && words[0] <= 'Z') words[0] = static_cast<char>(words[0] + 32); return words; }
bool within(glm::vec2 p, glm::vec2 a, glm::vec2 b) { return p.x >= a.x && p.y >= a.y && p.x < b.x && p.y < b.y; }

}   // namespace

DeskAt desk_at(const HudFacts::Desk& d, glm::vec2 size, glm::vec2 pointer)
{
    DeskAt out;
    if (!d.on || !(size.x > 0 && size.y > 0)) return out;
    const DeskPlaces p(size);
    const glm::vec2 at = (pointer - p.from) / p.unit;
    for (size_t i = 0; i < d.pages.size(); ++i)
        if (const float x = p.tab(i, d.pages.size()); within(at, {x, p.kTabs - 0.030f}, {x + p.kTab, p.kTabs + 0.030f})) out.page = static_cast<int>(i);
    const int first = p.first(d), rows = static_cast<int>(d.rows.size());
    for (int i = first; i < std::min(rows, first + p.kShown); ++i)
        if (const float y = p.kRows + p.kStep * static_cast<float>(i - first); within(at, {p.kList, y}, {p.kListTo, y + p.kRow})) out.row = i;
    if (d.row < 0 || d.row >= rows) return out;
    // The buttons belong to the chosen row. The main one comes first.
    const HudFacts::Desk::Row& row = d.rows[static_cast<size_t>(d.row)];
    float x = 0.062f;
    for (const int which : {1, -1}) {
        if ((which > 0 ? row.more : row.less).empty()) continue;
        if (within(at, {x, p.kFoot - p.kButton.y / 2}, glm::vec2(x, p.kFoot - p.kButton.y / 2) + p.kButton)) out.button = which;
        x += p.kButton.x + 0.014f;
    }
    return out;
}

// book-begin: desk
void hud_desk(const HudFacts& f, Pen& whole)
{
    const HudFacts::Desk& d = f.desk;
    if (!d.on) return;
    const DeskPlaces p(whole.size);
    Pen pen{whole.list, {whole.size.x, p.unit}, whole.view_proj};        // its shares are those of the board
    const glm::vec2 pointer = whole.size * 0.5f + glm::vec2(f.pointer.x, -f.pointer.y) * whole.size.y * 0.5f;
    const DeskAt under = desk_at(d, whole.size, pointer);
    pen.panel(p.at(0, 0), p.at(p.kWide, p.kHigh), 1, 0.038f);

    const std::string name = capitals(d.title);
    pen.spaced(p.at(0.040f, p.kTabs), 0.050f, kPlain, name, 0.0045f, UiFace::Bold);
    const float after = pen.width(name, 0.050f, UiFace::Bold) + pen.unit(0.0045f * static_cast<float>(name.size()) + 0.020f);
    pen.text(p.at(0.040f, p.kTabs + 0.006f) + glm::vec2(after, 0), 0.0235f, kCyan, d.sub, 0);
    for (size_t i = 0; i < d.pages.size(); ++i) {
        const float x = p.tab(i, d.pages.size());
        const bool chosen = static_cast<int>(i) == d.page, lit = under.page == static_cast<int>(i);
        const glm::vec2 a = p.at(x, p.kTabs - 0.030f), b = p.at(x + p.kTab - 0.006f, p.kTabs + 0.030f);
        if (chosen) pen.list.AddRectFilledMultiColor(pen.at(a), pen.at(b), faded(kAmber, 0), faded(kAmber, 0), faded(kAmber, 0.22f), faded(kAmber, 0.22f)), pen.line({a.x, b.y}, b, kAmber, 2.4f);
        pen.text((a + b) * 0.5f, 0.0255f, chosen ? IM_COL32(255, 255, 255, 255) : lit ? kPlain : kLabel, capitals(d.pages[i]));
    }

    // Over it what he has just been paid. It stays until he leaves: once it was gone after seven seconds, behind this screen, and Philipp had to ask whether he had got his money.
    if (!f.paid.empty()) {
        const glm::vec2 a = p.at(0, -0.076f), b = p.at(p.kWide, -0.012f);
        const float middle = (a.y + b.y) * 0.5f;
        pen.panel(a, b, 1, 0.020f), pen.line({a.x, b.y}, b, kGood, 2.4f);
        const float x = p.at(0.040f, 0).x;
        pen.text({x, middle}, 0.0300f, kGood, "PAID", 0, UiFace::Bold), pen.text({x + pen.unit(0.085f), middle}, 0.0400f, kPlain, f.paid, 0, UiFace::Bold);
        pen.text({p.at(p.kTextTo, 0).x, middle}, 0.0265f, kCyan, f.paid_for, 1);
    }

    // On the left what there is.
    const int first = p.first(d), rows = static_cast<int>(d.rows.size());
    for (int i = first; i < std::min(rows, first + p.kShown); ++i) {
        const HudFacts::Desk::Row& row = d.rows[static_cast<size_t>(i)];
        const float y = p.kRows + p.kStep * static_cast<float>(i - first), middle = y + p.kRow / 2;
        const bool chosen = i == d.row;
        pen.row(p.at(p.kList, y), p.at(p.kListTo, y + p.kRow), chosen, under.row == i);
        pen.icon(p.at(p.kList + 0.038f, middle), pen.unit(0.020f), row.icon, chosen ? kAmber : row.his ? kGood : kCyan);
        pen.text(p.at(p.kList + 0.075f, middle - 0.014f), 0.0285f, kPlain, row.title, 0);
        pen.text(p.at(p.kList + 0.075f, middle + 0.018f), 0.0220f, row.his && !chosen ? kGood : kSoft, row.sub, 0, UiFace::Medium);
        pen.text(p.at(p.kListTo - 0.022f, middle), 0.0300f, kPale, row.value, 1, UiFace::Bold);
    }
    const float below = p.kRows + p.kStep * p.kShown + 0.004f;
    if (rows > first + p.kShown) pen.text(p.at(p.kList + 0.075f, below), 0.0205f, kSoft, std::format("{} more below", rows - first - p.kShown), 0);
    if (first > 0) pen.text(p.at(p.kListTo - 0.022f, below), 0.0205f, kSoft, std::format("{} above", first), 1);

    // On the right all about the chosen one.
    if (d.row < 0 || d.row >= rows) pen.text(p.at(p.kText, 0.190f), 0.030f, kSoft, "There is nothing here just now.", 0, UiFace::Medium);
    else {
        const HudFacts::Desk::Row& row = d.rows[static_cast<size_t>(d.row)];
        pen.spaced(p.at(p.kText, 0.143f), 0.0225f, kAmber, row.kind, 0.0040f);
        pen.text(p.at(p.kText, 0.182f), 0.0470f, kPlain, row.title, 0, UiFace::Bold);
        if (row.his) pen.text(p.at(p.kTextTo, 0.143f), 0.0225f, kGood, "YOURS", 1);
        pen.text(p.at(p.kText, 0.224f), 0.0245f, kCyan, row.by, 0);
        float y = 0.276f;
        for (const std::string& line : pen.wrapped(row.text, 0.0280f, pen.unit(p.kTextTo - p.kText))) pen.text(p.at(p.kText, y), 0.0280f, IM_COL32(207, 227, 240, 255), line, 0, UiFace::Medium), y += 0.0365f;
        y += 0.004f;
        const float third = (p.kTextTo - p.kText) / 3;
        for (size_t i = 0; i < row.facts.size(); ++i) {
            const float x = p.kText + third * static_cast<float>(i % 3), top = y + 0.081f * static_cast<float>(i / 3);
            if (i % 3 == 0) pen.line(p.at(p.kText, top), p.at(p.kTextTo, top), faded(kCyan, 0.30f));
            pen.text(p.at(x, top + 0.023f), 0.0200f, kLabel, capitals(row.facts[i].first), 0);
            // Three names of stations need two lines.
            const std::vector<std::string> lines = pen.wrapped(row.facts[i].second, 0.0285f, pen.unit(third - 0.012f), UiFace::SemiBold);
            const float high = lines.size() > 1 ? 0.0225f : 0.0285f;
            const std::vector<std::string> fit = lines.size() > 1 ? pen.wrapped(row.facts[i].second, high, pen.unit(third - 0.012f), UiFace::SemiBold) : lines;
            for (size_t k = 0; k < std::min<size_t>(fit.size(), 2); ++k) pen.text(p.at(x, top + (fit.size() > 1 ? 0.045f : 0.052f) + 0.022f * static_cast<float>(k)), high, kPlain, fit[k], 0);
        }

        float x = 0.062f;
        for (const int which : {1, -1}) {
            const std::string& says = which > 0 ? row.more : row.less;
            if (says.empty()) continue;         // lit is what one would press: not to give up a job, nor to sell what one has not
            pen.button(p.at(x, p.kFoot - p.kButton.y / 2), p.at(x + p.kButton.x, p.kFoot + p.kButton.y / 2), says, which > 0 || (row.more.empty() && d.page != 1 && (d.page != 0 || row.his)), under.button == which);
            x += p.kButton.x + 0.014f;
        }
        x = std::max(x + 0.012f, 0.262f);
        const std::string all = std::format("1-{}", f.desk.pages.size());
        const auto hint = [&](std::initializer_list<const char*> keys, const std::string& what) {
            glm::vec2 at = p.at(x, p.kFoot);
            for (const char* key : keys) at.x = pen.key(at, key, 0.0205f) + pen.unit(0.006f);
            pen.text(at + glm::vec2(pen.unit(0.004f), 0), 0.0215f, kSoft, what, 0, UiFace::Medium);
            x = (at.x - p.from.x) / p.unit + 0.004f + pen.width(what, 0.0215f, UiFace::Medium) / p.unit + 0.022f;
        };
        if (!row.more.empty() && !row.less.empty()) hint({"D"}, lower(row.more)), hint({"A"}, lower(row.less));
        else if (!row.more.empty() || d.page != 1) hint({"Enter"}, lower(row.more.empty() ? row.less : row.more));
        else hint({"A"}, "give up");
        hint({"W", "S"}, "choose"), hint({all.c_str()}, "pages");
        if (d.page == 0) hint({"Shift"}, "all of it");
    }
    pen.text(p.at(p.kTextTo, p.kFoot - 0.014f), 0.0265f, kPale, f.purse, 1, UiFace::Bold);
    pen.text(p.at(p.kTextTo, p.kFoot + 0.016f), 0.0215f, kSoft, "hold " + f.hold, 1);
    if (!d.says.empty()) pen.text(p.at(p.kText, 0.722f), 0.0265f, d.good ? kGood : kWarn, d.says, 0);

    pen.ring(pointer, pen.unit(0.007f), kPlain, 2), pen.list.AddCircleFilled(pen.at(pointer), pen.unit(0.002f), kPlain);
}
// book-end: desk
