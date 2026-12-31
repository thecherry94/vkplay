// The screens of the hall below the pad. First three cards: which room. In each room a list at the left that stays where it is, and at the right all about the chosen one, against what he has.
// The middle belongs to the ship.
#include "scenes/space/hud.h"
#include "scenes/space/pen.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <vector>

namespace {

// Shares of the picture's height, from its upper left corner; the panel at the right counts from the right edge.
constexpr float kLeft = 0.045f, kListWide = 0.400f, kTop = 0.120f, kPad = 0.024f, kRow = 0.0620f, kNext = 0.0660f, kGroup = 0.0420f, kLow = 0.905f;
constexpr float kInfoWide = 0.620f, kEdge = 0.045f, kIn = 0.028f, kOffers = 0.080f, kOffer = 0.0530f, kOfferNext = 0.0575f, kSet = 0.0360f, kAim = 0.0520f;
constexpr glm::vec2 kButton = {0.300f, 0.060f};

struct Box { glm::vec2 from, to; };
// Where everything lies, in pixels: drawn and hit by the same numbers.
struct Places {
    float unit, right;              // right: the left edge of the panel at the right
    bool own_list;                  // the parts of his ship at the left, and what there is for one of them at the right; else the offers themselves are the list
    std::vector<Box> list, offers;
    Box info, aims[2] = {}, button;
    float after = 0;                // where the words begin in the panel at the right
    static Box box(float u, float x, float y, float wide, float high) { return {glm::vec2(x, y) * u, glm::vec2(x + wide, y + high) * u}; }
    Places(const HudFacts::Shop& d, glm::vec2 size) : unit(size.y), right(size.x / size.y - kEdge - kInfoWide), own_list(!d.seen.places.empty())
    {
        float y = kTop + 0.014f;
        const std::vector<WorkshopRow>& rows = own_list ? d.seen.places : d.seen.offers;
        float needs = 0;
        for (const WorkshopRow& row : rows) needs += (row.group.empty() ? 0 : kGroup) + kNext;
        const float closer = std::min(1.0f, (0.925f - y) / std::max(needs, 0.01f));            // a long list moves together, and never out of the picture
        for (const WorkshopRow& row : rows) y += row.group.empty() ? 0 : closer * kGroup, list.push_back(box(unit, kLeft, y, kListWide, closer * kRow)), y += closer * kNext;
        y = kTop + kOffers;
        if (own_list) for (const WorkshopRow& row : d.seen.offers) y += row.group.empty() ? 0 : kSet, offers.push_back(box(unit, right + kIn, y, kInfoWide - 2 * kIn, kOffer)), y += kOfferNext;
        if (d.seen.aims) {
            y += 0.006f;
            const float half = (kInfoWide - 2 * kIn - 0.010f) / 2;
            for (int i = 0; i < 2; ++i) aims[i] = box(unit, right + kIn + (half + 0.010f) * static_cast<float>(i), y, half, kAim);
            y += kAim;
        }
        after = own_list ? y + 0.034f : y;
        info = box(unit, right, kTop, kInfoWide, kLow - kTop);
        button = box(unit, right + kInfoWide - kIn - kButton.x, kLow - 0.022f - kButton.y, kButton.x, kButton.y);
    }
};
bool in(glm::vec2 p, const Box& b) { return p.x >= b.from.x && p.y >= b.from.y && p.x < b.to.x && p.y < b.to.y; }

// Small blocks: how far something is built, or how hard somebody fights.
void blocks(Pen& pen, glm::vec2 end, int full, int of, ImU32 c)
{
    const float wide = pen.unit(0.020f), high = pen.unit(0.0130f), step = pen.unit(0.0245f);
    for (int i = 0; i < of; ++i) {
        const glm::vec2 a = {end.x - step * static_cast<float>(of - i) + (step - wide), end.y - high / 2};
        pen.list.AddRectFilled(pen.at(a), pen.at(a + glm::vec2(wide, high)), i < full ? c : IM_COL32(90, 130, 160, 90));
    }
}
void arrow(Pen& pen, glm::vec2 m, bool up, ImU32 c)
{
    const float r = pen.unit(0.0075f), s = up ? -r : r;
    pen.list.AddTriangleFilled({m.x - r, m.y - s * 0.8f}, {m.x + r, m.y - s * 0.8f}, {m.x, m.y + s * 0.8f}, c);
}

// The names of his weapons beside their places on the ship: where each stands in the picture, and which part of its line is drawn. Only what lies between the two panels.
struct Label {
    const HudFacts::Shop::Mark* mark;
    glm::vec2 dots[2];
    int many = 0;
    Box box;            // of the name; only for weapons and for the chosen one
    bool named = false;
};
std::vector<Label> labels(const HudFacts::Shop& d, glm::vec2 size)
{
    std::vector<Label> out;
    const float u = size.y, left = (kLeft + kListWide + 0.030f) * u, right = size.x - (kEdge + kInfoWide + 0.016f) * u;
    for (const HudFacts::Shop::Mark& mark : d.marks) {
        if (d.inside && mark.bay != d.bay) continue;
        Label l{&mark};
        for (int i = 0; i < mark.many; ++i)
            if (const EdgeMark at = edge_mark(d.view_proj, mark.place[i], size, 0); at.inside && at.at.x > left && at.at.x < right && at.at.y > 0.13f * u && at.at.y < 0.90f * u) l.dots[l.many++] = at.at;
        if (l.many == 0) continue;
        l.named = is_hatch(mark.bay) || mark.bay == d.bay;
        if (l.named) {
            // Above what lies on top, below what hangs under it, and never on another name.
            const glm::vec2 wide = glm::vec2(0.200f, 0.064f) * u;
            const bool under = mark.bay == static_cast<int>(Bay::Gun) || mark.bay == static_cast<int>(Bay::Missiles) || mark.bay == static_cast<int>(Bay::Racks) || mark.bay == static_cast<int>(Bay::Hold);
            glm::vec2 from = l.dots[0] + glm::vec2(-0.5f * wide.x, under ? 0.075f * u : -0.075f * u - wide.y);
            const auto fits = [&] { from.x = std::clamp(from.x, left, std::max(left, right - wide.x)), from.y = std::clamp(from.y, 0.130f * u, 0.830f * u); };
            fits();
            for (int tries = 0; tries < 8; ++tries) {
                const auto hit = std::ranges::find_if(out, [&](const Label& o) { return o.named && from.x < o.box.to.x + 0.01f * u && from.x + wide.x > o.box.from.x - 0.01f * u && from.y < o.box.to.y + 0.01f * u && from.y + wide.y > o.box.from.y - 0.01f * u; });
                if (hit == out.end()) break;
                from.y = under ? hit->box.to.y + 0.014f * u : hit->box.from.y - 0.014f * u - wide.y, fits();
            }
            l.box = {from, from + wide};
        }
        out.push_back(l);
    }
    return out;
}

}   // namespace

ShopAt shop_at(const HudFacts::Shop& d, glm::vec2 size, glm::vec2 pointer)
{
    ShopAt out;
    if (!d.on || !(size.y > 0)) return out;
    if (on_way_back(size, pointer)) return out.back = true, out;
    if (!d.seen.cards.empty()) return out.card = card_at(d.seen.cards.size(), size, pointer), out;
    const Places p(d, size);
    for (size_t i = 0; i < p.list.size(); ++i) if (in(pointer, p.list[i])) (p.own_list ? out.bay : out.offer) = p.own_list ? d.seen.places[i].bay : static_cast<int>(i);
    for (size_t i = 0; i < p.offers.size(); ++i) if (in(pointer, p.offers[i])) out.offer = static_cast<int>(i);
    if (d.seen.aims && in(pointer, p.aims[d.seen.by_hand ? 0 : 1])) out.turns = true;
    if (!d.seen.button.empty() && in(pointer, p.button)) out.takes = true;
    if (d.inside || in(pointer, p.info) || pointer.x < (kLeft + kListWide + 0.014f) * size.y) return out;
    for (const Label& l : labels(d, size)) {
        bool here = l.named && in(pointer, l.box);
        for (int i = 0; i < l.many; ++i) here |= glm::distance(pointer, l.dots[i]) < 0.022f * size.y;
        if (here) return out.bay = l.mark->bay, out;
    }
    return out;
}

// book-begin: workshop-screen
void hud_workshop(const HudFacts& f, Pen& pen)
{
    const HudFacts::Shop& d = f.shop;
    const WorkshopSeen& seen = d.seen;
    const glm::vec2 pointer = pen.size * 0.5f + glm::vec2(f.pointer.x, -f.pointer.y) * pen.size.y * 0.5f;
    if (d.dark < 0.98f && d.ready) {
        const ShopAt under = shop_at(d, pen.size, pointer);
        const ShopRoom room = room_of(d.bay);
        // The head line, as at the station: the way back, where one is, and what one has.
        pen.shade({-pen.unit(0.05f), -pen.unit(0.05f)}, {pen.size.x + pen.unit(0.05f), pen.unit(0.112f)});
        const char* names[] = {"HANGAR", "WORKSHOP", "YOUR SHIPS", "TRAINING"};
        pen.spaced({hud_way_back(pen, under.back) + pen.unit(0.034f), pen.unit(kWayBack.y)}, 0.050f, kPlain, names[static_cast<size_t>(room)], 0.0045f, UiFace::Bold);
        pen.text({pen.size.x - pen.unit(kEdge), pen.unit(kWayBack.y)}, 0.0330f, kPale, f.purse, 1, UiFace::Bold);
        if (!d.says.empty()) pen.banner({pen.size.x * 0.5f, pen.unit(room == ShopRoom::Home ? 0.520f : 0.935f)}, 0.0300f, d.good ? kGood : kWarn, d.says);
        if (room == ShopRoom::Home) hud_cards(pen, seen.cards, d.card, under.card, "go in");
        else {
            const Places p(d, pen.size);
            const auto at = [&](float x, float y) { return glm::vec2(p.right + x, y) * p.unit; };
            // On the ship itself: each part at its place, with a line to its name. The chosen one is amber, here and in the list.
            const std::vector<Label> names = labels(d, pen.size);
            const auto colour = [&](const Label& l) { return l.mark->bay == d.bay ? kAmber : under.bay == l.mark->bay ? kPlain : l.named ? kCyan : faded(kCyan, 0.7f); };
            for (const Label& l : names) {                  // all lines first: none runs over a name
                if (!l.named || d.inside) continue;
                const glm::vec2 to = {std::clamp(l.dots[0].x, l.box.from.x + pen.unit(0.012f), l.box.to.x - pen.unit(0.012f)), l.box.from.y > l.dots[0].y ? l.box.from.y : l.box.to.y};
                pen.line(l.dots[0], to, IM_COL32(5, 12, 20, 170), 4.5f), pen.line(l.dots[0], to, colour(l), 1.8f);
            }
            for (const Label& l : names) {
                const ImU32 c = colour(l);
                if (l.named && !d.inside) {
                    const bool one = l.mark->what.empty();
                    pen.panel(l.box.from, l.box.to, 1, 0.012f, c);
                    if (l.mark->bay == d.bay) pen.tint(l.box.from, l.box.to, 0.012f, faded(kAmber, 0.18f));
                    pen.text(l.box.from + pen.unit(1) * glm::vec2(0.013f, one ? 0.032f : 0.020f), one ? 0.0260f : 0.0215f, one ? kPlain : c, l.mark->name, 0);
                    if (!one) pen.text(l.box.from + pen.unit(1) * glm::vec2(0.013f, 0.045f), 0.0260f, kPlain, l.mark->what, 0);
                }
                for (int i = 0; i < l.many; ++i) {
                    const float r = pen.unit(l.named ? 0.0105f : 0.0060f);
                    pen.list.AddCircleFilled(pen.at(l.dots[i]), r + pen.unit(0.003f), IM_COL32(5, 12, 20, 190));
                    pen.ring(l.dots[i], r, c, l.named ? 2.0f : 1.4f);
                    if (l.named) pen.list.AddCircleFilled(pen.at(l.dots[i]), r * 0.45f, c);
                }
            }

            // At the left the list. It never changes while he looks at one thing after the other.
            const std::vector<WorkshopRow>& rows = p.own_list ? seen.places : seen.offers;
            pen.panel(glm::vec2(kLeft - 0.014f, kTop) * p.unit, {p.list.back().to.x + pen.unit(0.014f), p.list.back().to.y + pen.unit(0.020f)}, 0.94f, 0.026f);
            for (size_t i = 0; i < rows.size(); ++i) {
                const WorkshopRow& row = rows[i];
                const Box& b = p.list[i];
                const float middle = (b.from.y + b.to.y) / 2, end = b.to.x - pen.unit(0.016f);
                const bool chosen = p.own_list ? row.bay == d.bay : static_cast<int>(i) == d.offer;
                if (!row.group.empty()) pen.spaced({b.from.x + pen.unit(0.004f), b.from.y - pen.unit(0.018f)}, 0.0215f, kCyan, row.group, 0.0030f);
                pen.row(b.from, b.to, chosen, p.own_list ? under.bay == row.bay : under.offer == static_cast<int>(i));
                pen.text({b.from.x + pen.unit(0.018f), middle}, 0.0310f, kPlain, row.title, 0);
                if (row.of > 0) blocks(pen, {end, middle}, row.level, row.of, chosen ? kAmber : p.own_list ? kGood : kCyan);
                else if (p.own_list) pen.text({end, middle}, 0.0245f, kSoft, row.bay == static_cast<int>(Bay::Triggers) ? "" : row.sub, 1, UiFace::Medium);
                else pen.text({end, middle}, 0.0270f, row.his ? kGood : row.dear ? kWarn : kPale, row.value, 1, UiFace::Bold);
            }

            // At the right all about it. First what there is for this part, then what the chosen one does, in words and in numbers.
            pen.panel(p.info.from, p.info.to, 0.94f, 0.030f);
            pen.text(at(kIn, kTop + 0.044f), 0.0440f, kPlain, p.own_list ? kBayNames[std::clamp(d.bay, 0, kBays - 1)] : seen.title, 0, UiFace::Bold);
            for (size_t i = 0; i < p.offers.size(); ++i) {
                const WorkshopRow& row = seen.offers[i];
                const Box& b = p.offers[i];
                const float middle = (b.from.y + b.to.y) / 2;
                const bool chosen = d.inside ? static_cast<int>(i) == d.offer : false;
                if (!row.group.empty()) pen.spaced({b.from.x + pen.unit(0.004f), b.from.y - pen.unit(0.016f)}, 0.0215f, kCyan, row.group, 0.0030f);
                pen.row(b.from, b.to, chosen, under.offer == static_cast<int>(i));
                pen.text({b.from.x + pen.unit(0.018f), middle}, 0.0290f, kPlain, row.title, 0);
                pen.text({b.to.x - pen.unit(0.014f), middle}, 0.0290f, row.his ? kGood : row.dear ? kWarn : kPale, row.his ? "yours" : row.value, 1, UiFace::Bold);
            }
            if (seen.aims) {
                const char* ways[] = {"Aims for you", "You aim: 40 % harder"};
                for (int i = 0; i < 2; ++i) {
                    const Box& b = p.aims[i];
                    const bool is = seen.by_hand == (i == 1);
                    pen.list.AddRectFilled(pen.at(b.from), pen.at(b.to), is ? faded(kAmber, 0.20f) : faded(kCyan, under.turns ? 0.20f : 0.07f));
                    pen.list.AddRect(pen.at(b.from), pen.at(b.to), is ? kAmber : faded(kCyan, 0.45f), 0, 0, pen.thin() * (is ? 1.6f : 1.0f));
                    pen.text((b.from + b.to) * 0.5f, 0.0245f, is ? kPlain : kSoft, ways[i]);
                }
            }
            float y = p.own_list ? p.after : kTop + 0.092f;
            if (!p.own_list) pen.text(at(kIn, y), 0.0265f, kCyan, seen.how, 0), y += 0.050f;
            for (const std::string& line : pen.wrapped(seen.text, 0.0270f, pen.unit(kInfoWide - 2 * kIn))) pen.text(at(kIn, y), 0.0270f, IM_COL32(207, 227, 240, 255), line, 0, UiFace::Medium), y += 0.0345f;
            if (!seen.ability.empty()) {                    // what only this ship can do
                y += 0.014f;
                const float x = pen.key(at(kIn, y), "B", 0.0230f) + pen.unit(0.012f);
                pen.text({x, at(0, y).y}, 0.0285f, kAmber, seen.ability, 0, UiFace::Bold), y += 0.040f;
                for (const std::string& line : pen.wrapped(seen.does, 0.0255f, pen.unit(kInfoWide - 2 * kIn))) pen.text(at(kIn, y), 0.0255f, IM_COL32(207, 227, 240, 255), line, 0, UiFace::Medium), y += 0.0325f;
            }
            y += 0.012f;
            const bool compares = std::ranges::any_of(seen.bars, [](const WorkshopBar& b) { return !b.says.empty(); });
            for (const WorkshopBar& bar : seen.bars) {
                pen.text(at(kIn, y), 0.0245f, kLabel, bar.name, 0, UiFace::Medium);
                pen.text(at(compares ? 0.372f : kInfoWide - kIn, y), 0.0260f, kPlain, bar.value, 1);
                if (compares) {
                    const ImU32 c = bar.better > 0 ? kGood : bar.better < 0 ? kWarn : kSoft;
                    if (bar.better != 0) arrow(pen, at(0.396f, y), !bar.says.ends_with("less"), c);      // it says more or less, the colour says whether that is good
                    pen.text(at(0.414f, y), 0.0240f, c, bar.says, 0, UiFace::Medium);
                }
                y += 0.0345f;
            }
            const size_t chosen = static_cast<size_t>(std::max(d.offer, 0));
            const float foot = (p.button.from.y + p.button.to.y) / 2;
            if (!seen.button.empty()) pen.button(p.button.from, p.button.to, seen.button, true, under.takes);
            else if (!seen.needs.empty()) {
                float low = p.button.from.y / p.unit - 0.004f;
                for (const std::string& line : pen.wrapped(seen.needs, 0.0255f, pen.unit(kInfoWide - 2 * kIn))) pen.text(at(kIn, low), 0.0255f, kWarn, line, 0, UiFace::Medium), low += 0.0325f;
            } else if (d.inside && chosen < seen.offers.size() && room != ShopRoom::Training) {
                const WorkshopRow& row = seen.offers[chosen];
                pen.text({p.button.to.x, foot}, 0.0270f, row.his ? kGood : kWarn, row.his ? room == ShopRoom::Ships ? "you fly this one" : "in your ship" : row.dear ? "you cannot pay for it yet" : "needs the step before it", 1);
            }
            if (!d.says.empty()) {}         // the answer stands where the keys are
            else if (room == ShopRoom::Training) hud_hints(pen, {{"W S", "choose"}, {"Enter", "fight"}});
            else if (room == ShopRoom::Ships) hud_hints(pen, {{"W S", "choose"}, {"Enter", "buy or fly"}});
            else if (!d.inside) hud_hints(pen, {{"W S", "choose a part"}, {"Enter", d.bay == static_cast<int>(Bay::Triggers) ? "change them" : "see what there is"}});
            else if (seen.aims) hud_hints(pen, {{"W S", "choose"}, {"E", "how it aims"}, {"Enter", "buy"}});
            else hud_hints(pen, {{"W S", "choose"}, {"Enter", d.bay == static_cast<int>(Bay::Triggers) ? "other button" : "buy"}});
        }
        hud_pointer(pen, pointer);
    }
    if (d.dark > 0) pen.list.AddRectFilled({0, 0}, pen.at(pen.size), IM_COL32(0, 0, 0, static_cast<int>(255 * std::min(d.dark, 1.0f))));
}
// book-end: workshop-screen
