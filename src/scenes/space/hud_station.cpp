// The screen of a station: the cards at which one chooses where to go, and its pages: trade, jobs, bar, hangar, take off. Each is a list at the left and at the right all about the chosen row, down to the one button; what the three looks
// do differently stands in `places` (where) and in those few functions that ask for the kind. What they say comes from game/life/desk.h.
#include "scenes/space/hud.h"

#include "scenes/space/pen.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

using glm::vec2;

namespace {

struct Box {
    vec2 a = {}, b = {};
    bool there() const { return b.x > a.x && b.y > a.y; }
    bool has(vec2 p) const { return p.x >= a.x && p.y >= a.y && p.x < b.x && p.y < b.y; }
    vec2 middle() const { return (a + b) * 0.5f; }
    float wide() const { return b.x - a.x; }
};
// As high as the picture, or less where that is narrow: so a page finds room on any screen, and stays as it is.
vec2 page_size(vec2 size) { return {size.x, std::min(size.y, size.x * 9 / 16)}; }
bool is(LookKind kind) { return look().kind == kind; }
template <class T> T by_look(T ice, T ember, T signal) { return is(LookKind::Ice) ? ice : is(LookKind::Ember) ? ember : signal; }

// ---- Where everything lies ------------------------------------------------------------------------------------------
// book-begin: places
struct Places {
    float u = 1;                            // pixels for one of 1440 lines
    float left = 0, list_to = 0;            // of the list
    float info = 0, info_to = 0;            // of what is said about the chosen row
    float columns = 0;                      // the line with the names of the columns; 0: they stand in each heading of a group
    std::vector<Box> rows;                  // by number; not there: above or below what is shown
    std::vector<float> groups;              // the middle of the heading over that row; 0: none
    int above = 0, below = 0;
    float title_line = 0;                   // in Signal a line lies below the title, as high as the lower edge of the first row
    float below_y = 0;                      // where it says how many more there are
    Box button, other;
    Box bar, fewer, more;                   // trade: how much; and the two keys for it, where they stand beside it
    bool round = false;                     // that bar is a dial
};
constexpr float kListFrom = 120;

// Widths: at 16 to 9 as in the drafts. What a wider picture has more goes to both sides.
Places places(const HudFacts::Desk& d, vec2 size)
{
    Places p;
    const float u = p.u = size.y / 1440, all = size.x / u, more = std::max(all - 2560, 0.0f);
    p.left = kListFrom * u, p.info = (by_look(1560.0f, 1580.0f, 1290.0f) + more * by_look(0.72f, 0.72f, 0.62f)) * u, p.info_to = (all - by_look(120.0f, 160.0f, 120.0f)) * u;
    p.list_to = p.info - by_look(120.0f, 140.0f, 96.0f) * u;

    const bool trade = d.page == static_cast<int>(Desk::Page::Market);
    const std::vector<DeskRow>& rows = d.seen.rows;
    const int many = static_cast<int>(rows.size());
    const auto step = [&](const DeskRow& r) { return trade ? (r.ware && r.ware->deal == Deal::None ? by_look(84.0f, 108.0f, 88.0f) : by_look(112.0f, 140.0f, 88.0f)) : by_look(104.0f, 124.0f, 100.0f); };
    const float between = by_look(0.0f, 8.0f, 0.0f), heading = by_look(62.0f, 46.0f, 50.0f), before = by_look(8.0f, 30.0f, 48.0f);
    const float top = head_ends_at(size) / u + by_look(28.0f, -14.0f, 0.0f), foot = 1290;
    if (is(LookKind::Ice)) p.columns = head_ends_at(size);
    // From which row on: the chosen one and the next are always to be seen, and the first one that is shown has its heading.
    const auto ends_at = [&](int first, int last) {
        float y = top;
        for (int i = first; i <= last && i < many; ++i) y += (i == first || !rows[static_cast<size_t>(i)].group.empty() ? heading + (i == first ? 0 : before) : 0) + step(rows[static_cast<size_t>(i)]);
        return y;
    };
    int first = 0;
    while (first < std::clamp(d.row, 0, std::max(many - 1, 0)) && ends_at(first, std::min(d.row + 1, many - 1)) > foot) ++first;
    p.rows.resize(rows.size()), p.groups.resize(rows.size()), p.above = first;
    float y = top;
    for (int i = first; i < many; ++i) {
        const DeskRow& r = rows[static_cast<size_t>(i)];
        const bool heads = i == first || !r.group.empty();
        const float from = y + (heads ? heading + (i == first ? 0 : before) : 0);
        if (from + step(r) - between > foot) { p.below = many - i; break; }
        if (heads) p.groups[static_cast<size_t>(i)] = (from - 32) * u;
        p.rows[static_cast<size_t>(i)] = {{p.left, from * u}, {p.list_to, (from + step(r) - between) * u}};
        y = from + step(r);
    }
    p.below_y = 1312 * u, p.title_line = (top + heading + (trade ? 88 : 100)) * u;

    // What belongs to the chosen row. The button is always in the same corner, and what one seldom does never under the pointer that has just pressed it.
    const auto box = [&](float x0, float y0, float x1, float y1) { return Box{vec2(x0, y0) * u, vec2(x1, y1) * u}; };
    const float info = p.info / u, to = p.info_to / u;
    p.button = by_look(box(to - 480, 1292, to, 1384), box(to - 440, 1172, to, 1268), box(to - 470, 1236, to, 1340));
    p.other = by_look(box(to - 740, 1292, to - 504, 1384), box(to - 700, 1172, to - 464, 1268), box(to - 730, 1236, to - 494, 1340));
    if (trade) {
        p.round = is(LookKind::Ember);
        p.bar = by_look(box(info + 224, 1028, to, 1086), box(info - 2, 916, info + 342, 1260), box(info, 1034, to, 1062));
        if (is(LookKind::Ember)) p.fewer = box(info + 118, 1140, info + 164, 1186), p.more = box(info + 176, 1140, info + 222, 1186);
        if (is(LookKind::Signal)) p.fewer = box(to - 234, 968, to - 188, 1014), p.more = box(to - 180, 968, to - 134, 1014);
    }
    return p;
}
// book-end: places

// His hold as cells, one for each tonne: what is in it already, what he has chosen, and what of this ware stays. The rest is free.
struct Cells {
    int all = 1, taken = 0, chosen = 0, stays = 0, goes = 0;
    bool buys = false;
};
Cells cells_of(const WareSeen& s)
{
    Cells c{.all = std::max(1, static_cast<int>(std::lround(s.room))), .taken = static_cast<int>(std::lround(s.taken)), .chosen = s.tonnes, .goes = s.goes, .buys = s.deal != Deal::Sell};
    const int aboard = static_cast<int>(std::lround(s.aboard));
    if (c.buys) c.taken += aboard; else c.stays = aboard - c.chosen;
    return c;
}
constexpr float kDialFrom = -0.375f, kDialTurns = 0.75f;         // open below, in turns from the top
vec2 on_dial(vec2 m, float r, float turn) { return m + r * vec2(std::sin(turn * 6.2831853f), -std::cos(turn * 6.2831853f)); }
// Which cell lies there; -1: none.
int cell_at(const Places& p, const Cells& c, vec2 at)
{
    if (!p.bar.there()) return -1;
    float share = 0;
    if (p.round) {
        const vec2 d = at - p.bar.middle();
        const float r = glm::length(d) / (p.bar.wide() * 0.5f);
        if (r < 0.60f || r > 0.90f) return -1;
        share = (std::atan2(d.x, -d.y) / 6.2831853f - kDialFrom) / kDialTurns;
    } else {
        if (!Box{p.bar.a - vec2(0, 10 * p.u), p.bar.b + vec2(0, 10 * p.u)}.has(at)) return -1;
        share = (at.x - p.bar.a.x) / p.bar.wide();
    }
    return share < 0 || share >= 1 ? -1 : static_cast<int>(share * static_cast<float>(c.all));
}

}   // namespace

DeskAt desk_at(const HudFacts::Desk& d, vec2 picture, vec2 pointer)
{
    DeskAt out;
    if (!d.on || !(picture.x > 0 && picture.y > 0)) return out;
    if (d.home) return out.card = card_at(d.seen.cards.size(), picture, pointer), out;
    const vec2 size = page_size(picture);
    if (on_way_back(size, pointer)) return out.back = true, out;
    const Places p = places(d, size);
    for (size_t i = 0; i < p.rows.size(); ++i) if (p.rows[i].there() && p.rows[i].has(pointer)) return out.row = static_cast<int>(i), out;
    if (d.row < 0 || static_cast<size_t>(d.row) >= d.seen.rows.size()) return out;
    const DeskRow& row = d.seen.rows[static_cast<size_t>(d.row)];
    if (!row.more.empty() && p.button.has(pointer)) out.button = 1;
    else if (!row.less.empty() && p.other.has(pointer)) out.button = -1;
    else if (row.ware && row.ware->goes > 0) {
        const Cells c = cells_of(*row.ware);
        if (p.fewer.has(pointer)) out.amount = -1;
        else if (p.more.has(pointer)) out.amount = 1;
        else if (const int cell = cell_at(p, c, pointer); cell >= 0) out.tonnes = std::clamp(cell - c.taken + 1, 1, c.goes);
    }
    return out;
}

namespace {

// ---- Small things ---------------------------------------------------------------------------------------------------
Letters as_high(Letters t, float high) { return t.high = px(high), t; }
std::string first_large(std::string words) { if (!words.empty() && words[0] >= 'a' && words[0] <= 'z') words[0] = static_cast<char>(words[0] - 32); return words; }
std::string first_small(std::string words) { if (words.size() > 1 && words[0] >= 'A' && words[0] <= 'Z' && words[1] >= 'a') words[0] = static_cast<char>(words[0] + 32); return words; }

// Words that flow around a picture at their right: beside it they end before it, below it they use all the room. Returns the middle of the line after them.
float flow(Pen& pen, vec2 from, float to, const Letters& t, ImU32 c, const std::string& words, const Box& around, float step)
{
    std::string line;
    const auto room = [&] { return (around.there() && from.y - step * 0.5f < around.b.y ? around.a.x : to) - from.x; };
    const auto ends = [&] { if (!line.empty()) pen.write(from, t, c, line), from.y += step, line.clear(); };
    for (size_t i = 0; i < words.size();) {
        const size_t end = std::min(words.find(' ', i), words.size());
        const std::string word = words.substr(i, end - i), next = line.empty() ? word : line + " " + word;
        if (!line.empty() && pen.wide(next, t) > room()) ends(), line = word;
        else line = next;
        i = end + 1;
    }
    ends();
    return from.y;
}
// A number and what follows it: "1,080" strong and "of 1,610 t" quiet, on one line.
float amount(Pen& pen, vec2 m, const Letters& strong, const Letters& weak, ImU32 c, ImU32 quiet, const std::string& number, const std::string& rest)
{
    pen.write(m, strong, c, number);
    const float x = m.x + pen.wide(number, strong) + pen.unit(px(8));
    return pen.write({x, m.y + pen.unit(0.35f * (strong.high - weak.high))}, weak, quiet, rest), x + pen.wide(rest, weak);      // on the same line
}
// How full their store is.
void level(Pen& pen, vec2 a, float wide, float share, ImU32 c, ImU32 quiet)
{
    share = std::clamp(share, 0.0f, 1.0f), a.y = std::round(a.y);
    const auto at = [&](float x, float y) { return ImVec2(a.x + x, a.y + y * pen.unit(px(1))); };
    if (!is(LookKind::Ember)) {
        pen.list.AddRectFilled(at(0, is(LookKind::Ice) ? 0.0f : 1.5f), at(wide, is(LookKind::Ice) ? 5.0f : 3.5f), quiet);
        pen.list.AddRectFilled(at(0, 0), at(wide * share, 5), c);
        return;
    }
    constexpr int kMany = 40;                // a scale with a mark above it
    for (int i = 0; i <= kMany; ++i) {
        const float x = wide * static_cast<float>(i) / kMany, high = i % 10 == 0 ? 20.0f : 11.0f;
        pen.list.AddRectFilled(at(x, 20 - high), {a.x + x + pen.unit(px(2.4f)), at(0, 20).y}, static_cast<float>(i) / kMany <= share ? c : quiet);
    }
    const float x = wide * share, r = pen.unit(px(8));
    pen.list.AddTriangleFilled({a.x + x - r, at(0, -9).y}, {a.x + x + r, at(0, -9).y}, {a.x + x, at(0, 0).y}, c);
}
// What it is about, as light: a picture of it where there is one, else its emblem, large and thin.
void shown(const HudFacts& f, Pen& pen, const DeskRow& row, vec2 m, float size)
{
    HoloPicture picture;
    if (f.holo) picture = row.ware ? f.holo->picture(HoloThing::Ware, row.about.sign) : !row.place.empty() ? f.holo->picture(HoloThing::Place, row.place) : !row.ship.empty() ? f.holo->picture(HoloThing::Ship, row.ship) : HoloPicture{};
    if (picture) pen.holo(picture, m, size, look().lit);
    else pen.emblem(m, size * 0.62f, row.about.sign, faded(look().lit, 0.85f), pen.unit(px(3)));
}

// ---- The list -------------------------------------------------------------------------------------------------------
// Where the columns stand, in shares of its width.
struct Columns { float name, store, store_to, price, aboard, pay, away, danger, time; };
Columns columns()
{
    return by_look(Columns{.name = 0.088f, .store = 0.333f, .store_to = 0.583f, .price = 0.773f, .aboard = 0.962f, .pay = 0.600f, .away = 0.718f, .danger = 0.755f, .time = 0.975f},
                   Columns{.name = 0.098f, .store = 0.350f, .store_to = 0.630f, .price = 0.975f, .aboard = 0.765f, .pay = 0.600f, .away = 0.712f, .danger = 0.745f, .time = 0.980f},
                   Columns{.name = 0.080f, .store = 0.345f, .store_to = 0.610f, .price = 0.980f, .aboard = 0.770f, .pay = 0.580f, .away = 0.692f, .danger = 0.722f, .time = 0.985f});
}

void names_of_columns(Pen& pen, const Places& p, int page, float y, Deal deal)
{
    const DisplayLook& l = look();
    const Columns c = columns();
    const float w = p.list_to - p.left;
    const Letters& t = is(LookKind::Ice) ? l.type.label : l.type.group;
    const auto name = [&](float x, const char* words, float align) { pen.write({p.left + w * x, y}, t, l.label, words, align); };
    if (page == static_cast<int>(Desk::Page::Market)) {
        if (is(LookKind::Ice)) name(c.name, "Ware", 0);
        name(c.store, "In store", 0), name(c.price, is(LookKind::Ice) ? "Price a tonne" : deal == Deal::Buy ? "Costs a tonne" : "Pays a tonne", 1), name(c.aboard, "On board", 1);
    } else if (page == static_cast<int>(Desk::Page::Jobs)) name(c.pay, "Pays", 1), name(c.away, "Away", 1), name(c.danger, "Danger", 0), name(c.time, "Time left", 1);
}

void list_row(Pen& pen, const Places& p, const DeskRow& r, const Box& box, Pen::Row is_)
{
    const DisplayLook& l = look();
    const Columns c = columns();
    const float w = p.list_to - p.left, y = box.middle().y, name = p.left + w * c.name;
    const auto at = [&](float x, float dy = 0) { return vec2(p.left + w * x, y + dy * p.u); };
    const bool chosen = is_ == Pen::Row::Chosen, off = r.ware && r.ware->deal == Deal::None && !chosen;
    const ImU32 title = Pen::ink(is_, off ? l.label : l.title), value = Pen::ink(is_, off ? l.label : l.value), label = Pen::ink(is_, l.label);
    // Black on white needs more of it than light on black.
    const auto heavier = [&](Letters t) { if (chosen && is(LookKind::Ice)) t.face = t.face == l.type.number.face ? UiFace::SairaBroadBold : UiFace::SairaMedium; return t; };
    if (off && is(LookKind::Ember) && is_ == Pen::Row::Plain) pen.list.AddRectFilledMultiColor({box.a.x, box.a.y}, {box.b.x, box.b.y}, faded(l.lit, 0.085f), faded(l.lit, 0.03f), faded(l.lit, 0.03f), faded(l.lit, 0.085f));
    else pen.row(box.a, box.b, is_);
    pen.emblem({p.left + by_look(52.0f, 60.0f, 34.0f) * p.u, y}, by_look(56.0f, 56.0f, 48.0f) * p.u, r.about.sign, chosen && is(LookKind::Signal) ? l.button : off ? l.label : Pen::ink(is_, is(LookKind::Ember) ? l.value : l.text));

    if (r.ware) {
        const WareSeen& s = *r.ware;
        pen.write({name, y}, heavier(l.type.name), title, r.about.title);
        if (s.deal != Deal::None) {
            const Letters number = is(LookKind::Ice) ? as_high(l.type.button, 29) : is(LookKind::Ember) ? as_high(l.type.number, 34) : as_high(l.type.name, 28), rest = as_high(l.type.label, 28);
            const float store = at(c.store).x, to = at(c.store_to).x;
            if (s.deal == Deal::Buy) (void)amount(pen, {store, y}, number, rest, value, label, thousands(std::floor(s.has)), "t");
            else {
                (void)amount(pen, {store, y - by_look(13.0f, 20.0f, 10.0f) * p.u}, number, rest, value, label, thousands(std::floor(s.has)), std::format("of {} t", thousands(s.most)));
                level(pen, {store, is(LookKind::Ember) ? box.b.y - 20 * p.u : y + by_look(18.0f, 0.0f, 22.0f) * p.u}, to - store, s.most > 0 ? static_cast<float>(s.has / s.most) : 0, chosen ? l.on_chosen : l.lit, chosen ? faded(l.on_chosen, 0.28f) : faded(l.lit, 0.24f));
            }
            Letters price = is(LookKind::Ember) ? l.type.figure : l.type.number;
            pen.figures(at(c.price), heavier(price), value, std::format("{:.0f}", s.price));
        }
        if (s.aboard >= 1) pen.write(at(c.aboard), heavier(as_high(l.type.name, 34)), title, std::format("{:.0f} t", s.aboard), 1);
        else if (s.deal != Deal::None) pen.write(at(c.aboard), as_high(l.type.name, 34), label, "-", 1);
        return;
    }
    // A name, and below it what kind of thing it is.
    const float room = (r.job ? at(c.pay).x - 130 * p.u : r.value.empty() ? p.list_to - 24 * p.u : at(c.price).x - 190 * p.u) - name;
    const std::string under = !r.job ? r.sub : r.job->done.empty() ? r.job->what : r.job->what + ", " + r.job->done;
    pen.write({name, y - 17 * p.u}, pen.fitted(r.about.title, heavier(l.type.name), room, px(28)), title, r.about.title);
    pen.write({name, y + 23 * p.u}, pen.fitted(under, l.type.label, room, px(24)), label, under);
    if (!r.job) return (void)(r.value.empty() ? 0 : (pen.figures(at(is(LookKind::Ice) ? c.aboard : c.price), heavier(l.type.number), value, r.value), 0));
    const JobSeen& job = *r.job;
    const Letters small = heavier(as_high(l.type.sentence, 29));
    pen.figures(at(c.pay), heavier(l.type.number), value, r.value);
    pen.write(at(c.away), small, job.metres < 0 ? label : title, job.metres < 0 ? "-" : job.metres < 500 ? "here" : how_far(job.metres), 1);
    pen.write(at(c.danger), small, chosen ? title : job.danger.level >= 3 ? l.danger : job.danger.level == 2 ? l.title : label, job.danger.word);
    pen.write(at(c.time), small, title, minutes(job.seconds), 1);
}

void list(Pen& pen, const HudFacts::Desk& d, const Places& p, int under)
{
    const DisplayLook& l = look();
    const std::vector<DeskRow>& rows = d.seen.rows;
    if (p.columns > 0 && !rows.empty()) names_of_columns(pen, p, d.page, p.columns, Deal::None);
    std::string group;
    for (size_t i = 0; i < rows.size(); ++i) {
        if (!rows[i].group.empty()) group = rows[i].group;
        if (!p.rows[i].there()) continue;
        if (p.groups[i] > 0) {
            pen.group({p.left, p.groups[i]}, p.list_to, group);
            if (!is(LookKind::Ice) && !(rows[i].ware && rows[i].ware->deal == Deal::None)) names_of_columns(pen, p, d.page, p.groups[i], rows[i].ware ? rows[i].ware->deal : Deal::None);
        }
    }
    // Lines lie between the rows, never in the chosen one, which is drawn last: its light falls on its neighbours.
    const auto row_is = [&](size_t i) { return static_cast<int>(i) == d.row ? Pen::Row::Chosen : static_cast<int>(i) == under ? Pen::Row::Lit : Pen::Row::Plain; };
    for (const bool chosen : {false, true})
        for (size_t i = 0; i < rows.size(); ++i) {
            if (!p.rows[i].there() || (row_is(i) == Pen::Row::Chosen) != chosen) continue;
            list_row(pen, p, rows[i], p.rows[i], row_is(i));
            if (!chosen && !is(LookKind::Ember)) pen.hair({p.rows[i].a.x, p.rows[i].b.y - pen.unit(px(2))}, p.rows[i].b.x);
        }
    if (p.below > 0) pen.write({p.left, p.below_y}, l.type.label, l.label, std::format("{} more below", p.below));
    if (p.above > 0) pen.write({p.list_to, p.below_y}, l.type.label, l.label, std::format("{} above", p.above), 1);
}

// ---- What is said about the chosen row ------------------------------------------------------------------------------
// From the row to what belongs to it: a line of light in Ice, its own point in Ember, the one orange line in Signal, which goes on below the title.
void joined(Pen& pen, const Places& p, const Box& row)
{
    const DisplayLook& l = look();
    const auto rect = [&](float x0, float y0, float x1, float y1, ImU32 c) { pen.list.AddRectFilled({x0, y0}, {x1, y1}, c); };
    if (is(LookKind::Ice)) {
        const float x = p.info - 60 * p.u, top = head_ends_at(pen.size) - 18 * p.u, foot = 1262 * p.u;
        rect(x, top, x + 2 * p.u, foot, l.line);
        if (!row.there()) return;
        rect(x - p.u, row.a.y, x + 3 * p.u, row.b.y, l.lit), rect(p.list_to, row.middle().y - p.u, x, row.middle().y + p.u, l.lit);
    }
    if (is(LookKind::Signal) && row.there()) {
        const float t = 3 * p.u, x = p.info - 48 * p.u, y = p.title_line - t, to = p.info + 0.58f * (p.info_to - p.info);
        rect(p.list_to, row.b.y - t, x + t, row.b.y, l.button), rect(x, std::min(y, row.b.y - t), x + t, std::max(y + t, row.b.y), l.button), rect(x, y, to, y + t, l.button);
    }
}

// The stations that want a ware, or make it: whoever is best for him in the first place.
void places_as_list(const HudFacts& f, Pen& pen, const Places& p, const WareSeen& s, float y, float to)
{
    const DisplayLook& l = look();
    const bool ember = is(LookKind::Ember);
    const float step = std::min((to - y - 24 * p.u) / 3, by_look(96.0f, 78.0f, 0.0f) * p.u), w = p.info_to - p.info;
    const char* const price = s.wanted ? ember ? "Pays" : "Pays a tonne" : ember ? "Costs" : "Costs a tonne";
    const float price_x = ember ? p.info + w * 0.665f : p.info_to, away_x = p.info + w * (ember ? 0.49f : 0.682f);
    const Letters& t = ember ? l.type.group : l.type.label;
    pen.write({p.info, y}, l.type.group, l.label, s.wanted ? "Who wants it" : "Who sells it");
    pen.write({price_x, y}, t, l.label, price, 1), pen.write({away_x, y}, t, l.label, "Away", 1);
    if (ember && s.price > 0) pen.write({p.info_to, y}, t, l.label, "Gain a tonne", 1);
    y += 24 * p.u;
    pen.hair({p.info, y - 2 * p.u}, p.info_to, true);
    for (const WareSeen::Place& o : s.places) {
        const float m = y + step * 0.5f;
        HoloPicture picture;
        if (f.holo && !ember) picture = f.holo->picture(HoloThing::Place, o.name);
        if (picture) pen.holo(picture, {p.info + 60 * p.u, m}, std::min(step * 1.25f, 124 * p.u), faded(l.lit, o.best ? 1.0f : 0.8f));
        else pen.emblem({p.info + by_look(60.0f, 23.0f, 0.0f) * p.u, m}, by_look(52.0f, 46.0f, 0.0f) * p.u, o.sign, ember ? l.value : l.lit);
        const float x = p.info + by_look(156.0f, 72.0f, 0.0f) * p.u;
        if (ember) {
            const Letters name = as_high(l.type.name, 33);
            pen.write({x, m - 13 * p.u}, name, l.title, o.name), pen.write({x, m + 19 * p.u}, as_high(l.type.label, 24), l.label, o.what);
        } else pen.write({x, m - 17 * p.u}, l.type.name, o.best ? l.title : l.value, o.name), pen.write({x, m + 23 * p.u}, as_high(l.type.label, 26), l.label, first_large(o.what));
        pen.write({away_x, m}, as_high(l.type.sentence, ember ? 30 : 34), l.value, how_far(o.metres), 1);
        Letters number = as_high(l.type.number, ember ? 38 : 44);
        pen.figures({price_x, m}, number, o.best ? l.title : l.value, std::format("{:.0f}", o.price));
        if (ember && s.price > 0) pen.figures({p.info_to, m}, number, o.gain < 0 ? l.label : l.value, o.gain == 0 ? "0" : std::format("{:+.0f}", o.gain));
        y += step;
        pen.hair({p.info, y - 2 * p.u}, p.info_to);
    }
    if (s.places.empty()) pen.write({p.info, y + 40 * p.u}, l.type.sentence, l.text, "Nobody else near here.");
}

// book-begin: map
// The same in Signal: how far away they are from left to right, what they pay upwards. A name stands at the left or the right of its line, wherever none of them lies over another.
void places_as_map(Pen& pen, const Places& p, const WareSeen& s, const std::string& here, float top, float base)
{
    const DisplayLook& l = look();
    const float u = p.u, w = p.info_to - p.info;
    pen.write({p.info, top}, l.type.label, l.label, s.wanted ? "What others pay for a tonne, and how far away they are" : "What others ask for a tonne, and how far away they are");
    if (s.places.empty()) return pen.write({p.info, top + 60 * u}, l.type.sentence, l.text, "Nobody else near here trades it.");
    double far_ = 0, low = s.price > 0 ? s.price : 1e9, high = s.price;
    for (const WareSeen::Place& o : s.places) far_ = std::max(far_, o.metres / 1000), low = std::min(low, o.price), high = std::max(high, o.price);
    const float km = w * 0.80f / static_cast<float>(std::max(far_, 1.0));
    const int every = far_ > 60 ? 10 : far_ > 25 ? 5 : 1;
    pen.list.AddRectFilled({p.info, base}, {p.info_to, base + 2 * u}, l.lit);
    for (int k = 0; static_cast<float>(k) * km <= w; k += every) pen.list.AddRectFilled({p.info + static_cast<float>(k) * km, base}, {p.info + static_cast<float>(k) * km + 1.6f * u, base + (k % (5 * every) == 0 ? 14 : 7) * u}, l.label);

    struct Mark { const WareSeen::Place* o; float x, y; Letters number, name; Box box; };
    const Letters what = as_high(l.type.label, 26);
    const float lowest = 84 * u, highest = base - top - 74 * u;
    bool narrow = false;                        // what a station is stands below its name, not beside it
    const auto box_of = [&](const Mark& m, int side) {
        const float name = pen.wide(m.o->name, m.name), kind = pen.wide(m.o->what, what), wide = std::max(pen.wide(std::format("{:.0f}", m.o->price), m.number), narrow ? std::max(name, kind) : name + 12 * u + kind), x = side > 0 ? m.x + 18 * u : m.x - 18 * u - wide;
        return Box{{x, m.y - 34 * u}, {x + wide, m.y + (narrow ? 92.0f : 62.0f) * u}};
    };
    std::vector<Mark> marks;
    for (const WareSeen::Place& o : s.places) {
        const auto share = static_cast<float>(high > low ? (o.price - low) / (high - low) : 1);
        marks.push_back({&o, p.info + static_cast<float>(o.metres / 1000) * km, base - glm::mix(lowest, highest, share), o.best ? as_high(l.type.figure, 76) : as_high(l.type.figure, 56), as_high(l.type.name, 30), {}});
    }
    const std::string own = std::format("{:.0f}", s.price);
    // Here as well: at the very left, and as high as its own price.
    const float home_y = base - glm::mix(lowest, highest, static_cast<float>(s.price > 0 && high > low ? (s.price - low) / (high - low) : 0));
    const Box home = s.price > 0 ? Box{{p.info + 18 * u, home_y - 34 * u}, {p.info + 18 * u + std::max(pen.wide(own, marks[0].number), pen.wide(here, marks[0].name) + 12 * u + pen.wide("here", what)), home_y + 62 * u}} : Box{};
    const auto over = [](const Box& a, const Box& b) { return std::max(0.0f, std::min(a.b.x, b.b.x) - std::max(a.a.x, b.a.x)) * std::max(0.0f, std::min(a.b.y, b.b.y) - std::max(a.a.y, b.a.y)); };
    const auto worst = [&](unsigned sides) {
        float all = 0;
        for (size_t i = 0; i < marks.size(); ++i) {
            const Box a = box_of(marks[i], sides >> i & 1 ? 1 : -1);
            all += over(a, home) + std::max(0.0f, a.b.x - p.info_to) * 1000 + std::max(0.0f, p.info - a.a.x) * 1000;
            for (size_t k = 0; k < marks.size(); ++k) if (k != i) all += over(a, {{marks[k].x - 9 * u, marks[k].y - 9 * u}, {marks[k].x + 9 * u, base}}) * 4 + (k > i ? over(a, box_of(marks[k], sides >> k & 1 ? 1 : -1)) * 8 : 0);
        }
        return all;
    };
    const auto best_sides = [&] { unsigned best = (1u << marks.size()) - 1; for (unsigned t = 0; t < 1u << marks.size(); ++t) if (worst(t) < worst(best)) best = t; return best; };
    unsigned sides = best_sides();
    if (worst(sides) > 0) {
        narrow = true;
        for (Mark& m : marks) m.y = std::min(m.y, base - 104 * u);
        sides = best_sides();
    }
    if (worst(sides) > 0) {                     // still no room: then one above the other, in the order of their prices
        std::vector<size_t> order(marks.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = i;
        std::ranges::stable_sort(order, {}, [&](size_t i) { return marks[i].o->price; });
        for (size_t i = 0; i < order.size(); ++i) marks[order[i]].y = base - glm::mix(104 * u, highest, order.size() > 1 ? static_cast<float>(i) / static_cast<float>(order.size() - 1) : 1);
        sides = best_sides();
    }
    const auto stem = [&](float x, float y, bool best) {
        const float half = (best ? 2.5f : 1.0f) * u, r = (best ? 9 : 6) * u;
        pen.list.AddRectFilled({x - half, y}, {x + half, base}, l.lit);
        pen.list.AddCircleFilled({x, y}, r, best ? l.lit : IM_COL32(11, 12, 13, 255)), pen.list.AddCircle({x, y}, r, l.lit, 0, 2 * u);
    };
    for (const Mark& m : marks) stem(m.x, m.y, m.o->best);
    if (home.there()) stem(p.info, home_y, false);
    for (size_t i = 0; i < marks.size(); ++i) {
        const Mark& m = marks[i];
        const int side = sides >> i & 1 ? 1 : -1;
        const Box b = box_of(m, side);
        const float x = side > 0 ? b.a.x : b.b.x, align = side > 0 ? 0.0f : 1.0f, kind = pen.wide(m.o->what, what);
        pen.write({x, b.a.y + 30 * u}, m.number, l.title, std::format("{:.0f}", m.o->price), align);
        if (narrow) pen.write({x, b.a.y + 78 * u}, m.name, l.title, m.o->name, align), pen.write({x, b.a.y + 112 * u}, what, l.label, m.o->what, align);
        else pen.write({x - align * (kind + 12 * u), b.a.y + 80 * u}, m.name, l.title, m.o->name, align), pen.write({x + (1 - align) * (pen.wide(m.o->name, m.name) + 12 * u), b.a.y + 80 * u}, what, l.label, m.o->what, align);
    }
    if (home.there()) pen.write({home.a.x, home.a.y + 30 * u}, as_high(l.type.figure, 56), l.title, own), pen.write({home.a.x, home.a.y + 80 * u}, marks[0].name, l.title, here), pen.write({home.a.x + pen.wide(here, marks[0].name) + 12 * u, home.a.y + 80 * u}, what, l.label, "here");
    // Two that are equally far away push each other aside.
    std::ranges::sort(marks, {}, &Mark::x);
    float last = -1e9f;
    for (const Mark& m : marks) {
        const std::string words = how_far(m.o->metres);
        const float half = pen.wide(words, what) * 0.5f, x = std::max(m.x, last + half + 16 * u);
        pen.write({x, base + 42 * u}, what, l.text, words, 0.5f), last = x + half;
    }
}
// book-end: map

// How much of it: his hold, a cell for each tonne.
void how_much(Pen& pen, const Places& p, const WareSeen& s)
{
    const DisplayLook& l = look();
    const Cells c = cells_of(s);
    const float u = p.u, share = 1.0f / static_cast<float>(c.all);
    const ImU32 taken = is(LookKind::Ember) ? l.used : is(LookKind::Ice) ? faded(l.lit, 0.36f) : l.text, chosen = by_look(faded(l.lit, 0.92f), l.lit, l.button), stays = is(LookKind::Signal) ? faded(l.button, 0.35f) : faded(l.lit, 0.50f), none = faded(l.lit, 0.13f);
    const auto colour = [&](int i) { return i < c.taken ? taken : i < c.taken + c.chosen ? chosen : i < c.taken + c.chosen + c.stays ? stays : none; };
    const int used = static_cast<int>(std::lround(s.taken + s.aboard));
    const std::string before = c.buys || s.goes == 0 ? std::format("{} t on board", used) : std::format("{:.0f} t of it on board", s.aboard);
    const std::string after = s.goes == 0 ? c.all > used ? std::format("{} t free", c.all - used) : "no room left" : s.stops.empty() ? "" : std::format("{} t, {}", s.goes, s.stops);
    const std::string number = std::format("{}", s.goes > 0 ? s.tonnes : used), heading = s.goes > 0 ? "How much" : "In your hold";
    if (p.round) {
        const vec2 m = p.bar.middle();
        const float r = p.bar.wide() * 0.5f, thick = r * 0.17f, mid = r * 0.75f, gap = std::min(0.0042f, kDialTurns * share * 0.12f);
        for (int i = 0; i < c.all; ++i) {
            const float from = kDialFrom + kDialTurns * share * static_cast<float>(i) + gap, to = kDialFrom + kDialTurns * share * static_cast<float>(i + 1) - gap;
            const int steps = std::max(1, static_cast<int>((to - from) * 90));
            for (int k = 0; k <= steps; ++k) { const vec2 q = on_dial(m, mid, glm::mix(from, to, static_cast<float>(k) / static_cast<float>(steps))); pen.list.PathLineTo({q.x, q.y}); }
            pen.list.PathStroke(colour(i), 0, thick);
        }
        for (int i = 0; i <= 16; ++i) { const float t = kDialFrom + kDialTurns * static_cast<float>(i) / 16; pen.line(on_dial(m, r * 0.87f, t), on_dial(m, r * (i % 4 == 0 ? 0.98f : 0.93f), t), faded(l.label, i % 4 == 0 ? 1.0f : 0.7f), 1.1f); }
        const Letters large = l.type.huge, unit = as_high(l.type.figure, 42);
        const float wide = pen.wide(number, large) + 10 * u + pen.wide("t", unit);
        const ImU32 ink = s.goes > 0 ? l.value : l.label;
        pen.write({m.x - wide * 0.5f, m.y - 30 * u}, large, ink, number), pen.write({m.x + wide * 0.5f - pen.wide("t", unit), m.y - 16 * u}, unit, ink, "t");
        pen.write({m.x, m.y + 30 * u}, l.type.label, l.label, s.goes == 0 ? "on board" : c.buys ? "to buy" : "to sell", 0.5f);
        if (s.goes > 0) pen.tap({p.fewer.a.x, p.fewer.middle().y}, "A"), pen.tap({p.more.a.x, p.more.middle().y}, "D");
        const Letters small = as_high(l.type.label, 25);
        const std::string first = s.goes == 0 ? after : before;
        const float x = m.x - (pen.wide(first, small) + 30 * u) * 0.5f, y = m.y + 130 * u;
        pen.list.AddRectFilled({x, y - 9 * u}, {x + 18 * u, y + 9 * u}, s.goes == 0 ? none : c.buys ? taken : chosen), pen.write({x + 30 * u, y}, small, l.label, first);
        if (s.goes > 0 && !after.empty()) pen.write({m.x, y + 34 * u}, pen.fitted(after, small, 372 * u, px(22)), l.label, after, 0.5f);
        return;
    }
    // From one cell to the next: room between them, but never more than a cell of a large hold has.
    const float gap = std::min(by_look(6.0f, 0.0f, 12.0f) * u, p.bar.wide() * share * 0.22f), step = (p.bar.wide() + gap) * share;
    for (int i = 0; i < c.all; ++i) pen.list.AddRectFilled({p.bar.a.x + step * static_cast<float>(i), p.bar.a.y}, {p.bar.a.x + step * static_cast<float>(i + 1) - gap, p.bar.b.y}, is(LookKind::Ice) && c.chosen > 0 && i == c.taken + c.chosen - 1 ? l.title : colour(i));
    const Letters small = as_high(l.type.label, 26);
    const float below = p.bar.b.y + by_look(28.0f, 0.0f, 32.0f) * u;
    if (is(LookKind::Ice)) {
        pen.write({p.info, 986 * u}, l.type.group, l.label, heading);
        const Letters large = as_high(l.type.huge, 92), unit = as_high(l.type.figure, 42);
        pen.write({p.info, p.bar.middle().y}, large, s.goes > 0 ? l.title : l.label, number), pen.write({p.info + pen.wide(number, large) + 14 * u, p.bar.b.y - 16 * u}, unit, s.goes > 0 ? l.title : l.label, "t");
        pen.write({p.bar.a.x, below}, small, l.label, before), pen.write({p.bar.b.x, below}, small, l.label, after, 1);
        return;
    }
    pen.write({p.info, 992 * u}, l.type.label, l.label, heading);
    if (s.goes > 0) (void)pen.tap({p.fewer.a.x, p.fewer.middle().y}, "A"), (void)pen.tap({p.more.a.x, p.more.middle().y}, "D"), pen.write({p.info_to, p.more.middle().y}, small, l.text, "less, more", 1);
    pen.write({p.info, below}, small, l.text, before);
    // Under its own cells, if there is room for the words.
    const float x = p.bar.a.x + step * static_cast<float>(c.buys ? c.taken : 0), wide = pen.wide(after, small);
    if (!after.empty()) { const float least = p.info + pen.wide(before, small) + 40 * u; pen.write({std::min(std::max(x, least), p.info_to - wide), below}, small, l.text, after); }
}

// What it costs, what it brings, and the one number that matters, beside the button.
void sums(Pen& pen, const Places& p, const DeskRow& row)
{
    const DisplayLook& l = look();
    const float u = p.u, w = p.info_to - p.info;
    const bool bad = row.comes && row.comes->credits < 0, trade = row.ware.has_value();
    const ImU32 strong = bad ? l.danger : l.title;
    const std::string comes = row.comes ? thousands(std::abs(row.comes->credits)) : "";
    if (is(LookKind::Ice)) {
        const Letters number = as_high(l.type.figure, 50), large = l.type.figure;
        const float y = 1172 * u, each = w * 0.34f;
        float x = p.info;
        for (const Sum& s : row.sums) pen.write({x, y}, pen.fitted(s.says, l.type.label, each - 20 * u, px(23)), l.label, s.says), pen.write({x, y + 52 * u}, number, l.value, thousands(s.credits)), x += each;
        if (row.comes) pen.write({x, y}, l.type.label, l.label, row.comes->says), pen.write({x, y + 52 * u}, large, strong, comes), (void)(row.sums.empty() ? pen.write({x + pen.wide(comes, large) + 20 * u, y + 60 * u}, l.type.label, l.label, row.comes_short), 0 : 0);
    } else if (is(LookKind::Ember)) {
        const float x = trade ? p.info + 400 * u : p.info, step = 66 * u;
        float y = (trade ? 1018 - 33 * static_cast<float>(row.sums.size()) : 1112) * u;
        const Letters number = as_high(l.type.figure, 38), large = as_high(l.type.figure, 56);
        for (const Sum& s : row.sums) pen.write({x, y}, pen.fitted(s.says, l.type.sentence, p.info_to - x - 150 * u, px(24)), l.text, s.says), pen.figures({p.info_to, y}, number, l.value, thousands(s.credits)), y += step;
        if (row.comes) {
            if (!row.sums.empty() || !trade) pen.hair({x, y - step * 0.5f - (row.sums.empty() ? 12 * u : 0)}, p.info_to, true);
            y += 4 * u;
            pen.write({x, y}, l.type.sentence, l.title, row.comes->says), pen.figures({p.info_to, y}, large, bad ? l.danger : l.value, comes);
        }
    } else if (row.comes) {
        const float ends = (row.less.empty() ? p.button : p.other).a.x, room = ends - 36 * u - p.info, y = (p.button.a.y + p.button.b.y) * 0.5f;
        Letters large = pen.fitted(comes, l.type.huge, room, px(110));
        const float wide = pen.wide(comes, large);
        const Letters name = as_high(l.type.name, 32), small = as_high(l.type.label, 26);
        std::vector<std::string> says;
        for (const Sum& s : row.sums) says.push_back(std::format("{} {}", s.says, thousands(s.credits)));
        if (room - wide > 205 * u && comes.size() < 4) {        // the words beside it
            const float x = p.info + wide + 20 * u;
            pen.write({p.info - 8 * u, y}, large, strong, comes);
            const std::vector<std::string> lines = pen.lines(row.comes_short, name, ends - 30 * u - x);
            float at = y - (static_cast<float>(lines.size()) * 38 + static_cast<float>(says.size()) * 34 - 36) * 0.5f * u;
            for (const std::string& line : lines) pen.write({x, at}, name, l.title, line), at += 38 * u;
            for (const std::string& line : says) pen.write({x, at}, pen.fitted(line, small, ends - 20 * u - x, px(22)), l.label, line), at += 34 * u;
        } else {                                                // or above it
            std::string all = says.empty() ? "" : says[0];
            for (size_t i = 1; i < says.size(); ++i) all += ", " + says[i];
            pen.write({p.info, 1152 * u}, pen.fitted(row.comes_short, name, w, px(26)), l.title, row.comes_short);
            pen.write({p.info + pen.wide(row.comes_short, name) + 26 * u, 1154 * u}, small, l.label, all);
            pen.write({p.info - 8 * u, y}, large, strong, comes);
        }
    }
}

void told(const HudFacts& f, Pen& pen, const HudFacts::Desk& d, const Places& p, const DeskRow& row)
{
    const DisplayLook& l = look();
    const float u = p.u, w = p.info_to - p.info;
    // The picture at the upper right, the words around it.
    const float size = by_look(340.0f, 330.0f, 340.0f) * u, top = by_look(250.0f, 170.0f, 222.0f) * u;
    const vec2 m = {p.info_to - size * (is(LookKind::Ember) ? 0.46f : 0.5f), top + size * 0.5f};
    shown(f, pen, row, m, size);
    const Box around = {{m.x - size * 0.5f - 20 * u, 0}, {p.info_to, top + size * (row.ware ? 0.92f : 0.97f)}};
    // The name of a ware is a title; names of jobs and people are written as one writes them, or one reads capitals for a whole line.
    const Letters title = is(LookKind::Ice) ? row.ware ? Letters{l.type.heading.face, px(60), l.type.heading.gap, true} : as_high(l.type.figure, 54) : is(LookKind::Ember) ? Letters{l.type.heading.face, px(58)} : Letters{l.type.huge.face, px(112), -0.02f};
    const float step = by_look(42.0f, 41.0f, 43.0f) * u;
    float y = by_look(372.0f, 294.0f, 440.0f) * u, first = by_look(300.0f, 222.0f, 306.0f) * u;
    // A long name takes two lines before it gets smaller than the names in the list; in Signal a line lies below the first.
    const std::string& name = row.about.title;
    Letters type = pen.fitted(name, title, around.a.x - p.info, px(28));
    std::vector<std::string> lines = {name};
    if (const float least = px(by_look(42.0f, 44.0f, 0.0f)); type.high < least) type = title, type.high = least, lines = pen.lines(name, type, around.a.x - p.info);
    for (const std::string& line : lines) pen.write({p.info - by_look(4.0f, 0.0f, 5.0f) * u, first}, type, l.title, line), first += pen.unit(type.high) * 1.16f;
    y += pen.unit(type.high) * 1.16f * static_cast<float>(lines.size() - 1);
    const auto by = [&] { if (!row.about.by.empty()) y = flow(pen, {p.info, y}, p.info_to, l.type.label, l.label, row.about.by, around, 38 * u); };
    if (!row.ware) by(), y += 12 * u;
    const bool quoted = row.about.text.starts_with('"');         // somebody says it, and it is all there is here
    y = flow(pen, {p.info, y + (quoted ? 8 * u : 0)}, p.info_to, quoted ? as_high(l.type.sentence, 38) : l.type.sentence, quoted ? l.title : l.text, row.about.text, around, quoted ? step * 1.24f : step);

    if (row.ware) {
        y += 4 * u, by();
        if (is(LookKind::Signal)) places_as_map(pen, p, *row.ware, d.seen.title, std::max(y + 14 * u, 620 * u), 888 * u);
        else places_as_list(f, pen, p, *row.ware, std::max(y + by_look(24.0f, 20.0f, 0.0f) * u, by_look(640.0f, 600.0f, 0.0f) * u), by_look(960.0f, 896.0f, 0.0f) * u);
        if (is(LookKind::Ember)) pen.hair({p.info - 40 * u, 900 * u}, p.info_to + 40 * u, true);
        how_much(pen, p, *row.ware);
    } else {
        const float until = (row.comes ? by_look(1130.0f, 1060.0f, 1110.0f) : by_look(1250.0f, 1140.0f, 1190.0f)) * u, tank = row.tank ? 150 * u : 0;
        y = std::max(y + 20 * u, by_look(620.0f, 540.0f, 620.0f) * u);
        if (row.tank) {
            const Filled& t = *row.tank;
            const auto share = [&](double v) { return static_cast<float>(std::clamp(v / std::max(t.most, 1e-3), 0.0, 1.0)); };
            pen.write({p.info, y + 16 * u}, l.type.group, l.label, t.name);
            (void)amount(pen, {p.info, y + 66 * u}, l.type.number, l.type.label, l.value, l.label, std::format("{:.1f}", t.now), std::format("of {:.0f} {}", t.most, t.unit));
            if (t.with > t.now) pen.write({p.info_to, y + 70 * u}, l.type.sentence, l.title, std::format("{:.1f} {} when it is filled", t.with, t.unit), 1);
            pen.meter({p.info, y + 102 * u}, w, share(t.now), is(LookKind::Ember) ? l.used : l.lit, share(t.with) - share(t.now)), y += tank;
        }
        const float each = std::min(54 * u, row.about.facts.empty() ? 0 : (until - y) / static_cast<float>(row.about.facts.size()));
        if (!row.about.facts.empty()) pen.hair({p.info, y}, p.info_to, true);
        for (const auto& [what, much] : row.about.facts) {
            const float mid = y + each * 0.5f;
            pen.write({p.info, mid}, l.type.label, l.label, what);
            pen.write({p.info_to, mid}, pen.fitted(much, l.type.sentence, w - pen.wide(what, l.type.label) - 30 * u, px(24)), l.title, much, 1), y += each;
            pen.hair({p.info, y}, p.info_to);
        }
    }
    sums(pen, p, row);
}

// ---- The whole screen -----------------------------------------------------------------------------------------------
Pen::Head head_of(const HudFacts& f)
{
    const HudFacts::Desk& d = f.desk;
    std::string money = f.purse, hold = f.hold;
    if (const size_t at = money.find(" credits"); at != std::string::npos) money.erase(at);
    if (const size_t at = hold.find(" / "); at != std::string::npos) hold.replace(at, 3, " of ");
    Pen::Head h{.name = d.seen.title, .about = first_large(d.seen.what), .note = d.seen.sub, .sign = d.seen.sign, .has = {}, .back = false};
    if (!d.home) h.name = kPages[static_cast<size_t>(d.page)], h.about = d.seen.title, h.note = is(LookKind::Ice) ? first_large(d.seen.what) : d.seen.what, h.back = true;
    if (!money.empty()) h.has.push_back({"Credits", money});
    if (!hold.empty()) h.has.push_back({"Hold", hold});
    return h;
}

// What he has just been paid stands there until he leaves: once it was gone after seven seconds, behind this screen, and Philipp had to ask whether he had got his money.
void home(const HudFacts& f, Pen& pen, vec2 pointer)
{
    const DisplayLook& l = look();
    const HudFacts::Desk& d = f.desk;
    const float u = pen.unit(px(1)), ends = head_ends_at(pen.size, false), side = pen.unit(Pen::kSide), right = pen.size.x - side;
    const bool paid = !f.paid.empty();
    pen.behind({0, 0}, {pen.size.x, ends + (paid ? 210 : 70) * u}, 110 * u);
    pen.head(head_of(f));
    if (paid) {
        const float y = ends + 40 * u, x = side + pen.wide(f.paid, l.type.figure) + 40 * u;
        std::string money = f.paid;
        pen.write({side, y - 30 * u}, l.type.group, l.label, "You were paid");
        pen.write({side, y + 26 * u}, l.type.figure, l.title, money);
        const std::vector<std::string> what = pen.lines(f.paid_for, l.type.sentence, right - x);
        for (size_t i = 0; i < std::min<size_t>(what.size(), 2); ++i) pen.write({x, y + (26 - 20 * static_cast<float>(std::min<size_t>(what.size(), 2) - 1) + 40 * static_cast<float>(i)) * u}, l.type.sentence, l.text, what[i]);
    }
    if (!d.says.empty()) pen.behind({0, 776 * u}, {pen.size.x, 976 * u}, 120 * u);       // the dark below the cards begins higher
    std::vector<Card> cards;
    for (const auto& [name, says] : d.seen.cards) cards.push_back({name, says});
    hud_cards(pen, cards, d.card, card_at(cards.size(), pen.size, pointer), "go there");
    if (!d.says.empty()) {
        pen.write({pen.size.x * 0.5f, 886 * u}, l.type.name, d.good ? l.title : l.danger, d.says, 0.5f);
    }
}

}   // namespace

// book-begin: desk
void hud_desk(const HudFacts& f, Pen& whole)
{
    const HudFacts::Desk& d = f.desk;
    if (!d.on) return;
    const DisplayLook& l = look();
    const vec2 pointer = whole.size * 0.5f + vec2(f.pointer.x, -f.pointer.y) * whole.size.y * 0.5f;
    if (d.home) return home(f, whole, pointer), hud_pointer(whole, pointer);
    whole.behind();
    Pen pen{whole.list, page_size(whole.size), whole.view_proj};
    const Places p = places(d, pen.size);
    const DeskAt under = desk_at(d, whole.size, pointer);
    const float u = p.u;
    const DeskRow* const row = d.row >= 0 && static_cast<size_t>(d.row) < d.seen.rows.size() ? &d.seen.rows[static_cast<size_t>(d.row)] : nullptr;
    const auto rect = [&](float x0, float y0, float x1, float y1, ImU32 c) { pen.list.AddRectFilled({x0, y0}, {x1, y1}, c); };
    if (is(LookKind::Ember) && row) {                        // a darker pane, closed by a line above and one below
        const float a = p.info - 40 * u, b = p.info_to + 40 * u, low = 1290 * u;
        rect(a, head_ends_at(pen.size) - 48 * u, b, low, l.ground), pen.hair({a, low}, b, true);
    }
    if (is(LookKind::Signal)) for (const float x : {p.left, p.info, p.info_to}) rect(x, 0, x + std::max(1.0f, u), pen.size.y, faded(l.lit, 0.055f));
    Pen::Head head = head_of(f);
    head.lit = under.back;
    pen.head(head);
    if (row) joined(pen, p, p.rows[static_cast<size_t>(d.row)]);
    list(pen, d, p, under.row);
    if (!row) pen.write({p.left, head_ends_at(pen.size) + 60 * u}, l.type.name, l.text, d.page == static_cast<int>(Desk::Page::Jobs) ? "No work here just now. Others may have some." : "There is nothing here just now.");
    else {
        told(f, pen, d, p, *row);
        const char* const enter = is(LookKind::Ice) ? nullptr : "Enter";
        if (!row->more.empty()) pen.press(p.button.a, p.button.b, row->more, enter, under.button == 1);
        else if (!row->no.empty()) pen.press(p.button.a, p.button.b, row->no, nullptr, false, false);
        if (!row->less.empty()) pen.other(p.other.a, p.other.b, row->less, "A", under.button == -1);
    }
    // What the keys do now, and what has just been done.
    std::string does = row ? first_small(row->more.substr(0, row->more.find_first_of("0123456789"))) : "";          // the button says how much, the key only what
    for (const std::string_view end : {" ", " for"}) if (does.ends_with(end)) does.erase(does.size() - end.size());
    const bool amounts = row && row->ware && row->ware->goes > 0;
    if (amounts && is(LookKind::Ice)) hud_hints(pen, {{"W S", "ware"}, {"A D", "how much"}, {"Enter", does.c_str()}});
    else if (!does.empty()) hud_hints(pen, {{"W S", "choose"}, {"Enter", does.c_str()}});
    else if (row) hud_hints(pen, {{"W S", "choose"}});
    if (!d.says.empty()) {
        const float y = Pen::kFoot * pen.size.y;
        pen.write({p.list_to, y}, l.type.sentence, d.good ? l.title : l.danger, d.says, 1);
    }
    hud_pointer(whole, pointer);
}
// book-end: desk
