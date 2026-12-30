// The screen of the workshop: at the left the places on his ship, or what there is for one of them; at the right all about it, against what he has. The middle belongs to the ship.
#include "scenes/space/hud.h"
#include "scenes/space/pen.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace {

// Shares of the picture's height, from its upper left corner; the panel at the right counts from the right edge.
constexpr float kLeft = 0.045f, kTo = 0.470f, kTop = 0.150f, kRow = 0.0600f, kNext = 0.0670f, kOffer = 0.0760f, kOfferStep = 0.0850f;
constexpr float kInfoWide = 0.545f, kInfoTop = 0.150f, kEdge = 0.045f, kFoot = 0.905f, kPad = 0.026f;
constexpr glm::vec2 kButton = {0.215f, 0.052f};

struct Places {
    glm::vec2 size;
    float unit;
    glm::vec2 at(float x, float y) const { return {x * unit, y * unit}; }
    glm::vec2 right(float x, float y) const { return {size.x - x * unit, y * unit}; }
    explicit Places(glm::vec2 s) : size(s), unit(s.y) {}
};
bool within(glm::vec2 p, glm::vec2 a, glm::vec2 b) { return p.x >= a.x && p.y >= a.y && p.x < b.x && p.y < b.y; }
glm::vec2 button_at(const Places& p) { return p.right(kEdge + kPad + kButton.x, kFoot - kPad - kButton.y); }

}   // namespace

ShopAt shop_at(const HudFacts::Shop& d, glm::vec2 size, glm::vec2 pointer)
{
    ShopAt out;
    if (!d.on || !(size.y > 0)) return out;
    const Places p(size);
    const bool inside = d.inside;
    const size_t rows = inside ? d.seen.offers.size() : d.seen.places.size();
    const float step = inside ? kOfferStep : kNext, high = inside ? kOffer : kRow;
    for (size_t i = 0; i < rows; ++i) {
        const float y = kTop + step * static_cast<float>(i);
        if (within(pointer, p.at(kLeft, y), p.at(kTo, y + high))) (inside ? out.offer : out.bay) = static_cast<int>(i);
    }
    if (within(pointer, p.at(kLeft, kTop - 0.060f), p.at(kLeft + 0.130f, kTop - 0.014f))) out.back = true;
    if (!d.seen.button.empty() && within(pointer, button_at(p), button_at(p) + kButton * p.unit)) out.takes = true;
    return out;
}

// book-begin: workshop-screen
void hud_workshop(const HudFacts& f, Pen& pen)
{
    const HudFacts::Shop& d = f.shop;
    const Places p(pen.size);
    const glm::vec2 pointer = pen.size * 0.5f + glm::vec2(f.pointer.x, -f.pointer.y) * pen.size.y * 0.5f;
    const float lit = 1 - d.dark;
    if (lit > 0.02f && d.ready) {
        const ShopAt under = shop_at(d, pen.size, pointer);
        // The head line: where one is, and the way back.
        pen.shade(p.at(kLeft - 0.03f, 0.022f), p.at(kLeft + 0.42f, 0.142f));
        pen.spaced(p.at(kLeft, 0.058f), 0.042f, kPlain, "WORKSHOP", 0.0050f, UiFace::Bold);
        pen.text(p.at(kLeft + 0.270f, 0.063f), 0.0235f, kCyan, d.where, 0);
        const float after = pen.key(p.at(kLeft, kTop - 0.037f), "A", 0.0190f);
        const std::string back = d.inside ? capitals(kBayNames[std::clamp(d.bay, 0, kBays - 1)]) : "";
        if (d.inside) pen.text({after + pen.unit(0.010f), p.at(0, kTop - 0.037f).y}, 0.0240f, under.back ? kPlain : kAmber, back, 0, UiFace::Bold);
        else pen.text({after + pen.unit(0.010f), p.at(0, kTop - 0.037f).y}, 0.0205f, under.back ? kPlain : kSoft, "back up", 0, UiFace::Medium);

        const std::vector<WorkshopRow>& rows = d.inside ? d.seen.offers : d.seen.places;
        const float step = d.inside ? kOfferStep : kNext, high = d.inside ? kOffer : kRow;
        for (size_t i = 0; i < rows.size(); ++i) {
            const WorkshopRow& row = rows[i];
            const float y = kTop + step * static_cast<float>(i), middle = y + high / 2;
            const int number = static_cast<int>(i);
            const bool chosen = number == (d.inside ? d.offer : d.bay);
            pen.panel(p.at(kLeft, y), p.at(kTo, y + high), 0.90f, 0.012f, chosen ? kAmber : faded(kCyan, 0.35f));
            pen.row(p.at(kLeft, y), p.at(kTo, y + high), chosen, (d.inside ? under.offer : under.bay) == number);
            pen.text(p.at(kLeft + 0.022f, middle - 0.012f), 0.0265f, kPlain, row.title, 0);
            pen.text(p.at(kLeft + 0.022f, middle + 0.016f), 0.0200f, row.his ? kGood : kSoft, row.sub, 0, UiFace::Medium);
            pen.text(p.at(kTo - 0.018f, middle), 0.0265f, row.dear ? kWarn : kPale, row.value, 1, UiFace::Bold);
        }

        // At the right what it is, what it does, and how it stands against his own.
        const float bars = 0.0365f * static_cast<float>(d.seen.bars.size());
        const std::vector<std::string> words = pen.wrapped(d.seen.text, 0.0250f, pen.unit(kInfoWide - 2 * kPad));
        const float text = 0.0320f * static_cast<float>(words.size());
        const float low = kFoot, top = std::max(kInfoTop, low - (0.150f + text + bars + 0.026f + (d.inside ? kButton.y + 0.030f : 0.0f)));
        const auto at = [&](float x, float y) { return p.right(kEdge + kInfoWide - x, y); };
        pen.panel(at(0, top), at(kInfoWide, low), 0.86f, 0.030f);
        pen.spaced(at(kPad, top + 0.034f), 0.0190f, kAmber, d.seen.kind, 0.0040f);
        pen.text(at(kPad, top + 0.070f), 0.0400f, kPlain, d.seen.title, 0, UiFace::Bold);
        pen.text(at(kPad, top + 0.104f), 0.0215f, kCyan, d.seen.how, 0);
        float y = top + 0.142f;
        for (const std::string& line : words) pen.text(at(kPad, y), 0.0250f, IM_COL32(207, 227, 240, 255), line, 0, UiFace::Medium), y += 0.0320f;
        y += 0.012f;
        for (const WorkshopBar& bar : d.seen.bars) {
            const float x = 0.222f, wide = kInfoWide - kPad - x - 0.128f, h = 0.0085f;
            pen.text(at(kPad, y), 0.0205f, kLabel, bar.name, 0, UiFace::Medium);
            pen.list.AddRectFilled(pen.at(at(x, y - h)), pen.at(at(x + wide, y + h)), IM_COL32(90, 130, 160, 46));
            const float both = std::min(bar.now, bar.then);
            pen.list.AddRectFilled(pen.at(at(x, y - h)), pen.at(at(x + wide * both, y + h)), kCyan);
            if (bar.then > bar.now + 0.004f) pen.list.AddRectFilled(pen.at(at(x + wide * both, y - h)), pen.at(at(x + wide * bar.then, y + h)), kGood);
            if (bar.now > bar.then + 0.004f) pen.list.AddRectFilled(pen.at(at(x + wide * both, y - h)), pen.at(at(x + wide * bar.now, y + h)), faded(kWarn, 0.75f));
            pen.text(at(kInfoWide - kPad, y), 0.0215f, kPlain, bar.value, 1);
            y += 0.0365f;
        }
        if (d.inside) {
            const glm::vec2 b = button_at(p);
            if (!d.seen.button.empty()) pen.button(b, b + kButton * p.unit, d.seen.button, true, under.takes);
            const bool his = d.offer >= 0 && static_cast<size_t>(d.offer) < rows.size() && rows[static_cast<size_t>(d.offer)].his;
            if (d.seen.button.empty()) pen.text({b.x + kButton.x * p.unit, b.y + kButton.y * p.unit / 2}, 0.0235f, his ? kGood : kWarn, his ? "in your ship" : "too dear for you", 1);
        }

        if (!d.says.empty()) pen.banner({pen.size.x * 0.5f, p.at(0, 0.835f).y}, 0.0270f, d.good ? kGood : kWarn, d.says);
        // The keys.
        pen.shade(p.at(kLeft - 0.03f, 0.930f), p.at(kLeft + 0.66f, 0.992f));
        float x = kLeft;
        const auto hint = [&](std::initializer_list<const char*> keys, const char* what) {
            glm::vec2 from = p.at(x, 0.962f);
            for (const char* key : keys) from.x = pen.key(from, key, 0.0190f) + pen.unit(0.006f);
            pen.text(from + glm::vec2(pen.unit(0.003f), 0), 0.0205f, kSoft, what, 0, UiFace::Medium);
            x = from.x / p.unit + 0.003f + pen.width(what, 0.0205f, UiFace::Medium) / p.unit + 0.024f;
        };
        hint({"W", "S"}, "choose");
        if (d.inside) hint({"Enter"}, d.bay == static_cast<int>(Bay::Ships) ? "take her" : d.bay == static_cast<int>(Bay::Practice) ? "fight" : "build it in"), hint({"A"}, "other places");
        else hint({"D"}, "what there is for it"), hint({"A"}, "back up");
        pen.text(p.right(kEdge, 0.063f), 0.0300f, kPale, f.purse, 1, UiFace::Bold);
        pen.ring(pointer, pen.unit(0.007f), kPlain, 2), pen.list.AddCircleFilled(pen.at(pointer), pen.unit(0.002f), kPlain);
    }
    if (d.dark > 0) pen.list.AddRectFilled({0, 0}, pen.at(pen.size), IM_COL32(0, 0, 0, static_cast<int>(255 * std::min(d.dark, 1.0f))));
}
// book-end: workshop-screen
