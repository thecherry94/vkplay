#include "scenes/space/hud_parts.h"

#include "scenes/space/holo.h"
#include "scenes/space/ship_outline.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <format>

using glm::vec2;
using glm::vec3;

namespace {

bool ice() { return look().kind == LookKind::Ice; }
bool ember() { return look().kind == LookKind::Ember; }
bool signal() { return look().kind == LookKind::Signal; }
ImU32 dark(float share) { return faded(look().ground | IM_COL32_A_MASK, share); }
std::string percent(float share) { return std::format("{:.0f}", 100 * std::clamp(share, 0.0f, 9.99f)); }
std::string capital_first(std::string words) { if (!words.empty() && words[0] >= 'a' && words[0] <= 'z') words[0] = static_cast<char>(words[0] - 32); return words; }
// "212" and "m/s", "235" and "million km".
std::pair<std::string, std::string> apart(const std::string& words)
{
    const size_t space = words.find(' ');
    return space == std::string::npos ? std::pair(words, std::string()) : std::pair(words.substr(0, space), words.substr(space + 1));
}
void box(Pen& pen, vec2 a, vec2 b, ImU32 c) { pen.list.AddRectFilled(pen.at(a), pen.at(b), c); }
void frame(Pen& pen, vec2 a, vec2 b, ImU32 c, float thick) { pen.list.AddRect(pen.at(a), pen.at(b), c, 0, 0, std::max(1.0f, thick * one(pen))); }

}   // namespace

// ---------------------------------------------------------------- what is free

void Taken::take_drawn(const Pen& pen, int from)
{
    vec2 a = vec2(1e9f), b = vec2(-1e9f);
    for (int i = from; i < pen.list.VtxBuffer.Size; ++i) {
        const vec2 p = {pen.list.VtxBuffer[i].pos.x, pen.list.VtxBuffer[i].pos.y};
        a = glm::min(a, p), b = glm::max(b, p);
    }
    if (a.x < b.x) take(a, b);
}
bool Taken::is_free(vec2 a, vec2 b) const
{
    return std::ranges::none_of(all, [&](const auto& t) { return a.x < t.second.x && b.x > t.first.x && a.y < t.second.y && b.y > t.first.y; });
}

// ---------------------------------------------------------------- signs

ImU32 sign_ink(ThingSign sign)
{
    const DisplayLook& l = look();
    switch (sign) {
    case ThingSign::Enemy: return l.danger;
    case ThingSign::Target: return ice() ? l.title : l.danger;
    case ThingSign::Friend: case ThingSign::Station: return l.friends;
    case ThingSign::Goal: case ThingSign::Task: return l.goal;
    default: return l.label;
    }
}

// book-begin: signs
// Enemies have corners, friends are round and full, the goal is hollow, what he has to do has six sides, a station four.
void thing_sign(Pen& pen, vec2 m, float r, ThingSign sign)
{
    const ImU32 c = sign_ink(sign);
    const float thick = std::max(1.0f, 2.8f * one(pen));
    const auto shape = [&](int corners, float turned, bool full) {
        for (int i = 0; i < corners; ++i) { const float a = 6.2831853f * (static_cast<float>(i) / static_cast<float>(corners) + turned); pen.list.PathLineTo(pen.at(m + r * vec2(std::sin(a), -std::cos(a)))); }
        if (full) return pen.list.PathFillConvex(c);
        const ImVector<ImVec2> points = pen.list._Path;
        pen.list.PathFillConvex(dark(0.7f)), pen.list.AddPolyline(points.Data, points.Size, c, ImDrawFlags_Closed, thick);
    };
    switch (sign) {
    case ThingSign::Enemy: ice() ? shape(4, 0, true) : shape(3, 0, false); break;
    case ThingSign::Target: shape(ice() ? 4 : 3, 0, true); break;
    case ThingSign::Friend: pen.list.AddCircleFilled(pen.at(m), 0.75f * r, c); break;
    case ThingSign::Goal:
        if (ice()) { shape(4, 0, false); break; }
        pen.list.AddCircleFilled(pen.at(m), r, dark(0.7f)), pen.list.AddCircle(pen.at(m), r, c, 0, thick);
        if (ember()) pen.list.AddCircleFilled(pen.at(m), 0.32f * r, c);
        break;
    case ThingSign::Task: shape(6, 0, false), pen.list.AddCircleFilled(pen.at(m), 0.26f * r, c); break;
    case ThingSign::Station: shape(4, 0.125f, false); break;
    case ThingSign::Nobody: pen.list.AddCircleFilled(pen.at(m), 0.45f * r, c); break;
    }
}
// book-end: signs

// ---------------------------------------------------------------- what there is to say

ImU32 shield_ink(const HudFacts& f) { return f.open || f.shield < 0.25f ? look().danger : look().own; }
ImU32 hull_ink(float hull) { return hull < 0.34f ? look().danger : look().lit; }

Doing doing(const HudFacts& f)
{
    if (f.ability_on) return {f.ability};
    if (f.coughs) return {"Engine coughs", true};
    if (f.drifting) return {"Drifting"};
    if (f.rides > 0) return {"In the lane"};
    if (f.carried) return {"Highway"};
    if (f.fast) return {f.cruise ? "Cruise" : f.charged > 0 ? std::format("Charged {:.0f} s", std::ceil(f.charged)) : "Full drive"};
    if (f.bursting) return {"Burst"};
    if (f.boosting) return {"Boost"};
    if (f.drive_out > 0) return {std::format("Drive out {:.0f} s", std::ceil(f.drive_out)), true};
    return {};
}

static std::vector<std::string> hurt_parts(const HudFacts::Body& b)
{
    std::vector<size_t> hurt;
    for (size_t i = 0; i < b.parts.size(); ++i) if (b.parts[i].whole < 0.98f) hurt.push_back(i);
    std::ranges::stable_sort(hurt, {}, [&](size_t i) { return b.parts[i].whole; });
    std::vector<std::string> out;
    for (const size_t i : hurt) {
        const HudFacts::Body::Part& p = b.parts[i];
        out.push_back(capital_first(p.name) + (p.whole <= 0 ? b.mending == static_cast<int>(i) ? std::format(" out, repair {:.0f} s", std::ceil(b.mended_in)) : " out" : std::format(" {:.0f} %", 100 * p.whole)));
    }
    return out;
}

void hurt_rows(const HudFacts& f, Pen& pen, vec2 from, float wide, size_t most, float letters)
{
    const std::vector<std::string> words = hurt_parts(f.own);
    const Letters type = sized(look().type.label, 27 * letters);
    size_t lines = 0;
    for (size_t i = 0; i < words.size(); ++i) {
        std::vector<std::string> broken = pen.lines(words[i], type, wide);
        if (const size_t comma = words[i].find(", "); broken.size() > 1 && comma != std::string::npos) broken = {words[i].substr(0, comma + 1), words[i].substr(comma + 2)};
        if (lines + broken.size() > most) return;
        // Whatever finds no room any more is counted, on the last line that there is.
        const bool last = lines + broken.size() == most && i + 1 < words.size();
        for (size_t k = 0; k < broken.size(); ++k, ++lines, from.y += 31 * letters * one(pen)) {
            std::string more = last && k + 1 == broken.size() ? std::format(", {} more", words.size() - i - 1) : "";
            if (!more.empty() && pen.wide(broken[k] + more, type) > wide) more.clear();
            pen.open(from, type, words[i].find(" out") != std::string::npos ? look().danger : look().goal, broken[k] + more);
        }
    }
}

const char* missiles_called(const Arms& arms) { return arms.missile == Arms::Swarm ? "Swarms" : arms.missile == Arms::Torpedo ? "Torpedoes" : "Missiles"; }

// ---------------------------------------------------------------- ships of light

// book-begin: in-ring
void ship_in_ring(Pen& pen, vec2 m, vec2 r, float large, const HudFacts& f, const HudFacts::Body& b, bool own)
{
    const DisplayLook& l = look();
    const ImU32 ink = ember() ? own ? l.lit : l.danger : l.lit, ring = own ? shield_ink(f) : signal() ? l.danger : ember() ? l.own : l.lit;
    const float share = own ? f.open ? 0 : f.shield : b.shield;
    pen.list.AddEllipseFilled(pen.at(m), {1.12f * r.x, 1.35f * r.y}, dark(0.30f));
    const auto thin = [&](bool behind) {                            // two lines beside it
        if (!ice()) return;
        for (const float k : {0.84f, 1.14f}) {
            for (int i = 0; i <= 24; ++i) { const float a = 3.1415927f * (static_cast<float>(i) / 24 + (behind ? -0.5f : 0.5f)); pen.list.PathLineTo(pen.at(m + k * r * vec2(std::sin(a), -std::cos(a)))); }
            pen.list.PathStroke(faded(l.lit, k > 1 ? 0.45f : 0.3f), 0, std::max(1.0f, 1.5f * one(pen)));
        }
    };
    thin(true), pen.ring(m, r, share, ring, 1);
    HoloPicture picture;
    if (f.holo && large > 0) {
        // His own ship stands there for good, seen from behind and from above, as the seat looks at it; the target turns as he sees it turn.
        const float above = own ? 34.0f : 16.0f, aside = own && !ice() ? -24.0f : 0.0f;
        const glm::mat3 tilts = glm::mat3(glm::rotate(glm::mat4(1), glm::radians(above), vec3(1, 0, 0)));
        picture = f.holo->ship(b.kind, own ? 0 : 1, own ? tilts * glm::mat3(glm::rotate(glm::mat4(1), glm::radians(aside), vec3(0, 1, 0))) : tilts * glm::mat3(f.view) * b.turned);
    }
    if (picture) pen.holo(picture, m - vec2(0, 0.14f * large * (ice() ? 0.55f : 0.35f)), large, ink);
    else if (b.outline && large > 0) {                              // its shape lies in the ring
        const vec2 half = 0.5f * (b.outline->high - b.outline->low), middle = 0.5f * (b.outline->high + b.outline->low);
        const float k = 0.74f / std::max({half.x, half.y, 1e-3f});
        for (const glm::vec4& line : b.outline->lines) pen.line(m + k * r * (vec2(line.x, line.y) - middle), m + k * r * (vec2(line.z, line.w) - middle), ink, 1.2f);
    }
    pen.ring(m, r, share, ring, -1), thin(false);
}
// book-end: in-ring
void thing_in_ring(Pen& pen, vec2 m, vec2 r, float large, const HoloPicture& picture)
{
    const DisplayLook& l = look();
    pen.list.AddEllipseFilled(pen.at(m), {1.12f * r.x, 1.35f * r.y}, dark(0.30f));
    pen.list.AddEllipse(pen.at(m), {r.x, r.y}, faded(l.lit, 0.35f), 0, 0, std::max(1.0f, 2 * one(pen)));
    pen.holo(picture, m - vec2(0, 0.06f * large), large, l.lit);
}

// book-begin: body
// A ship from above: its outline, and each of its parts as a round that is as full as it is whole. from, to: what it fills.
void hud_body(const HudFacts::Body& b, Pen& pen, vec2 from, vec2 to)
{
    if (!b.outline) return;
    const DisplayLook& l = look();
    const vec2 room = to - from, size = b.outline->high - b.outline->low, middle = (from + to) * 0.5f, centre = (b.outline->low + b.outline->high) * 0.5f;
    const float scale = std::min(room.x / std::max(size.x, 1e-3f), room.y / std::max(size.y, 1e-3f));
    const auto at = [&](vec2 p) { return middle + (p - centre) * scale; };
    for (const glm::vec4& line : b.outline->lines) pen.line(at({line.x, line.y}), at({line.z, line.w}), faded(l.lit, 0.75f), 1.1f);
    for (size_t i = 0; i < b.parts.size(); ++i) {
        const HudFacts::Body::Part& p = b.parts[i];
        const float r = std::max(p.radius * scale, 8 * one(pen));
        const ImU32 c = p.whole < 0.5f ? l.danger : p.whole < 0.98f ? l.goal : l.own;
        const vec2 m = at(p.at);
        pen.list.AddCircleFilled(pen.at(m), r, dark(0.6f));
        if (p.whole > 0) pen.list.AddCircleFilled(pen.at(m), r * std::sqrt(p.whole), faded(c, 0.45f));
        else for (const float s : {-1.0f, 1.0f}) pen.line(m + r * vec2(-0.75f, -0.75f * s), m + r * vec2(0.75f, 0.75f * s), c, 1.8f);       // out: crossed
        pen.ring(m, r, c, 1.2f);
        if (b.chosen == static_cast<int>(i)) pen.corners(m, r * 1.7f, l.title, 1.8f);
    }
}
// book-end: body

// ---------------------------------------------------------------- the radar

// book-begin: radar
// Near things get most of the room: the first ring is at 500 metres, the second at two kilometres and a half, the rim at twelve.
void radar(const HudFacts& f, Pen& pen, vec2 m, vec2 r)
{
    const DisplayLook& l = look();
    const float u = one(pen), lies = ice() ? 0.2f : 0.0f;                  // in Ice what is ahead is a little smaller
    const auto out = [](float metres) { return std::min(std::log2(1 + metres / 150) / std::log2(1 + 12000.0f / 150), 1.0f); };
    const auto seen = [&](float x, float ahead_, float up = 0) { const float d = 1 + lies * ahead_; return vec2(m.x + r.x * x / d, m.y - r.y * ahead_ / d - up / d); };
    const auto on = [&](float a, float k) { return seen(k * std::sin(a), k * std::cos(a)); };
    const auto round = [&](float k) { for (int i = 0; i < 64; ++i) pen.list.PathLineTo(pen.at(on(6.2831853f * static_cast<float>(i) / 64, k))); };
    const auto ring = [&](float k, ImU32 c, float thick) { round(k), pen.list.PathStroke(c, ImDrawFlags_Closed, std::max(1.0f, thick * u)); };
    if (!signal()) pen.list.AddEllipseFilled(pen.at(m), {1.10f * r.x, 1.16f * r.y}, dark(0.35f));
    round(1), pen.list.PathFillConvex(dark(signal() ? 0.45f : 0.62f));
    // So much of it one sees through the windscreen.
    constexpr float kHalf = 0.78f;
    pen.list.PathLineTo(pen.at(seen(0, 0)));
    for (int i = 0; i <= 16; ++i) pen.list.PathLineTo(pen.at(on(glm::mix(-kHalf, kHalf, static_cast<float>(i) / 16), 1)));
    pen.list.PathFillConvex(faded(l.lit, ice() ? 0.13f : 0.08f));
    if (!ice()) for (const float s : {-1.0f, 1.0f}) pen.line(seen(0, 0), on(s * kHalf, 1), faded(l.lit, 0.38f), 0.8f);
    ring(1, ice() ? l.lit : faded(l.lit, 0.9f), 3), ring(out(2500), faded(l.lit, 0.40f), 2), ring(out(500), faded(l.lit, 0.40f), 2);
    if (ice()) ring(1.07f, faded(l.lit, 0.3f), 1.5f), pen.line(seen(0, -1), seen(0, 1), faded(l.lit, 0.3f)), pen.line(seen(-1, 0), seen(1, 0), faded(l.lit, 0.3f));
    for (int i = 0; i < 72 && ember(); ++i) { const float a = 6.2831853f * static_cast<float>(i) / 72; pen.line(on(a, 1), on(a, i % 6 ? 1.05f : 1.10f), i % 6 ? faded(l.label, 0.8f) : l.lit, i % 6 ? 1.0f : 1.5f); }
    for (int i = 0; i < 12 && signal(); ++i) { const float a = 6.2831853f * static_cast<float>(i) / 12; pen.line(on(a, 1), on(a, i % 3 ? 0.93f : 0.84f), faded(l.lit, 0.75f), 1); }
    const vec2 own = seen(0, 0);
    const ImVec2 arrow[] = {pen.at(own + u * vec2(0, -13)), pen.at(own + u * vec2(11, 9)), pen.at(own + u * vec2(0, 3)), pen.at(own + u * vec2(-11, 9))};
    pen.list.AddConcavePolyFilled(arrow, 4, l.title);

    const glm::mat3 into = glm::transpose(glm::mat3(f.cockpit));
    const vec3 here = vec3(f.cockpit[3]);
    const auto blip = [&](vec3 way, float metres, ThingSign sign, float size, bool chosen) {
        const vec3 d = into * way, n = d / std::max(glm::length(d), 1e-6f);
        const float k = out(metres), up = std::clamp(n.y * k * 110, -52.0f, 52.0f) * u;
        const ImU32 c = sign_ink(sign);
        const vec2 foot = seen(n.x * k, -n.z * k), top = seen(n.x * k, -n.z * k, up);
        if (std::abs(up) > 3 * u) pen.line(foot, top, faded(c, 0.8f), 1.3f), pen.list.AddEllipseFilled(pen.at(foot), {5 * u, 2.2f * u}, faded(c, 0.7f));
        thing_sign(pen, top, size * u, sign);
        if (chosen) pen.corners(top, 19 * u, c, 1.5f);
    };
    for (const vec3& p : f.passers) if (const float metres = glm::distance(p, here); metres < 12000) blip(p - here, metres, ThingSign::Nobody, 6, false);
    for (const HudFacts::Neighbour& n : f.neighbours) blip(n.place - here, static_cast<float>(n.metres), n.wanted ? ThingSign::Task : n.patrol ? ThingSign::Friend : ThingSign::Station, n.wanted ? 10.0f : n.patrol ? 7.0f : 8.0f, false);
    if (f.station.on) blip(f.station.place - here, static_cast<float>(f.station.metres), ThingSign::Station, 11, f.station.chosen);
    for (const HudFacts::Task& t : f.tasks) blip(t.place - here, static_cast<float>(t.metres), ThingSign::Task, 10, false);
    for (const HudFacts::Break& b : f.breaks) blip(b.place - here, static_cast<float>(b.metres), ThingSign::Task, 10, false);
    for (const HudFacts::Goal& g : f.goals) if (g.chosen) blip(g.towards, 1e9f, ThingSign::Goal, 10, false);
    for (const HudFacts::Other& o : f.others) blip(o.place - here, o.metres, o.ours ? ThingSign::Friend : !o.name.empty() ? ThingSign::Nobody : o.target ? ThingSign::Target : ThingSign::Enemy, (o.heavy ? 13.0f : 10.0f) + (o.target ? 1.0f : 0.0f), o.target && !ice());
}
// book-end: radar

// ---------------------------------------------------------------- speed, energy, bursts, power

// What he flies at, and of what: "212" "m/s", "of 350 m/s".
static std::pair<std::string, std::string> speed_words(const HudFacts& f)
{
    const auto [much, unit] = apart(how_fast(f.speed));
    const float most = f.limit > 0 ? f.limit : f.fast || f.carried || f.rides > 0 ? 0 : f.speed_most;
    return {much, most > 0 ? std::format("of {:.0f} {}", most < 1000 ? most : std::round(most / 50) * 50, unit) : unit};
}
static float speed_share(const HudFacts& f)
{
    const float most = f.limit > 0 ? f.limit : f.speed_most;
    return f.fast && f.limit <= 0 ? f.throttle : most > 0 ? f.speed / most : f.throttle;
}

void speed(const HudFacts& f, Pen& pen, vec2 from, float wide)
{
    const DisplayLook& l = look();
    const float u = one(pen), share = std::clamp(speed_share(f), 0.0f, 1.0f), y = from.y + (ice() ? 52 : 42) * u;
    const auto [much, of] = speed_words(f);
    const bool under = wide < 300 * u;                              // no room beside the number
    const Letters large = sized(l.type.huge, wide < 460 * u ? 78.0f : 92.0f), small = sized(l.type.label, 27);
    pen.write({from.x - 4 * u, y}, large, l.title, much);
    // As wide as if every figure were the widest: it changes all the time, and what stands beside it shall not dance.
    const float x = under ? from.x : from.x + pen.figures_wide(much, large) + 4 * u;
    // What he does just now stands above that. Where there is no room beside the number it stands in its place: over the number there is the edge of the radar.
    const Doing now = doing(f);
    if (!under || now.words.empty()) pen.write({x, y + (under ? 56 : 21) * u}, small, ice() ? l.label : l.text, of);
    if (!now.words.empty()) pen.write({x, y + (under ? 56 : -17) * u}, small, now.bad ? l.danger : l.goal, now.words);
    const vec2 bar = {from.x, from.y + (ice() ? 108 : 92) * u + (!under ? 0 : ice() ? 34 * u : 38 * u)};
    if (ice()) {
        pen.meter(bar, wide, share, l.own);
        for (int i = 0; i <= 7; ++i) box(pen, bar + vec2(wide * static_cast<float>(i) / 7 - (i == 7 ? 2 * u : 0), 13 * u), bar + vec2(wide * static_cast<float>(i) / 7 + (i == 7 ? 0 : 2 * u), (i % 7 ? 20 : 25) * u), faded(l.lit, 0.55f));
    } else {
        box(pen, bar, bar + vec2(wide, 2 * u), faded(l.lit, 0.3f)), box(pen, bar - vec2(0, u), bar + vec2(wide * share, 3 * u), l.lit);
    }
    // What his hand asks for: the ship is on its way there.
    const float ask = bar.x + wide * std::clamp(f.throttle, 0.0f, 1.0f);
    pen.list.AddTriangleFilled({ask - 7 * u, bar.y - 13 * u}, {ask + 7 * u, bar.y - 13 * u}, {ask, bar.y - 3 * u}, l.title);
}

static void dial_ground(Pen& pen, vec2 m, float r)
{
    if (pen_words) pen_words->push_back({kPenDial, {m + vec2(-r, -r), m + vec2(r, -r), m + vec2(r, r), m + vec2(-r, r)}, 2 * r});
    pen.list.AddCircleFilled(pen.at(m + vec2(0, 0.06f * r)), 1.12f * r, dark(0.45f)), pen.list.AddCircleFilled(pen.at(m), r, dark(0.92f));
    pen.list.AddCircle(pen.at(m), r, faded(look().label, 0.55f), 0, std::max(1.0f, 3 * one(pen)));
}
void speed_dial(const HudFacts& f, Pen& pen, vec2 m, float r)
{
    const DisplayLook& l = look();
    const float u = one(pen), k = r / (132 * u), small = std::max(23.0f, 26 * k);
    const auto [much, of] = speed_words(f);
    dial_ground(pen, m, r), pen.dial(m, 0.79f * r, speed_share(f), l.lit, 0, 1.1f);
    const float a = (-0.375f + 0.75f * std::clamp(f.throttle, 0.0f, 1.0f)) * 6.2831853f;          // what his hand asks for
    const vec2 way = {std::sin(a), -std::cos(a)}, side = {-way.y, way.x}, tip = m + 0.955f * r * way;
    pen.list.AddTriangleFilled(pen.at(tip), pen.at(tip + 0.085f * r * way + 0.055f * r * side), pen.at(tip + 0.085f * r * way - 0.055f * r * side), l.title);
    const Letters number = sized(l.type.figure, pen.figures_wide(much, sized(l.type.figure, 58 * k)) > 1.06f * r ? 42 * k : 58 * k);
    pen.figures(m - vec2(0, 0.16f * r), number, l.value, much, 0.5f);
    pen.write(m + vec2(0, 0.17f * r), sized(l.type.label, small), l.text, f.fast || f.rides > 0 ? apart(how_fast(f.speed)).second : "m/s", 0.5f);
    if (f.charges_most > 0) pen.write(m + vec2(0, 0.45f * r), sized(l.type.label, small), l.label, "burst", 0.5f), bursts(f, pen, m + vec2(0.5f * (28 * k * static_cast<float>(f.charges_most) - 6 * k) * u, 0.64f * r), k);
    if (const Doing now = doing(f); !now.words.empty() || f.limit > 0) {          // over it
        const std::string words = now.words.empty() ? of : f.limit > 0 ? now.words + ", " + of : now.words;
        pen.open(m - vec2(0, r + 26 * u), sized(l.type.label, 28), now.bad ? l.danger : l.title, words, 0.5f);
    }
}
void energy_dial(const HudFacts& f, Pen& pen, vec2 m, float r)
{
    const DisplayLook& l = look();
    const float u = one(pen), k = r / (132 * u), small = std::max(23.0f, 26 * k);
    const bool guns = f.armed > 0 || f.arming, low = guns ? f.dry || f.store < 0.2f : f.fuel < 0.2f, hot = guns && f.heat > 0.3f;
    const float share = guns ? f.store : f.fuel;
    dial_ground(pen, m, r), pen.dial(m, 0.79f * r, share, low ? l.danger : l.lit, 0, 1.1f);
    if (guns && f.heat > 0.02f) pen.curve(m, 0.56f * r, -0.375f, -0.375f + 0.75f * std::min(f.heat, 1.0f), f.heat > 0.8f || f.overheated ? l.danger : l.label, 5);      // heat, inside of it
    pen.figures(m - vec2(0, 0.16f * r), sized(l.type.figure, 58 * k), low ? l.danger : l.value, percent(share), 0.5f);
    pen.write(m + vec2(0, 0.17f * r), sized(l.type.label, small), l.text, guns ? "% energy" : "% fuel", 0.5f);
    pen.write(m + vec2(0, 0.45f * r), sized(l.type.label, small), f.overheated || (hot && f.heat > 0.8f) ? l.danger : l.label, hot ? "heat " + percent(f.heat) : guns ? "weapons" : "tank", 0.5f);
}

void bursts(const HudFacts& f, Pen& pen, vec2 right, float scale)
{
    const DisplayLook& l = look();
    const float u = one(pen) * scale, step = (ice() ? 42 : ember() ? 28 : 34) * u, gap = 6 * u;
    for (int i = 0; i < f.charges_most; ++i) {
        // The one that is being stored fills up, and is not bright before it can be used.
        const float full = std::clamp(f.charges - static_cast<float>(i), 0.0f, 1.0f), x = right.x - step * static_cast<float>(f.charges_most - i) + gap;
        const ImU32 c = full >= 1 ? f.bursting ? l.goal : l.lit : faded(l.lit, 0.42f);
        if (!ice()) {
            const vec2 a = {x, right.y - (ember() ? 6 : 9) * u}, b = {x + step - gap, right.y + (ember() ? 6 : 9) * u};
            box(pen, a, b, faded(l.lit, 0.20f)), box(pen, a, {glm::mix(a.x, b.x, full), b.y}, c);
            continue;
        }
        const auto chevron = [&](float k) { return std::array<ImVec2, 6>{ImVec2(x, right.y - 17 * u), {x + 18 * u * k, right.y - 17 * u}, {x + 18 * u * k + 15 * u, right.y}, {x + 18 * u * k, right.y + 17 * u}, {x, right.y + 17 * u}, {x + 15 * u, right.y}}; };
        if (full > 0) pen.list.AddConcavePolyFilled(chevron(full).data(), 6, c);
        if (full < 1) pen.list.AddPolyline(chevron(1).data(), 6, faded(l.lit, 0.7f), ImDrawFlags_Closed, std::max(1.0f, 2 * u));
    }
}

void power_cells(const HudFacts& f, Pen& pen, vec2 from, float wide, bool stacked)
{
    const DisplayLook& l = look();
    constexpr const char* kNames[] = {"Engines", "Weapons", "Shield"};
    const float u = one(pen);
    for (int i = 0; i < 3; ++i) {
        const bool new_ = f.power_new > 0 && (f.power_to == i + 1 || f.power_to == 4);
        const float step = (ember() ? 31 : 39) * u;
        const vec2 a = stacked ? from + vec2(0, step * static_cast<float>(i)) : from + vec2(static_cast<float>(i) * (wide - 4 * (ice() ? 32 : 24) * u) * 0.5f, 0);
        const vec2 cell = ice() ? vec2(27, 16) * u : ember() ? vec2(19, 12) * u : vec2(18, 17) * u, first = stacked ? a + vec2(0, 0.5f * (step - cell.y)) : a + vec2(0, 28 * u);
        const ImU32 c = new_ ? l.title : i == 2 && !signal() ? l.own : l.lit;
        for (int k = 0; k < 4; ++k) {
            const float full = std::clamp(f.power[i] - static_cast<float>(k), 0.0f, 1.0f);
            const vec2 p = first + vec2(static_cast<float>(k) * (cell.x + 5 * u), 0);
            if (ice()) frame(pen, p, p + cell, faded(l.lit, 0.45f), 2); else box(pen, p, p + cell, faded(l.lit, 0.20f));
            if (full > 0) box(pen, p, p + vec2(cell.x * full, cell.y), c);
        }
        const ImU32 words = new_ ? l.title : ice() || ember() ? l.label : l.title;
        if (stacked) {
            if (signal()) pen.hair(a, a.x + wide);
            pen.write({a.x + 4 * (cell.x + 5 * u) + 8 * u, a.y + 0.5f * step}, sized(l.type.label, signal() ? 29.0f : 27.0f), words, kNames[i]);
        } else pen.write({a.x, a.y + 10 * u}, sized(l.type.label, ice() ? 27.0f : 26.0f), words, kNames[i]);
    }
}

void ability(const HudFacts& f, Pen& pen, vec2 m, float align, float letters, float room)
{
    if (f.ability.empty()) return;
    const DisplayLook& l = look();
    const bool ready = f.ability_ready >= 1 || f.ability_on;
    const float u = one(pen), cap = letters * (pen.wide("B", l.type.key) + 24 * u), gap = 12 * u;
    const Letters type = sized(l.type.label, 28 * letters);
    std::string words = ready ? f.ability : std::format("{} in {} s", f.ability, f.ability_in);
    if (!ready && cap + gap + pen.wide(words, type) > room) words = std::format("in {} s", f.ability_in);
    const float x = m.x - align * (cap + gap + pen.wide(words, type));
    const float ends = pen.tap({x, m.y}, "B", letters);
    pen.open({ends + gap, m.y}, type, f.ability_on ? l.goal : ready ? l.text : l.label, words);
}

// ---------------------------------------------------------------- shield and hull

// book-begin: shield-and-hull
float shield_and_hull(Pen& pen, vec2 from, float wide, float shield, ImU32 of_shield, float hull, ImU32 of_hull, bool off, float letters)
{
    const DisplayLook& l = look();
    const float u = one(pen);
    const struct { const char* name; float share; ImU32 c; bool off; } both[] = {{"Shield", shield, of_shield, off}, {"Hull", hull, of_hull, false}};
    for (int i = 0; i < 2; ++i) {
        const auto& is = both[i];
        const bool bad = is.c == l.danger;
        const std::string much = is.off ? "off" : percent(is.share);
        if (ice()) {
            const float gap = (wide > 380 * u ? 44 : 30) * u, w = (wide - gap) * 0.5f, high = w < 160 * u ? 50.0f : 60.0f;
            const vec2 a = from + vec2(static_cast<float>(i) * (w + gap), 0);
            pen.write(a + vec2(0, 12 * u), sized(l.type.label, 27 * letters), l.label, is.name);
            pen.quantity(a + vec2(-2 * u, 58 * u), sized(l.type.figure, high), bad ? l.danger : l.title, much, is.off ? "" : "%", sized(l.type.figure, 32), bad ? l.danger : l.title);
            pen.meter(a + vec2(0, 98 * u), w, is.off ? 0 : is.share, is.c);
        } else if (ember()) {
            const vec2 a = from + vec2(0, 86 * u * static_cast<float>(i));
            const Letters name = sized(l.type.sentence, 28 * letters), number = sized(l.type.figure, 46), unit = sized(l.type.figure, 29 * letters);
            const bool fits = pen.wide(is.name, name) + pen.wide(much, number) + pen.wide("%", unit) + 18 * u < wide;
            pen.write(a + vec2(0, 22 * u), name, is.c, is.name), pen.quantity(a + vec2(wide, 16 * u), number, is.c, much, fits && !is.off ? "%" : "", unit, is.c, 1);
            pen.meter(a + vec2(0, 42 * u), wide, is.off ? 0 : is.share, is.c);
        } else {
            const vec2 a = from + vec2(i == 0 ? 0 : 152 * u, 0);
            pen.write(a + vec2(0, (i == 0 ? 36 : 42) * u), sized(l.type.huge, i == 0 ? 88.0f : 70.0f), is.c, much);
            pen.write(a + vec2(4 * u, 92 * u), sized(l.type.label, 27 * letters), is.c, i == 0 ? "shield" : "hull");
        }
    }
    return (ice() ? 106 : ember() ? 146 : 104) * u;
}
// book-end: shield-and-hull

// ---------------------------------------------------------------- weapons

float weapons(const HudFacts& f, Pen& pen, vec2 from, float wide, bool draws)
{
    const DisplayLook& l = look();
    const float u = one(pen);
    const Letters words = sized(l.type.label, 29);
    float y = from.y + 14 * u;
    // In fast flight and on the way into a berth they stay in, and nothing is said about a key that does nothing. Two looks have the numbers elsewhere.
    const bool stays = f.fast || f.carried || f.rides > 0 || f.dock.on;
    const auto bar = [&](const char* name, float share, ImU32 c) {
        if (draws) {
            pen.open({from.x, y + 6 * u}, words, l.text, name);
            pen.quantity({from.x + wide, y}, sized(l.type.number, 42), c == l.danger ? c : l.value, percent(share), "%", sized(l.type.number, 28), c == l.danger ? c : l.value, 1);
            pen.meter({from.x, y + 27 * u}, wide, share, c);
        }
        y += 78 * u;
    };
    if (f.armed > 0 || f.arming) {
        const float new_ = std::clamp(2 * f.set_new, 0.0f, 1.0f), there = 0.45f + 0.55f * f.armed;
        if (draws) pen.open({from.x, y}, l.type.group, new_ > 0 ? l.title : l.text, f.armed < 1 ? "Weapons move" : std::format("Weapon group {}", f.set + 1));
        y += 48 * u;
        const auto trigger = [&](const char* sign, const std::string& gun) {
            if (draws) pen.emblem({from.x + 15 * u, y}, 42 * u, sign, faded(l.value, there));
            for (const std::string& line : pen.lines(gun.empty() ? "nothing" : gun, words, wide - 46 * u)) {
                if (draws) pen.open({from.x + 46 * u, y}, words, faded(gun.empty() ? l.label : new_ > 0 ? l.title : l.value, there), line);
                y += 34 * u;
            }
            y += 14 * u;
        };
        if (f.turrets >= 0) trigger("left button", std::format("{} of {} turrets", f.turrets, f.turrets_all)), trigger("right button", f.long_gun >= 1 ? "Long gun" : std::format("Long gun {:.0f} %", 100 * f.long_gun));
        else trigger("left button", f.guns_first), trigger("right button", f.guns_second);
    } else {
        if (draws) pen.open({from.x, y}, l.type.group, l.text, "Weapons in");
        y += 48 * u;
        if (!stays && draws) pen.sentence({from.x, y}, words, l.text, "F: weapons out");
        if (!stays) y += 48 * u;
    }
    if (!f.ability.empty() && !stays) {
        if (draws) ability(f, pen, {from.x, y}, 0);
        y += 54 * u;
    }
    if (f.armed > 0 || f.arming) {
        if (!ice()) return y - from.y;
        if (f.turrets < 0) bar("Energy", f.store, f.dry || f.store < 0.2f ? l.danger : l.lit);
        if (f.heat > 0.02f) bar("Heat", f.heat, f.heat > 0.8f || f.overheated ? l.danger : l.lit);
    } else if (f.under_way && !f.purse.empty() && !ember()) bar("Fuel", f.fuel, f.fuel < 0.2f ? l.danger : l.lit);
    return y - from.y;
}

// ---------------------------------------------------------------- what the right side tells

void target_words(const HudFacts& f, Pen& pen, const Side& s)
{
    const DisplayLook& l = look();
    const HudFacts::Body& b = f.theirs;
    const float u = one(pen);
    const bool part = b.chosen >= 0 && static_cast<size_t>(b.chosen) < b.parts.size();
    const std::string name = b.pilot.empty() ? b.title : b.pilot, sort = b.pilot.empty() ? b.note : std::format("{}, {}", b.title, b.note);
    const ImU32 shield = ice() ? l.lit : ember() ? l.own : l.title, hull = signal() ? l.title : l.lit;
    const auto of_part = [&](vec2 at) {
        if (!part) return;
        const HudFacts::Body::Part& p = b.parts[static_cast<size_t>(b.chosen)];
        const Letters type = sized(l.type.label, 27 * s.letters);
        const std::string much = p.whole <= 0 ? "out" : std::format("{:.0f} %", 100 * p.whole);
        pen.write(at, type, l.text, capital_first(p.name));
        pen.write({at.x + pen.wide(capital_first(p.name), type) + 14 * u, at.y}, type, p.whole < 0.5f ? l.danger : l.title, much);
    };
    if (ice()) {
        shield_and_hull(pen, s.from, s.wide, b.shield, shield, b.hull, hull, false, s.letters);
        pen.write(s.from + vec2(0, 144 * u), sized(l.type.name, 32), l.value, name), pen.write(s.from + vec2(0, 184 * u), sized(l.type.label, 27 * s.letters), l.label, sort);
        of_part(s.from + vec2(0, 224 * u));
        return;
    }
    pen.write(s.from + vec2(0, 16 * u), sized(l.type.name, 38), l.title, name);
    pen.write(s.from + vec2(0, 54 * u), sized(l.type.label, 27 * s.letters), l.label, sort);
    shield_and_hull(pen, s.from + vec2(0, (ember() ? 76 : 80) * u), ember() ? s.wide : 0, b.shield, shield, b.hull, hull, false, s.letters);
    of_part(s.from + vec2(0, (ember() ? 244 : 214) * u));
}

bool has_course(const HudFacts& f) { return (f.station.on && f.station.chosen) || std::ranges::any_of(f.goals, &HudFacts::Goal::chosen); }
HoloPicture course_picture(const HudFacts& f)
{
    if (!f.holo) return {};
    if (f.station.on && f.station.chosen) return f.holo->picture(HoloThing::Place, f.station.name);
    const auto goal = std::ranges::find_if(f.goals, &HudFacts::Goal::chosen);
    return goal == f.goals.end() ? HoloPicture{} : f.holo->picture(HoloThing::Place, goal->name);
}
void course_words(const HudFacts& f, Pen& pen, const Side& s)
{
    const DisplayLook& l = look();
    const float u = one(pen);
    const Letters label = sized(l.type.label, 27 * s.letters);
    const auto goal = std::ranges::find_if(f.goals, &HudFacts::Goal::chosen);
    const bool station = f.station.on && f.station.chosen;
    if (!station && goal == f.goals.end()) return pen.write(s.from + vec2(0, 16 * u), sized(l.type.name, 34), l.label, "No target"), void(pen.sentence(s.from + vec2(0, 68 * u), sized(l.type.sentence, 34 * s.letters), l.text, "T: choose one"));
    thing_sign(pen, s.from + vec2(11, 16) * u, 11 * u, station ? ThingSign::Station : ThingSign::Goal);
    pen.write(s.from + vec2(36, 16) * u, sized(l.type.name, 38), l.title, station ? f.station.name : goal->name);
    pen.write(s.from + vec2(0, 57 * u), label, l.label, station ? f.station.note : goal->what);
    const auto [much, unit] = apart(how_far(station ? f.station.metres : goal->metres));
    pen.quantity(s.from + vec2(-2 * u, 112 * u), sized(l.type.figure, 56), l.value, much, unit, label, l.text);
    float x = s.from.x;
    const float y = s.from.y + 168 * u;
    const float seconds = station ? 0 : f.rides > 0 ? f.rides : goal->seconds;
    if (seconds > 0) x = pen.quantity({x, y}, sized(l.type.number, 40), l.value, std::format("{:.0f}", seconds), "s", label, l.text) + 34 * u;
    if (station && f.station.feels >= 0) pen.write({x, y}, label, f.station.feels < 2 ? l.danger : l.text, kFeelsWords[f.station.feels]);
    if (!station && goal->danger_word && *goal->danger_word) pen.write({x, y + 4 * u}, label, goal->danger > 1 ? l.danger : l.text, std::format("danger {}", goal->danger_word));
}

// How one comes in: a square with the line in its middle, how far it still is, and how fast one may be here. The mark is the line, seen from the ship: fly towards it.
void dock_words(const HudFacts& f, Pen& pen, const Side& s)
{
    const DisplayLook& l = look();
    const HudFacts::Dock& d = f.dock;
    const float u = one(pen), half = 84 * u;
    if (d.held) {
        pen.write(s.from + vec2(0, 16 * u), sized(l.type.group, 27 * s.letters), l.label, "Docking");
        pen.paragraph(s.from + vec2(0, 62 * u), sized(l.type.sentence, 30), l.title, capital_first(d.what), s.wide);
        return;
    }
    const vec2 middle = s.from + vec2(half + 4 * u, half + 4 * u);
    for (const float k : {1.0f, 0.62f, 0.30f}) {                     // the way in, seen along it
        if (k == 1) pen.corners(middle, half, l.lit, 2.2f);
        else frame(pen, middle - k * half, middle + k * half, faded(l.lit, 0.30f), 1.5f);
    }
    for (const vec2 c : {vec2(1, 1), vec2(-1, 1), vec2(1, -1), vec2(-1, -1)}) pen.line(middle + c * 0.30f * half, middle + c * 0.92f * half, faded(l.lit, 0.16f));
    const float off = glm::length(d.beside);
    const vec2 to = off > 1e-3f ? vec2(-d.beside.x, d.beside.y) / off * half * 0.92f * std::min(1.0f, std::sqrt(off / 80)) : vec2(0);
    const ImU32 c = off < 14 ? l.own : off < 45 ? l.goal : l.danger;
    if (glm::length(to) > 22 * u) pen.line(middle, middle + to * (1 - 16 * u / glm::length(to)), c, 1.4f);
    pen.list.AddCircleFilled(pen.at(middle + to), 13 * u, off < 14 ? c : dark(0.8f)), pen.list.AddCircle(pen.at(middle + to), 13 * u, c, 0, std::max(1.0f, 4 * u));
    const float x = middle.x + half + 30 * u;
    const auto [much, unit] = apart(how_far(static_cast<double>(d.left)));
    const bool fast = f.speed > d.limit * 1.12f;
    const Letters label = sized(l.type.label, 27 * std::min(s.letters, 1.08f));
    pen.write({x, s.from.y + 16 * u}, label, l.label, "Berth in"), pen.quantity({x - 2 * u, s.from.y + 60 * u}, sized(l.type.figure, 54), l.title, much, unit, label, l.text);
    pen.write({x, s.from.y + 112 * u}, label, fast ? l.danger : l.label, fast ? "Slower, up to" : "Up to"), pen.quantity({x - 2 * u, s.from.y + 152 * u}, sized(l.type.figure, 48), fast ? l.danger : l.title, std::format("{:.0f}", d.limit), "m/s", label, l.text);
}
