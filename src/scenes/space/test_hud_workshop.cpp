// The screens of the workshop, as the game fills them in: in every look, on every shape of picture, with the longest words and with nothing in the lists. No words lie over other words or leave the picture, none is too small to be read, and
// what one clicks on is what one sees there.
#include "base/ui_on_cpu.h"
#include "scenes/space/hud_samples.h"
#include "scenes/space/look.h"
#include "scenes/space/pen.h"
#include "scenes/space/workshop_shown.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <span>
#include <string>
#include <vector>

using glm::vec2;

namespace {

int g_wrong = 0;
std::string g_where;
void expect(bool is, const std::string& what)
{
    if (is) return;
    if (++g_wrong <= 60) std::printf("FAIL %s: %s\n", g_where.c_str(), what.c_str());
}

struct Box { vec2 from, to; };
Box box_of(const PenWords& w)
{
    Box b{w.corners[0], w.corners[0]};
    for (const vec2 c : w.corners) b.from = glm::min(b.from, c), b.to = glm::max(b.to, c);
    return b;
}
std::vector<std::string> overlaps(const std::vector<PenWords>& all)
{
    std::vector<std::string> out;
    for (size_t i = 0; i < all.size(); ++i) for (size_t k = i + 1; k < all.size(); ++k) {
        const Box a = box_of(all[i]), b = box_of(all[k]);
        const vec2 both = glm::min(a.to, b.to) - glm::max(a.from, b.from);
        if (both.x > 1 && both.y > 1) out.push_back("'" + all[i].words + "' lies over '" + all[k].words + "'");
    }
    return out;
}

struct Lines final : HoloSource {           // a picture of everything, which nobody looks at
    HoloPicture ship(ShipKind, int, const glm::mat3&) override { return {1000}; }
    HoloPicture picture(HoloThing, std::string_view) override { return {1000}; }
};

std::vector<PenWords> written(const HudFacts& facts, vec2 size)
{
    std::vector<PenWords> out;
    for (int frame = 0; frame < 2; ++frame) {                   // letters of a size that is new come with the second one
        out.clear(), pen_words = &out;
        ImGui::GetIO().DisplaySize = {size.x, size.y};
        ImGui::NewFrame(), hud_draw(facts, *ImGui::GetBackgroundDrawList(), size), ImGui::Render();
        pen_words = nullptr;
    }
    return out;
}

void reads(const std::vector<PenWords>& all, vec2 size)
{
    for (const std::string& o : overlaps(all)) expect(false, o);
    const float unit = size.y / 1440;
    for (const PenWords& w : all) {
        const Box b = box_of(w);
        expect(b.from.x >= 0 && b.from.y >= 0 && b.to.x <= size.x && b.to.y <= size.y, "'" + w.words + "' leaves the picture");
        expect(w.high >= 21.9f * unit, "'" + w.words + "' is too small: " + std::to_string(w.high / unit));
        if (w.words.ends_with('.') || w.words.find(". ") != std::string::npos || w.words.find(", ") != std::string::npos) expect(w.high >= (w.words.ends_with('.') ? 27.9f : 23.9f) * unit, "'" + w.words + "' is a sentence, and too small for one: " + std::to_string(w.high / unit));
    }
}

// The rows of a list, the switch, the button and the way back: each is found by the middle of its own words.
void clicks(const HudFacts& f, const std::vector<PenWords>& all, vec2 size)
{
    const HudFacts::Shop& d = f.shop;
    const auto find = [&](const std::string& words, bool right, size_t which) {
        std::vector<vec2> at;
        for (const PenWords& w : all) if (const Box b = box_of(w); w.words == words && ((b.from.x + b.to.x) * 0.5f > size.x * 0.5f) == right) at.push_back((b.from + b.to) * 0.5f);
        std::ranges::stable_sort(at, {}, &vec2::y);
        return which < at.size() ? at[which] : vec2(-1);
    };
    const auto rows = [&](const std::vector<WorkshopRow>& list, bool right) {
        std::map<std::string, size_t> times;
        for (size_t i = 0; i < list.size(); ++i) {
            const WorkshopRow& row = list[i];
            const vec2 at = find(row.title, right, times[row.title]++);
            const ShopAt is = shop_at(d, size, at);
            expect(at.x >= 0, "the row '" + row.title + "' is not written");
            expect(row.bay >= 0 ? is.bay == row.bay && is.offer < 0 : is.offer == static_cast<int>(i) && is.bay < 0, "a click on '" + row.title + "' finds something else");
            expect(!is.back && !is.takes && !is.turns && is.card < 0, "a click on '" + row.title + "' does more than one thing");
        }
    };
    const vec2 back = find("back", false, 0);
    expect(back.x >= 0 && shop_at(d, size, back).back, "the way back");
    if (!d.seen.cards.empty()) return;
    if (!d.seen.places.empty()) rows(d.seen.places, false), rows(d.seen.offers, true);
    else rows(d.seen.offers, false);
    const auto pressed = [&](const std::string& words) {
        for (const PenWords& w : all) if (w.words == words) if (const Box b = box_of(w); shop_at(d, size, (b.from + b.to) * 0.5f).takes) return true;
        return false;
    };
    if (!d.seen.button.empty()) expect(pressed(d.seen.button), "the button '" + d.seen.button + "'");
    else if (!d.seen.needs.empty()) expect(find(d.seen.needs, true, 0).x >= 0 && !pressed(d.seen.needs), "'" + d.seen.needs + "' is said, and is no button");
    if (d.seen.aims && !d.seen.offers.empty()) {
        const std::string ways[] = {"Aims for you", "You aim: 40 % harder"};
        expect(shop_at(d, size, find(ways[d.seen.by_hand ? 0 : 1], true, 0)).turns && !shop_at(d, size, find(ways[d.seen.by_hand ? 1 : 0], true, 0)).turns, "the other way to aim");
    }
}

// On the ship itself: what one sees of its places can be clicked as well, and only where the ship is.
void marks()
{
    const HudFacts f = hud_sample("place", HudSample::Plain);
    const vec2 size = {2560, 1440};
    std::set<int> found;
    for (float y = 300; y < 1000; y += 8) for (float x = 760; x < 1640; x += 8) if (const ShopAt at = shop_at(f.shop, size, {x, y}); at.bay >= 0) found.insert(at.bay);
    expect(found.contains(static_cast<int>(Bay::Laser)) && found.contains(static_cast<int>(Bay::Gun)) && found.size() >= 3, "places on the ship: " + std::to_string(found.size()));
    bool hidden = false;
    for (const HudFacts::Shop::Mark& m : f.shop.marks) for (int i = 0; i < m.many; ++i) hidden |= m.seen[i] < 0.5f;
    expect(hidden, "the hull hides some of them");
    HudFacts close = hud_sample("weapons", HudSample::Plain);
    expect(shop_at(close.shop, size, size * 0.5f).bay < 0, "close to one of them only that one is shown");
}

// Of every ship and each of its places: where the line leads is to be seen between the two lists, from far away and from close by.
void places()
{
    const vec2 size = {2560, 1440};
    for (size_t ship = 0; ship < kOwnShips; ++ship) for (const ShopSlot& slot : std::span(shop_slots(kOwn[ship].kind), kShopSlotsMany)) for (const bool inside : {false, true}) {
        const HudFacts f = hud_sample_place(ship, slot.bay, inside);
        if (!has_racks(kOwn[ship].kind) && (slot.bay == static_cast<int>(Bay::Missiles) || slot.bay == static_cast<int>(Bay::Racks))) {          // no such place on it, and so no mark
            expect(std::ranges::none_of(f.shop.marks, [&](const HudFacts::Shop::Mark& m) { return m.bay == slot.bay; }), std::string(kOwn[ship].name) + ", " + kBayNames[slot.bay] + ": there is none");
            continue;
        }
        bool seen = false;
        std::string where;
        for (const HudFacts::Shop::Mark& m : f.shop.marks) for (int i = 0; i < m.many && m.bay == slot.bay; ++i) {
            const glm::vec4 c = f.shop.view_proj * glm::vec4(m.place[i], 1);
            const vec2 at = (vec2(c) / c.w * 0.5f + 0.5f) * size;
            seen |= c.w > 0.5f && at.x > 740 && at.x < 1600 && at.y > 290 && at.y < 1000;
            where += " " + std::to_string(static_cast<int>(at.x)) + "," + std::to_string(static_cast<int>(at.y)) + " (" + std::to_string(static_cast<int>(100 * m.seen[i])) + " %)";
        }
        expect(seen, std::string(kOwn[ship].name) + ", " + kBayNames[slot.bay] + (inside ? ", close:" : ", all of it:") + where);
    }
}

}   // namespace

int main(int, char** args)
{
    ui_on_cpu_begin({2560, 1440}, std::filesystem::path(args[0]).parent_path() / "fonts");
    Lines lines;
    size_t many = 0;
    for (const HudSampleOf& sample : hud_samples_hall()) {
        for (const HudSample how : {HudSample::Plain, HudSample::Long, HudSample::Empty}) {
            HudFacts facts = sample.facts(how);
            expect(facts.shop.on && facts.shop.ready && (!facts.shop.seen.cards.empty() || !facts.shop.seen.title.empty()), std::string(sample.name) + ": he is not in the hall");
            facts.holo = how == HudSample::Long ? nullptr : &lines, facts.blurred = 1000;
            for (int look = 0; look < static_cast<int>(LookKind::kCount); ++look) {
                look_use(static_cast<LookKind>(look));
                for (const vec2 size : {vec2(2560, 1440), vec2(1280, 720), vec2(3440, 1440), vec2(1920, 1200)}) {
                    g_where = std::string(sample.name) + (how == HudSample::Long ? " long" : how == HudSample::Empty ? " empty" : "") + ", " + look_of(static_cast<LookKind>(look)).name + ", " + std::to_string(static_cast<int>(size.x)) + "x" + std::to_string(static_cast<int>(size.y));
                    const std::vector<PenWords> all = written(facts, size);
                    reads(all, size), clicks(facts, all, size), many += all.size();
                }
            }
        }
    }
    g_where = "marks", look_use(LookKind::Ice), marks(), places();

    // And it would be noticed: the same screen once more, with one line of words written over another.
    g_where = "a mistake on purpose";
    const HudFacts facts = hud_sample("weapons", HudSample::Plain);
    std::vector<PenWords> all = written(facts, {2560, 1440});
    const size_t before = overlaps(all).size();
    ImGui::NewFrame(), pen_words = &all;
    Pen{*ImGui::GetBackgroundDrawList(), {2560, 1440}, glm::mat4(1)}.write(box_of(all[all.size() / 2]).from, look().type.label, look().text, "over it");
    pen_words = nullptr, ImGui::Render();
    expect(before == 0 && overlaps(all).size() == 1, "one pair, and not " + std::to_string(overlaps(all).size()));
    ImGui::DestroyContext();
    std::printf(g_wrong ? "workshop: %d wrong of %zu words\n" : "workshop: %d wrong, %zu words can be read, and a click finds what it is on\n", g_wrong, many);
    return g_wrong ? 1 : 0;
}
