// The kit of the looks: see pen.h. Every function that draws differently in Ice, Ember and Signal asks for the kind here, and nobody else has to.
#include "scenes/space/pen.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <format>
#include <utility>

using glm::vec2;

namespace {

constexpr float kTurn = 6.2831853f;
constexpr float kAgainstAxis = 0.670f;                       // where the line that stands for his own part is, in a comparison
constexpr ImU32 kSofter = IM_COL32(165, 165, 165, 255);      // the picture behind a screen gives less light than it has
vec2 round_at(vec2 m, vec2 r, float turn) { return m + r * vec2(std::sin(turn * kTurn), -std::cos(turn * kTurn)); }       // turn: 0 above, 0.25 at the right

// book-begin: emblems
// Signs of one family: 48 by 48, lines without faces, in the words of an SVG path (M L H V C A Z, never relative).
struct Sign { std::string_view name, path; };
constexpr Sign kSigns[] = {
    {"ore", "M9 35L5 22L16 9L31 6L43 18L40 34L26 43ZM16 9L22 23L5 22M22 23L43 18M22 23L26 43"},
    {"ice", "M24 4V44M7 14L41 34M41 14L7 34M18 7L24 13L30 7M18 41L24 35L30 41M6 22L14 19L12 10M42 26L34 29L36 38M42 22L34 19L36 10M6 26L14 29L12 38"},
    {"plates", "M24 7L43 16L24 25L5 16ZM5 24L24 33L43 24M5 32L24 41L43 32"},
    {"fuel", "M24 5C31 15 37 22 37 30A13 13 0 0 1 11 30C11 22 17 15 24 5ZM17 30A7 7 0 0 0 24 37"},
    {"food", "M24 44V12M24 12C20 9 20 5 24 2C28 5 28 9 24 12M24 21C17 21 13 17 13 11C19 11 24 15 24 21C24 15 29 11 35 11C35 17 31 21 24 21M24 32C17 32 13 28 13 22C19 22 24 26 24 32C24 26 29 22 35 22C35 28 31 32 24 32"},
    {"parts", "M20.6 8.9L20.9 3.2L27.1 3.2L27.4 8.9L32.3 10.9L36.5 7.1L40.900 11.5L37.1 15.7L39.1 20.6L44.8 20.9L44.8 27.1L39.1 27.4L37.1 32.3L40.9 36.5L36.5 40.9L32.3 37.1L27.4 39.1L27.1 44.8L20.9 44.8L20.6 39.1L15.7 37.1L11.5 40.9L7.1 36.5L10.9 32.3L8.9 27.4L3.2 27.1L3.2 20.9L8.9 20.6L10.9 15.7L7.1 11.5L11.5 7.1L15.7 10.9ZM24 17A7 7 0 1 0 24.01 17Z"},
    {"kestrel", "M24 4L26.5 11C33 11 41 9 47 5C45 12 41 16 36 18C34 21 31 23 28 24L27 32L31 44L24 40L17 44L21 32L20 24C17 23 14 21 12 18C7 16 3 12 1 5C7 9 15 11 21.5 11ZM28 24C25.5 25 22.5 25 20 24M12 18L18 17M36 18L30 17"},
    {"laser", "M4 18H22V30H4ZM22 21H30V27H22ZM34 24H45M9 18V13H17V18"},
    {"gun", "M4 17H20V31H4ZM20 20H44V28H20M28 20V28M34 20V28M8 31V37H16V31"},
    {"missile", "M6 20H32L43 24L32 28H6ZM6 20L2 14H12L16 20M6 28L2 34H12L16 28M26 20V28"},
    {"engine", "M8 14H24L38 9V39L24 34H8ZM24 14V34M30 12V36M8 20H24M8 28H24"},
    {"shield", "M24 5L41 11V24C41 34 33 40 24 44C15 40 7 34 7 24V11ZM24 13V36M14 22H34"},
    {"tank", "M12 10H36L40 16V32L36 38H12L8 32V16ZM8 20H40M8 28H40M20 10V5H28V10"},
    {"hold", "M24 5L42 14V34L24 43L6 34V14ZM6 14L24 23L42 14M24 23V43"},
    {"scatter", "M4 17H18V31H4ZM18 20L30 16M18 24H32M18 28L30 32M37 12H43M39 24H45M37 36H43"},
    {"flare", "M24 20V4M24 28V44M20 24H4M28 24H44M21 21L11 11M27 21L37 11M21 27L11 37M27 27L37 37"},
    {"habitat", "M24 4A20 20 0 1 0 24.01 4ZM24 10A14 14 0 1 0 24.01 10ZM24 19.5A4.5 4.5 0 1 0 24.01 19.5ZM24 10V19.5M24 28.5V38M10 24H19.5M28.5 24H38"},
    {"farm", "M4 37A20 20 0 0 1 44 37ZM24 37V23M24 29C19 29 16 27 16 22C21 22 24 24 24 29M24 26C29 26 32 24 32 19C27 19 24 21 24 26M4 42H44"},
    {"watch", "M10 42H38M13 42L16 22H32L35 42M12 22V7H18V13H21V7H27V13H30V7H36V22ZM24 29V35"},
    {"raider", "M8 12C13 7 35 7 40 12L38 26L32 31V39H16V31L10 26ZM15 19L21 22L16 25ZM33 19L27 22L32 25ZM24 27V31M20 39V34M28 39V34"},
    {"person", "M24 6A8 8 0 1 0 24.01 6ZM8 43C8 31 15 27 24 27C33 27 40 31 40 43"},
    {"nest", "M4 42L13 9L22 24L31 6L44 42ZM20 42V33H28V42"},
    {"target", "M24 9A15 15 0 1 0 24.01 9ZM24 3V15M24 33V45M3 24H15M33 24H45"},
    {"smuggled", "M4 24L14 13H34L44 24L34 35H14ZM6 42L42 6"},
    {"fitting", "M30 6A12 12 0 0 0 19 22L6 35L13 42L26 29A12 12 0 0 0 42 18L34 21L27 14Z"},
    {"leave", "M26 6H6V42H26M18 24H44M35 15L44 24L35 33"},
    {"credits", "M24 4L41 14V34L24 44L7 34V14ZM30 18A8 8 0 1 0 30 30"},
    {"radio", "M6 20V28M13 14V34M20 8V40M27 16V32M34 11V37M41 20V28"},
    {"left button", "M12 20C12 8 36 8 36 20V32C36 46 12 46 12 32ZM12 22H36M24 11V22M15 20C15 14 19 12.5 22 12V20ZM17 19C17 16 19 14.5 21 14V19Z"},
    {"right button", "M12 20C12 8 36 8 36 20V32C36 46 12 46 12 32ZM12 22H36M24 11V22M33 20C33 14 29 12.5 26 12V20ZM31 19C31 16 29 14.5 27 14V19Z"},
    {"danger", "M24 6L45 42H3ZM24 18V30M24 35V37.5"},
    {"ship", "M24 4L29 18L30 26L44 34V39L30 36L28 42H20L18 36L4 39V34L18 26L19 18ZM21.5 21H26.5M24 26V36"},
    {"smelter", "M5 42V24L16 30V24L27 30V6H35V30L43 24V42ZM12 36H17M23 36H28M34 36H39"},
    {"store", "M5 42V17L24 6L43 17V42ZM13 42V24H35V42M13 30H35M13 36H35"},
    {"power", "M24 3V11M24 37V45M3 24H11M37 24H45M9.2 9.2L14.8 14.8M33.2 33.2L38.8 38.8M38.8 9.2L33.2 14.8M14.8 33.2L9.2 38.8M24 15A9 9 0 1 0 24.01 15Z"},
    {"unlisted", "M8 42V16L30 9V42ZM30 20L41 25V42H30M14 22H20M14 30H20M4 42H45"},
    {"corvette", "M4 27L10 20H32L45 25L32 31H10ZM14 20V14H20V20M25 20V16H30V20M6 31V36H13V31M17 25.5H30"},
    {"racks", "M4 10H44M12 10V16M34 10V16M6 16H32L42 21L32 26H6ZM12 26V32M34 26V32M6 32H32L42 37L32 42H6Z"},
    {"triggers", "M12 20C12 8 36 8 36 20V32C36 46 12 46 12 32ZM12 22H36M24 11V22"},
};
// book-end: emblems

// An arc as SVG means it, from a to b with one radius, into the path of the list.
void arc_to(ImDrawList& list, vec2 a, vec2 b, float r, bool large, bool sweep, const auto& place)
{
    const vec2 half = (a - b) * 0.5f;
    const float d = glm::length(half);
    if (d < 1e-5f) return;
    r = std::max(r, d);
    const float away = std::sqrt(std::max(r * r - d * d, 0.0f)) * (large == sweep ? -1.0f : 1.0f);
    const vec2 m = (a + b) * 0.5f + away * vec2(half.y, -half.x) / d;
    const float from = std::atan2(a.y - m.y, a.x - m.x);
    float over = std::atan2(b.y - m.y, b.x - m.x) - from;
    if (sweep && over <= 0) over += kTurn;
    if (!sweep && over >= 0) over -= kTurn;
    const int steps = std::max(4, static_cast<int>(std::abs(over) * 7));
    for (int i = 1; i <= steps; ++i) { const float t = from + over * static_cast<float>(i) / static_cast<float>(steps); list.PathLineTo(place(m + r * vec2(std::cos(t), std::sin(t)))); }
}

// The next letter of these words, from `at` on: a degree sign is two bytes.
std::string_view letter_at(std::string_view words, size_t at)
{
    size_t end = at + 1;
    while (end < words.size() && (static_cast<unsigned char>(words[end]) & 0xC0) == 0x80) ++end;
    return words.substr(at, end - at);
}

// For tests (PenWords). m: as for Pen::write, but x is where they begin.
void kept(vec2 m, float wide, float em, float capital, const std::string& words)
{
    if (!pen_words) return;
    const float up = 0.5f * capital * em, low = up + 0.1f * em;
    pen_words->push_back({words, {{m.x, m.y - up}, {m.x + wide, m.y - up}, {m.x + wide, m.y + low}, {m.x, m.y + low}}, em});
}

ImU32 between(ImU32 a, ImU32 b, float t)
{
    ImU32 out = 0;
    for (int k = 0; k < 32; k += 8) out |= static_cast<ImU32>(std::lround(glm::mix(static_cast<float>(a >> k & 255), static_cast<float>(b >> k & 255), t))) << k;
    return out;
}

}   // namespace

// ---------------------------------------------------------------- letters

// book-begin: write
float Pen::wide(const std::string& words, const Letters& t) const
{
    const float size = unit(t.high) * ui_face_measures(t.face).size;
    const std::string shown = t.capitals ? capitals(words) : words;
    const float plain = ui_face(t.face)->CalcTextSizeA(size, 1e9f, 0, shown.c_str()).x;
    return t.gap == 0 || shown.empty() ? plain : plain + unit(t.high) * t.gap * static_cast<float>(shown.size() - 1);
}
void Pen::write(vec2 m, const Letters& t, ImU32 c, const std::string& words, float align)
{
    if (words.empty()) return;
    const UiFaceMeasures is = ui_face_measures(t.face);
    const float em = unit(t.high), size = em * is.size;
    const std::string shown = t.capitals ? capitals(words) : words;
    ImFont* font = ui_face(t.face);
    vec2 at = {m.x - (align == 0 ? 0 : wide(words, t) * align), std::round(m.y + em * (is.capital * 0.5f - is.line))};
    kept({at.x, m.y}, pen_words ? wide(words, t) : 0, em, is.capital, shown);
    const int first = list.VtxBuffer.Size;
    const auto count = [&] { if (pen_words) pen_words->back().drawn = (list.VtxBuffer.Size - first) / 4; };
    if (t.gap == 0) { list.AddText(font, size, {std::round(at.x), at.y}, c, shown.c_str()); return count(); }
    for (size_t i = 0; i < shown.size();) {
        const std::string_view one = letter_at(shown, i);
        const char *from = one.data(), *to = from + one.size();
        list.AddText(font, size, {at.x, at.y}, c, from, to);
        at.x += font->CalcTextSizeA(size, 1e9f, 0, from, to).x + em * t.gap, i += one.size();
    }
    count();
}
void Pen::figures(vec2 m, const Letters& t, ImU32 c, const std::string& number, float align)
{
    const UiFaceMeasures is = ui_face_measures(t.face);
    const float em = unit(t.high), size = em * is.size;
    ImFont* font = ui_face(t.face);
    const auto one_wide = [&](std::string_view one) { return font->CalcTextSizeA(size, 1e9f, 0, one.data(), one.data() + one.size()).x; };
    const float zero = one_wide("0");
    const auto figure = [](std::string_view one) { return one[0] >= '0' && one[0] <= '9'; };
    const auto room = [&](std::string_view one) { return (figure(one) ? zero : one_wide(one)) + em * t.gap; };
    float all = 0;
    for (size_t i = 0; i < number.size(); i += letter_at(number, i).size()) all += room(letter_at(number, i));
    vec2 at = {m.x - all * align, std::round(m.y + em * (is.capital * 0.5f - is.line))};
    kept({at.x, m.y}, all, em, is.capital, number);
    for (size_t i = 0; i < number.size();) {
        const std::string_view one = letter_at(number, i);
        list.AddText(font, size, {at.x + (figure(one) ? (zero - one_wide(one)) * 0.5f : 0), at.y}, c, one.data(), one.data() + one.size());
        at.x += room(one), i += one.size();
    }
}
// book-end: write
std::vector<std::string> Pen::lines(const std::string& words, const Letters& t, float room) const
{
    std::vector<std::string> out(1);
    for (size_t i = 0; i < words.size();) {
        const size_t end = std::min(words.find(' ', i), words.size());
        const std::string word = words.substr(i, end - i), next = out.back().empty() ? word : out.back() + " " + word;
        if (!out.back().empty() && wide(next, t) > room) out.push_back(word);
        else out.back() = next;
        i = end + 1;
    }
    return out;
}
float Pen::paragraph(vec2 from, const Letters& t, ImU32 c, const std::string& words, float room, float step)
{
    for (const std::string& line : lines(words, t, room)) write(from, t, c, line), from.y += unit(t.high) * step;
    return from.y;
}

// ---------------------------------------------------------------- what lies below

void Pen::behind()
{
    if (out_of_focus) list.AddImage(out_of_focus, {0, 0}, {size.x, size.y}, {0, 0}, {1, 1}, kSofter);
    list.AddRectFilled({0, 0}, {size.x, size.y}, look().ground);
}
void Pen::behind(vec2 a, vec2 b, float soft)
{
    // Nine pieces: full in the middle, going down to nothing at the edges that do not lie at the edge of the picture.
    const float x[] = {a.x, a.x <= 0 ? a.x : a.x + soft, b.x >= size.x ? b.x : b.x - soft, b.x}, y[] = {a.y, a.y <= 0 ? a.y : a.y + soft, b.y >= size.y ? b.y : b.y - soft, b.y};
    const auto full = [&](int i, int k) { return (i == 1 || i == 2 || x[i] <= 0 || x[i] >= size.x) && (k == 1 || k == 2 || y[k] <= 0 || y[k] >= size.y); };
    for (const bool picture : {true, false}) {
        if (picture && !out_of_focus) continue;
        const ImU32 c = picture ? kSofter : look().ground;
        list.PushTexture(picture ? ImTextureRef(out_of_focus) : ImGui::GetIO().Fonts->TexRef);
        const ImVec2 white = ImGui::GetDrawListSharedData() ? ImGui::GetFontTexUvWhitePixel() : ImVec2(0, 0);
        for (int i = 0; i < 3; ++i) {
            for (int k = 0; k < 3; ++k) {
                if (x[i + 1] - x[i] < 0.5f || y[k + 1] - y[k] < 0.5f) continue;
                list.PrimReserve(6, 4);
                const auto base = static_cast<ImDrawIdx>(list._VtxCurrentIdx);
                // A corner piece is cut so that its light falls off evenly to both sides.
                const bool turned = full(i, k) != full(i + 1, k + 1) ? false : true;
                for (const int n : turned ? std::array<int, 6>{0, 1, 3, 1, 2, 3} : std::array<int, 6>{0, 1, 2, 0, 2, 3}) list.PrimWriteIdx(static_cast<ImDrawIdx>(base + n));
                for (const glm::ivec2 d : {glm::ivec2(0, 0), glm::ivec2(1, 0), glm::ivec2(1, 1), glm::ivec2(0, 1)}) {
                    const ImVec2 p = {x[i + d.x], y[k + d.y]};
                    list.PrimWriteVtx(p, picture ? ImVec2(p.x / size.x, p.y / size.y) : white, full(i + d.x, k + d.y) ? c : c & ~IM_COL32_A_MASK);
                }
            }
        }
        list.PopTexture();
    }
}
void Pen::air(vec2 a, vec2 b, float share)
{
    const float soft = std::min({unit(px(44)), 0.5f * (b.x - a.x), 0.5f * (b.y - a.y)});
    const float x[] = {a.x, a.x + soft, b.x - soft, b.x}, y[] = {a.y, a.y + soft, b.y - soft, b.y};
    const ImU32 dark = faded(look().air, share), none = dark & ~IM_COL32_A_MASK;
    const auto c = [&](int i, int k) { return (i == 1 || i == 2) && (k == 1 || k == 2) ? dark : none; };
    for (int i = 0; i < 3; ++i) for (int k = 0; k < 3; ++k) list.AddRectFilledMultiColor({x[i], y[k]}, {x[i + 1], y[k + 1]}, c(i, k), c(i + 1, k), c(i + 1, k + 1), c(i, k + 1));
}
void Pen::hair(vec2 from, float to, bool strong) { const float h = std::max(1.0f, std::round(unit(px(2)))); list.AddRectFilled({from.x, from.y}, {to, from.y + h}, strong ? look().line : look().hair); }

// ---------------------------------------------------------------- rows, headings, keys, the button

// book-begin: row
void Pen::row(vec2 a, vec2 b, Row is)
{
    const DisplayLook& l = look();
    const auto band = [&](ImU32 from, ImU32 to) { list.AddRectFilledMultiColor(at(a), at(b), from, to, to, from); };
    if (l.kind == LookKind::Ember && is == Row::Plain) band(faded(l.lit, 0.17f), faded(l.lit, 0.06f));
    if (is == Row::Lit) band(faded(l.lit, 0.20f), faded(l.lit, 0.08f));
    if (is != Row::Open && is != Row::Chosen) return;
    const bool chosen = is == Row::Chosen;
    band(chosen ? l.chosen : l.open, chosen ? l.chosen_end : l.open_end);
    const float mark = unit(px(6));
    if (l.kind == LookKind::Ice && !chosen) list.AddRectFilled(at(a), {a.x + mark, b.y}, l.lit);
    if (l.kind == LookKind::Ember) {                                                       // its end points to what belongs to it
        const float r = (b.y - a.y) * 0.5f, x = std::min(r * 0.62f, unit(px(28)));
        list.AddTriangleFilled({b.x, a.y}, {b.x + x, a.y + r}, {b.x, b.y}, chosen ? l.chosen_end : l.open_end);
    }
    if (l.kind == LookKind::Signal) list.AddRectFilled({a.x - mark, a.y}, {a.x, b.y}, l.button), list.AddRectFilled({a.x - mark, b.y - unit(px(3))}, at(b), l.button);
}
ImU32 Pen::ink(Row is, ImU32 plain) { return is == Row::Chosen ? look().on_chosen : is == Row::Open ? look().on_open : plain; }
// book-end: row

// book-begin: head
std::pair<vec2, vec2> way_back_at(vec2 size)
{
    const float y = look().kind == LookKind::Ice ? 82.0f : look().kind == LookKind::Ember ? 89.0f : 104.0f, unit = size.y / 1440;
    return {vec2(Pen::kSide * 1440 - 20, y - 40) * unit, vec2(Pen::kSide * 1440 + 170, y + 40) * unit};
}
static float head_line(vec2 size, bool back) { return (look().kind == LookKind::Ice ? (back ? 232.0f : 200.0f) : look().kind == LookKind::Ember ? 156.0f : 196.0f) * size.y / 1440; }
float head_ends_at(vec2 size, bool back) { return head_line(size, back) + (look().kind == LookKind::Signal ? 50.0f : 48.0f) * size.y / 1440; }
float Pen::head(const Head& is)
{
    const DisplayLook& l = look();
    const auto p = [&](float x, float y) { return vec2(x, y) * unit(px(1)); };
    const float side = kSide * 1440, y = (way_back_at(size).first.y + way_back_at(size).second.y) * 0.5f, right = size.x - p(side, 0).x;
    float x = p(side, 0).x;
    if (is.back) {
        const float cap = tap({x, y}, "Esc");
        write({cap + unit(px(14)), y}, l.type.sentence, is.lit ? l.title : l.text, "back");
    }
    vec2 title = {x, y};
    if (l.kind == LookKind::Ice) title.y = is.back ? p(0, 166).y : p(0, 130).y;
    else if (is.back) title.x = p(l.kind == LookKind::Ember ? 300.0f : 380.0f, 0).x;
    write(title, l.type.heading, l.title, is.name);
    x = title.x + wide(is.name, l.type.heading) + unit(px(l.kind == LookKind::Ice ? 84 : 46));
    if (!is.sign.empty()) emblem({x + unit(px(26)), title.y}, unit(px(l.kind == LookKind::Ice ? 74 : 50)), is.sign, l.lit), x += unit(px(l.kind == LookKind::Ice ? 92 : 68));
    if (l.kind == LookKind::Ice && !is.note.empty()) write({x, title.y - unit(px(20))}, l.type.name, l.value, is.about), write({x, title.y + unit(px(24))}, l.type.label, l.label, is.note);
    else write({x, title.y + unit(px(l.kind == LookKind::Ice ? 0 : 8))}, l.type.sentence, l.kind == LookKind::Ice ? l.value : l.label, is.note.empty() ? is.about : is.about + ", " + is.note);
    // At the right, the first of them outermost.
    x = right;
    for (const auto& [label, value] : is.has) {
        const bool under = l.kind == LookKind::Signal;
        write({x, title.y + unit(px(under ? 50 : -44))}, l.type.group, l.label, label, 1);
        // "4 of 16 t": only what he has is large.
        const size_t of = std::min(value.find(" of "), value.size());
        const std::string has = value.substr(0, of), rest = of < value.size() ? value.substr(of + 1) : "";
        Letters small = l.type.sentence;
        small.high = px(34);
        const float y = title.y + unit(px(under ? -6 : 6)), beside = rest.empty() ? 0 : wide(rest, small) + unit(px(14));
        figures({x - beside, y}, l.type.figure, l.value, has);
        write({x, y + unit(0.35f * (l.type.figure.high - small.high))}, small, l.label, rest, 1);
        x -= std::max(wide(label, l.type.group), wide(has, l.type.figure) + beside) + unit(px(86));
    }
    const float line_ = head_line(size, is.back), left = p(side, 0).x;
    if (l.kind == LookKind::Signal) {                                       // the crosses of its grid instead of a line
        for (const float at_ : {left, title.x, size.x * 0.5f, right}) line({at_ - unit(px(9)), line_}, {at_ + unit(px(9)), line_}, l.quiet), line({at_, line_ - unit(px(9))}, {at_, line_ + unit(px(9))}, l.quiet);
        return head_ends_at(size, is.back);
    }
    hair({left, line_}, right, true);
    if (l.kind == LookKind::Ember) for (int i = 0; left + unit(px(16)) * static_cast<float>(i) <= right; ++i) list.AddRectFilled({left + unit(px(16)) * static_cast<float>(i), line_}, {left + unit(px(16)) * static_cast<float>(i) + thin(), line_ + unit(px(i % 10 == 0 ? 11.0f : 6.0f))}, l.line);
    return head_ends_at(size, is.back);
}
// book-end: head

float Pen::group(vec2 from, float to, const std::string& words, const std::string& right)
{
    const DisplayLook& l = look();
    write(from, l.type.group, l.label, words);
    if (!right.empty()) write({to, from.y}, l.kind == LookKind::Ember ? l.type.group : l.type.label, l.label, right, 1);
    const float y = from.y + unit(px(l.kind == LookKind::Ice ? 30 : 32));
    if (l.kind == LookKind::Ice && right.empty()) hair({from.x + wide(words, l.type.group) + unit(px(24)), from.y}, to, true);
    if (l.kind == LookKind::Signal) hair({from.x, y}, to);
    return y;
}

void Pen::press(vec2 a, vec2 b, const std::string& words, const char* key, bool lit, bool can)
{
    const DisplayLook& l = look();
    const float k = unit(px(l.kind == LookKind::Ice ? 26 : 22));
    ImVec2 shape[6] = {at(a), {b.x, a.y}, {b.x, b.y}, {a.x, b.y}};
    int many = 4;
    if (l.kind == LookKind::Ice) shape[2] = {b.x, b.y - k}, shape[3] = {b.x - k, b.y}, shape[4] = {a.x, b.y}, many = 5;
    if (l.kind == LookKind::Ember) shape[0] = {a.x + k, a.y}, shape[1] = {b.x, a.y}, shape[2] = {b.x, b.y - k}, shape[3] = {b.x - k, b.y}, shape[4] = {a.x, b.y}, shape[5] = {a.x, a.y + k}, many = 6;
    if (can) {
        const int first = list.VtxBuffer.Size;
        list.AddConvexPolyFilled(shape, many, lit ? between(l.button, IM_COL32_WHITE, 0.25f) : l.button);
        for (int i = first; i < list.VtxBuffer.Size; ++i) {                                  // from its upper edge to its lower one
            ImDrawVert& v = list.VtxBuffer[i];
            const ImU32 c = between(l.button, l.button_end, std::clamp((v.pos.y - a.y) / (b.y - a.y), 0.0f, 1.0f));
            v.col = ((lit ? between(c, IM_COL32_WHITE, 0.25f) : c) & ~IM_COL32_A_MASK) | (v.col & IM_COL32_A_MASK);
        }
    } else {
        list.AddConvexPolyFilled(shape, many, faded(l.label, 0.10f)), list.AddPolyline(shape, many, l.hair, ImDrawFlags_Closed, thin());
    }
    const ImU32 c = can ? l.on_button : l.quiet;
    const float y = (a.y + b.y) * 0.5f, cap = key ? wide(key, l.type.key) + unit(px(26)) : 0, gap = key ? unit(px(22)) : 0, all = cap + gap + wide(words, l.type.button);
    float x = (a.x + b.x - all) * 0.5f;
    if (key) {
        const float h = unit(px(22));
        if (l.kind == LookKind::Ember) list.AddRectFilled({x, y - h}, {x + cap, y + h}, c, unit(px(5)));
        else list.AddRect({x, y - h}, {x + cap, y + h}, c, l.kind == LookKind::Signal ? unit(px(3)) : 0, 0, std::max(1.0f, unit(px(2))));
        write({x + cap * 0.5f, y}, l.type.key, l.kind == LookKind::Ember ? (can ? l.button : l.ground) : c, key, 0.5f);
    }
    write({x + cap + gap, y}, l.type.button, c, words);
}
float Pen::tap(vec2 m, const std::string& key, float scale)
{
    const DisplayLook& l = look();
    Letters t = l.type.key;
    t.high *= scale;
    const float cap = std::max(wide(key, t) + unit(px(22 * scale)), unit(px(42 * scale))), h = unit(px(21 * scale)), edge = l.kind == LookKind::Ember ? 5.0f : l.kind == LookKind::Signal ? 3.0f : 0.0f;
    list.AddRect({m.x, m.y - h}, {m.x + cap, m.y + h}, faded(l.kind == LookKind::Ice ? l.lit : l.label, l.kind == LookKind::Ice ? 0.55f : 1), unit(px(edge)), 0, std::max(1.0f, unit(px(2))));
    write({m.x + cap * 0.5f, m.y}, t, l.kind == LookKind::Ice ? l.value : l.title, key, 0.5f);
    return m.x + cap;
}
float Pen::hint(vec2 m, std::initializer_list<const char*> keys, const std::string& does)
{
    for (const char* key : keys) m.x = tap(m, key) + unit(px(8));
    write({m.x + unit(px(6)), m.y}, look().type.label, look().text, does);
    return m.x + unit(px(6)) + wide(does, look().type.label) + unit(px(46));
}

// ---------------------------------------------------------------- pictures

std::vector<std::string_view> emblems()
{
    std::vector<std::string_view> out;
    for (const Sign& s : kSigns) out.push_back(s.name);
    return out;
}
void Pen::emblem(vec2 m, float wide_, std::string_view name, ImU32 c) { emblem(m, wide_, name, c, std::max(1.2f, wide_ / 48 * (look().kind == LookKind::Ember ? 2.6f : 2.1f))); }
void Pen::emblem(vec2 m, float wide_, std::string_view name, ImU32 c, float thick)
{
    const auto* sign = std::ranges::find(kSigns, name, &Sign::name);
    if (sign == std::end(kSigns)) return;
    const float k = wide_ / 48;
    const auto place = [&](vec2 p) { return at(m + (p - 24.0f) * k); };
    const char* s = sign->path.data();
    const char* const end = s + sign->path.size();
    const auto number = [&] { char* after = nullptr; const float f = std::strtof(s, &after); s = after == s ? s + 1 : after; return f; };
    vec2 here = {}, begin = {};
    bool open = false;
    const auto finish = [&](bool closed) { if (open) list.PathStroke(c, closed ? ImDrawFlags_Closed : 0, thick); open = false; };
    for (char does = 0; s < end;) {
        while (s < end && (*s == ' ' || *s == ',')) ++s;
        if (s < end && *s >= 'A' && *s <= 'Z') does = *s++;
        switch (does) {
        case 'M': finish(false), here.x = number(), here.y = number(), begin = here, list.PathClear(), list.PathLineTo(place(here)), open = true, does = 'L'; break;
        case 'L': here.x = number(), here.y = number(), list.PathLineTo(place(here)); break;
        case 'H': here.x = number(), list.PathLineTo(place(here)); break;
        case 'V': here.y = number(), list.PathLineTo(place(here)); break;
        case 'C': { vec2 p[3]; for (vec2& q : p) q.x = number(), q.y = number(); list.PathBezierCubicCurveTo(place(p[0]), place(p[1]), place(p[2]), 10), here = p[2]; break; }
        case 'A': { const float r = number(); number(), number(); const bool large = number() > 0.5f, sweep = number() > 0.5f; vec2 to; to.x = number(), to.y = number(); arc_to(list, here, to, r, large, sweep, place), here = to; break; }
        case 'Z': finish(true), here = begin, does = 0; break;
        default: ++s; break;
        }
    }
    finish(false);
}
void Pen::holo(const HoloPicture& p, vec2 m, float wide_, ImU32 c)
{
    if (p) list.AddImage(p.id, at(m - wide_ * 0.5f), at(m + wide_ * 0.5f), at(p.from), at(p.to), c);
}

// ---------------------------------------------------------------- limits

// book-begin: limits
void Pen::meter(vec2 a, float w, float share, ImU32 c, float added)
{
    const DisplayLook& l = look();
    const float freed = std::clamp(-added, 0.0f, std::clamp(share, 0.0f, 1.0f));
    share = std::clamp(share, 0.0f, 1.0f) - freed, added = std::clamp(added, 0.0f, 1 - share);
    if (l.kind == LookKind::Ice) {                                       // a bar of light
        const float h = unit(px(8));
        list.AddRectFilled(at(a), {a.x + w, a.y + h}, faded(l.lit, 0.16f));
        if (share > 0) list.AddRectFilled(at(a), {a.x + w * share, a.y + h}, c);
        if (added > 0) list.AddRectFilled({a.x + w * share, a.y - h * 0.5f}, {a.x + w * (share + added), a.y + h * 1.5f}, l.added);
        return;
    }
    // Ember: a scale with longer strokes; Signal: a tick for each part.
    const bool ember = l.kind == LookKind::Ember;
    const float step = unit(px(ember ? 7.5f : 9.0f)), h = unit(px(ember ? 16 : 18)), thick = ember ? unit(px(2.6f)) : step * 0.68f;
    const int many = std::max(8, static_cast<int>(w / step));
    for (int i = 0; i < many; ++i) {
        const float x = a.x + w * static_cast<float>(i) / static_cast<float>(many), t = (static_cast<float>(i) + 0.5f) / static_cast<float>(many);
        const ImU32 is = t <= share ? c : t <= share + freed ? faded(c, 0.48f) : t <= share + added ? l.added : faded(l.lit, ember ? 0.26f : 0.18f);
        const float high = ember && i % 5 != 0 ? h * 0.62f : h;
        list.AddRectFilled({x, a.y + h - high}, {x + thick, a.y + h}, is);
    }
}
void Pen::dial(vec2 m, float r, float share, ImU32 c, float added, float warns)
{
    const DisplayLook& l = look();
    // From lower left over the top to lower right: three quarters of a round.
    const auto turn = [](float t) { return -0.375f + 0.75f * t; };
    const auto arc = [&](float r0, float from, float to, ImU32 colour, float thick) {
        if (to <= from) return;
        const int steps = std::max(3, static_cast<int>((to - from) * 72));
        for (int i = 0; i <= steps; ++i) list.PathLineTo(at(round_at(m, vec2(r0), turn(glm::mix(from, to, static_cast<float>(i) / static_cast<float>(steps))))));
        list.PathStroke(colour, 0, thick);
    };
    const float thick = r * 0.17f, freed = std::clamp(-added, 0.0f, std::clamp(share, 0.0f, 1.0f));
    share = std::clamp(share, 0.0f, 1.0f) - freed, added = std::clamp(added, 0.0f, 1 - share);
    arc(r * 0.86f, 0, 1, faded(l.lit, 0.13f), thick), arc(r * 0.86f, share, share + freed, faded(c, 0.42f), thick);
    arc(r * 0.86f, 0, share, c, thick), arc(r * 0.86f, share, share + added, share + added > warns ? l.danger : l.added, thick);
    if (warns < 1) arc(r * 1.06f, warns, 1, l.danger, std::max(1.5f, r * 0.030f));
    for (int i = 0; i <= 20; ++i) {
        const float t = static_cast<float>(i) / 20, out = i % 5 == 0 ? 1.18f : 1.11f;
        line(round_at(m, vec2(r * 1.04f), turn(t)), round_at(m, vec2(r * out), turn(t)), t > warns ? faded(l.danger, 0.9f) : faded(l.lit, i % 5 == 0 ? 0.8f : 0.45f), 1.1f);
    }
    line(round_at(m, vec2(r * 0.70f), turn(share + added)), round_at(m, vec2(r * 1.02f), turn(share + added)), l.title, 2.4f);
}
void Pen::limit(vec2 a, vec2 b, const Limit& is)
{
    const DisplayLook& l = look();
    const float most = std::max(is.most, 1e-3f), now = is.now / most, with = is.with / most, add = with - now;
    const bool over = with > 1.0001f, other = is.was != is.has;
    const ImU32 strong = over ? l.danger : l.value, used = now > 1.0001f && over ? l.danger : l.used;
    if (l.kind == LookKind::Ember) {
        const float r = std::min((b.y - a.y) * 0.5f, unit(px(84)));
        const vec2 m = {a.x + r * 1.18f, (a.y + b.y) * 0.5f + r * 0.12f};
        dial(m, r * 0.86f, now, used, add, over ? 0.999f : 1.0f);
        Letters big = l.type.number;
        big.high = px(46);
        figures({m.x, m.y - r * 0.02f}, fitted(is.has, big, r * 1.02f, px(34)), strong, is.has, 0.5f);
        write({m.x, m.y + r * 0.38f}, l.type.label, l.label, is.of, 0.5f);
        const float x = m.x + r * 1.28f;
        Letters name = l.type.group;
        name.high = px(27);
        write({x, m.y - r * 0.40f}, name, l.title, is.name);
        if (other) write({x, m.y + r * 0.08f}, l.type.label, l.text, "now " + is.was);
        if (!is.note.empty()) write({x, m.y + r * (other ? 0.50f : 0.08f)}, l.type.label, over ? l.danger : l.label, is.note);
        return;
    }
    const float y = a.y + unit(px(26));
    if (l.kind == LookKind::Ice) {
        write({a.x, y}, l.type.group, l.label, is.name);
        const float x = b.x - wide(is.of, l.type.label);
        write({x, y + unit(px(4))}, l.type.label, l.label, is.of), figures({x - unit(px(10)), y - unit(px(2))}, l.type.number, over ? l.danger : l.title, is.has);
        const float top = y + unit(px(38)), h = unit(px(16)), w = b.x - a.x, full = std::min(std::min(now, with), 1.0f);
        list.AddRectFilled({a.x, top}, {b.x, top + h}, faded(l.lit, 0.16f)), list.AddRectFilled({a.x, top}, {a.x + w * full, top + h}, used);
        if (add > 0 && now < 1) list.AddRectFilled({a.x + w * full, top - h * 0.25f}, {a.x + w * std::min(with, 1.0f), top + h * 1.25f}, over ? l.danger : l.added);
        if (add < 0 && with < 1) list.AddRect({a.x + w * full, top}, {a.x + w * std::min(now, 1.0f), top + h}, l.used, 0, 0, std::max(1.0f, unit(px(2))));         // what would be free again
        list.AddRectFilled({b.x - unit(px(3)), top - h * 0.6f}, {b.x, top + h * 1.6f}, l.title);
        for (int i = 0; i <= 8; ++i) list.AddRectFilled({a.x + w * static_cast<float>(i) / 8, top + h * 1.7f}, {a.x + w * static_cast<float>(i) / 8 + thin(), top + h * (i % 2 == 0 ? 2.3f : 2.0f)}, l.line);
        const float below = top + h * 3.9f;
        if (other) write({b.x, below}, l.type.label, l.label, "now " + is.was, 1);
        if (!is.note.empty()) write({a.x, below}, l.type.label, over ? l.danger : l.label, is.note);
    } else {
        // In a narrow picture what is less important is left out: the sign says that it is too much, and the ticks say how much it is now.
        write({a.x, y}, l.type.label, l.label, is.name);
        float x = b.x - wide(is.note, l.type.label);
        if (over) emblem({std::max(x - unit(px(26)), a.x + wide(is.name, l.type.label) + unit(px(28))), y}, unit(px(30)), "danger", l.danger), x -= unit(px(44));
        if (!is.note.empty() && x > a.x + wide(is.name, l.type.label) + unit(px(12))) write({b.x, y}, l.type.label, over ? l.danger : l.label, is.note, 1);
        const float line = y + unit(px(50)), number = std::max(figures_wide(is.has, l.type.figure), wide(is.has, l.type.figure));
        figures({a.x, line}, l.type.figure, strong, is.has, 0), write({a.x + number + unit(px(16)), line + unit(px(10))}, l.type.sentence, l.text, is.of);
        if (const std::string now_ = "now " + is.was; other && a.x + number + wide(is.of, l.type.sentence) + wide(now_, l.type.label) + unit(px(36)) < b.x) write({b.x, line + unit(px(12))}, l.type.label, l.label, now_, 1);
        meter({a.x, line + unit(px(42))}, b.x - a.x, now, used, add);
        list.AddRectFilled({b.x, line + unit(px(36))}, {b.x + unit(px(3)), line + unit(px(66))}, over ? l.danger : l.title);
    }
}
// book-end: limits

void Pen::against(vec2 a, float w, const Against& is)
{
    const DisplayLook& l = look();
    const bool good = is.better > 0, same = is.better == 0;
    const float right = a.x + w, x = a.x + w * 0.645f, much = std::min(std::abs(is.better), 1.0f);
    write(a, l.type.label, l.text, is.name);
    Letters number = l.type.number;
    number.high = px(l.kind == LookKind::Ember ? 34.0f : 32.0f);
    const float at_ = w * (l.kind == LookKind::Ice ? 0.615f : l.kind == LookKind::Ember ? 0.570f : 0.550f);
    write({a.x + at_, a.y}, fitted(is.value, number, at_ - wide(is.name, l.type.label) - unit(px(18)), px(26)), l.value, is.value, 1);      // its units differ from line to line: there is no column to be kept
    if (l.kind == LookKind::Ice) {
        const float r = unit(px(10));
        if (!same) {
            const vec2 m = {x + r * 1.5f, a.y};
            const ImVec2 up[] = {{m.x - r, m.y + r * 0.7f}, {m.x + r, m.y + r * 0.7f}, {m.x, m.y - r}}, down[] = {{m.x - r, m.y - r * 0.7f}, {m.x + r, m.y - r * 0.7f}, {m.x, m.y + r}};
            if (good) list.AddConvexPolyFilled(up, 3, l.title); else list.AddPolyline(down, 3, l.label, ImDrawFlags_Closed, thin());
        }
        write({x + r * 4, a.y}, l.type.label, good ? l.title : l.label, is.than);
        return;
    }
    // A line in the middle is what he has: filled and to the right is better, hollow and to the left is worse.
    const float m = a.x + w * kAgainstAxis, reach = w * 0.090f, h = unit(px(9));
    list.AddRectFilled({m - thin(), a.y - h * 1.9f}, {m + thin(), a.y + h * 1.9f}, l.title);
    if (good) list.AddRectFilled({m, a.y - h * 0.8f}, {m + reach * std::max(much, 0.12f), a.y + h * 0.8f}, l.kind == LookKind::Ember ? l.lit : l.title);
    else if (!same) list.AddRect({m - reach * std::max(much, 0.12f), a.y - h * 0.8f}, {m, a.y + h * 0.8f}, l.title, 0, 0, std::max(1.0f, unit(px(2))));
    write({right, a.y}, l.type.label, good ? (l.kind == LookKind::Ember ? l.value : l.title) : l.text, is.than, 1);
}

// book-begin: ring
void Pen::ring(vec2 m, vec2 r, float share, ImU32 c, int half)
{
    const DisplayLook& l = look();
    share = std::clamp(share, 0.0f, 1.0f);
    const int many = l.kind == LookKind::Signal ? 120 : 50;
    const float fill = l.kind == LookKind::Signal ? 1.02f : 0.72f, thick = unit(px(l.kind == LookKind::Ice ? 10 : 7));
    for (int i = 0; i < many; ++i) {
        // It is lost at the far side first, evenly to the left and to the right; the near side is what one sees best.
        const float from = (static_cast<float>(i) + 0.5f * (1 - fill)) / static_cast<float>(many), to = (static_cast<float>(i) + 0.5f * (1 + fill)) / static_cast<float>(many), t = 0.5f * (from + to);
        const bool far_ = t < 0.25f || t > 0.75f, on = std::abs(t - 0.5f) < 0.5f * share;
        if ((half > 0 && !far_) || (half < 0 && far_)) continue;
        const float deep = 0.72f + 0.28f * (0.5f - 0.5f * std::cos(t * kTurn));             // the near side is thicker
        list.AddLine(at(round_at(m, r, from)), at(round_at(m, r, to)), on ? c : faded(c, 0.20f), thick * deep * (on ? 1.0f : 0.55f));
    }
}
// book-end: ring

// ---------------------------------------------------------------- for cards, long names, and what one does seldom

Letters Pen::fitted(const std::string& words, Letters type, float room, float least) const
{
    if (const float has = wide(words, type); has > room) type.high = std::max(least, std::floor(type.high * 1440 * room / has) / 1440);
    return type;
}
void Pen::card(vec2 a, vec2 b, Row is)
{
    const DisplayLook& l = look();
    // The point of a row in Ember shows to what stands beside it, and that is another card here.
    if (l.kind == LookKind::Ember && is == Row::Chosen) { list.AddRectFilledMultiColor(at(a), at(b), l.chosen, l.chosen_end, l.chosen_end, l.chosen); return; }
    row(a, b, is);
    if (l.kind == LookKind::Ember || is == Row::Chosen) return;
    if (is == Row::Plain) list.AddRectFilledMultiColor(at(a), at(b), faded(l.lit, 0.08f), faded(l.lit, 0.08f), faded(l.lit, 0.02f), faded(l.lit, 0.02f));
    hair(a, b.x, true);
}
void Pen::other(vec2 a, vec2 b, const std::string& words, const char* key, bool lit)
{
    const DisplayLook& l = look();
    if (lit) list.AddRectFilled(at(a), at(b), faded(l.lit, 0.16f));
    list.AddRect(at(a), at(b), faded(l.label, lit ? 1.0f : 0.6f), l.kind == LookKind::Ice ? 0 : unit(px(4)), 0, std::max(1.0f, unit(px(2))));
    Letters t = l.type.button;
    t.high = px(31);
    const float y = (a.y + b.y) * 0.5f, cap = key ? std::max(wide(key, l.type.key) + unit(px(22)), unit(px(42))) + unit(px(18)) : 0, x = (a.x + b.x - cap - wide(words, t)) * 0.5f;
    if (key) tap({x, y}, key);
    write({x + cap, y}, t, lit ? l.title : l.text, words);
}
// ---------------------------------------------------------------- lists of parts, and where they are

float Pen::against_head(vec2 a, float w, const std::string& words, const std::string& shorter)
{
    const DisplayLook& l = look();
    const float m = a.x + w * kAgainstAxis, apart = unit(px(14)), from = m - apart - wide("worse", l.type.label) - unit(px(24));
    const bool sides = l.kind != LookKind::Ice;
    write(a, l.type.group, l.label, sides && a.x + wide(words, l.type.group) > from ? shorter : words);
    if (sides) write({m - apart, a.y}, l.type.label, l.label, "worse", 1), write({m + apart, a.y}, l.type.label, l.label, "better");
    return a.y + unit(px(44));
}
void Pen::steps(vec2 end, int full, int of, ImU32 c)
{
    const DisplayLook& l = look();
    const float step = unit(px(l.kind == LookKind::Ember ? 26 : 24)), r = unit(px(7)), thick = std::max(1.0f, unit(px(2)));
    for (int i = 0; i < of; ++i) {
        const vec2 m = {end.x - step * (static_cast<float>(of - i) - 0.5f), end.y};
        const bool on = i < full;
        const ImU32 is = on ? c : faded(c, 0.55f);
        if (l.kind == LookKind::Ember) on ? list.AddCircleFilled(at(m), r * 1.1f, is) : list.AddCircle(at(m), r, is, 0, thick);
        else if (l.kind == LookKind::Ice) on ? list.AddQuadFilled({m.x, m.y - r * 1.3f}, {m.x + r * 1.3f, m.y}, {m.x, m.y + r * 1.3f}, {m.x - r * 1.3f, m.y}, is) : list.AddQuad({m.x, m.y - r * 1.2f}, {m.x + r * 1.2f, m.y}, {m.x, m.y + r * 1.2f}, {m.x - r * 1.2f, m.y}, is, thick);
        else on ? list.AddRectFilled({m.x - r * 1.2f, m.y - r}, {m.x + r * 1.2f, m.y + r}, is) : list.AddRect({m.x - r * 1.2f, m.y - r}, {m.x + r * 1.2f, m.y + r}, is, 0, 0, thick);
    }
}
void Pen::either(vec2 a, vec2 b, const std::string& words, bool is, bool lit)
{
    const DisplayLook& l = look();
    if (is) list.AddRectFilledMultiColor(at(a), at(b), l.open, l.open_end, l.open_end, l.open);
    else if (lit) list.AddRectFilled(at(a), at(b), faded(l.lit, 0.14f));
    list.AddRect(at(a), at(b), is ? faded(l.lit, 0.75f) : l.line, 0, 0, std::max(1.0f, unit(px(2))));
    const vec2 m = {a.x + unit(px(28)), (a.y + b.y) * 0.5f};
    list.AddCircle(at(m), unit(px(9)), is ? l.on_open : l.label, 0, std::max(1.0f, unit(px(2))));
    if (is) list.AddCircleFilled(at(m), unit(px(5)), l.kind == LookKind::Signal ? l.button : l.on_open);
    const float x = m.x + unit(px(24));
    write({x, m.y}, fitted(words, l.type.label, b.x - x - unit(px(12)), px(23)), is ? l.on_open : l.text, words);
}

// book-begin: spots
void Pen::spot(vec2 m, vec2 r, Spot is, float share)
{
    const DisplayLook& l = look();
    const ImU32 dark = faded(l.ground | IM_COL32_A_MASK, 0.55f * share), c = faded(is == Spot::Plain ? l.lit : l.title, share);
    const float small = unit(px(is == Spot::Lit ? 15 : 11)), thick = std::max(1.0f, unit(px(3)));
    if (l.kind == LookKind::Ice) {
        if (is != Spot::Chosen) {
            const float s = small * 1.3f;
            list.AddQuadFilled({m.x, m.y - s}, {m.x + s, m.y}, {m.x, m.y + s}, {m.x - s, m.y}, dark), list.AddQuad({m.x, m.y - s}, {m.x + s, m.y}, {m.x, m.y + s}, {m.x - s, m.y}, c, thick);
            return;
        }
        const float arm = std::min(unit(px(30)), 0.5f * std::min(r.x, r.y));
        for (const bool below : {true, false})                  // dark first: the lamps of a hall are as bright as they are
            for (const float x : {-1.0f, 1.0f}) for (const float y : {-1.0f, 1.0f}) {
                const vec2 k = m + r * vec2(x, y);
                const ImVec2 way[] = {{k.x - x * arm, k.y}, at(k), {k.x, k.y - y * arm}};
                list.AddPolyline(way, 3, below ? dark : c, 0, unit(px(below ? 9 : 4)));
            }
        return;
    }
    const ImU32 strong = faded(l.kind == LookKind::Ember ? l.lit : l.button, share);
    if (is != Spot::Chosen) {
        list.AddCircleFilled(at(m), small, dark), list.AddCircle(at(m), small, c, 0, thick * 0.9f);
        if (l.kind == LookKind::Ember) list.AddCircleFilled(at(m), small * 0.35f, c);
        return;
    }
    const float big = unit(px(l.kind == LookKind::Ember ? 34 : 21));
    list.AddCircle(at(m), big, dark, 0, thick * 3), list.AddCircle(at(m), big, strong, 0, thick), list.AddCircleFilled(at(m), unit(px(6)), strong);
    if (l.kind == LookKind::Ember) for (int i = 0; i < 12; ++i) {
        const float t = static_cast<float>(i) / 12;
        list.AddLine(at(round_at(m, vec2(big * 1.18f), t)), at(round_at(m, vec2(big * (i % 3 == 0 ? 1.58f : 1.36f)), t)), strong, thick * (i % 3 == 0 ? 1.0f : 0.7f));
    }
}
void Pen::lead(std::vector<vec2> way, float before, float share)
{
    while (way.size() > 1) {                                    // from its end back
        const vec2 to = way.back(), from = way[way.size() - 2];
        const float has = glm::distance(from, to);
        if (has > before) { way.back() = to + (from - to) * (before / has); break; }
        before -= has, way.pop_back();
    }
    if (way.size() < 2) return;
    const DisplayLook& l = look();
    const ImU32 c = l.kind == LookKind::Ice ? l.title : l.kind == LookKind::Ember ? l.lit : l.button;
    std::vector<ImVec2> points;
    for (const vec2 p : way) points.push_back(at(p));
    const int many = static_cast<int>(points.size());
    list.AddPolyline(points.data(), many, faded(l.ground | IM_COL32_A_MASK, 0.40f * share), 0, unit(px(7)));
    list.AddPolyline(points.data(), many, faded(c, share), 0, std::max(1.0f, unit(px(l.kind == LookKind::Ice ? 2.2f : 2.8f))));
}
// book-end: spots
// ---------------------------------------------------------------- in the open

Letters sized(Letters t, float pixels) { t.high = px(pixels); return t; }

// book-begin: open
void Pen::open(vec2 m, const Letters& t, ImU32 c, const std::string& words, float align)
{
    if (words.empty()) return;
    // Dark copies around it, close and strong, then wider and faint: what lies behind a letter is dark, whatever the picture shows there. They are no words of their own for whoever counts words.
    std::vector<PenWords>* const counts = std::exchange(pen_words, nullptr);
    const float share = static_cast<float>(c >> IM_COL32_A_SHIFT) / 255, near_ = std::max(1.0f, unit(px(2.2f))), wide_ = std::max(2.0f, unit(px(4.8f)));
    const ImU32 dark = look().ground | IM_COL32_A_MASK;
    for (int i = 0; i < 8; ++i) {
        const vec2 way = {std::cos(0.7853982f * static_cast<float>(i)), std::sin(0.7853982f * static_cast<float>(i))};
        if (i % 2 == 1) write(m + way * wide_, t, faded(dark, 0.18f * share), words, align);
        write(m + way * near_, t, faded(dark, 0.34f * share), words, align);
    }
    pen_words = counts;
    write(m, t, c, words, align);
}
void Pen::stroke(vec2 a, vec2 b, ImU32 c, float thick) { stroke({a, b}, c, thick); }
void Pen::stroke(std::initializer_list<vec2> points, ImU32 c, float thick, bool closed)
{
    const float share = static_cast<float>(c >> IM_COL32_A_SHIFT) / 255, wide_ = std::max(1.0f, unit(px(thick)));
    for (const bool edge : {true, false}) {
        for (const vec2& p : points) list.PathLineTo(at(p));
        list.PathStroke(edge ? faded(look().ground | IM_COL32_A_MASK, 0.5f * share) : c, closed ? ImDrawFlags_Closed : 0, edge ? wide_ + 2 * std::max(1.0f, unit(px(2.5f))) : wide_);
    }
}
void Pen::curve(vec2 m, float r, float from, float to, ImU32 c, float thick)
{
    if (to - from < 1e-4f) return;
    const float share = static_cast<float>(c >> IM_COL32_A_SHIFT) / 255, wide_ = std::max(1.0f, unit(px(thick)));
    const int steps = std::clamp(static_cast<int>((to - from) * std::max(48.0f, r)), 4, 128);
    for (const bool edge : {true, false}) {
        for (int i = 0; i <= steps; ++i) list.PathLineTo(at(round_at(m, vec2(r), glm::mix(from, to, static_cast<float>(i) / static_cast<float>(steps)))));
        list.PathStroke(edge ? faded(look().ground | IM_COL32_A_MASK, 0.5f * share) : c, 0, edge ? wide_ + 2 * std::max(1.0f, unit(px(2.5f))) : wide_);
    }
}
// book-end: open

float Pen::figures_wide(const std::string& number, const Letters& t) const
{
    const float em = unit(t.high), size_ = em * ui_face_measures(t.face).size;
    ImFont* font = ui_face(t.face);
    float all = 0;
    for (size_t i = 0; i < number.size();) {
        const std::string_view has = letter_at(number, i), one = has[0] >= '0' && has[0] <= '9' ? "0" : has;
        all += font->CalcTextSizeA(size_, 1e9f, 0, one.data(), one.data() + one.size()).x + em * t.gap, i += has.size();
    }
    return all;
}
float Pen::quantity(vec2 m, const Letters& t, ImU32 c, const std::string& number, const std::string& what, const Letters& small, ImU32 quiet, float align)
{
    const float gap = what.empty() ? 0 : unit(t.high) * 0.14f, has = wide(number, t), all = has + gap + wide(what, small);
    m.x -= all * align;
    write(m, t, c, number);
    // Both stand on the same line.
    const float low = 0.5f * (unit(t.high) * ui_face_measures(t.face).capital - unit(small.high) * ui_face_measures(small.face).capital);
    write({m.x + has + gap, m.y + low}, small, quiet, what);
    return m.x + all;
}
float Pen::sentence(vec2 m, const Letters& t, ImU32 c, const std::string& words, float align)
{
    // "tap J: cruise": what comes before a key, the key, and what it does.
    struct Piece { std::string before, key, does; };
    std::vector<Piece> pieces;
    for (size_t i = 0; i < words.size();) {
        const size_t end = std::min(words.find("   ", i), words.size()), colon = words.find(": ", i);
        const std::string part = words.substr(i, end - i);
        if (colon < end) {
            const size_t space = words.rfind(' ', colon), from = space == std::string::npos || space < i ? i : space + 1;
            // A key is a capital letter, or one of these; "air for: " is none.
            if (const std::string key = words.substr(from, colon - from); key.size() == 1 || key == "Shift" || key == "Ctrl" || key == "Enter") pieces.push_back({words.substr(i, from > i ? from - i - 1 : 0), key, words.substr(colon + 2, end - colon - 2)});
            else pieces.push_back({part, {}, {}});
        } else if (!part.empty()) pieces.push_back({part, {}, {}});
        i = end + 3;
        while (i < words.size() && words[i] == ' ') ++i;
    }
    const float scale = std::max(t.high / px(30), 0.97f), gap = unit(px(12)) * scale, apart = unit(px(34)) * scale;
    const auto cap = [&](const std::string& key) { return std::max(wide(key, sized(look().type.key, look().type.key.high * 1440 * scale)) + unit(px(22 * scale)), unit(px(42 * scale))); };
    float all = 0;
    for (const Piece& p : pieces) all += (all > 0 ? apart : 0) + wide(p.before, t) + (p.key.empty() ? 0 : (p.before.empty() ? 0 : gap) + cap(p.key) + gap + wide(p.does, t));
    float x = m.x - all * align;
    bool first = true;
    for (const Piece& p : pieces) {
        if (!std::exchange(first, false)) x += apart;
        open({x, m.y}, t, c, p.before), x += wide(p.before, t);
        if (p.key.empty()) continue;
        x += p.before.empty() ? 0 : gap;
        list.AddRectFilled({x, m.y - unit(px(21 * scale))}, {x + cap(p.key), m.y + unit(px(21 * scale))}, faded(look().ground | IM_COL32_A_MASK, 0.6f));
        x = tap({x, m.y}, p.key, scale) + gap, open({x, m.y}, t, c, p.does), x += wide(p.does, t);
    }
    return x;
}
