// What the pilot reads in first person: it stands on the glass of the cockpit (cockpit.h), or floats before it, and stays there when he turns his head.
#include "scenes/space/cockpit.h"
#include "scenes/space/hud.h"
#include "scenes/space/pen.h"
#include "scenes/space/steering.h"

#include <algorithm>
#include <cmath>
#include <format>

using glm::vec2;
using glm::vec3;

// book-begin: onto
Onto::Onto(Pen& p, std::function<vec3(vec2)> where) : pen(p), place(std::move(where)), from(p.list.VtxBuffer.Size), words_from(pen_words ? pen_words->size() : 0) {}
Onto::~Onto()
{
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
    return {pen, [=](vec2 p) {
        const vec2 at = (p - corner) / size.y * kSmall * high, begin = (to - vec2(0.5f * size.x / size.y, 0.5f)) * high;
        const vec3 seat = vec3(0, 1.13f, -3.92f);
        return vec3(ship * glm::vec4(seat + vec3(begin.x + at.x * std::cos(turn), -begin.y - at.y, -kAway - at.x * std::sin(turn)), 1));
    }};
}

namespace {

// A sheet of glass as a picture of its own. high: how many pixels it has from top to bottom, about as many as it covers.
struct Sheet {
    vec2 size;
    Onto onto;
    Pen pen;
    Sheet(const HudFacts& f, Pen& outer, Screen screen, float high)
        : size(high * glm::length(screen_glass(*f.seat, screen).right) / glm::length(screen_glass(*f.seat, screen).up), high),
          onto(outer, [g = screen_glass(*f.seat, screen), m = f.cockpit, s = size](vec2 p) { return vec3(m * glm::vec4(g.at({2 * p.x / s.x - 1, 1 - 2 * p.y / s.y}), 1)); }), pen{outer.list, size, outer.view_proj}
    {
        pen.list.AddRectFilledMultiColor({0, 0}, {size.x, size.y}, IM_COL32(12, 34, 52, 120), IM_COL32(12, 34, 52, 120), IM_COL32(5, 14, 22, 120), IM_COL32(5, 14, 22, 120));
    }
    vec2 at(float x, float y) const { return {x * size.x, y * size.y}; }
};

void number(Pen& pen, vec2 at, const char* what, const std::string& much, ImU32 colour, float align = 0)
{
    pen.text(at, 0.072f, kSoft, what, align), pen.text(at + vec2(0, pen.unit(0.105f)), 0.130f, colour, much, align, UiFace::Bold);
}

void column(Pen& pen, vec2 low, vec2 size, float share, ImU32 colour)
{
    pen.list.AddRectFilled(pen.at(low - vec2(0, size.y)), pen.at(low + vec2(size.x, 0)), faded(colour, 0.14f));
    pen.list.AddRectFilled(pen.at(low - vec2(0, size.y * std::clamp(share, 0.0f, 1.0f))), pen.at(low + vec2(size.x, 0)), faded(colour, 0.9f));
    for (int i = 0; i <= 4; ++i) pen.line(low + vec2(size.x * 1.25f, -size.y * 0.25f * static_cast<float>(i)), low + vec2(size.x * (i % 4 == 0 ? 2.0f : 1.6f), -size.y * 0.25f * static_cast<float>(i)), kDim);
}

void middle_screen(const HudFacts& f, Pen& outer)
{
    Sheet s(f, outer, Screen::Middle, outer.unit(0.250f));
    Pen& pen = s.pen;
    column(pen, s.at(0.035f, 0.70f), {pen.unit(0.050f), pen.unit(0.56f)}, f.throttle, kCyan);
    column(pen, s.at(0.936f, 0.70f), {pen.unit(0.050f), pen.unit(0.56f)}, f.fuel, f.fuel < 0.02f ? kWarn : f.fuel < 0.2f ? kAmber : kPale);
    pen.text(s.at(0.035f, 0.775f), 0.072f, kSoft, "THR", 0), pen.text(s.at(0.965f, 0.775f), 0.072f, f.fuel < 0.2f ? kWarn : kSoft, f.fuel < 0.02f ? "EMPTY" : "FUEL", 1);
    const std::string fast = how_fast(f.speed);
    const size_t gap = std::min(fast.find(' '), fast.size());
    pen.text(s.at(0.035f, 0.895f), 0.175f, IM_COL32(255, 255, 255, 255), fast.substr(0, gap), 0, UiFace::Bold);
    pen.text({s.at(0.035f, 0).x + pen.width(fast.substr(0, gap), 0.175f, UiFace::Bold) + pen.unit(0.03f), s.at(0, 0.925f).y}, 0.070f, kSoft, capitals(fast.substr(std::min(gap + 1, fast.size()))), 0);
    const std::string does = f.ability_on ? capitals(f.ability) : f.drifting ? "DRIFTING" : f.fast && f.cruise ? (f.limit > 0 ? std::format("LIMIT {:.0f}", std::round(f.limit / 50) * 50) : "CRUISE") : f.fast ? "FULL DRIVE" : f.bursting ? "BURST" : f.boosting ? "BOOST" : f.drive_out > 0 ? std::format("DRIVE OUT {:.0f}", std::ceil(f.drive_out)) : "";
    if (!does.empty()) pen.text(s.at(0.965f, 0.905f), 0.092f, f.boosting || f.bursting || f.ability_on ? kAmber : f.drive_out > 0 ? kWarn : kGood, does, 1, UiFace::Bold);
    if (f.charges_most > 0) pen.charges(s.at(0.5f, 0) + vec2(-0.5f * 0.95f * pen.unit(0.085f) * static_cast<float>(f.charges_most), pen.unit(0.885f)), pen.unit(0.085f), f.charges, f.charges_most, f.bursting);
    if (!f.ability.empty() && !f.ability_on) pen.text(s.at(0.5f, 0.775f), 0.066f, f.ability_ready >= 1 ? kPlain : kSoft, f.ability_ready >= 1 ? "B  " + f.ability : std::format("B  in {} s", f.ability_in), 0.5f);
    if (f.store < 0.985f) pen.bar(s.at(0.30f, 0.080f), {s.size.x * 0.40f, pen.unit(0.028f)}, f.store, f.dry || f.store < 0.2f ? kWarn : kPale);
    if (f.heat > 0.02f) pen.bar(s.at(0.30f, 0.035f), {s.size.x * 0.40f, pen.unit(0.028f)}, f.heat, f.heat > 0.8f || f.overheated ? kWarn : kTheirs);
}

// book-begin: radar
// A disc that floats before the middle screen: the ship lies in its centre, ahead is away from the pilot, and whatever is above or below stands on a stalk. Near things get most of the room:
// the first ring is at 500 metres, the second at two kilometres and a half, the rim at twelve.
void radar(const HudFacts& f, Pen& pen)
{
    const vec3 centre = vec3(f.seat->eyes) + f.seat->screens[0].at + vec3(0, 0.030f, 0.048f), right = {1, 0, 0}, up = glm::normalize(vec3(0, 0.93f, 0.36f)), ahead = glm::cross(up, right);
    const float wide = 0.100f * f.seat->screens[0].high / 0.190f;
    const auto out = [](float metres) { return std::min(std::log2(1 + metres / 150) / std::log2(1 + 12000.0f / 150), 1.0f); };
    const auto seen = [&](vec3 p) {                             // p: right, up, ahead, in shares of the disc
        const glm::vec4 c = pen.view_proj * f.cockpit * glm::vec4(centre + wide * (p.x * right + p.y * up + p.z * ahead), 1);
        return c.w < 0.05f ? vec2(-1e4f) : vec2((c.x / c.w * 0.5f + 0.5f) * pen.size.x, (c.y / c.w * 0.5f + 0.5f) * pen.size.y);
    };
    if (seen({}).x < -1e3f) return;
    constexpr int kSides = 56;
    const auto ring = [&](float r, ImU32 c, float thick) {
        for (int i = 0; i < kSides; ++i) pen.list.PathLineTo(pen.at(seen({r * std::sin(6.2831853f * static_cast<float>(i) / kSides), 0, r * std::cos(6.2831853f * static_cast<float>(i) / kSides)})));
        pen.list.PathStroke(c, ImDrawFlags_Closed, thick * pen.thin());
    };
    for (int i = 0; i < kSides; ++i) pen.list.PathLineTo(pen.at(seen({std::sin(6.2831853f * static_cast<float>(i) / kSides), 0, std::cos(6.2831853f * static_cast<float>(i) / kSides)})));
    pen.list.PathFillConvex(IM_COL32(20, 70, 110, 46));
    ring(1, faded(kCyan, 0.85f), 1.6f), ring(out(2500), faded(kCyan, 0.36f), 1), ring(out(500), faded(kCyan, 0.36f), 1);
    for (const float a : {0.0f, 1.5707963f, 3.1415927f, 4.712389f}) pen.line(seen({0.06f * std::sin(a), 0, 0.06f * std::cos(a)}), seen({std::sin(a), 0, std::cos(a)}), faded(kCyan, 0.20f));
    for (const float s : {-1.0f, 1.0f}) pen.line(seen({}), seen({s * 0.72f, 0, 0.69f}), faded(kCyan, 0.30f));           // so much of it one sees through the windscreen
    const float sweep = 1.6f * f.since_begin;
    for (int i = 0; i < 14; ++i) {
        const float a = sweep - 0.045f * static_cast<float>(i), b = a - 0.05f;
        pen.list.AddTriangleFilled(pen.at(seen({})), pen.at(seen({std::sin(a), 0, std::cos(a)})), pen.at(seen({std::sin(b), 0, std::cos(b)})), faded(kCyan, 0.11f * (1 - static_cast<float>(i) / 14)));
    }
    pen.list.AddTriangleFilled(pen.at(seen({0, 0, 0.075f})), pen.at(seen({0.045f, 0, -0.05f})), pen.at(seen({-0.045f, 0, -0.05f})), kPlain);

    const glm::mat3 into = glm::transpose(glm::mat3(f.cockpit));
    const vec3 own = vec3(f.cockpit[3]);
    const auto blip = [&](vec3 way, float metres, ImU32 colour, float size, bool square, bool chosen) {
        const vec3 d = into * way, n = d / std::max(glm::length(d), 1e-6f);
        const float r = out(metres);
        const vec2 foot = seen({n.x * r, 0, -n.z * r}), top = seen({n.x * r, 0.62f * n.y * r, -n.z * r});
        pen.line(foot, top, faded(colour, 0.55f), 1.2f);
        pen.line(foot - vec2(pen.unit(0.003f), 0), foot + vec2(pen.unit(0.003f), 0), faded(colour, 0.55f));
        const float half = pen.unit(size);
        if (square) pen.list.AddRect(pen.at(top - half), pen.at(top + half), colour, 0, 0, 1.4f * pen.thin());
        else pen.list.AddCircleFilled(pen.at(top), half, colour);
        if (chosen) pen.corners(top, half * 2.0f, kPlain, 1.4f);
    };
    for (const HudFacts::Neighbour& n : f.neighbours) blip(n.place - own, static_cast<float>(n.metres), faded(n.patrol ? kOurs : kPlain, 0.65f), 0.0032f, !n.patrol, false);
    for (const vec3& p : f.passers) if (const float metres = glm::distance(p, own); metres < 12000) blip(p - own, metres, faded(kNobodysInk, 0.6f), 0.0020f, false, false);
    if (f.station.on) blip(f.station.place - own, static_cast<float>(f.station.metres), kLane, 0.0045f, true, f.station.chosen);
    for (const HudFacts::Task& t : f.tasks) blip(t.place - own, static_cast<float>(t.metres), kTask, 0.0036f, false, false);
    for (const HudFacts::Goal& g : f.goals) if (g.chosen) blip(g.towards, 1e9f, kGoal, 0.0036f, false, false);
    for (const HudFacts::Other& o : f.others) blip(o.place - own, o.metres, o.ours ? kOurs : !o.name.empty() ? kNobodysInk : kTheirs, o.heavy ? 0.0046f : 0.0034f, false, o.target);
}
// book-end: radar

void left_screen(const HudFacts& f, Pen& outer)
{
    Sheet s(f, outer, Screen::Left, outer.unit(0.245f));
    Pen& pen = s.pen;
    if (f.own_ship.outline) hud_body(f.own_ship, pen, s.at(0.01f, 0), s.at(0.62f, 1), HudFacts::BodyStyle::Bare);
    const float x = s.at(0.65f, 0).x, wide = s.at(0.30f, 0).x;
    const bool bare = f.shield < 0.25f;
    const ImU32 hull = f.hull < 0.34f ? kWarn : f.hull < 0.6f ? kAmber : kGood, shield = bare ? kWarn : kOurs;
    if (bare || f.hull < 0.34f) pen.list.AddRectFilled({0, 0}, pen.at(s.size), faded(kWarn, 0.10f + 0.10f * std::sin(9 * f.since_begin)));
    number(pen, {x, pen.unit(0.10f)}, "SHIELD", std::format("{:.0f}", 100 * f.shield), shield), pen.bar({x, pen.unit(0.29f)}, {wide, pen.unit(0.045f)}, f.shield, shield);
    number(pen, {x, pen.unit(0.42f)}, "HULL", std::format("{:.0f}", 100 * f.hull), hull), pen.bar({x, pen.unit(0.61f)}, {wide, pen.unit(0.045f)}, f.hull, hull);
    pen.text({x, pen.unit(0.73f)}, 0.070f, f.missiles ? kPlain : kSoft, std::format("MSL  {}", f.missiles), 0), pen.text({x + wide, pen.unit(0.73f)}, 0.070f, f.flares ? kPlain : kSoft, std::format("FLR  {}", f.flares), 1);
    if (f.armed > 0 || f.arming) pen.text({x, pen.unit(0.86f)}, 0.078f, f.armed >= 1 ? kAmber : faded(kAmber, 0.55f), f.armed >= 1 ? "WEAPONS OUT" : "WEAPONS", 0, UiFace::Bold);
    else pen.text({x, pen.unit(0.86f)}, 0.070f, kDim, "WEAPONS IN", 0);
}

void approach(const HudFacts::Dock& d, float speed, Sheet& s)
{
    Pen& pen = s.pen;
    pen.spaced(s.at(0.05f, 0.09f), 0.076f, kAmber, "APPROACH", 0.012f);
    if (d.held) return pen.text(s.at(0.5f, 0.5f), 0.095f, kGood, d.what, 0.5f, UiFace::Bold);
    const float half = pen.unit(0.33f);
    const vec2 middle = s.at(0.34f, 0.56f);
    pen.corners(middle, half, faded(kCyan, 0.9f), 1.8f);
    pen.line(middle - vec2(half * 0.5f, 0), middle + vec2(half * 0.5f, 0), faded(kPlain, 0.35f)), pen.line(middle - vec2(0, half * 0.5f), middle + vec2(0, half * 0.5f), faded(kPlain, 0.35f));
    const float off = glm::length(d.beside);
    const vec2 to = off > 1e-3f ? vec2(-d.beside.x, d.beside.y) / off * half * 0.92f * std::min(1.0f, std::sqrt(off / 80)) : vec2(0);
    pen.ring(middle + to, pen.unit(0.040f), off < 14 ? kGood : off < 45 ? kGoal : kWarn, 2.6f);
    const bool fast = speed > d.limit * 1.12f;
    const std::string left = how_far(static_cast<double>(d.left));
    number(pen, s.at(0.66f, 0.27f), "BERTH", left, kPlain), number(pen, s.at(0.66f, 0.57f), fast ? "SLOWER" : "UP TO", std::format("{:.0f} m/s", d.limit), fast ? kWarn : kGood);
}

void right_screen(const HudFacts& f, Pen& outer)
{
    Sheet s(f, outer, Screen::Right, outer.unit(0.245f));
    Pen& pen = s.pen;
    if (f.dock.on) return approach(f.dock, f.speed, s);
    if (f.theirs.outline) return hud_body(f.theirs, pen, s.at(0, 0), s.at(1, 1), HudFacts::BodyStyle::Wide);
    const auto goal = std::ranges::find_if(f.goals, &HudFacts::Goal::chosen);
    if (f.station.on && f.station.chosen) {
        pen.spaced(s.at(0.06f, 0.10f), 0.072f, kLane, "STATION", 0.012f), pen.text(s.at(0.06f, 0.29f), 0.150f, kPlain, f.station.name, 0, UiFace::Bold), pen.text(s.at(0.06f, 0.44f), 0.084f, kSoft, f.station.note, 0);
        number(pen, s.at(0.06f, 0.64f), "DISTANCE", how_far(f.station.metres), kPlain);
    } else if (goal != f.goals.end()) {
        pen.spaced(s.at(0.06f, 0.10f), 0.072f, kAmber, "COURSE", 0.012f), pen.text(s.at(0.06f, 0.29f), 0.150f, kPlain, goal->name, 0, UiFace::Bold), pen.text(s.at(0.06f, 0.44f), 0.084f, kSoft, goal->what, 0);
        number(pen, s.at(0.06f, 0.60f), "DISTANCE", how_far(goal->metres), kPlain);
        // A row of its own: "235 million km" needs all of the width.
        const std::string danger = goal->danger_word;
        pen.text(s.at(0.94f, 0.87f), 0.105f, goal->danger > 1 ? kWarn : goal->danger > 0 ? kGoal : kPlain, danger, 1, UiFace::Bold);
        pen.text(s.at(0.94f, 0.87f) - vec2(pen.width(danger, 0.105f, UiFace::Bold) + pen.unit(0.035f), 0), 0.072f, kSoft, "DANGER", 1);
        if (goal->seconds > 0 || f.rides > 0) pen.text(s.at(0.06f, 0.87f), 0.105f, kGoal, std::format("{:.0f} s", f.rides > 0 ? f.rides : goal->seconds), 0, UiFace::Bold);
    } else {
        pen.text(s.at(0.5f, 0.5f), 0.090f, kDim, "NO TARGET");
    }
}

void side_screens(const HudFacts& f, Pen& outer)
{
    {
        Sheet s(f, outer, Screen::SideLeft, outer.unit(0.200f));
        s.pen.spaced(s.at(0.06f, 0.11f), 0.080f, kAmber, "SHIP", 0.012f);
        const std::pair<const char*, std::string> rows[] = {{"CREDITS", f.purse.substr(0, f.purse.find(' '))}, {"HOLD", f.hold}, {"FUEL", std::format("{:.0f} %", 100 * f.fuel)}, {"AIR", f.air >= 0 ? std::format("{:.0f} s", f.air) : "ok"}};
        for (size_t i = 0; i < std::size(rows); ++i) {
            const float y = 0.31f + 0.175f * static_cast<float>(i);
            s.pen.text(s.at(0.06f, y), 0.086f, kSoft, rows[i].first, 0), s.pen.text(s.at(0.94f, y), 0.105f, i == 3 && f.air >= 0 ? kWarn : kPlain, rows[i].second, 1, UiFace::Bold);
        }
    }
    Sheet s(f, outer, Screen::SideRight, outer.unit(0.200f));
    s.pen.spaced(s.at(0.06f, 0.11f), 0.080f, kAmber, "JOBS", 0.012f);
    if (f.jobs.empty()) s.pen.text(s.at(0.06f, 0.33f), 0.090f, kDim, "none", 0);
    float y = 0.31f;
    for (const auto& [name, note] : f.jobs) {
        if (y > 0.85f) break;
        s.pen.text(s.at(0.06f, y), 0.088f, kPlain, name, 0), s.pen.text(s.at(0.06f, y + 0.105f), 0.076f, note.starts_with("DONE") ? kGood : kSoft, note, 0, UiFace::Medium), y += 0.245f;
    }
}

// The lamps on the hood: names and places as in tools/space/cockpit.py. They burn only while there is something to tell.
void warnings(const HudFacts& f, Pen& outer)
{
    const bool blinks = std::fmod(f.since_begin, 0.7f) < 0.42f, bad = f.hull < 0.34f || f.air >= 0;
    const struct { const char* name; bool on, red; } kLamps[2][4] = {{{"HULL", f.hull < 0.5f, true}, {"SHIELD", f.shield < 0.25f, false}, {"HEAT", f.heat > 0.8f || f.overheated, false}, {"MASTER CAUTION", bad && blinks, true}},
                                                                     {{"MISSILE", f.missile_comes && blinks, true}, {"MASS LOCK", f.clear_in > 0, false}, {"FUEL LOW", f.fuel < 0.2f, false}, {"O2 LOW", f.air >= 0 && blinks, true}}};
    for (int side = 0; side < 2; ++side) {
        const vec3 from = f.seat->warnings * vec3(side == 0 ? -1 : 1, 1, 1), at = vec3(f.seat->eyes) + from, n = glm::normalize(-from), right = glm::normalize(glm::cross(vec3(0, 1, 0), n)), up = glm::cross(n, right);
        const float big = f.seat->warnings_wide, dot = outer.unit(0.0165f / 0.9f / 1.25f) / 0.0165f;             // pixels for a metre there
        for (int i = 0; i < 4; ++i) {
            const auto& lamp = kLamps[side][i];
            if (!lamp.on) continue;
            const vec3 middle = at + big * (i % 2 == 0 ? -0.031f : 0.031f) * right + big * (i < 2 ? 0.0095f : -0.0095f) * up + 0.0036f * n;
            const vec2 size = big * vec2(0.0575f, 0.0160f) * dot;
            const Onto lies(outer, [=, m = f.cockpit](vec2 p) { return vec3(m * glm::vec4(middle + (p.x - size.x / 2) / dot * right - (p.y - size.y / 2) / dot * up, 1)); });
            Pen pen{outer.list, size, outer.view_proj};
            const ImU32 colour = lamp.red ? IM_COL32(255, 58, 34, 255) : IM_COL32(255, 176, 52, 255);
            pen.list.AddRectFilled({0, 0}, pen.at(size), colour, 2);
            const float high = std::min(0.86f, 0.86f * size.x * 0.88f / pen.width(lamp.name, 0.86f, UiFace::Bold));
            pen.text(size * 0.5f, high, IM_COL32(20, 8, 4, 255), lamp.name, 0.5f, UiFace::Bold);
        }
    }
}

// Over the box on the hood, where one sees it without looking down: hardly there, until somebody shifts something.
void power_hologram(const HudFacts& f, Pen& outer)
{
    const vec3 middle = vec3(f.seat->eyes) + f.seat->hologram, n = glm::normalize(-f.seat->hologram), right = glm::normalize(glm::cross(vec3(0, 1, 0), n)), up = glm::cross(n, right);
    const vec2 size = vec2(0.178f, 0.084f) * outer.unit(1) / (2 * 1.0f * std::tan(glm::radians(32.0f)));
    const float metre = size.x / 0.178f;
    const Onto lies(outer, [=, m = f.cockpit](vec2 p) { return vec3(m * glm::vec4(middle + (p.x - size.x / 2) / metre * right - (p.y - size.y / 2) / metre * up, 1)); });
    Pen pen{outer.list, size, outer.view_proj};
    const vec2 low = {size.x * 0.5f, size.y * 1.06f};
    pen.list.AddRectFilled({0, -0.06f * size.y}, pen.at({size.x, size.y * 1.0f}), IM_COL32(4, 12, 20, 120), 0.08f * size.y);        // rings and clouds behind it are as bright
    for (const float s : {-1.0f, 1.0f}) pen.list.AddTriangleFilled(pen.at(low), pen.at({size.x * (0.5f + 0.5f * s), size.y * 0.80f}), pen.at({size.x * 0.5f, size.y * 0.80f}), faded(kCyan, 0.05f + 0.08f * f.power_new));
    pen.powers({size.x * 0.05f, size.y * 0.03f}, {size.x * 0.90f, size.y * 0.95f}, f.power, 0.255f, f.power_new, f.power_to);
}

}   // namespace

void hud_cockpit(const HudFacts& f, Pen& pen)
{
    if (!f.seat) return;
    middle_screen(f, pen), left_screen(f, pen), right_screen(f, pen), side_screens(f, pen), warnings(f, pen), power_hologram(f, pen);
    radar(f, pen);
}
