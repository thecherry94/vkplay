// The seat: what the pilot reads in first person. It lies on the glass of the cockpit (cockpit.h) or floats before it, and stays there when he turns his head.
#include "scenes/space/cockpit.h"
#include "scenes/space/hud_parts.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

using glm::vec2;
using glm::vec3;

// book-begin: onto
Onto::Onto(Pen& p, std::function<vec3(vec2)> where) : pen(p), place(std::move(where)), from(p.list.VtxBuffer.Size), words_from(pen_words ? pen_words->size() : 0)
{
    // ImGui leaves out letters that lie outside of the picture. Here they are not where they seem to be yet.
    pen.list.PushClipRect({-20000, -20000}, {20000, 20000});
}
Onto::~Onto()
{
    pen.list.PopClipRect();
    // Everything that has been drawn since is made of small triangles with corners in pixels. Each corner goes to its place on the glass and from there into the picture. Between the corners nothing
    // is bent, which nobody sees on a letter that is a few pixels wide.
    ImVector<ImDrawVert>& all = pen.list.VtxBuffer;
    bool behind = false;
    const auto seen = [&](vec2 p) {
        const glm::vec4 c = pen.view_proj * glm::vec4(place(p), 1);
        behind |= c.w < 0.05f;
        return behind ? vec2(-10) : vec2((c.x / c.w * 0.5f + 0.5f) * pen.size.x, (c.y / c.w * 0.5f + 0.5f) * pen.size.y);
    };
    for (int i = from; i < all.Size; ++i) { const vec2 p = seen({all[i].pos.x, all[i].pos.y}); all[i].pos = {p.x, p.y}; }
    if (behind) for (int i = from; i < all.Size; ++i) all[i].pos = {-10, -10};      // he looks away
    if (!pen_words) return;
    if (behind) { pen_words->resize(words_from); return; }
    for (size_t i = words_from; i < pen_words->size(); ++i) {
        PenWords& w = (*pen_words)[i];
        const float was = glm::distance(w.corners[0], w.corners[3]) + glm::distance(w.corners[1], w.corners[2]);
        for (vec2& corner : w.corners) corner = seen(corner);
        w.high *= (glm::distance(w.corners[0], w.corners[3]) + glm::distance(w.corners[1], w.corners[2])) / std::max(was, 1e-3f);
    }
}
// book-end: onto

Onto hologram(const HudFacts& f, Pen& pen, vec2 corner, vec2 to, float side)
{
    // The picture as it would lie on a pane 95 cm before the eyes, moved and made smaller, and turned towards the pilot around that corner.
    constexpr float kAway = 0.95f, kSmall = 0.80f;
    const float high = 2 * kAway * std::tan(glm::radians(32.0f)), turn = side * glm::radians(24.0f);
    const vec2 size = pen.size;
    const glm::mat4 ship = f.cockpit;
    const vec3 seat = f.seat ? vec3(f.seat->eyes) : vec3(0, 1.13f, -3.92f);
    return {pen, [=](vec2 p) {
        const vec2 at = (p - corner) / size.y * kSmall * high, begin = (to - vec2(0.5f * size.x / size.y, 0.5f)) * high;
        return vec3(ship * glm::vec4(seat + vec3(begin.x + at.x * std::cos(turn), -begin.y - at.y, -kAway - at.x * std::sin(turn)), 1));
    }};
}

namespace {

constexpr float kSees = 0.6248694f;             // the tangent of 32 degrees: half of what the eyes see from top to bottom while nothing pushes the ship (chase_step)
constexpr float kNarrowMiddle = 370;            // of 1440: a middle screen that is less wide
// What he sees at a pixel while he sits still and looks ahead hangs in the air there, 82 cm before his eyes, and stays there when the ship moves his head.
auto ahead_place(const HudFacts& f, const Pen& pen)
{
    return [m = f.cockpit, eyes = f.seat ? vec3(f.seat->eyes) : vec3(0), size = pen.size](vec2 p) {
        constexpr float kAway = 0.82f;
        const vec2 way = (p - 0.5f * size) / (0.5f * size.y) * kSees;
        return vec3(m * glm::vec4(eyes + kAway * vec3(way.x, -way.y, -1), 1));
    };
}

// Where something lies in the picture that he sees looking straight ahead, pixels. way: from his eyes, in the ship's frame.
vec2 seen_ahead(const Pen& pen, vec3 way) { return 0.5f * pen.size + 0.5f * pen.size.y / kSees * vec2(way.x, -way.y) / std::max(-way.z, 0.05f); }

// One of the large screens as a sheet of pixels: as many as it covers when he looks ahead. Ships have it at different heights, and of some one sees only the upper half then (the Gyrfalcon): `lift` moves everything up until the places
// `low` are in the picture. What does not fit on the glass then floats above it. `aside` does the same to the side (to the right).
struct Sheet {
    Glass glass;
    vec3 eyes;
    float wide = 0, high = 0, lift = 0, aside = 0;
    Sheet(const HudFacts& f, const Pen& pen, Screen screen, std::initializer_list<vec2> low = {}) : glass(screen_glass(*f.seat, screen)), eyes(vec3(f.seat->eyes))
    {
        wide = glm::distance(seen_ahead(pen, glass.at({-1, 0}) - eyes), seen_ahead(pen, glass.at({1, 0}) - eyes)), high = wide * glm::length(glass.up) / glm::length(glass.right);
        rises(pen, low);
    }
    void rises(const Pen& pen, std::initializer_list<vec2> low)
    {
        for (const vec2& p : low) while (lift < high && seen(pen, p).y > pen.size.y - 10 * one(pen)) lift += 2 * one(pen);
    }
    vec3 place(vec2 p) const { return glass.at({2 * (p.x + aside) / wide - 1, 1 - 2 * (p.y - lift) / high}); }
    vec2 seen(const Pen& pen, vec2 p) const { return seen_ahead(pen, place(p) - eyes); }
    Onto onto(const HudFacts& f, Pen& pen) const { return {pen, [s = *this, m = f.cockpit](vec2 p) { return vec3(m * glm::vec4(s.place(p), 1)); }}; }
};

// The box of warning lamps at the left: its corners in the picture ahead.
std::pair<vec2, vec2> lamps_at(const HudFacts& f, const Pen& pen)
{
    const vec3 way = f.seat->warnings * vec3(-1, 1, 1);
    const vec2 m = seen_ahead(pen, way), half = vec2(0.068f, 0.027f) * f.seat->warnings_wide * 0.5f * pen.size.y / kSees / -way.z;
    return {m - half, m + half};
}

// ---------------------------------------------------------------- three arrangements

// Rings in the air above the screens at both sides, the radar over the middle one; on the glass only what is a number.
void ice(const HudFacts& f, Pen& pen, Taken& taken)
{
    const DisplayLook& l = look();
    const float u = one(pen);
    const Letters label = sized(l.type.label, 27);
    const std::pair<vec2, vec2> lamps = lamps_at(f, pen);
    for (const bool own : {true, false}) {
        const Sheet probe(f, pen, own ? Screen::Left : Screen::Right);
        const float edge = 30 * u * probe.wide / (545 * u), outer = own ? edge : probe.wide - edge, y = 28 * u;
        const Sheet s(f, pen, own ? Screen::Left : Screen::Right, {{outer, y + 110 * u}, {(own ? 0.5f : 0.72f) * probe.wide, y + (own ? f.own.outline ? 262.0f : 200.0f : f.theirs.chosen >= 0 ? 238.0f : 196.0f) * u}});
        const float wide = s.wide - 2 * edge, gap = (wide > 380 * u ? 44 : 30) * u, half = (wide - gap) * 0.5f;
        // The ring: over the middle of the upper edge, but not before the lamps.
        const vec2 a = s.seen(pen, {0, 0}), b = s.seen(pen, {s.wide, 0});
        const float r = 0.433f * s.wide, side = own ? 1.0f : -1.0f, lamp = own ? lamps.first.x : pen.size.x - lamps.first.x;
        float x = (a.x + b.x) * 0.5f + side * 18 * u;
        x = own ? std::min(x, lamp - 0.71f * r) : std::max(x, lamp + 0.71f * r);
        const vec2 m = {x, glm::mix(a.y, b.y, (x - a.x) / (b.x - a.x)) - 0.385f * r};
        const int from = pen.list.VtxBuffer.Size;
        {
            const Onto air = ahead(f, pen);
            if (own) ship_in_ring(pen, m, {r, 0.28f * r}, f.choices.empty() ? 1.55f * r : 0, f, f.own_ship, true);          // while he talks the answers hang where his ship would be
            else if (f.dock.on) {}
            else if (f.theirs.outline) ship_in_ring(pen, m, {r, 0.28f * r}, 1.55f * r, f, f.theirs, false);
            else if (const HoloPicture picture = course_picture(f)) thing_in_ring(pen, m, {r, 0.28f * r}, 1.2f * r, picture);
        }
        {
            const Onto glass = s.onto(f, pen);
            if (!own) { f.dock.on ? dock_words(f, pen, {{edge, y - 6 * u}, wide, kAtTheSide}) : f.theirs.outline ? target_words(f, pen, {{edge, y}, wide, kAtTheSide}) : course_words(f, pen, {{edge, y}, wide, kAtTheSide}); }
            else {
                shield_and_hull(pen, {edge, y}, wide, f.shield, shield_ink(f), f.hull, hull_ink(f.hull), f.open, kAtTheSide);
                const Letters small = sized(l.type.label, 27 * kAtTheSide);
                const float column = edge + half + gap, numbers = column + std::max(pen.wide(missiles_called(f.arms), small), pen.wide("Flares", small)) + 20 * u;
                const auto many = [&](float down, const char* name, uint32_t n) { pen.write({column, y + down * u}, small, l.label, name), pen.write({numbers, y + (down - 2) * u}, sized(l.type.number, 38), n ? l.title : l.quiet, std::format("{}", n)); };
                if (f.racks) many(146, missiles_called(f.arms), f.missiles);
                many(f.racks ? 186 : 146, "Flares", f.flares);
                hurt_rows(f, pen, {column, y + 226 * u}, wide - half - gap, 2, 1.08f);
            }
        }
        taken.take_drawn(pen, from);
    }
    // A round one (the Gnat) has no room for three words beside each other: there they stand below each other, and all of it a little higher.
    const bool narrow = Sheet(f, pen, Screen::Middle).wide < kNarrowMiddle * u;
    const Sheet s(f, pen, Screen::Middle, {{20 * u, (narrow ? 306.0f : 226.0f) * u}});
    const float wide = s.wide - 40 * u, top = 26 * u;
    const int from = pen.list.VtxBuffer.Size;
    {
        const Onto glass = s.onto(f, pen);
        speed(f, pen, {20 * u, top}, wide);
        if (f.charges_most > 0) pen.write({20 * u + wide, top + 18 * u}, label, l.label, "Burst", 1), bursts(f, pen, {20 * u + wide, top + 62 * u}, 0.92f);
        power_cells(f, pen, {20 * u, top + (narrow ? 162 : 148) * u}, wide, narrow);
    }
    {
        const Onto air = ahead(f, pen);
        radar(f, pen, s.seen(pen, {0.5f * s.wide, 0}) - vec2(0, 72 * u), vec2(272, 88) * u);
    }
    taken.take_drawn(pen, from);
    const float high = weapons(f, pen, {}, 270 * u, false);
    vec2 at = {std::max(0.5f * pen.size.x - 1210 * u, 56 * u), 660 * u - std::max(high - 372 * u, 0.0f)};
    // The ship moves his head about, and what hangs at the edge of the picture would be out of it for a moment.
    if (!f.looks_around) {
        const glm::vec4 c = pen.view_proj * glm::vec4(ahead_place(f, pen)(at), 1);
        if (c.w > 0) at.x += std::clamp(44 * u - (0.5f + 0.5f * c.x / c.w) * pen.size.x, 0.0f, 260 * u);
    }
    const int list = pen.list.VtxBuffer.Size;
    if (!f.keys) {
        const Onto air = ahead(f, pen);
        pen.air(at - 50 * u, at + vec2(340 * u, std::max(372 * u, high)), 0.9f), weapons(f, pen, at, 270 * u);
    }
    taken.take_drawn(pen, list);
}

// Everything on the glass but two round instruments between the screens and the radar over the middle one. Where there is no gap between the screens (the Sparrow, the Gyrfalcon) the two stand before it, and the rest between them.
constexpr float kDials = 104, kDialsAway = 250;             // of 1440: their radius there, and how far from the middle
float dials_gap(const HudFacts& f, const Pen& pen)
{
    const Sheet left(f, pen, Screen::Left), flat(f, pen, Screen::Middle);
    return flat.seen(pen, {0, 0.5f * flat.high}).x - left.seen(pen, {left.wide, 0.5f * left.high}).x;
}
void ember(const HudFacts& f, Pen& pen, Taken& taken)
{
    const DisplayLook& l = look();
    const float u = one(pen), beside = (kDialsAway + kDials + 4) * u;
    const bool tight = dials_gap(f, pen) < 220 * u;
    for (const bool own : {true, false}) {
        const Sheet probe(f, pen, own ? Screen::Left : Screen::Right);
        const bool close = probe.wide < 480 * u;                    // the round instruments stand before its inner edge
        const float wide = std::max(192 * u, 0.425f * probe.wide), x = own ? probe.wide - (close ? 30 : 12) * u - wide : (close ? 32 : 20) * u, top = 10 * u, k = probe.wide / (545 * u);
        const vec2 lowest = {own ? x : x + wide, top + (own ? 252.0f : f.theirs.chosen >= 0 ? 266.0f : 236.0f) * u}, ring_low = {own ? 20 * u : probe.wide - 20 * u, 168 * u};
        Sheet s(f, pen, own ? Screen::Left : Screen::Right, {lowest, ring_low});
        // Where the screens stand close together (the Gnat) the instruments would stand before the words: these move outwards.
        const float way = own ? -1.0f : 1.0f;
        if (tight) for (const float y : {top, top + 250 * u}) while (std::abs(s.aside) < s.wide && way * (s.seen(pen, {own ? x + wide : x, y}).x - 0.5f * pen.size.x) < beside) s.aside += way * 2 * u;
        s.rises(pen, {lowest, ring_low});
        const float middle = 0.5f * (own ? x : s.wide + x + wide), round_ = std::min(158 * u * k, 0.5f * (own ? x : s.wide - x - wide) - 14 * u);
        const vec2 ring = s.seen(pen, {middle, 96 * u}), r = {round_, 0.355f * round_};
        const int from = pen.list.VtxBuffer.Size;
        {
            const Onto air = ahead(f, pen);
            if (own) ship_in_ring(pen, ring, r, 2.05f * r.x, f, f.own_ship, true);
            else if (f.dock.on) {}
            else if (f.theirs.outline) ship_in_ring(pen, ring, r, 2.05f * r.x, f, f.theirs, false);
            else if (const HoloPicture picture = course_picture(f)) thing_in_ring(pen, ring, r, 1.7f * r.x, picture);
        }
        {
            const Onto glass = s.onto(f, pen);
            if (!own) { f.dock.on ? dock_words(f, pen, {{x, top + 10 * u}, s.wide - 2 * x, kAtTheSide}) : f.theirs.outline ? target_words(f, pen, {{x, top}, wide, kAtTheSide}) : course_words(f, pen, {{x, top + 6 * u}, wide, kAtTheSide}); }
            else {
                shield_and_hull(pen, {x, top}, wide, f.shield, shield_ink(f), f.hull, hull_ink(f.hull), f.open, 1.10f);
                const Letters number = sized(l.type.number, 40);
                const std::string flares = std::format("{}", f.flares);
                const float y = top + 184 * u, right = x + wide - 48 * u - pen.wide(flares, number);
                if (f.racks) pen.emblem({x + 22 * u, y}, 44 * u, "missile", f.missiles ? l.value : l.quiet), pen.write({x + 52 * u, y}, number, f.missiles ? l.value : l.quiet, std::format("{}", f.missiles));
                pen.emblem({right + 18 * u, y}, 42 * u, "flare", f.flares ? l.value : l.quiet), pen.write({x + wide, y}, number, f.flares ? l.value : l.quiet, flares, 1);
                ability(f, pen, {x, top + 234 * u}, 0, 1.08f, wide + 10 * u);
                hurt_rows(f, pen, {20 * u, -74 * u}, s.wide - 40 * u, 2, 1.05f);
            }
        }
        taken.take_drawn(pen, from);
    }
    const vec2 half = 0.5f * pen.size;
    const Sheet flat(f, pen, Screen::Middle);
    const float gap = dials_gap(f, pen);
    const bool close = gap < 220 * u;
    const float r = close ? kDials * u : std::min(132 * u, 0.43f * gap), away = close ? kDialsAway * u : half.x - flat.seen(pen, {0, 0.5f * flat.high}).x + 0.5f * gap, y = std::min(flat.seen(pen, {0, 0.5f * flat.high}).y - 30 * u, pen.size.y - r - 12 * u);
    const bool guns = f.armed > 0 || f.arming, stays = f.fast || f.carried || f.rides > 0 || f.dock.on;         // then nothing is said about a key that does nothing
    const Letters words = sized(l.type.label, 26);
    const int from = pen.list.VtxBuffer.Size;
    {
        const Onto air = ahead(f, pen);
        speed_dial(f, pen, {half.x - away, y}, r), energy_dial(f, pen, {half.x + away, y}, r);
    }
    if (close) {
        const Onto air = ahead(f, pen);
        const float x = half.x - 128 * u, top = y - 66 * u;
        radar(f, pen, {half.x, y - r - 68 * u}, vec2(262, 80) * u);
        pen.air({x - 34 * u, top - 40 * u}, {half.x + 166 * u, std::min(pen.size.y, top + 200 * u)}, 1.3f);
        if (guns) {
            int line = 0;
            for (const auto& [sign, gun] : {std::pair<const char*, const std::string&>{"left button", f.guns_first}, {"right button", f.guns_second}}) {
                // Long names get smaller letters, and then only the first of them.
                std::string name = gun.empty() ? "nothing" : gun;
                const Letters less = sized(l.type.label, pen.wide(name, words) > 224 * u ? 23.0f : 26.0f);
                if (pen.wide(name, less) > 224 * u) name = name.substr(0, name.find(" + ")) + " + 1 more";
                const float line_ = top + 36 * u * static_cast<float>(line++);
                pen.emblem({x + 12 * u, line_}, 36 * u, sign, l.value), pen.write({x + 34 * u, line_}, less, f.set_new > 0 ? l.title : l.text, name);
            }
        } else pen.write({half.x, top}, words, l.text, "Weapons in", 0.5f), stays ? void() : void(pen.sentence({half.x, top + 38 * u}, words, l.text, "F: weapons out", 0.5f));
        power_cells(f, pen, {x + 10 * u, top + 62 * u}, 250 * u, true);
        taken.take_drawn(pen, from);
        return;
    }
    const Sheet s(f, pen, Screen::Middle, {{14 * u, 250 * u}});
    {
        const Onto glass = s.onto(f, pen);
        const float x = 14 * u, to = s.wide - 14 * u, line = 172 * u;
        if (!guns) {
            pen.write({x, line}, words, l.text, "Weapons in");
            if (!stays) pen.sentence({to, line}, words, l.text, "F: weapons out", 1);
        } else {
            const std::string one_ = f.guns_first.empty() ? "nothing" : f.guns_first, two = f.guns_second.empty() ? "nothing" : f.guns_second;
            const ImU32 c = f.set_new > 0 ? l.title : l.text;
            pen.write({x, line}, words, c, "Group");
            const float begins = pen.quantity({x + pen.wide("Group", words) + 8 * u, line - 2 * u}, sized(l.type.number, 33), l.value, std::format("{}", f.set + 1), "", words, c) + 20 * u;
            const float gun = 34 * u, all = 2 * gun + pen.wide(one_, words) + pen.wide(two, words) + 20 * u;
            if (begins + all < to) {
                pen.emblem({begins + 13 * u, line}, 36 * u, "left button", l.value), pen.write({begins + gun, line}, words, c, one_);
                const float second = to - pen.wide(two, words) - gun;
                pen.emblem({second + 13 * u, line}, 36 * u, "right button", l.value), pen.write({second + gun, line}, words, c, two);
            } else {
                const Letters less = sized(l.type.label, 24);
                pen.emblem({begins + 13 * u, line - 15 * u}, 28 * u, "left button", l.value), pen.write({begins + gun, line - 15 * u}, less, c, one_);
                pen.emblem({begins + 13 * u, line + 14 * u}, 28 * u, "right button", l.value), pen.write({begins + gun, line + 14 * u}, less, c, two);
            }
        }
        pen.hair({x, line + 32 * u}, to, true);
        pen.write({x, line + 58 * u}, words, l.text, "Power"), power_cells(f, pen, {x + 96 * u, line + 38 * u}, to - x - 96 * u, false);
    }
    {
        const Onto air = ahead(f, pen);
        radar(f, pen, s.seen(pen, {0.5f * s.wide, 0}) + vec2(0, 40 * u), vec2(262, 96) * u);
    }
    taken.take_drawn(pen, from);
}

// Along the rim: what each button of the mouse fires, and beside it what he throws. From the middle outwards, as on the mouse.
// upper: where the middle screen begins; close: the screens stand so close together that there is less room for it.
void along_the_rim(const HudFacts& f, Pen& pen, float upper, bool close)
{
    const std::pair<vec2, vec2> lamps = lamps_at(f, pen);
    const float u = one(pen), mid = 0.5f * pen.size.x;
    const DisplayLook& l = look();
    const bool guns = f.armed > 0 || f.arming, stays = f.fast || f.carried || f.rides > 0 || f.dock.on;
    const float begins = (close ? 88 : 116) * u, gap = (close ? 22 : 34) * u, reach = 400 * u;
    const float y = !close ? std::max(upper - 112 * u, lamps.second.y - 2 * u) : lamps.second.x > mid - reach ? lamps.second.y + 18 * u : upper - 43 * u;
    const Letters words = sized(l.type.label, 28);
    if (!stays) ability(f, pen, {mid, close ? y - 54 * u : y + 52 * u}, 0.5f);
    for (const float side : {-1.0f, 1.0f}) {
        const float align = side < 0 ? 1.0f : 0.0f;
        float x = mid + side * begins;
        const auto says = [&](const std::string& text, float down, ImU32 c) {
            // A long name takes two lines; one that is longer than that is told by its beginning.
            const float room = (close ? 180 : 210) * u;
            const Letters type = pen.wide(text, words) > room ? sized(l.type.label, 26) : words;
            std::vector<std::string> lines = pen.wide(text, words) > room ? pen.lines(text, type, room) : std::vector<std::string>{text};
            if (lines.size() > 2) lines = {text.substr(0, text.find(" + ")), "+ 1 more"};
            float w = 0, at = y + down * u - 15 * u * static_cast<float>(lines.size() - 1);
            for (const std::string& line : lines) pen.open({x, at}, type, c, line, align), at += 30 * u, w = std::max(w, pen.wide(line, type));
            x += side * (w + gap);
        };
        if (guns) {
            const std::string& gun = side < 0 ? f.guns_first : f.guns_second;
            pen.emblem({x, y}, 38 * u, side < 0 ? "left button" : "right button", l.lit), x += side * 24 * u;
            says(gun.empty() ? "nothing" : gun, 2, f.set_new > 0 ? l.lit : l.title);
            if (side > 0 && !f.racks) continue;
            const uint32_t n = side < 0 ? f.flares : f.missiles;
            std::string what = side < 0 ? "flares" : missiles_called(f.arms);
            what[0] = static_cast<char>(what[0] | 32);
            if (n == 1) what.resize(what.size() - (what.ends_with("oes") ? 2 : 1));
            says(std::format("{} {}", n, what), close ? 2.0f : 20.0f, n ? l.title : l.label);
        } else if (side > 0) says(std::format("fuel {:.0f} %", 100 * f.fuel), 0, f.fuel < 0.2f ? l.danger : l.text);
        else if (!stays) pen.sentence({x, y}, words, l.text, "F: weapons out", 1);
    }
    if (guns && f.set_new > 0) pen.open({mid, y - (close ? 98 : 52) * u}, words, l.title, std::format("group {}", f.set + 1), 0.5f);
}

// Nothing floats but his weapons along the rim of the dashboard, and two arcs beside the sight (hud.cpp draws those).
void signal(const HudFacts& f, Pen& pen, Taken& taken)
{
    const DisplayLook& l = look();
    const float u = one(pen);
    for (const bool own : {true, false}) {
        const Sheet probe(f, pen, own ? Screen::Left : Screen::Right);
        const float wide = kSignalNumbers * u, x = own ? probe.wide - 8 * u - wide : 20 * u, top = 6 * u;
        const Sheet s(f, pen, own ? Screen::Left : Screen::Right, {{own ? x : x + wide, top + 236 * u}, {own ? 20 * u : probe.wide - 20 * u, 168 * u}});
        const float middle = 0.5f * (own ? x : s.wide + x + wide), round_ = std::min(146 * u, 0.5f * (own ? x : s.wide - x - wide) - 8 * u);
        const vec2 ring = s.seen(pen, {middle, 92 * u}), r = {round_, 0.42f * round_};
        const int from = pen.list.VtxBuffer.Size;
        {
            const Onto air = ahead(f, pen);
            if (own) ship_in_ring(pen, ring, r, 2.15f * r.x, f, f.own_ship, true);
            else if (f.dock.on) {}
            else if (f.theirs.outline) ship_in_ring(pen, ring, r, 2.15f * r.x, f, f.theirs, false);
            else if (const HoloPicture picture = course_picture(f)) thing_in_ring(pen, ring, r, 1.7f * r.x, picture);
        }
        {
            const Onto glass = s.onto(f, pen);
            if (!own) { f.dock.on ? dock_words(f, pen, {{x, top + 12 * u}, s.wide - 2 * x, kAtTheSide}) : f.theirs.outline ? target_words(f, pen, {{x, top + 6 * u}, wide, kAtTheSide}) : course_words(f, pen, {{x, top + 10 * u}, wide, kAtTheSide}); }
            else {
                shield_and_hull(pen, {x, top}, wide, f.shield, f.open || f.shield < 0.25f ? l.danger : l.own, f.hull, f.hull < 0.34f ? l.danger : l.title, f.open, 1.10f);
                power_cells(f, pen, {x, top + 118 * u}, wide, true);
                hurt_rows(f, pen, {20 * u, -74 * u}, s.wide - 40 * u, 2, 1.05f);
            }
        }
        taken.take_drawn(pen, from);
    }
    const bool narrow = Sheet(f, pen, Screen::Middle).wide < kNarrowMiddle * u;          // then what follows the number of his speed stands below it
    const Sheet s(f, pen, Screen::Middle, {{22 * u, (narrow ? 290.0f : 246.0f) * u}});
    const vec2 middle = s.seen(pen, {0.5f * s.wide, 0});
    const int from = pen.list.VtxBuffer.Size;
    {
        const Onto glass = s.onto(f, pen);
        speed(f, pen, {22 * u, 150 * u}, s.wide - 44 * u);
        if (f.charges_most > 0) bursts(f, pen, {s.wide - 22 * u, 176 * u}), pen.write({s.wide - 22 * u, 213 * u}, sized(l.type.label, 27), l.text, "burst", 1);
    }
    {
        const Onto air = ahead(f, pen);
        radar(f, pen, middle + vec2(0, 78 * u), vec2(212, 70) * u);
    }
    const Sheet left(f, pen, Screen::Left);
    {
        const Onto air = ahead(f, pen);
        along_the_rim(f, pen, middle.y + s.lift, s.seen(pen, {0, 0}).x - left.seen(pen, {left.wide, 0}).x < 220 * u);
    }
    taken.take_drawn(pen, from);
}

// ---------------------------------------------------------------- at his sides, and the lamps

// A small screen at his elbow is far too small to be read: what it says stands over it in the air, large, once he looks there.
void side_panes(const HudFacts& f, Pen& pen, Taken& taken)
{
    if (!f.looks_around) return;
    const DisplayLook& l = look();
    const float u = one(pen), wide = 560 * u, high = 470 * u, pad = 34 * u;
    for (const Screen screen : {Screen::SideLeft, Screen::SideRight}) {
        const Glass g = screen_glass(*f.seat, screen);
        const vec3 eyes = vec3(f.seat->eyes), way = g.middle - eyes, n = glm::normalize(-way), right = glm::normalize(glm::cross(vec3(0, 1, 0), n)), up = glm::cross(n, right);
        const float metre = 0.5f * pen.size.y / kSees / glm::length(way);             // pixels for a metre there
        const int from = pen.list.VtxBuffer.Size;
        {
            const Onto onto(pen, [=, m = f.cockpit](vec2 p) { return vec3(m * glm::vec4(g.middle + (p.x - 0.5f * wide) / metre * right - (p.y - 0.72f * high) / metre * up, 1)); });
            pen.air({-20 * u, -20 * u}, {wide + 20 * u, high + 20 * u}, 1.35f), pen.air({-20 * u, -20 * u}, {wide + 20 * u, high + 20 * u}, 1);
            float y = pen.group({pad, 40 * u}, wide - pad, screen == Screen::SideLeft ? "Ship" : "Jobs") + 26 * u;
            if (screen == Screen::SideLeft) {
                const std::pair<const char*, std::string> kRows[] = {{"Credits", f.purse.substr(0, f.purse.find(' '))}, {"Hold", f.hold}, {"Fuel", std::format("{:.0f} %", 100 * f.fuel)}, {"Air", f.air >= 0 ? std::format("{:.0f} s", f.air) : "all is well"}};
                for (const auto& [name, value] : kRows) {
                    const bool bad = name[0] == 'A' ? f.air >= 0 : name[0] == 'F' && f.fuel < 0.2f;
                    pen.write({pad, y}, l.type.sentence, l.label, name), pen.write({0.56f * wide, y}, sized(l.type.number, 36), bad ? l.danger : l.value, value, 1), y += 50 * u;
                }
                hud_body(f.own_ship, pen, {0.63f * wide, 90 * u}, {wide - pad, 300 * u});
                hurt_rows(f, pen, {pad, y + 8 * u}, wide - 2 * pad, 4);
            } else {
                if (f.jobs.empty()) pen.write({pad, y}, l.type.sentence, l.label, "You have promised nothing to anybody.");
                size_t left = f.jobs.size();
                for (const auto& [name, note] : f.jobs) {
                    if (y > high - 120 * u && left > 1) { pen.write({pad, y}, l.type.label, l.label, std::format("and {} more", left)); break; }
                    const bool done = note.starts_with("DONE");
                    pen.write({pad, y}, l.type.sentence, l.title, name), y += 36 * u, --left;
                    y = pen.paragraph({pad, y}, sized(l.type.label, 26), done ? l.goal : l.text, done ? "Done, " + note.substr(note.find_first_not_of(' ', 4)) : note, wide - 2 * pad, 1.25f) + 20 * u;
                }
            }
        }
        taken.take_drawn(pen, from);
    }
}

// The lamps on the hood: names and places as in tools/space/cockpit.py. They burn only while there is something to tell.
void warnings(const HudFacts& f, Pen& outer)
{
    const DisplayLook& l = look();
    const bool blinks = std::fmod(f.since_begin, 0.7f) < 0.42f, bad = f.hull < 0.34f || f.air >= 0;
    const struct { const char* name; bool on, red; } kLamps[2][4] = {{{"HULL", f.hull < 0.5f, true}, {"SHIELD", f.shield < 0.25f, false}, {"HEAT", f.heat > 0.8f || f.overheated, false}, {"MASTER CAUTION", bad && blinks, true}},
                                                                     {{"MISSILE", f.missile_comes && blinks, true}, {"MASS LOCK", f.clear_in > 0, false}, {"FUEL LOW", f.fuel < 0.2f, false}, {"O2 LOW", f.air >= 0 && blinks, true}}};
    for (int side = 0; side < 2; ++side) {
        const vec3 from = f.seat->warnings * vec3(side == 0 ? -1 : 1, 1, 1), at = vec3(f.seat->eyes) + from, n = glm::normalize(-from), right = glm::normalize(glm::cross(vec3(0, 1, 0), n)), up = glm::cross(n, right);
        const float big = f.seat->warnings_wide, dot = 0.5f * outer.size.y / kSees / 0.9f;             // pixels for a metre there
        for (int i = 0; i < 4; ++i) {
            const auto& lamp = kLamps[side][i];
            if (!lamp.on) continue;
            const vec3 middle = at + big * (i % 2 == 0 ? -0.031f : 0.031f) * right + big * (i < 2 ? 0.0095f : -0.0095f) * up + 0.0036f * n;
            const vec2 size = big * vec2(0.0575f, 0.0160f) * dot;
            const Onto lies(outer, [=, m = f.cockpit](vec2 p) { return vec3(m * glm::vec4(middle + (p.x - size.x / 2) / dot * right - (p.y - size.y / 2) / dot * up, 1)); });
            outer.list.AddRectFilled({0, 0}, outer.at(size), lamp.red ? l.danger : l.kind == LookKind::Signal ? l.title : l.goal, 2);
            Letters type = {UiFace::ArchivoBroadBold, px(17)};
            type.high *= std::min(1.0f, 0.90f * size.x / outer.wide(lamp.name, type));
            outer.write(size * 0.5f, type, IM_COL32(20, 8, 4, 255), lamp.name, 0.5f);
        }
    }
}

}   // namespace

Onto ahead(const HudFacts& f, Pen& pen) { return {pen, ahead_place(f, pen)}; }

float hood_at(const HudFacts& f, const Pen& pen) { return f.seat ? lamps_at(f, pen).first.y : pen.size.y; }

void hud_cockpit(const HudFacts& f, Pen& pen, Taken& taken)
{
    if (!f.seat) return;
    warnings(f, pen);
    look().kind == LookKind::Ice ? ice(f, pen, taken) : look().kind == LookKind::Ember ? ember(f, pen, taken) : signal(f, pen, taken);
    side_panes(f, pen, taken);
}
