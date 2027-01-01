// The screens of the hall below the pad (docs/superpowers/specs/2027-01-01-three-looks-design.md). First which room; in each room a list at the left that stays where it is, and at the right all about the chosen one, against
// what he has. The middle belongs to the ship: nothing lies over it but marks where its parts are, and a line from the chosen one to its place.
//
// The three looks share the order of things and differ in measures (kSizes) and in what stands out: Ice sorts a comparison into better and worse, Ember puts the right side on a pane of its own, Signal shows the one number
// that matters very large, and the ship from above.
#include "scenes/space/hud.h"
#include "scenes/space/pen.h"
#include "scenes/space/ship_outline.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <vector>

using glm::vec2;

namespace {

struct Box {
    vec2 from = {}, to = {};
    vec2 middle() const { return (from + to) * 0.5f; }
    bool has(vec2 p) const { return p.x >= from.x && p.y >= from.y && p.x < to.x && p.y < to.y; }
};

// Measures of each look, in pixels of a picture with 1440 lines.
struct Sizes {
    float places, others;       // how wide the list is: of the parts of his ship; of ships and of fights
    float right, pad;           // how wide what stands at the right is, and how far inside of its pane
    float two, one, gap;        // rows of the list: with a second line, without, and between two
    float before, after;        // the heading of a group: from the last row to its middle, and from there to the next row
    float offer, offer_two;     // rows at the right
    float ship = 84, trigger = 62;
};
constexpr Sizes kSizes[] = {
    {.places = 470, .others = 560, .right = 640, .pad = 0, .two = 92, .one = 68, .gap = 0, .before = 42, .after = 32, .offer = 74, .offer_two = 92},
    {.places = 452, .others = 560, .right = 672, .pad = 36, .two = 84, .one = 68, .gap = 7, .before = 38, .after = 34, .offer = 78, .offer_two = 92},
    {.places = 560, .others = 560, .right = 659, .pad = 0, .two = 60, .one = 60, .gap = 0, .before = 44, .after = 32, .offer = 64, .offer_two = 88},
};

// Where everything lies, in pixels: drawn and hit by the same numbers.
struct Places {
    LookKind kind;
    const Sizes& s;
    float u;                    // of this picture, for one of 1440 lines
    bool hatch;                 // he looks at a place for weapons
    bool tight;                 // the limits of his ship stand at the foot, and take their room from the list
    bool parts;                 // the parts of his ship at the left, and what fits into one of them at the right; else the offers themselves are the list
    float top;                  // the middle of the first heading
    float foot;                 // from here on down the ship as a whole
    vec2 left, right;           // the two columns, from and to
    std::vector<Box> list, offers;
    Box aims[2], button, free;  // free: what belongs to the ship
    float after = 0;            // where the words about the chosen one may begin, and where they have to end
    float low = 0;
    float advice = 0;           // the last line of what would help, if he cannot have it

    Places(const HudFacts::Shop& d, vec2 size) : kind(look().kind), s(kSizes[static_cast<size_t>(kind)]), u(size.y / 1440), hatch(is_hatch(d.bay)), tight(!d.seen.limits.empty()), parts(!d.seen.places.empty()), top(head_ends_at(size))
    {
        const bool ice = kind == LookKind::Ice, ember = kind == LookKind::Ember, budgets = !d.seen.limits.empty();
        const float side = Pen::kSide * size.y;
        foot = (!parts ? 1310 : ice ? (budgets ? 1132.0f : 1184.0f) : ember ? (budgets ? 1040.0f : 1164.0f) : (budgets ? 996.0f : 1180.0f)) * u;
        left = {side, side + (parts ? s.places : s.others) * u}, right = {size.x - side - (s.pad + s.right) * u, size.x - side - s.pad * u};

        const float out = kind == LookKind::Signal ? 14 * u : 0;       // a chosen row of Signal begins before its words
        const std::vector<WorkshopRow>& rows = parts ? d.seen.places : d.seen.offers;
        const bool ships = std::ranges::none_of(rows, [](const WorkshopRow& r) { return r.of > 0; });
        const auto high = [&](const WorkshopRow& row) { return !parts && ships ? s.ship : second(row) ? s.two : s.one; };
        float needs = 0;
        for (size_t i = 0; i < rows.size(); ++i) needs += (rows[i].group.empty() ? 0 : (i ? s.before : 0) + s.after) + high(rows[i]) + s.gap;
        const float closer = std::min(1.0f, ((kind == LookKind::Signal ? 1310 * u : foot - 22 * u) - top) / std::max(needs * u, 1.0f));         // a long list moves together, and never out of the picture
        float y = top;
        for (size_t i = 0; i < rows.size(); ++i) {
            y += (rows[i].group.empty() ? 0 : (i ? s.before : 0) + s.after) * closer * u;
            list.push_back({{left.x - out, y}, {left.y, y + high(rows[i]) * closer * u}}), y += (high(rows[i]) + s.gap) * closer * u;
        }

        button = ice ? Box{{right.y - 520 * u, 1292 * u}, {right.y, 1384 * u}} : ember ? Box{{right.x, 1166 * u}, {right.y, 1262 * u}} : Box{{right.y - 600 * u, 1228 * u}, {right.y, 1334 * u}};
        low = ice ? (parts ? foot - 22 * u : 1262 * u) : button.from.y - 24 * u;
        advice = ice && parts ? foot - 40 * u : button.from.y - 34 * u;
        const bool triggers = d.bay == static_cast<int>(Bay::Triggers);
        y = top + (ember && parts ? (triggers ? 118 : 104) * u : 0);
        if (parts) {
            for (size_t i = 0; i < d.seen.offers.size(); ++i) {
                const WorkshopRow& row = d.seen.offers[i];
                y += i == 0 ? (ember && row.group.empty() ? 0 : s.after * u) : row.group.empty() ? 0 : (s.before + s.after) * u;
                offers.push_back({{right.x - s.pad * u - out, y}, {right.y + s.pad * u, y + (triggers ? s.trigger : second(row) ? s.offer_two : s.offer) * u}}), y = offers.back().to.y;
            }
            if (d.seen.aims && !offers.empty()) {
                y += 16 * u;
                const float half = (right.y - right.x - 12 * u) * 0.5f;
                for (int i = 0; i < 2; ++i) aims[i] = {{right.x + static_cast<float>(i) * (half + 12 * u), y}, {right.x + static_cast<float>(i) * (half + 12 * u) + half, y + 56 * u}};
                y += 56 * u;
            }
        }
        after = y;
        free = {{left.y + 56 * u, top}, {right.x - (s.pad + 40) * u, foot - 96 * u}};
    }
    // What stands below the name of a row: what is in a hatch, what a step brings, where a ship of his is. Where there is little room, what is in a hatch stands beside its name.
    bool second(const WorkshopRow& row) const
    {
        if (row.sub.empty() || row.bay == static_cast<int>(Bay::Triggers)) return false;
        if (row.bay >= 0) return kind != LookKind::Signal && !tight;
        return parts ? !hatch : row.his;
    }
};

const char* sign_of(int bay)
{
    constexpr const char* kSigns[kBays] = {"laser", "gun", "missile", "engine", "shield", "racks", "tank", "hold", "", "", "triggers", "fitting"};
    return bay >= 0 && bay < kBays ? kSigns[bay] : "";
}
std::string lower(std::string words) { if (!words.empty() && words[0] >= 'A' && words[0] <= 'Z') words[0] = static_cast<char>(words[0] + 32); return words; }
// "1,200 m/s": the number, and what it is counted in.
std::pair<std::string, std::string> number_and_unit(const std::string& value)
{
    const size_t end = value.find(' ');
    return end == std::string::npos ? std::pair{value, std::string()} : std::pair{value.substr(0, end), value.substr(end + 1)};
}

// ---------------------------------------------------------------- where things are on the ship

// book-begin: shop-marks
// Where the parts of his ship are in the picture, as far as they lie in the middle that is free. They come and go softly at its edges, since the camera moves.
struct Mark {
    int bay;
    vec2 at, r;                 // r: about how large such a part is there
    float share;                // how much of it is to be seen
};
std::vector<Mark> marks_of(const HudFacts::Shop& d, const Places& p, vec2 size)
{
    std::vector<Mark> out;
    for (const HudFacts::Shop::Mark& mark : d.marks) {
        if (d.inside && mark.bay != d.bay) continue;
        for (int i = 0; i < mark.many; ++i) {
            const glm::vec4 c = d.view_proj * glm::vec4(mark.place[i], 1);
            if (c.w < 0.5f) continue;
            const vec2 at = (vec2(c) / c.w * 0.5f + 0.5f) * size;
            const vec2 edge = glm::min(at - p.free.from, p.free.to - at);
            float share = glm::smoothstep(0.0f, 46 * p.u, std::min(edge.x, edge.y));
            const bool chosen = mark.bay == d.bay;
            // What the hull hides is not shown, or it would seem to lie on what stands before it. Of the chosen one always the better side.
            if (!chosen || (mark.many > 1 && mark.seen[i] < mark.seen[1 - i])) share *= mark.seen[i];
            // Two that lie at the same place in the picture: only the first.
            if (!chosen) for (const Mark& other : out) share *= glm::smoothstep(22 * p.u, 40 * p.u, glm::distance(other.at, at));
            if (share < 0.02f) continue;
            const float away = glm::length(glm::vec3(d.view_proj[0][1], d.view_proj[1][1], d.view_proj[2][1])) / c.w * 0.5f * size.y;      // pixels for a metre there
            const float r = std::clamp(1.15f * away, 30 * p.u, 104 * p.u);
            out.push_back({mark.bay, at, glm::min(vec2(r, 0.86f * r), edge + 10 * p.u), share});
        }
    }
    return out;
}
int mark_at(const HudFacts::Shop& d, const Places& p, vec2 size, vec2 pointer)
{
    int bay = -1;
    float least = 34 * p.u;
    for (const Mark& m : marks_of(d, p, size)) if (const float away = glm::distance(m.at, pointer); m.share > 0.5f && away < least) least = away, bay = m.bay;
    return bay;
}

// A way with one bend, first across and then slanting, or first up or down where the place lies far above or below: it moves with its end and never jumps.
std::vector<vec2> slanting(vec2 from, float bend, vec2 to)
{
    const float side = to.x > bend ? 1.0f : -1.0f, across = std::abs(to.x - bend), up = to.y - from.y, much = std::abs(up), way = up > 0 ? 1.0f : -1.0f;
    if (much > across) return {from, {bend, from.y}, {bend, from.y + way * (much - across)}, to};
    return {from, {bend + side * (across - much), from.y}, to};
}

void marks(Pen& pen, const HudFacts::Shop& d, const Places& p, int under)
{
    const std::vector<Mark> all = marks_of(d, p, pen.size);
    std::vector<const Mark*> chosen;
    for (const Mark& m : all) if (m.bay == d.bay) chosen.push_back(&m);
    std::ranges::sort(chosen, {}, [](const Mark* m) { return m->at.x; });
    for (size_t i = 0; i < p.list.size() && !chosen.empty(); ++i) {
        if (d.seen.places[i].bay != d.bay) continue;
        const Box& row = p.list[i];
        if (p.kind == LookKind::Ice) {                          // to the nearer one, whose brackets are larger
            const Mark& m = *std::ranges::max(chosen, {}, [](const Mark* k) { return k->r.x; });
            const float y = row.middle().y, bend = std::min(row.to.x + 126 * p.u, m.at.x - m.r.x);
            pen.lead({{row.to.x, y}, {bend, y}, {m.at.x - m.r.x, m.at.y + std::clamp(1.5f * (y - m.at.y), -m.r.y, m.r.y)}}, 0, m.share);
        } else if (p.kind == LookKind::Ember) {                 // over both, and down to each
            const float y = row.middle().y;
            for (size_t k = chosen.size(); k-- > 0;) {
                const Mark& m = *chosen[k];
                pen.lead({{k ? chosen[k - 1]->at.x : row.to.x + 26 * p.u, y}, {m.at.x, y}}, 0, m.share);
                // Down over the hull it is only a hint, and strong again where it arrives.
                const float end = m.at.y - (m.at.y > y ? 46 : -46) * p.u, way = end - y;
                if (std::abs(m.at.y - y) < 60 * p.u) continue;
                constexpr int kParts = 24;
                for (int i = 0; i < kParts; ++i) {
                    const float from = static_cast<float>(i) / kParts, to = static_cast<float>(i + 1) / kParts, t = std::abs(from + to - 1);
                    pen.lead({{m.at.x, y + way * from}, {m.at.x, y + way * to}}, 0, m.share * glm::mix(0.38f, 1.0f, glm::smoothstep(0.35f, 0.95f, t)));
                }
            }
        } else {                                                // from the place at the left to one side, and from what fits there to the other
            const float y = row.to.y - 2 * p.u;
            pen.lead(slanting({row.to.x, y}, row.to.x + 36 * p.u, chosen.front()->at), 21 * p.u, chosen.front()->share);
            if (d.inside && chosen.size() > 1 && d.offer >= 0 && static_cast<size_t>(d.offer) < p.offers.size()) {
                const Box& offer = p.offers[static_cast<size_t>(d.offer)];
                pen.lead(slanting({offer.from.x, offer.to.y - 2 * p.u}, offer.from.x - 26 * p.u, chosen.back()->at), 21 * p.u, chosen.back()->share);
            }
        }
    }
    for (const Mark& m : all) pen.spot(m.at, m.r, m.bay == d.bay ? Pen::Spot::Chosen : m.bay == under ? Pen::Spot::Lit : Pen::Spot::Plain, m.share);
}

// The ship from above, its bow to the right, and where its places are: seen as a whole also while the camera is close to one of them.
void plan(Pen& pen, const HudFacts& f, const Places& p)
{
    const ShipOutline* o = f.own_ship.outline;
    const float from = p.list.back().to.y + 56 * p.u, to = 1312 * p.u;
    if (!o || to - from < 190 * p.u || !(o->high.x > o->low.x && o->high.y > o->low.y)) return;
    const DisplayLook& l = look();
    pen.write({p.left.x, from}, l.type.name, l.title, f.shop.seen.ship);
    const vec2 room = {p.left.y - p.left.x, to - from - 44 * p.u}, large = o->high - o->low, middle = (o->low + o->high) * 0.5f;
    const float scale = std::min(room.x / large.y, room.y / large.x);
    const vec2 m = {p.left.x + 0.5f * large.y * scale, to - 0.5f * room.y};
    const auto at = [&](vec2 k) { return m + scale * vec2(middle.y - k.y, k.x - middle.x); };
    for (const glm::vec4& line : o->lines) pen.line(at({line.x, line.y}), at({line.z, line.w}), faded(l.lit, 0.55f), 0.9f);
    for (const bool chosen : {false, true})
        for (const HudFacts::Shop::Mark& mark : f.shop.marks)
            for (int i = 0; i < mark.many; ++i) if ((mark.bay == f.shop.bay) == chosen) {
                const vec2 k = at(o->seen(mark.place[i]));
                const ImU32 c = chosen ? l.button : l.title;
                pen.list.AddCircleFilled(pen.at(k), (chosen ? 14 : 7) * p.u, l.ground | IM_COL32_A_MASK), pen.list.AddCircle(pen.at(k), (chosen ? 14 : 7) * p.u, c, 0, std::max(1.0f, 2.4f * p.u));
                if (chosen) pen.list.AddCircleFilled(pen.at(k), 6 * p.u, c);
            }
}
// book-end: shop-marks

// ---------------------------------------------------------------- lists

ImU32 name_ink(const Places& p) { return p.kind == LookKind::Ice ? look().value : look().title; }
Letters heavier(Letters t, Pen::Row is) { if (is == Pen::Row::Chosen && look().kind == LookKind::Ice) t.face = t.face == UiFace::Saira ? UiFace::SairaMedium : UiFace::SairaBroadMedium; return t; }       // black on white looks thinner than white on black

// A heading over some rows, in the words of the game.
void heading(Pen& pen, const Places& p, vec2 column, float first_row, const std::string& words, const std::string& right = {}) { pen.group({column.x, first_row - p.s.after * p.u}, column.y, words, right); }

// The list at the left: the parts of his ship, or ships, or fights.
void list_at_left(Pen& pen, const HudFacts& f, const Places& p, int lit)
{
    const DisplayLook& l = look();
    const HudFacts::Shop& d = f.shop;
    const std::vector<WorkshopRow>& rows = p.parts ? d.seen.places : d.seen.offers;
    const bool sizes = std::ranges::any_of(rows, [](const WorkshopRow& r) { return r.size > 0; }), levels = std::ranges::any_of(rows, [](const WorkshopRow& r) { return r.of > 0; });
    const auto shown = [&](const WorkshopRow& row) { return f.holo && !p.parts ? f.holo->picture(HoloThing::Ship, row.title) : HoloPicture{}; };
    const bool pictures = std::ranges::any_of(rows, [&](const WorkshopRow& r) { return static_cast<bool>(shown(r)); });
    for (size_t i = 0; i < rows.size(); ++i) {
        const WorkshopRow& row = rows[i];
        const Box& b = p.list[i];
        const bool chosen = p.parts ? row.bay == d.bay : static_cast<int>(i) == d.offer;
        const Pen::Row is = chosen ? p.parts && d.inside ? Pen::Row::Open : Pen::Row::Chosen : lit == static_cast<int>(i) ? Pen::Row::Lit : Pen::Row::Plain;
        if (!row.group.empty()) heading(pen, p, p.left, b.from.y, row.group, p.parts && sizes && row.size > 0 ? "Size" : i == 0 && !p.parts && levels ? "How hard" : i == 0 && !p.parts ? "Price" : "");
        pen.row(b.from, b.to, is);
        if (p.kind != LookKind::Ember && !chosen) pen.hair({p.left.x, b.to.y - pen.thin()}, p.left.y);
        const float y = b.middle().y, in = (p.kind == LookKind::Signal ? 0 : 20) * p.u, strong = p.kind == LookKind::Signal ? 8 * p.u : 20 * p.u;
        float x = p.left.x + in, end = p.left.y - strong;
        const ImU32 sign = chosen && p.kind == LookKind::Signal ? l.button : pen.ink(is, p.kind == LookKind::Ice ? l.text : l.value);
        if (p.parts) pen.emblem({x + 23 * p.u, y}, 46 * p.u, sign_of(row.bay), sign), x += 64 * p.u;
        else if (pictures || levels) {                          // the ship itself; of a fight who waits there
            if (const HoloPicture picture = shown(row)) pen.holo(picture, {x + 46 * p.u, y}, std::min(118 * p.u, 1.7f * (b.to.y - b.from.y)), sign);
            else if (levels) pen.emblem({x + 46 * p.u, y}, 40 * p.u, row.of > 0 ? "raider" : "watch", sign);
            x += 110 * p.u;
        }
        // At the right what one compares: its size, how far it is built, its price.
        if (row.size > 0) pen.figures({end, y}, heavier(l.type.number, is), pen.ink(is, l.value), std::format("{}", row.size)), end -= 44 * p.u;
        else if (p.parts && is_hatch(row.bay)) end -= 44 * p.u;
        else if (row.of > 0) pen.steps({end, y}, row.level, row.of, pen.ink(is, l.value)), end -= (26.0f * static_cast<float>(row.of) + 18) * p.u;
        else if (!row.value.empty()) {
            const Letters t = row.his ? l.type.label : heavier(l.type.number, is);
            const ImU32 c = pen.ink(is, row.his ? l.label : row.dear ? l.quiet : l.value);
            row.his ? pen.write({end, y}, t, c, row.value, 1) : pen.write({end, y}, t, c, row.value, 1);
            end -= pen.wide(row.value, t) + 24 * p.u;
        }
        Letters name = heavier(l.type.name, is);
        name.high = px(p.kind == LookKind::Ice ? 34 : 32);
        const bool two = p.second(row);
        if (!two && !row.sub.empty() && is_hatch(row.bay) && p.parts) {           // beside the name, so much of it as there is room for
            const std::string what = row.sub.substr(0, row.sub.find(','));
            pen.write({end, y}, pen.fitted(what, l.type.label, end - x - pen.wide(row.title, name) - 24 * p.u, px(24)), pen.ink(is, l.label), what, 1);
            end -= pen.wide(what, l.type.label) + 20 * p.u;
        }
        pen.write({x, two ? y - 17 * p.u : y}, pen.fitted(row.title, name, end - x, px(28)), pen.ink(is, name_ink(p)), row.title);
        if (two) pen.write({x, y + 21 * p.u}, pen.fitted(row.sub, l.type.label, end - x, px(24)), is == Pen::Row::Chosen ? l.on_chosen : is == Pen::Row::Open ? l.value : l.label, row.sub);
    }
}

// At the right what fits into that place.
void offers(Pen& pen, const HudFacts& f, const Places& p, int lit)
{
    const DisplayLook& l = look();
    const HudFacts::Shop& d = f.shop;
    const std::vector<WorkshopRow>& rows = d.seen.offers;
    const bool hatch = is_hatch(d.bay), triggers = d.bay == static_cast<int>(Bay::Triggers), signal = p.kind == LookKind::Signal;
    for (size_t i = 0; i < rows.size(); ++i) {
        const WorkshopRow& row = rows[i];
        const Box& b = p.offers[i];
        const bool chosen = d.inside && static_cast<int>(i) == d.offer;
        const Pen::Row is = chosen ? Pen::Row::Chosen : lit == static_cast<int>(i) ? Pen::Row::Lit : Pen::Row::Plain;
        if (!row.group.empty() || (i == 0 && p.kind != LookKind::Ember)) heading(pen, p, p.right, b.from.y, !row.group.empty() ? row.group : hatch ? "Fits here" : d.bay == static_cast<int>(Bay::Ready) ? "Fit the whole ship" : "Can be built in", signal && !triggers ? "Price" : "");
        if (is != Pen::Row::Plain) {                            // in Ember only what is chosen has a ground there: it lies on a pane already, and ends with it
            pen.list.PushClipRect(pen.at(b.from - vec2(p.kind == LookKind::Ember ? 0 : 20 * p.u, 0)), pen.at(b.to));
            pen.row(b.from, b.to, is), pen.list.PopClipRect();
        }
        if (!chosen) pen.hair({p.right.x, b.to.y - pen.thin()}, p.right.y);
        const float y = b.middle().y;
        float x = p.right.x + (p.kind == LookKind::Ice ? 18 * p.u : 0), end = p.right.y - (p.kind == LookKind::Ice ? 22 : signal ? 8 : 0) * p.u;
        const ImU32 sign = chosen && signal ? l.button : pen.ink(is, p.kind == LookKind::Ice ? l.lit : l.value);
        if (hatch && !signal) {                                 // its picture, and where there is none a sign
            if (const HoloPicture picture = f.holo ? f.holo->picture(HoloThing::Weapon, row.title) : HoloPicture{}) pen.holo(picture, {x + 74 * p.u, y}, 172 * p.u, sign);
            else pen.emblem({x + 74 * p.u, y}, 52 * p.u, sign_of(d.bay), sign);
            x += 172 * p.u;
        } else if (triggers) pen.emblem({x + 23 * p.u, y}, 46 * p.u, i % 2 ? "gun" : "laser", sign), x += 66 * p.u;
        if (triggers) {                                         // which button: in a word, and as one sees it in his hand
            for (const int button : {2, 1}) if (row.buttons & button) pen.emblem({end - 20 * p.u, y}, 44 * p.u, button == 2 ? "right button" : "left button", sign), end -= 52 * p.u;
            end -= 8 * p.u, pen.write({end, y}, l.type.label, pen.ink(is, row.buttons ? l.value : l.quiet), row.value, 1), end -= pen.wide(row.value, l.type.label) + 24 * p.u;
        } else {
            const std::string& value = row.value;
            const bool words = row.his || !(value[0] == '+' || (value[0] >= '0' && value[0] <= '9'));
            Letters t = words ? l.type.sentence : heavier(l.type.number, is);
            if (!words) t.high = px(38);
            const ImU32 c = pen.ink(is, words ? l.label : row.dear ? l.quiet : l.value);
            words ? pen.write({end, y}, t, c, value, 1) : pen.write({end, y}, t, c, value, 1);
            end -= pen.wide(value, t) + 24 * p.u;
        }
        const bool two = p.second(row);
        pen.write({x, two ? y - 18 * p.u : y}, pen.fitted(row.title, heavier(l.type.name, is), end - x, px(28)), pen.ink(is, name_ink(p)), row.title);
        if (two) pen.write({x, y + 22 * p.u}, pen.fitted(row.sub, l.type.label, end - x, px(24)), is == Pen::Row::Chosen ? l.on_chosen : l.label, row.sub);
    }
    if (rows.empty()) return pen.write({p.right.x, p.after + 40 * p.u}, l.type.sentence, l.text, "Nothing fits here.");
    if (d.seen.aims) {
        const char* ways[] = {"Aims for you", "You aim: 40 % harder"};
        for (int i = 0; i < 2; ++i) pen.either(p.aims[i].from, p.aims[i].to, ways[i], d.seen.by_hand == (i == 1), lit == -2 && d.seen.by_hand != (i == 1));
    }
}

// ---------------------------------------------------------------- all about the chosen one

// book-begin: shop-about
// Written from above to below. close: 1 as the look wants it, less: lines and rows move together; no letter gets smaller. numbers: so many of them at most, the most important ones. draws: false, only to know how much room it takes. Returns where it ends.
float about(Pen& pen, const HudFacts& f, const Places& p, float close, size_t numbers, bool draws)
{
    const DisplayLook& l = look();
    const HudFacts::Shop& d = f.shop;
    WorkshopSeen seen = d.seen;
    seen.bars.resize(std::min(seen.bars.size(), numbers));
    const float u = p.u, x = p.right.x, wide = p.right.y - p.right.x, step = glm::mix(1.24f, 1.38f, close);
    const bool ice = p.kind == LookKind::Ice, ember = p.kind == LookKind::Ember, signal = p.kind == LookKind::Signal, compares = !seen.than.empty();
    const WorkshopRow* row = d.offer >= 0 && static_cast<size_t>(d.offer) < seen.offers.size() ? &seen.offers[static_cast<size_t>(d.offer)] : nullptr;
    float y = p.after;
    const auto write = [&](float from, float at, const Letters& t, ImU32 c, const std::string& words, float align = 0) { if (draws) pen.write({from, at}, t, c, words, align); };
    const auto paragraph = [&](const Letters& t, ImU32 c, const std::string& words) {
        for (const std::string& line : pen.lines(words, t, wide)) write(x, y, t, c, line), y += pen.unit(t.high) * step;
    };
    const auto head = [&](const std::string& words) { if (draws) pen.group({x, y}, p.right.y, words); y += (signal ? 54 : glm::mix(39.0f, 46.0f, close)) * u; };

    // Its name, where no list beside it says it already.
    if (!p.parts) {
        Letters title = l.type.figure;
        title.high = px(ice ? 60 : 54);
        if (ice) { if (draws) pen.group({x, y}, p.right.y, seen.kind); y += 76 * u; }
        else y += 14 * u;
        if (signal) write(p.right.y, y + 6 * u, l.type.label, l.label, seen.kind, 1);
        write(x, y, pen.fitted(seen.title, title, wide - (signal ? pen.wide(seen.kind, l.type.label) + 20 * u : 0), px(28)), l.title, seen.title), y += 58 * u;
        if (ember) write(x, y, l.type.label, l.label, seen.kind), y += 50 * u;
        paragraph(l.type.sentence, ice ? l.label : l.value, seen.how), y += 10 * u;
    } else y += glm::mix(26.0f, 42.0f, close) * u;

    // Signal: the one number that matters, and the thing itself beside it.
    size_t first = 0;
    const std::optional<std::pair<std::string, std::string>> huge = !signal ? std::nullopt : row && !p.parts && row->of > 0 ? std::optional(std::pair(std::format("{}", row->level), std::format("of {}", row->of)))
        : !seen.bars.empty() && seen.bars[0].value[0] >= '0' && seen.bars[0].value[0] <= '9' ? std::optional(number_and_unit(seen.bars[0].value)) : std::nullopt;
    if (huge) {
        const bool hard = !p.parts && row && row->of > 0;
        Letters t = l.type.huge;
        t.high = px(glm::mix(132.0f, 196.0f, close));
        const float high = pen.unit(t.high) * 0.72f, m = y + high * 0.5f - 6 * u, end = x + pen.wide(huge->first, t) + 14 * u;
        if (draws) {
            pen.write({x - 8 * u, m}, t, l.title, huge->first);
            pen.write({end, m + high * 0.5f - 12 * u}, l.type.sentence, l.text, huge->second);
            const float from = end + (huge->second.empty() ? 10 * u : pen.wide(huge->second, l.type.sentence) + 20 * u), room = std::min((p.right.y - from) / 0.88f, high * 2.7f);
            if (const HoloPicture picture = f.holo && is_hatch(d.bay) ? f.holo->picture(HoloThing::Weapon, seen.title) : HoloPicture{}; picture && room > 150 * u) pen.holo(picture, {p.right.y - 0.44f * room, m}, room, l.lit);
        }
        y += high + 34 * u;
        std::string words;
        if (hard) words = "how hard it is";
        else {
            const WorkshopBar& b = seen.bars[0];
            first = 1, words = lower(b.name);
            if (compares && b.says == "the same") words += ", the same as " + seen.than;
            else if (compares && !b.says.empty()) words += ", " + b.says + (b.says.ends_with("times") ? " " : " than ") + seen.than;
        }
        const Letters strong = {UiFace::ArchivoMedium, px(31)};
        for (const std::string& line : pen.lines(words, strong, wide)) write(x, y, strong, l.title, line), y += 38 * u;
        y += 8 * u;
    }

    paragraph(l.type.sentence, l.text, seen.text);
    if (!seen.changes.empty()) y += 6 * u, paragraph(l.type.sentence, l.title, seen.changes);
    if (d.bay == static_cast<int>(Bay::Triggers)) y += 12 * u, paragraph(l.type.sentence, l.value, seen.how);
    if (!seen.ability.empty()) {                                // what only this ship can do
        y += glm::mix(16.0f, 30.0f, close) * u;
        if (draws) pen.write({pen.tap({x, y}, "B") + 16 * u, y}, l.type.name, l.title, seen.ability);
        y += 46 * u, paragraph(l.type.sentence, l.text, seen.does);
    }
    if (first >= seen.bars.size()) return y;

    // In numbers: against his own, or only what it has.
    y += glm::mix(12.0f, 30.0f, close) * u;
    const float rows = glm::mix(ice ? 36.0f : 38.0f, ember ? 52.0f : 47.0f, close) * u;
    const auto line = [&](const WorkshopBar& b) { if (draws) pen.against({x, y}, wide, {b.name, b.value, b.says, static_cast<float>(b.better) * std::max(b.by, 0.02f)}); y += rows; };
    if (!compares) {
        head("In numbers");
        for (size_t i = first; i < seen.bars.size(); ++i, y += rows) {
            Letters number = l.type.number;
            number.high = px(34);
            const WorkshopBar& b = seen.bars[i];
            write(x, y, l.type.label, l.text, b.name);
            if (draws) pen.write({p.right.y, y}, number, l.value, b.value, 1), pen.hair({x, y + rows * 0.5f - pen.thin()}, p.right.y);
        }
        return y;
    }
    if (!ice) {
        if (draws) pen.against_head({x, y}, wide, "Against " + seen.than, "Against yours");
        y += 44 * u;
        for (size_t i = first; i < seen.bars.size(); ++i) {
            if (draws && signal) pen.hair({x, y - rows * 0.5f}, p.right.y);
            line(seen.bars[i]);
        }
        return y;
    }
    // Ice: first what is better, then what is worse. What is the same does not help to decide and stands last.
    bool any = false;
    for (const int which : {1, -1, 0}) {
        if (std::ranges::none_of(seen.bars, [&](const WorkshopBar& b) { return b.better == which; })) continue;
        if (any) y += glm::mix(2.0f, 14.0f, close) * u;
        if (which != 0) head(std::string(which > 0 ? "Better" : "Worse") + (any ? "" : " than " + seen.than));
        else if (draws) pen.hair({x, y - rows * 0.5f}, p.right.y, true);
        if (which == 0) y += 6 * u;
        any = true;
        for (const WorkshopBar& b : seen.bars) if (b.better == which) line(b);
    }
    return y;
}
// book-end: shop-about

std::vector<std::string> advice_of(const Pen& pen, const HudFacts::Shop& d, const Places& p) { return d.seen.advice.empty() ? std::vector<std::string>() : pen.lines(d.seen.advice, look().type.sentence, p.right.y - p.right.x); }
// The one button of the screen, or in its place why there is none.
void button(Pen& pen, const HudFacts::Shop& d, const Places& p, bool lit)
{
    const DisplayLook& l = look();
    if (d.seen.button.empty() && d.seen.needs.empty()) return;
    const std::vector<std::string> advice = advice_of(pen, d, p);
    for (size_t i = 0; i < advice.size(); ++i) pen.write({p.right.x, p.advice - 40 * static_cast<float>(advice.size() - 1 - i) * p.u}, l.type.sentence, l.text, advice[i]);
    if (!d.seen.button.empty()) return pen.press(p.button.from, p.button.to, d.seen.button, p.kind == LookKind::Ice ? nullptr : "Enter", lit);
    pen.press(p.button.from, p.button.to, "", nullptr, false, false);
    pen.write(p.button.middle(), pen.fitted(d.seen.needs, l.type.name, p.button.to.x - p.button.from.x - 40 * p.u, px(28)), l.text, d.seen.needs, 0.5f);
}

// ---------------------------------------------------------------- the ship as a whole

void whole(Pen& pen, const HudFacts::Shop& d, const Places& p)
{
    const DisplayLook& l = look();
    const float u = p.u, end = p.right.x - (p.s.pad + 60) * u, room = p.kind == LookKind::Signal ? end - (p.left.y + 32 * u) : end - p.left.x;
    const std::vector<WorkshopFact>& facts = d.seen.whole;
    const auto many = static_cast<float>(std::max<size_t>(facts.size(), 1)), budgets = static_cast<float>(d.seen.limits.size());
    const auto limit = [&](size_t i, vec2 a, vec2 b) { const WorkshopLimit& is = d.seen.limits[i]; pen.limit(a, b, {is.name, is.now, is.with, is.most, is.has, is.was, is.of, is.note}); };
    const std::string with = d.seen.than.empty() ? d.seen.ship.empty() ? "" : "Your " + d.seen.ship : d.bay == static_cast<int>(Bay::Ready) ? "Fitted " + lower(d.seen.title) : "With the " + lower(d.seen.title);
    // A number with its name above it, or below.
    Letters t = l.type.figure;
    t.high = px(p.kind == LookKind::Signal ? 54 : 46);
    const auto fact = [&](const WorkshopFact& is, vec2 a, bool below) {
        pen.write({a.x, a.y + (below ? 54 * u : 0)}, l.type.label, l.label, is.name);
        const float y = a.y + (below ? 0 : 50 * u);
        pen.write({a.x, y}, t, l.value, is.value), pen.write({a.x + pen.wide(is.value, t) + 12 * u, y + 7 * u}, l.type.label, p.kind == LookKind::Signal ? l.text : l.label, is.unit);
    };
    if (p.kind == LookKind::Ice) {
        pen.hair({p.left.x, p.foot}, pen.size.x - Pen::kSide * pen.size.y, true);
        const float all = pen.size.x - 2 * Pen::kSide * pen.size.y, numbers = budgets > 0 ? 830 * u : 0, each = std::min(500 * u, (all - numbers) / std::max(budgets, 1.0f));
        for (size_t i = 0; i < d.seen.limits.size(); ++i) limit(i, {p.left.x + each * static_cast<float>(i), p.foot + 24 * u}, {p.left.x + each * (static_cast<float>(i) + 0.86f), p.foot + 150 * u});
        float x = p.left.x + each * budgets;
        if (budgets > 0) pen.list.AddRectFilled({x - 20 * u, p.foot + 32 * u}, {x - 18 * u, p.foot + 136 * u}, l.line), x += 20 * u;
        constexpr float kAt[] = {0, 150, 300, 560};
        for (size_t i = 0; i < facts.size(); ++i) fact(facts[i], {budgets > 0 ? x + kAt[std::min<size_t>(i, 3)] * u : x + std::min(330 * u, room / many) * static_cast<float>(i), p.foot + 46 * u}, false);
    } else if (p.kind == LookKind::Ember && budgets > 0) {
        pen.write({p.left.x, p.foot + 30 * u}, l.type.group, l.label, with);
        const float each = std::min(490 * u, (end - p.left.x) / budgets);
        for (size_t i = 0; i < d.seen.limits.size(); ++i) limit(i, {p.left.x + each * static_cast<float>(i), p.foot + 62 * u}, {p.left.x + each * static_cast<float>(i + 1), p.foot + 250 * u});
        float x = pen.size.x - Pen::kSide * pen.size.y;         // in the line of the keys, from its right end
        t = l.type.number, t.high = px(38);
        const float y = Pen::kFoot * pen.size.y;
        for (size_t i = facts.size(); i-- > 0;) {
            if (!facts[i].unit.empty()) pen.write({x, y}, l.type.label, l.label, facts[i].unit, 1), x -= pen.wide(facts[i].unit, l.type.label) + 10 * u;
            pen.write({x, y}, t, l.value, facts[i].value, 1), x -= pen.wide(facts[i].value, t) + 14 * u;
            pen.write({x, y}, l.type.label, l.text, facts[i].name, 1), x -= pen.wide(facts[i].name, l.type.label) + 62 * u;
        }
    } else if (p.kind == LookKind::Ember) {
        pen.write({p.left.x, p.foot + 30 * u}, l.type.group, l.label, d.seen.ship.empty() ? "The ship as a whole" : "Your " + d.seen.ship + " as a whole");
        for (size_t i = 0; i < facts.size(); ++i) fact(facts[i], {p.left.x + std::min(330 * u, room / many) * static_cast<float>(i), p.foot + 78 * u}, false);
    } else {
        const float x = p.left.y + 32 * u;
        float y = p.foot;
        if (budgets > 0) {
            Letters name = l.type.name;
            name.high = px(30);
            pen.write({x, y + 14 * u}, name, l.title, with);
            const float gap = 46 * u, each = (std::min(room, 986 * u) + gap) / budgets;
            for (size_t i = 0; i < d.seen.limits.size(); ++i) limit(i, {x + each * static_cast<float>(i), y + 42 * u}, {x + each * static_cast<float>(i + 1) - gap, y + 190 * u});
            y += 210 * u;
        }
        pen.hair({x, y}, x + std::min(room, 986 * u));
        // As far apart as there is room, whatever their width.
        std::vector<float> wide;
        float all = 0;
        for (const WorkshopFact& is : facts) wide.push_back(std::max(pen.wide(is.value, t) + (is.unit.empty() ? 0 : 12 * u + pen.wide(is.unit, l.type.label)), pen.wide(is.name, l.type.label))), all += wide.back();
        float at = x;
        for (size_t i = 0; i < facts.size(); ++i) fact(facts[i], {at, y + 56 * u}, true), at += wide[i] + (std::min(room, 940 * u) - all) / std::max(many - 1, 1.0f);
    }
}

// What he is told after he has done something: below the ship, where no line goes.
void answer(Pen& pen, const HudFacts::Shop& d, float from, float to, float y)
{
    if (d.says.empty()) return;
    const DisplayLook& l = look();
    const std::vector<std::string> lines = pen.lines(d.says, l.type.sentence, to - from - pen.unit(px(60)));
    const float step = pen.unit(px(42)), m = (from + to) * 0.5f;
    float wide = 0;
    for (const std::string& line : lines) wide = std::max(wide, pen.wide(line, l.type.sentence));
    y -= step * static_cast<float>(lines.size() - 1);
    pen.air({m - wide * 0.5f - pen.unit(px(70)), y - pen.unit(px(64))}, {m + wide * 0.5f + pen.unit(px(70)), y + step * static_cast<float>(lines.size() - 1) + pen.unit(px(64))}, 1.5f);
    for (const std::string& line : lines) pen.write({m, y}, l.type.sentence, d.good ? l.title : l.danger, line, 0.5f), y += step;
}

// The picture stays sharp where the ship is, and only behind words it is dark and out of focus.
void grounds(Pen& pen, const Places& p)
{
    const float u = p.u, over = 60 * u;
    const vec2 size = pen.size;
    const float soft = (p.kind == LookKind::Signal ? 250 : 130) * u;
    pen.behind({0, 0}, {p.left.y + 20 * u + soft, size.y}, soft);
    pen.behind({p.right.x - p.s.pad * u - 20 * u - soft, 0}, {size.x, size.y}, soft);
    pen.behind({0, 0}, {size.x, p.top + over}, 100 * u);
    if (p.parts) pen.behind({0, p.foot - over - 40 * u}, {size.x, size.y}, 90 * u);
    else pen.behind({0, 1290 * u}, {size.x, size.y}, 60 * u);
    if (p.kind != LookKind::Ember) return;
    const float a = p.right.x - p.s.pad * u, b = p.right.y + p.s.pad * u, y = head_ends_at(size) - 46 * u;
    pen.list.AddRectFilled({a, y}, {b, 1290 * u}, faded(look().ground, 0.55f)), pen.hair({a, 1290 * u}, b, true);
}

}   // namespace

ShopAt shop_at(const HudFacts::Shop& d, vec2 size, vec2 pointer)
{
    ShopAt out;
    if (!d.on || !(size.y > 0)) return out;
    if (on_way_back(size, pointer)) return out.back = true, out;
    if (!d.seen.cards.empty()) return out.card = card_at(d.seen.cards.size(), size, pointer), out;
    const Places p(d, size);
    for (size_t i = 0; i < p.list.size(); ++i) if (p.list[i].has(pointer)) return (p.parts ? out.bay : out.offer) = p.parts ? d.seen.places[i].bay : static_cast<int>(i), out;
    for (size_t i = 0; i < p.offers.size(); ++i) if (p.offers[i].has(pointer)) return out.offer = static_cast<int>(i), out;
    if (d.seen.aims && !p.offers.empty() && p.aims[d.seen.by_hand ? 0 : 1].has(pointer)) return out.turns = true, out;
    if (!d.seen.button.empty() && p.button.has(pointer)) return out.takes = true, out;
    if (!d.inside) out.bay = mark_at(d, p, size, pointer);
    return out;
}

// book-begin: workshop-screen
void hud_workshop(const HudFacts& f, Pen& pen)
{
    const HudFacts::Shop& d = f.shop;
    const vec2 pointer = pen.size * 0.5f + vec2(f.pointer.x, -f.pointer.y) * pen.size.y * 0.5f;
    if (d.dark < 0.98f && d.ready) {
        const ShopAt under = shop_at(d, pen.size, pointer);
        const ShopRoom room = room_of(d.bay);
        const char* names[] = {"Hangar", "Workshop", "Your ships", "Training"};
        const std::string credits = f.purse.substr(0, f.purse.find(' ')), sign = lower(d.where);
        const Pen::Head head = {.name = names[static_cast<size_t>(room)], .about = room == ShopRoom::Fit ? d.seen.ship : d.where, .note = room == ShopRoom::Fit ? "at " + d.where : "", .sign = sign, .has = {{"Credits", credits}}, .lit = under.back};
        if (room == ShopRoom::Home) {
            pen.behind({0, 0}, {pen.size.x, head_ends_at(pen.size) + pen.unit(px(60))}, pen.unit(px(100)));
            pen.head(head), hud_cards(pen, d.seen.cards, d.card, under.card, "go in");
            answer(pen, d, 0, pen.size.x, 0.52f * pen.size.y);
        } else {
            const Places p(d, pen.size);
            grounds(pen, p);
            // What the keys do. Enter only where it does something.
            const bool can = !d.seen.button.empty(), triggers = d.bay == static_cast<int>(Bay::Triggers);
            if (p.parts && !d.inside) hud_hints(pen, {{"W S", "choose a part"}, {"Enter", triggers ? "change them" : "see what there is"}});
            else if (d.seen.aims && can) hud_hints(pen, {{"W S", "choose"}, {"E", "how it aims"}, {"Enter", d.seen.button.starts_with("Swap") ? "swap" : "buy"}});
            else if (d.seen.aims) hud_hints(pen, {{"W S", "choose"}, {"E", "how it aims"}});
            else if (can) hud_hints(pen, {{"W S", "choose"}, {"Enter", triggers ? "other button" : room == ShopRoom::Training ? "begin" : d.seen.button.starts_with("Fly") ? "fly it" : d.seen.button.starts_with("Go") ? "go aboard" : d.seen.button.starts_with("Swap") ? "swap" : d.seen.button.starts_with("Take") ? "take out" : d.seen.button.starts_with("Fit") ? "fit all of it" : "buy"}});
            else hud_hints(pen, {{"W S", "choose"}});
            if (p.parts) marks(pen, d, p, under.bay);
            pen.head(head);
            int lit = -1;
            for (size_t i = 0; i < p.list.size(); ++i) if (p.parts ? under.bay == d.seen.places[i].bay : under.offer == static_cast<int>(i)) lit = static_cast<int>(i);
            list_at_left(pen, f, p, lit);
            if (p.kind == LookKind::Signal && p.parts) plan(pen, f, p);
            if (p.kind == LookKind::Ember && p.parts) {
                Letters title = look().type.name;
                title.high = px(44);
                std::string where;
                for (const WorkshopRow& row : d.seen.places) if (row.bay == d.bay) where = row.size > 0 ? std::format("{}size {}", row.sub.ends_with("right") ? "left and right, " : "", row.size) : is_hatch(d.bay) ? "now: " + lower(row.sub) : d.bay == static_cast<int>(Bay::Triggers) || d.bay == static_cast<int>(Bay::Ready) ? row.sub : std::format("{} of {} steps built in", row.level, row.of);
                pen.write({p.right.x, p.top + 12 * p.u}, title, look().title, kBayNames[std::clamp(d.bay, 0, kBays - 1)]), pen.write({p.right.x, p.top + 62 * p.u}, look().type.label, look().label, where);
            }
            if (p.parts) offers(pen, f, p, under.turns ? -2 : under.offer), whole(pen, d, p);
            // Everything about the chosen one has to fit in. How long it gets goes evenly with how close its lines are.
            // What does not fit even then leaves out its last numbers: why he cannot have it, and what would help, count more.
            size_t numbers = d.seen.bars.size();
            const float advice = static_cast<float>(advice_of(pen, d, p).size());
            const float low = (advice > 0 ? std::min(p.low, p.advice + (8 - 40 * advice) * p.u) : p.low) + 20 * p.u;
            while (numbers > 2 && about(pen, f, p, 0, numbers, false) > low) --numbers;
            const float loose = about(pen, f, p, 1, numbers, false), close = about(pen, f, p, 0, numbers, false);
            about(pen, f, p, loose > low && loose > close ? std::clamp((low - close) / (loose - close), 0.0f, 1.0f) : 1.0f, numbers, true);
            button(pen, d, p, under.takes);
            answer(pen, d, p.left.y + 20 * p.u, p.right.x - (p.s.pad + 20) * p.u, p.foot - 52 * p.u);
        }
        hud_pointer(pen, pointer);
    }
    if (d.dark > 0) pen.list.AddRectFilled({0, 0}, pen.at(pen.size), IM_COL32(0, 0, 0, static_cast<int>(255 * std::min(d.dark, 1.0f))));
}
// book-end: workshop-screen
