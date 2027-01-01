#include "scenes/space/hud_marks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <functional>

using glm::vec2;
using glm::vec3;

namespace {

bool ice() { return look().kind == LookKind::Ice; }
bool ember() { return look().kind == LookKind::Ember; }
bool signal() { return look().kind == LookKind::Signal; }

struct Marks {
    const HudFacts& f;
    Pen& pen;
    const MarkRoom& room;
    Taken& taken;
    const DisplayLook& l = look();
    const float u = one(pen);
    const vec2 middle = pen.size * 0.5f;
    const vec3 eye = vec3(glm::inverse(f.view)[3]);

    EdgeMark find(vec3 place) const
    {
        EdgeMark m = edge_mark(pen.view_proj, place, pen.size, 0.01f);
        m.inside = m.inside && m.at.x >= room.low.x && m.at.y >= room.low.y && m.at.x <= room.high.x && m.at.y <= room.high.y;
        return m;
    }
    // book-begin: room-for-words
    // Some words that belong to a mark, at the first of these places (their upper left corners) that is free. must: the first one, even if none is.
    bool words(vec2 size, std::initializer_list<vec2> places, const std::function<void(vec2)>& draws, bool must = false)
    {
        const vec2 pad = vec2(10, 6) * u;
        const auto fits = [&](vec2 a) { return a.x - pad.x > 0 && a.y - pad.y > 0 && a.x + size.x + pad.x < pen.size.x && a.y + size.y + pad.y < room.high.y && taken.is_free(a - pad, a + size + pad); };
        const auto* at = std::ranges::find_if(places, fits);
        if (at == places.end()) { if (!must) return false; at = places.begin(); }
        const vec2 a = at == places.begin() && must ? glm::clamp(*at, vec2(12 * u), glm::max(vec2(12 * u), pen.size - size - 12 * u)) : *at;
        pen.air(a - vec2(34, 24) * u, a + size + vec2(34, 24) * u, 0.85f);
        taken.take(a - pad, a + size + pad), draws(a);
        return true;
    }
    // book-end: room-for-words
    // "Kestrel" "18 km": a name and how far it is, in one line.
    struct Line { std::string name, rest; Letters type, small; ImU32 ink, quiet; };
    float wide(const Line& is) const { return pen.wide(is.name, is.type) + (is.rest.empty() ? 0 : 14 * u + pen.wide(is.rest, is.small)); }
    void write(const Line& is, vec2 m)
    {
        pen.open(m, is.type, is.ink, is.name);
        if (!is.rest.empty()) pen.open({m.x + pen.wide(is.name, is.type) + 14 * u, m.y}, is.small, is.quiet, is.rest);
    }
    Line line(const std::string& name, const std::string& rest, ImU32 ink, float high) const { return {name, rest, signal() ? sized(l.type.name, high) : sized(l.type.sentence, high), sized(l.type.sentence, high), ink, signal() ? l.title : ink}; }

    void corners(const SeenBox& b, float leg, ImU32 c, float thick)
    {
        const vec2 at[] = {b.low, {b.high.x, b.low.y}, b.high, {b.low.x, b.high.y}};
        constexpr vec2 kIn[] = {{1, 1}, {-1, 1}, {-1, -1}, {1, -1}};
        const float n = std::min({leg * u, 0.4f * (b.high.x - b.low.x), 0.4f * (b.high.y - b.low.y)});
        for (int i = 0; i < 4; ++i) pen.stroke({at[i] + vec2(0, kIn[i].y * n), at[i], at[i] + vec2(kIn[i].x * n, 0)}, c, thick);
    }

    // An arrow to something that lies beside the picture: around the middle, where he looks anyway. At the edge of a large screen nobody saw it in eight minutes.
    void arrow(vec2 towards, ThingSign sign, const std::string& name, const std::string& rest, bool strong)
    {
        const float round_ = 345 * u, low = std::clamp(room.high.y - middle.y - 46 * u, 120 * u, round_);
        for (const float turned : {0.0f, 0.14f, -0.14f, 0.28f, -0.28f, 0.42f, -0.42f, 0.56f, -0.56f, 0.70f, -0.70f}) {
            const vec2 way = {towards.x * std::cos(turned) - towards.y * std::sin(turned), towards.x * std::sin(turned) + towards.y * std::cos(turned)}, side = {-way.y, way.x};
            const vec2 at = middle + way * (way.y > 0 ? 1 / std::sqrt(way.x * way.x / (round_ * round_) + way.y * way.y / (low * low)) : round_), half = vec2(40 * u);
            if (!taken.is_free(at - half, at + half)) continue;
            taken.take(at - half, at + half);
            const ImU32 c = sign_ink(sign);
            thing_sign(pen, at - 12 * u * way, (strong ? 12 : 10) * u, sign);
            for (int i = 0; i < (strong ? 2 : 1); ++i) {
                const vec2 tip = at + (22 + 13 * static_cast<float>(i)) * u * way;
                pen.stroke({tip + 15 * u * (side - way), tip, tip - 15 * u * (side + way)}, c, strong ? 4.0f : 3.0f);
            }
            const Line is = line(name, rest, c, strong ? 30.0f : 28.0f);
            const float w = wide(is), h = 26 * u;
            words({w, h}, {way.x >= 0 ? at + vec2(half.x + 12 * u, -h / 2) : at - vec2(half.x + 12 * u + w, h / 2), at + vec2(-w / 2, half.y + 12 * u), at - vec2(w / 2, half.y + 12 * u + h), at + vec2(half.x + 12 * u, -h / 2), at - vec2(half.x + 12 * u + w, h / 2)}, [&](vec2 a) { write(is, a + vec2(0, h / 2)); });
            return;
        }
    }

    // ---- whom he fights

    void bars(const HudFacts::Other& o, const SeenBox& b)
    {
        const float w = std::max(b.high.x - b.low.x, 190 * u), x = b.middle().x - w / 2, y = b.high.y + 20 * u;
        const ImU32 dark = faded(l.ground | IM_COL32_A_MASK, 0.55f);
        if (signal()) {                                             // two short ones with their names, below its right corner
            const Letters small = sized(l.type.label, 25);
            for (int i = 0; i < 2; ++i) {
                const vec2 a = {b.high.x - (i == 0 ? 188 : 88) * u, y};
                pen.list.AddRectFilled(pen.at(a - 3 * u), pen.at(a + vec2(91, 11) * u), dark), pen.list.AddRectFilled(pen.at(a + vec2(0, 3 * u)), pen.at(a + vec2(88, 5) * u), faded(l.lit, 0.5f));
                pen.list.AddRectFilled(pen.at(a), pen.at(a + vec2(88 * std::clamp(i == 0 ? o.shield : o.hull, 0.0f, 1.0f), 8) * u), l.lit);
                pen.open(a + vec2(0, 30 * u), small, l.title, i == 0 ? "shield" : "hull");
            }
            taken.take({b.high.x - 196 * u, y - 6 * u}, {b.high.x + 6 * u, y + 46 * u});
            return;
        }
        const float h = (ice() ? 8 : 16) * u, step = (ice() ? 18 : 22) * u;
        pen.list.AddRectFilled({x - 4 * u, y - 4 * u}, {x + w + 4 * u, y + step + h + 4 * u}, dark);
        pen.meter({x, y}, w, o.shield, ice() ? l.value : l.own), pen.meter({x, y + step}, w, o.hull, l.lit);
        taken.take({x - 6 * u, y - 6 * u}, {x + w + 6 * u, y + step + h + 6 * u});
    }
    void fought(const HudFacts::Other& o, const SeenBox& is)
    {
        corners(is, ember() ? 46.0f : 35.0f, sign_ink(ThingSign::Target), ice() ? 4.0f : 4.5f);
        // A missile that looks for him puts a second pair of corners around these, and everything else stands outside of them.
        const vec2 more = f.lock > 0 ? vec2(20 * u) : vec2(0);
        const SeenBox b = {is.low - more, is.high + more};
        bars(o, b);
        // His name and how far he is, beside the corners; in Signal above them, and how far is the large one.
        const HudFacts::Body& body = f.theirs;
        const std::string ship = o.stands ? o.stands : !body.title.empty() ? body.title : o.ship, name = body.pilot.empty() ? ship : body.pilot, sort = o.stands ? "" : body.pilot.empty() ? body.note : body.note.empty() ? ship : ship + ", " + body.note;
        const std::string away = how_far(static_cast<double>(o.metres));
        const size_t gap = std::min(away.find(' '), away.size());
        const std::string much = away.substr(0, gap), unit = away.substr(std::min(gap + 1, away.size()));
        const float right = b.high.x + 18 * u;
        if (signal()) {
            const Letters large = sized(l.type.huge, 80), called = sized(l.type.name, 34), small = sized(l.type.sentence, 32);
            const float w = pen.figures_wide(much, large) + 12 * u + pen.wide(unit, small), all = std::max(b.high.x - b.low.x, w + 40 * u + pen.wide(name, called)), h = 62 * u;
            // Above it, unless that is where the sight is; then wherever there is room, in the end above the sight.
            const vec2 above = {b.low.x, b.low.y - h - 16 * u}, below = {b.low.x, b.high.y + 84 * u}, beside = {right, b.low.y}, before = {b.low.x - all - 18 * u, b.low.y};
            const bool sight = above.y < middle.y + 84 * u && above.y + h > middle.y - 84 * u && above.x < middle.x + 84 * u && above.x + all > middle.x - 84 * u;
            words({all, h}, {sight ? below : above, sight ? beside : below, sight ? before : beside, sight ? vec2(b.low.x, middle.y - 100 * u - h) : before}, [&](vec2 a) {
                pen.quantity({a.x - 4 * u, a.y + h / 2}, large, l.title, much, unit, small, l.title), pen.open({a.x + all, a.y + h - 14 * u}, called, l.title, name, 1);
            }, true);
        } else if (ember()) {
            const Letters called = sized(l.type.name, 42), number = sized(l.type.number, 42);
            const float w = std::max(pen.wide(name, called), pen.wide(away, number)), h = 92 * u;
            words({w, h}, {{right, b.low.y + 4 * u}, {b.low.x - w - 18 * u, b.low.y + 4 * u}, {b.low.x, b.low.y - h - 18 * u}, {b.low.x, b.high.y + 70 * u}}, [&](vec2 a) { pen.open(a + vec2(0, 18 * u), called, l.title, name), pen.open(a + vec2(0, 74 * u), number, l.value, away); }, true);
        } else {
            const Letters called = sized(l.type.name, 38), small = sized(l.type.label, 27), number = sized(l.type.figure, 54), what = sized(l.type.figure, 30);
            const float w = std::max({pen.wide(name, called), sort.empty() ? 0 : 32 * u + pen.wide(sort, small), pen.figures_wide(much, number) + 12 * u + pen.wide(unit, what)}), h = (sort.empty() ? 98 : 140) * u;
            words({w, h}, {{right, b.low.y}, {b.low.x - w - 18 * u, b.low.y}, {b.low.x, b.low.y - h - 18 * u}, {b.low.x, b.high.y + 64 * u}}, [&](vec2 a) {
                pen.open(a + vec2(0, 15 * u), called, l.title, name);
                if (!sort.empty()) thing_sign(pen, a + vec2(11, 62) * u, 10 * u, ThingSign::Enemy), pen.open(a + vec2(32, 62) * u, small, l.text, sort);
                const float y = a.y + h - 24 * u;
                pen.open({a.x - 2 * u, y}, number, l.title, much), pen.open({a.x + pen.wide(much, number) + 8 * u, y + 8 * u}, what, l.title, unit);
            }, true);
        }
        if (f.lock > 0) {                                           // his missile looks for him: a second pair of corners closes in
            const bool ready = f.lock >= 1;
            const vec2 m = b.middle(), over = (b.high - b.low) * 0.5f * (1 + 0.9f * (1 - std::min(f.lock, 1.0f)));
            corners({m - over, m + over}, ready ? 50.0f : 24.0f, ready ? l.goal : l.title, ready ? 5.0f : 2.5f);
            const Letters type = sized(l.type.name, 32);
            const float w = pen.wide("Missile ready", type) + 60 * u;
            if (ready) words({w, 34 * u}, {{m.x - w / 2, b.high.y + 72 * u}, {m.x - w / 2, b.low.y - 60 * u}, {b.low.x - w - 30 * u, m.y}, {b.high.x + 30 * u, b.high.y - 20 * u}, {b.low.x - w - 30 * u, b.high.y - 20 * u}}, [&](vec2 a) { pen.sentence({a.x, a.y + 17 * u}, type, l.goal, "R: missile ready"); });
        }
    }
    // Somebody who only has his own business, and at whom he looks: who that is, what his people think of him, and what one can do. While one talks to him it is said already.
    void civil(const HudFacts::Other& o, const SeenBox& b)
    {
        corners(b, 26, o.armed ? l.danger : l.title, 2.5f);
        if (!f.choices.empty()) return;
        const Letters called = sized(l.type.name, 34), small = sized(l.type.label, 27);
        const bool keys = f.may_hail && f.scan <= 0;
        const std::string second = (o.feels >= 0 ? std::string(kFeelsWords[o.feels]) + ", " : "") + how_far(static_cast<double>(o.metres)) + (o.armed ? ", weapons out" : "");
        float w = std::max({pen.wide(o.name, called), pen.wide(o.note, small), pen.wide(second, small), 190 * u, f.may_scan && keys ? 300 * u : 0.0f});
        if (!o.hold.empty()) w = std::max(w, pen.wide(o.hold, small));
        const float h = (100 + (o.hold.empty() ? 0 : 36) + (keys ? 50 : f.scan > 0 ? 30 : 0)) * u, right = b.high.x + 18 * u;
        words({w, h}, {{right, b.low.y}, {b.low.x - w - 18 * u, b.low.y}, {b.low.x, b.high.y + 24 * u}, {b.low.x, b.low.y - h - 24 * u}}, [&](vec2 a) {
            float y = a.y + 14 * u;
            pen.open({a.x, y}, called, l.title, o.name), y += 38 * u;
            pen.open({a.x, y}, small, l.text, o.note), y += 35 * u;
            pen.open({a.x, y}, small, o.armed || (o.feels >= 0 && o.feels < 2) ? l.danger : o.feels > 2 ? l.friends : l.text, second), y += 36 * u;
            if (!o.hold.empty()) pen.open({a.x, y}, small, o.caught ? l.danger : l.value, o.hold), y += 36 * u;
            if (f.scan > 0) pen.meter({a.x, y - 8 * u}, w, f.scan, l.lit);
            else if (keys) pen.sentence({a.x, y + 8 * u}, small, l.text, f.may_scan ? "H: hail   X: hold to scan" : "H: hail");
        }, true);
        if (f.scan > 0) { const float y = glm::mix(b.low.y, b.high.y, std::fmod(3 * f.scan, 1.0f)); pen.stroke(vec2(b.low.x, y), vec2(b.high.x, y), l.lit, 2.5f); }     // a line that sweeps over him
    }
    void others()
    {
        std::vector<const HudFacts::Other*> near_;                  // enemies who get a name: the closest ones
        for (const HudFacts::Other& o : f.others) if (!o.ours && !o.target && !o.stands && o.metres < 3000) near_.push_back(&o);
        std::ranges::sort(near_, {}, &HudFacts::Other::metres);
        near_.resize(std::min<size_t>(near_.size(), 3));
        for (const HudFacts::Other& o : f.others) {
            if (o.target) continue;                                 // he was first
            const EdgeMark mark = find(o.place);
            const std::optional<SeenBox> box = box_of(o, pen, room);
            if (!box) {
                if (o.ours || o.stands) continue;
                // At the edge, and the closer he is the stronger.
                const vec2 half = (room.high - room.low) * 0.5f, m = (room.high + room.low) * 0.5f, d = mark.towards, at = m + d * std::min(half.x / std::max(std::abs(d.x), 1e-4f), half.y / std::max(std::abs(d.y), 1e-4f)), side = {-d.y, d.x};
                if (!taken.is_free(at - 20 * u, at + 20 * u)) continue;
                const ImU32 c = faded(l.danger, 1 - std::clamp(o.metres / 8000, 0.0f, 0.7f));
                const ImVec2 shape[] = {pen.at(at + 24 * u * d), pen.at(at + 15 * u * side - 7 * u * d), pen.at(at - 15 * u * side - 7 * u * d)};
                pen.list.AddConvexPolyFilled(shape, 3, c), pen.list.AddPolyline(shape, 3, faded(l.ground | IM_COL32_A_MASK, 0.5f), ImDrawFlags_Closed, pen.thin());
                taken.take(at - 22 * u, at + 22 * u);
                continue;
            }
            const vec2 m = box->middle(), half = (box->high - box->low) * 0.5f;
            if (o.ours) {                                           // two round brackets: one of ours
                const float r = std::clamp(glm::length(half) * 0.8f, 16 * u, 130 * u);
                for (const float side : {0.25f, 0.75f}) pen.curve(m, r, side - 0.11f, side + 0.11f, l.friends, 3);
                continue;
            }
            const bool small = half.x < 26 * u;
            if (o.stands) {
                corners(*box, 12, faded(l.danger, 0.7f), 2);
                const Letters type = sized(l.type.label, 25);
                words({pen.wide(o.stands, type), 22 * u}, {{m.x - pen.wide(o.stands, type) / 2, box->high.y + 12 * u}}, [&](vec2 a) { pen.open(a + vec2(0, 11 * u), type, l.text, o.stands); });
                continue;
            }
            if (!signal() && !small) corners(*box, 26, l.danger, ice() ? 3.0f : 2.5f);
            const bool named = std::ranges::find(near_, &o) != near_.end() && !o.ship.empty();
            const Line is = {o.ship, how_far(static_cast<double>(o.metres)), signal() ? sized(l.type.name, 30) : sized(l.type.sentence, 29), sized(l.type.sentence, 29), ice() ? l.value : ember() ? l.danger : l.title, ice() ? l.value : l.title};
            const float sign = ember() ? 0 : 34 * u, w = sign + wide(is), h = 26 * u;
            const bool done = named && words({w, h}, {{m.x - w / 2, box->low.y - h - 18 * u}, {m.x - w / 2, box->high.y + 18 * u}, {box->low.x, box->low.y - h - 18 * u}, {box->high.x - w, box->low.y - h - 18 * u}, {box->high.x + 16 * u, m.y - h / 2}, {box->low.x - 16 * u - w, m.y - h / 2}, {box->high.x - w, box->high.y + 18 * u}, {box->low.x, box->high.y + 18 * u}}, [&](vec2 a) {
                if (ember()) pen.list.AddRectFilled(pen.at(a - vec2(16, 11) * u), pen.at(a + vec2(w, h) + vec2(16, 11) * u), faded(l.ground | IM_COL32_A_MASK, 0.72f));
                else if (ice()) thing_sign(pen, a + vec2(11 * u, h / 2), 10 * u, ThingSign::Enemy);
                else { const ImVec2 down[] = {pen.at(a + vec2(0, 2) * u), pen.at(a + vec2(24, 2) * u), pen.at(a + vec2(12, 23) * u)}; pen.list.AddConvexPolyFilled(down, 3, faded(l.ground | IM_COL32_A_MASK, 0.6f)), pen.list.AddPolyline(down, 3, l.danger, ImDrawFlags_Closed, std::max(1.0f, 3 * u)); }
                write(is, a + vec2(sign, h / 2));
            });
            if (!done) thing_sign(pen, {m.x, box->low.y - 16 * u}, 9 * u, ThingSign::Enemy);
        }
    }
    void target()
    {
        const auto it = std::ranges::find_if(f.others, &HudFacts::Other::target);
        if (it == f.others.end()) return;
        const HudFacts::Other& o = *it;
        const std::optional<SeenBox> box = box_of(o, pen, room);
        if (!box) {
            const vec2 d = find(o.place).towards, side = {-d.y, d.x}, half = (room.high - room.low) * 0.5f - 24 * u, m = (room.high + room.low) * 0.5f;
            const vec2 at = m + d * std::min(half.x / std::max(std::abs(d.x), 1e-4f), half.y / std::max(std::abs(d.y), 1e-4f));
            const ImU32 c = o.name.empty() ? l.danger : l.title;
            const ImVec2 shape[] = {pen.at(at + 36 * u * d), pen.at(at + 26 * u * side - 12 * u * d), pen.at(at - 26 * u * side - 12 * u * d)};
            pen.list.AddConvexPolyFilled(shape, 3, c), pen.stroke({at + 26 * u * side - 24 * u * d, at - 26 * u * side - 24 * u * d}, c, 4);
            taken.take(at - 34 * u, at + 34 * u);
            const Letters type = sized(l.type.number, 36);
            const std::string away = how_far(static_cast<double>(o.metres));
            const float w = pen.wide(away, type);
            words({w, 30 * u}, {at - d * 74.0f * u - vec2(w / 2 + d.x * w / 2, 15 * u), at - vec2(w / 2, 84 * u), at + vec2(-w / 2, 50 * u)}, [&](vec2 a) { pen.open(a + vec2(0, 15 * u), type, l.title, away); });
            return;
        }
        taken.take(box->low - 8 * u, box->high + 8 * u);
        o.name.empty() ? fought(o, *box) : civil(o, *box);
        if (f.part_seen)                                            // the part of it at which he aims
            if (const EdgeMark m = find(f.part_at); m.inside) { const float r = 13 * u; pen.stroke({m.at + vec2(0, -r), m.at + vec2(r, 0), m.at + vec2(0, r), m.at + vec2(-r, 0)}, l.title, 3, true); }
    }
    // Where to aim so that what he throws meets him.
    void lead()
    {
        if (!f.has_lead || f.armed <= 0) return;
        const EdgeMark m = find(f.lead);
        if (!m.inside) return;
        const ImU32 c = signal() ? l.danger : l.title;
        const float r = (ice() ? 40 : ember() ? 30 : 21) * u;
        pen.list.AddCircleFilled(pen.at(m.at), 1.35f * r, faded(l.ground | IM_COL32_A_MASK, 0.30f));
        if (const std::optional<SeenBox> b = target_box(f, pen, room)) {                          // a line to whom it belongs
            const vec2 to = glm::clamp(m.at, b->low, b->high), way = to - m.at;
            if (const float length = glm::length(way); length > 1.6f * r) {
                const vec2 d = way / length, from = m.at + d * 1.45f * r;
                if (ember()) pen.stroke(from, to - d * 6.0f * u, c, 2.5f);
                else for (float k = 0; k < length - 1.6f * r && k < 200 * u; k += 15 * u) pen.stroke(from + d * k, from + d * std::min(k + 8 * u, length - 1.5f * r), c, 2.5f);
            }
        }
        pen.curve(m.at, r, 0, 1, c, ice() ? 5.0f : 4.0f), pen.list.AddCircleFilled(pen.at(m.at), 5.5f * u, c);
        if (!signal()) for (const vec2 d : {vec2(1, 0), vec2(-1, 0), vec2(0, 1), vec2(0, -1)}) pen.stroke(m.at + d * (ice() ? 0.70f : 1.2f) * r, m.at + d * (ice() ? 1.35f : 1.6f) * r, c, ice() ? 5.0f : 3.0f);
        taken.take(m.at - 1.6f * r, m.at + 1.6f * r);
    }

    // ---- where he goes

    // His goal. Ice: a diamond on its corner with a stem up to its name; Ember: two angles that hold it; Signal: a round on a stem.
    void goal(const HudFacts::Goal& g)
    {
        const EdgeMark m = find(eye + 1000.0f * g.towards);
        const std::string rest = how_far(g.metres) + (g.seconds > 0 ? std::format(", {:.0f} s", g.seconds) : "");
        if (!m.inside) return arrow(m.towards, ThingSign::Goal, g.name, "", true);
        const Line is = line(g.name, rest, l.goal, 32);
        const float w = wide(is), h = 28 * u;
        taken.take(m.at - 24 * u, m.at + 24 * u);
        if (ember()) {
            for (const float s : {-1.0f, 1.0f}) pen.stroke({m.at + vec2(s * 26, -24) * u, m.at + vec2(s * 52, 0) * u, m.at + vec2(s * 26, 24) * u}, l.goal, 4);
            words({w, h}, {m.at + vec2(-w / 2, 48 * u), m.at - vec2(w / 2, 48 * u + h), m.at + vec2(72 * u, -h / 2), m.at - vec2(72 * u + w, h / 2)}, [&](vec2 a) { write(is, a + vec2(0, h / 2)); });
            return;
        }
        const float stem = ice() ? 92 * u : 74 * u;
        const bool up = m.at.y > stem + 60 * u && (ice() ? taken.is_free(m.at - vec2(w / 2 + 10 * u, stem + h + 20 * u), m.at - vec2(-w / 2 - 10 * u, stem)) : taken.is_free(m.at - vec2(16 * u, stem + 16 * u), m.at + vec2(w + 40 * u, -stem + 16 * u)));
        if (ice()) {
            thing_sign(pen, m.at, 15 * u, ThingSign::Goal);
            if (up) pen.stroke(m.at - vec2(0, 26 * u), m.at - vec2(0, stem - 12 * u), l.goal, 3);
            words({w, h}, {up ? m.at - vec2(w / 2, stem + h) : m.at + vec2(34 * u, -h / 2), m.at + vec2(-w / 2, 34 * u), m.at - vec2(34 * u + w, h / 2)}, [&](vec2 a) { write(is, a + vec2(0, h / 2)); });
        } else {
            const vec2 top = m.at - vec2(0, up ? stem : 0);
            if (up) pen.stroke(m.at, top + vec2(0, 13 * u), l.goal, 3), pen.list.AddCircleFilled(pen.at(m.at), 4 * u, l.goal);
            thing_sign(pen, top, 13 * u, ThingSign::Goal);
            words({w, h}, {top + vec2(32 * u, -h / 2), top - vec2(32 * u + w, h / 2), top + vec2(-w / 2, 30 * u), top - vec2(w / 2, 30 * u + h)}, [&](vec2 a) { write({is.name, is.rest, is.type, is.small, l.title, l.title}, a + vec2(0, h / 2)); });
        }
    }
    void goals()
    {
        for (const HudFacts::Goal& g : f.goals)                     // these have a ring around them
            if (g.looked_at || g.take) if (const EdgeMark m = find(eye + 1000.0f * g.towards); m.inside) taken.take(m.at - 37 * u, m.at + 37 * u);
        for (const HudFacts::Goal& g : f.goals) if (g.chosen && !(!f.tasks.empty() && f.loads <= 0)) goal(g);
    }
    void other_goals()
    {
        const bool fights = f.enemies > 0 && f.armed > 0;
        for (const HudFacts::Goal& g : f.goals) {
            if (g.chosen || (f.station.on && f.station.name == g.name) || (!f.tasks.empty() && f.loads <= 0) || (fights && !g.take)) continue;
            const EdgeMark m = find(eye + 1000.0f * g.towards);
            if (!m.inside) continue;
            if (!g.take && !g.looked_at && !taken.is_free(m.at - 12 * u, m.at + 12 * u)) continue;
            const ImU32 c = g.take || g.looked_at ? l.goal : l.text;
            if (g.take) {                                           // something to be had, in its middle: a ring to fly through
                const float beat = 0.5f + 0.5f * std::sin(4 * f.since_begin);
                pen.curve(m.at, (30 + 5 * beat) * u, 0, 1, l.goal, 4), pen.list.AddCircleFilled(pen.at(m.at), 5 * u, l.goal);
            } else if (g.signal) for (const vec2 d : {vec2(1, 0), vec2(0, 1), vec2(-1, 0), vec2(0, -1)}) pen.stroke(m.at + 5 * u * d, m.at + 15 * u * d, c, 3);           // four rays: somebody calls
            else pen.stroke({m.at + vec2(0, -8) * u, m.at + vec2(8, 0) * u, m.at + vec2(0, 8) * u, m.at + vec2(-8, 0) * u}, c, 2, true);
            if (g.looked_at) pen.curve(m.at, 36 * u, 0, 1, l.goal, 2.5f);
            taken.take(m.at - 16 * u, m.at + 16 * u);
            const Line is = line(g.name, how_far(g.metres) + (g.seconds > 0 ? std::format(", {:.0f} s", g.seconds) : ""), c, 27);
            const float w = wide(is) + (g.looked_at ? 60 * u : 0), h = 24 * u, off = (g.looked_at || g.take ? 48 : 26) * u;
            words({w, h}, {m.at + vec2(off, -h / 2), m.at - vec2(off + w, h / 2), m.at + vec2(-w / 2, off), m.at - vec2(w / 2, off + h)}, [&](vec2 a) { write({is.name, is.rest, is.type, is.small, c, l.text}, a + vec2(0, h / 2)); if (g.looked_at) pen.tap(a + vec2(w - 44 * u, h / 2), "G"); });
        }
    }
    void gates()
    {
        for (const HudFacts::Gate& g : f.gates) {
            const EdgeMark m = find(eye + 1000.0f * g.towards);
            const ImU32 c = g.back_in && g.dark ? l.danger : g.to_goal || g.back_in ? l.own : l.text;
            if (!m.inside) { if (g.back_in) arrow(m.towards, ThingSign::Station, "Lane", how_far(g.metres), false); continue; }
            const float r = std::max(22 * u, static_cast<float>(75 / std::max(g.metres, 1.0)) * std::abs(pen.view_proj[1][1]) * middle.y);
            const bool free_ = taken.is_free(m.at - 14 * u, m.at + 14 * u);        // over words that somebody reads it is hardly there, or not at all
            if (!free_ && !g.to_goal) continue;
            if (r < 430 * u) pen.curve(m.at, r, 0.60f, 1.40f, free_ ? c : faded(c, 0.3f), g.to_goal ? 3.5f : 2.0f);          // three quarters of a ring, open below
            taken.take(m.at - vec2(std::min(r, 60 * u)), m.at + vec2(std::min(r, 60 * u)));
            Line is = line(g.name, how_far(g.metres), c, g.to_goal ? 29.0f : 27.0f);
            if (!is.name.empty() && is.name[0] == 'l') is.name[0] = 'L';
            const float w = wide(is), h = 26 * u, top = std::min(r, 430 * u);
            words({w, h}, {m.at - vec2(w / 2, top + 14 * u + h), m.at + vec2(-w / 2, top + 14 * u), m.at + vec2(top + 14 * u, -h / 2)}, [&](vec2 a) { write(is, a + vec2(0, h / 2)); });
        }
    }

    // ---- what he has to do here

    // book-begin: tasks
    // On the screen: a six-sided mark with its name. Beside it, above or behind: an arrow around the middle, where one looks anyway.
    void tasks()
    {
        for (const HudFacts::Task& t : f.tasks) {
            const EdgeMark m = find(t.place);
            if (!m.inside) { arrow(m.towards, ThingSign::Task, t.name, how_far(t.metres), false); continue; }
            thing_sign(pen, m.at, 17 * u, ThingSign::Task), taken.take(m.at - 20 * u, m.at + 20 * u);
            const Line is = line(t.name, how_far(t.metres), l.goal, 29);
            const float w = wide(is), h = 26 * u;
            words({w, h}, {m.at + vec2(32 * u, -h / 2), m.at - vec2(32 * u + w, h / 2), m.at + vec2(-w / 2, 30 * u), m.at - vec2(w / 2, 30 * u + h)}, [&](vec2 a) { write(is, a + vec2(0, h / 2)); });
        }
    }
    // book-end: tasks
    // In the first night: what he has to break.
    void breaks()
    {
        for (const HudFacts::Break& b : f.breaks) {
            const EdgeMark m = find(b.place);
            if (!m.inside) { arrow(m.towards, ThingSign::Task, b.name, how_far(b.metres), true); continue; }
            const float r = 36 * u;
            std::array<vec2, 6> six;
            for (int i = 0; i < 6; ++i) { const float a = 1.0471976f * static_cast<float>(i); six[static_cast<size_t>(i)] = m.at + r * vec2(std::sin(a), -std::cos(a)); }
            pen.stroke({six[0], six[1], six[2], six[3], six[4], six[5]}, l.goal, 4, true);
            pen.list.AddRectFilled(pen.at(m.at + vec2(-54 * u, r + 10 * u)), pen.at(m.at + vec2(54 * u, r + 34 * u)), faded(l.ground | IM_COL32_A_MASK, 0.5f));
            pen.meter(m.at + vec2(-48 * u, r + 14 * u), 96 * u, b.shield > 0 ? b.shield : b.hull, b.shield > 0 ? l.own : l.lit);
            taken.take(m.at - vec2(54 * u, r), m.at + vec2(54 * u, r + 34 * u));
            const Line is = line(b.name, how_far(b.metres), l.goal, 30);
            const float w = wide(is), h = 28 * u;
            // From afar two of them stand so close that one name has to do.
            words({w, h}, {m.at - vec2(w / 2, r + 16 * u + h), m.at + vec2(r + 22 * u, -h / 2), m.at - vec2(r + 22 * u + w, h / 2)}, [&](vec2 a) { write(is, a + vec2(0, h / 2)); });
        }
    }

    // ---- stations

    // The one that hears him: what it is, what its people think of him, and the key.
    void station()
    {
        const HudFacts::Station& s = f.station;
        if (!s.on || f.enemies > 0 || f.dock.on) return;
        const EdgeMark m = find(s.place);
        if (!m.inside) return arrow(m.towards, ThingSign::Station, s.name, "", false);
        const float half = std::clamp(static_cast<float>(150 / std::max(s.metres, 1.0)) * std::abs(pen.view_proj[1][1]) * middle.y, 26 * u, 250 * u);
        const SeenBox b = {m.at - half, m.at + half};
        for (const float side : {-1.0f, 1.0f}) pen.stroke({m.at + vec2(side * (half - 22 * u), -half), m.at + vec2(side * half, -half), m.at + vec2(side * half, half), m.at + vec2(side * (half - 22 * u), half)}, s.chosen ? l.title : l.friends, s.chosen ? 4.0f : 2.5f);           // two sides of a frame
        taken.take(b.low, b.high);
        const Letters called = sized(l.type.name, 36), small = sized(l.type.label, 28);
        const bool bad = s.feels == 0 || s.feels == 1;
        const std::string note = how_far(s.metres) + (s.feels >= 0 && s.feels != 2 ? std::string(", ") + kFeelsWords[s.feels] : "");
        const float w = std::max(46 * u + pen.wide(s.name, called), pen.wide(note, small) + 170 * u), h = 84 * u;
        words({w, h}, {{b.high.x + 20 * u, b.low.y}, {b.low.x - 20 * u - w, b.low.y}, {m.at.x - w / 2, b.high.y + 20 * u}, {m.at.x - w / 2, b.low.y - h - 20 * u}}, [&](vec2 a) {
            pen.emblem(a + vec2(17, 15) * u, 36 * u, "habitat", l.friends), pen.open(a + vec2(46, 15) * u, called, l.title, s.name);
            pen.open(a + vec2(0, 62 * u), small, bad ? l.danger : l.text, note), pen.sentence(a + vec2(pen.wide(note, small) + 28 * u, 62 * u), small, l.text, "H: dock");
        }, true);
    }
    void neighbours()
    {
        if (f.dock.on) return;                                      // through the walls of a hall they would only be in the way
        for (const bool wanted : {true, false})
            for (const HudFacts::Neighbour& n : f.neighbours) {
                if (n.wanted != wanted || (!wanted && f.enemies > 0 && f.armed > 0)) continue;
                const EdgeMark m = find(n.place);
                if (!m.inside) { if (n.wanted && f.enemies == 0) arrow(m.towards, ThingSign::Task, n.name, how_far(n.metres), false); continue; }      // he has promised to go there, so he has to find it
                if (!n.wanted && !taken.is_free(m.at - 10 * u, m.at + 10 * u)) continue;
                if (n.patrol) for (const float s : {-1.0f, 1.0f}) pen.stroke(m.at + vec2(0, -26) * u, m.at + vec2(s * 14, -36) * u, l.friends, 3);      // a small angle over them
                else thing_sign(pen, m.at, (n.wanted ? 15 : 9) * u, n.wanted ? ThingSign::Task : ThingSign::Station);
                taken.take(m.at - 16 * u, m.at + 16 * u);
                const Line is = line(n.name, how_far(n.metres), n.wanted ? l.goal : n.patrol ? l.friends : l.text, n.wanted ? 29.0f : 27.0f);
                const float w = wide(is), h = 24 * u, off = (n.wanted ? 30 : 24) * u;
                words({w, h}, {n.patrol ? m.at - vec2(w / 2, 46 * u + h) : m.at + vec2(off, -h / 2), m.at - vec2(off + w, h / 2), m.at + vec2(-w / 2, off), m.at - vec2(w / 2, off + h)}, [&](vec2 a) { write({is.name, is.rest, is.type, is.small, is.ink, n.wanted ? is.quiet : l.text}, a + vec2(0, h / 2)); });
            }
        if (!f.highway || f.carried) return;
        const EdgeMark m = find(f.highway_at);
        if (!m.inside || !taken.is_free(m.at - 22 * u, m.at + 22 * u)) return;
        pen.curve(m.at, 13 * u, 0, 1, l.own, 2.5f), pen.stroke(m.at - vec2(22, 0) * u, m.at - vec2(13, 0) * u, l.own, 2.5f), pen.stroke(m.at + vec2(13, 0) * u, m.at + vec2(22, 0) * u, l.own, 2.5f);      // a ring on a line
        const Line is = line("Highway", how_far(f.highway_metres), l.own, 27);
        words({wide(is), 24 * u}, {m.at + vec2(34, -12) * u, m.at - vec2(34 * u + wide(is), 12 * u)}, [&](vec2 a) { write(is, a + vec2(0, 12 * u)); });
    }
};

}   // namespace

// book-begin: seen-box
std::optional<SeenBox> box_of(const HudFacts::Other& o, const Pen& pen, const MarkRoom& room)
{
    const float u = one(pen);
    const EdgeMark m = edge_mark(pen.view_proj, o.place, pen.size, 0.01f);
    if (!m.inside || m.at.x < room.low.x || m.at.y < room.low.y || m.at.x > room.high.x || m.at.y > room.high.y) return {};
    SeenBox b = {m.at, m.at};
    const float w = (pen.view_proj * glm::vec4(o.place, 1)).w, r = o.half_long * std::abs(pen.view_proj[1][1]) / std::max(w, 1.0f) * pen.size.y * 0.5f;
    if (o.low == o.high) b = {m.at - vec2(r, 0.62f * r), m.at + vec2(r, 0.62f * r)};
    else
        for (int i = 0; i < 8; ++i) {                               // whichever way it is turned: where its corners are seen
            const glm::vec4 c = pen.view_proj * glm::vec4(o.place + o.turned * vec3(i & 1 ? o.high.x : o.low.x, i & 2 ? o.high.y : o.low.y, i & 4 ? o.high.z : o.low.z), 1);
            if (c.w < 1) continue;
            const vec2 p = (vec2(c) / c.w * 0.5f + 0.5f) * pen.size;
            b.low = glm::min(b.low, p), b.high = glm::max(b.high, p);
        }
    const vec2 least = (o.target ? vec2(46, 32) : vec2(18, 14)) * u, most = vec2(330, 240) * u;
    b.low = glm::clamp(b.low - 12 * u, m.at - most, m.at - least), b.high = glm::clamp(b.high + 12 * u, m.at + least, m.at + most);
    return b;
}
// book-end: seen-box
std::optional<SeenBox> target_box(const HudFacts& f, const Pen& pen, const MarkRoom& room)
{
    const auto it = std::ranges::find_if(f.others, &HudFacts::Other::target);
    return it == f.others.end() ? std::nullopt : box_of(*it, pen, room);
}

void hud_marks(const HudFacts& f, Pen& pen, const MarkRoom& room, Taken& taken)
{
    Marks m{f, pen, room, taken};
    const vec2 half = vec2(88 * m.u);                                   // around the sight nothing is written
    const EdgeMark aim = edge_mark(pen.view_proj, f.aim, pen.size, 0);
    if (f.alive) for (const vec2 at : {m.middle, aim.at}) taken.take(at - half, at + half);
    // What matters most takes its place first.
    m.lead(), m.target();
    if (f.under_way) {
        if (!f.night.empty()) m.breaks();
        else if (f.practice.empty()) {
            if (!f.dock.on) m.goals();
            if (f.loads <= 0) m.tasks();
            m.station(), m.others();
            if (!f.dock.on) m.gates();
            m.neighbours();
            if (!f.dock.on) m.other_goals();
            return;
        }
    } else if (f.loads <= 0) m.tasks();
    m.others();
}

// book-begin: sight
void hud_sight(const HudFacts& f, Pen& pen)
{
    const DisplayLook& l = look();
    const float u = one(pen);
    const vec2 middle = pen.size * 0.5f, pointer = middle + vec2(f.pointer.x, -f.pointer.y) * middle.y;
    if (!f.looks_around) {                                          // where the ship will turn to
        if (glm::distance(pointer, middle) > 60 * u) pen.line(middle + (pointer - middle) * 0.12f, middle + (pointer - middle) * 0.9f, faded(l.label, 0.35f));
        pen.curve(pointer, 9 * u, 0, 1, faded(l.value, 0.85f), 2);
    }
    const vec2 at = edge_mark(pen.view_proj, f.aim, pen.size, 0).at;
    const ImU32 c = f.overheated ? l.danger : f.helped ? l.title : ember() ? l.lit : l.value;
    pen.list.AddCircleFilled(pen.at(at), 52 * u, faded(l.ground | IM_COL32_A_MASK, 0.14f)), pen.list.AddCircleFilled(pen.at(at), 34 * u, faded(l.ground | IM_COL32_A_MASK, 0.16f));
    // Its strokes come from outside while the weapons come out, and are not there without them.
    if (f.armed > 0) {
        const float out = 90 * u * (1 - f.armed);
        const auto stroke = [&](vec2 d, float from, float to, float thick) { pen.stroke(at + d * (from * u + out), at + d * (to * u + out), faded(c, f.armed), thick); };
        if (ice()) for (const vec2 d : {vec2(1, 0), vec2(-1, 0), vec2(0, 1), vec2(0, -1)}) stroke(d, 11, 31, 3.5f);
        else if (ember()) for (const vec2 d : {vec2(1, 0), vec2(-1, 0), vec2(0, 1), vec2(0, -1)}) stroke(d, d.x != 0 ? 24.0f : 22.0f, d.x != 0 ? 62.0f : 52.0f, 3);
        else { pen.curve(at, 11 * u, 0, 1, faded(c, f.armed), 3); for (const vec2 d : {vec2(1, 0), vec2(-1, 0), vec2(0, 1)}) stroke(d, 23, 42, 3); }
    }
    pen.list.AddCircleFilled(pen.at(at), (f.helped ? 5.0f : 3.2f) * u, c);
    if (f.helped) pen.curve(at, 17 * u, 0, 1, l.title, 2.5f);      // it lies on somebody: shoot
    if (f.fixed && f.armed >= 1) {                                 // where guns shoot that look where the nose does: two brackets, and once they would hit somebody they close around a full point
        const vec2 nose = edge_mark(pen.view_proj, f.nose_at, pen.size, 0).at;
        const float half = (f.snaps ? 15 : 20) * u, foot = (f.snaps ? 12 : 8) * u;
        for (const float s : {-1.0f, 1.0f}) pen.stroke({nose + vec2(s * (half - foot), -half), nose + vec2(s * half, -half), nose + vec2(s * half, half), nose + vec2(s * (half - foot), half)}, f.snaps ? l.title : faded(l.value, 0.85f), f.snaps ? 5.0f : 2.5f);
        pen.list.AddCircleFilled(pen.at(nose), (f.snaps ? 5.0f : 2.5f) * u, l.title);
    }
    if (f.hit > 0) for (const vec2 d : {vec2(1, 1), vec2(-1, 1), vec2(1, -1), vec2(-1, -1)}) pen.stroke(at + d * (14 + 10 * f.hit) * u, at + d * (26 + 10 * f.hit) * u, faded(l.title, f.hit), 4);      // it has landed
    if (f.lance > 0) pen.curve(at, 38 * u, 0, f.lance, l.goal, 5);                                     // the lance: a ring that closes, and is full when it goes
    if (f.turrets >= 0 && f.armed >= 1) {                          // of a corvette: a square for each turret, and at the left a bow that fills while the long gun loads
        for (int k = 0; k < f.turrets_all; ++k) {
            const vec2 m = at + vec2((static_cast<float>(k) - 0.5f * static_cast<float>(f.turrets_all - 1)) * 17, 50) * u;
            if (k < f.turrets) pen.list.AddRectFilled(pen.at(m - 5 * u), pen.at(m + 5 * u), f.overheated ? l.danger : l.lit); else pen.list.AddRect(pen.at(m - 5 * u), pen.at(m + 5 * u), faded(l.label, 0.6f), 0, 0, pen.thin());
        }
        pen.curve(at, 46 * u, 0.64f, 0.64f + 0.22f * std::clamp(f.long_gun, 0.0f, 1.0f), f.long_gun >= 1 ? l.title : faded(l.lit, 0.7f), f.long_gun >= 1 ? 5.0f : 3.0f);
        return;
    }
    // Close to the sight only what is about to stop him: energy at the left, heat at the right. All of it stands with his weapons.
    if (f.armed > 0 && (f.dry || f.store < 0.35f)) pen.curve(at, 46 * u, 0.64f, 0.86f, faded(l.lit, 0.25f), 4), pen.curve(at, 46 * u, 0.64f, 0.64f + 0.22f * std::max(f.store, 0.02f), f.dry || f.store < 0.2f ? l.danger : l.lit, 4);
    if (f.armed > 0 && f.heat > 0.5f) pen.curve(at, 46 * u, 0.36f - 0.22f * std::min(f.heat, 1.0f), 0.36f, f.heat > 0.8f || f.overheated ? l.danger : l.goal, 4);
}
// book-end: sight
