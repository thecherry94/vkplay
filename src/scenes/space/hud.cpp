#include "scenes/space/hud.h"

#include "base/camera.h"
#include "scenes/space/hud_marks.h"
#include "scenes/space/hud_parts.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>

using glm::vec2;
using glm::vec3;

// book-begin: edge-mark
EdgeMark edge_mark(const glm::mat4& view_proj, glm::vec3 place, glm::vec2 size, float margin)
{
    const glm::vec4 clip = view_proj * glm::vec4(place, 1);
    const glm::vec2 half = size * 0.5f, edge = half - glm::vec2(margin * size.y);
    // Before the division by w: this way it points to the right side also for what lies behind.
    glm::vec2 towards = glm::vec2(clip) * half;
    const float length = glm::length(towards);
    towards = length > 1e-6f ? towards / length : glm::vec2(0, 1);
    if (clip.w > 1e-4f) {
        const glm::vec2 at = glm::vec2(clip) / clip.w * half;
        if (std::abs(at.x) <= edge.x && std::abs(at.y) <= edge.y) return {half + at, true, towards};
    }
    const float reach = std::min(edge.x / std::max(std::abs(towards.x), 1e-6f), edge.y / std::max(std::abs(towards.y), 1e-6f));
    return {half + towards * reach, false, towards};
}
// book-end: edge-mark

static float nearest_enemy(const HudFacts& f)
{
    float least = 1e9f;
    for (const HudFacts::Other& o : f.others) if (!o.ours && o.name.empty() && !o.stands) least = std::min(least, o.metres);
    return least;
}

std::string goal_advice(const HudFacts& f, const HudFacts::Goal& g)
{
    constexpr double kThere = 6000, kWorthTheDrive = 1e5;
    if (f.caught == HudFacts::Caught::Pulls) return "keep the nose in the ring   J: let go on purpose";
    if (f.caught == HudFacts::Caught::Hunted) return "raiders are coming up behind you";
    if (f.dead > 0.02f) return "controls are coming back";
    if (f.enemies > 0 && f.loads <= 0) return std::format("{} {}   {}", f.enemies, f.enemies == 1 ? "raider" : "raiders", f.fast ? "the drive lets go when you are there" : f.drive_out > 0 ? "they are coming for you" : nearest_enemy(f) > 2500 ? "tap J: cruise to them" : "fight, or J: flee");
    for (const HudFacts::Goal& other : f.goals)
        if (other.looked_at && !other.chosen && f.fast) return "the drive brakes for the signal ahead   G: make it the goal";
    for (const HudFacts::Goal& other : f.goals)
        if (other.take) return std::format("fly through the ring in the middle of the wreck, {:.0f} m", other.metres);
    if (f.rides > 0) return "in the lane   J: leave it";
    if (g.metres < kThere) return {};
    if (f.loads > 0) return "the drive loads, keep the goal ahead";
    const float ahead_ = glm::dot(glm::normalize(f.nose), g.towards);
    if (ahead_ < (f.fast ? 0.996f : 0.985f)) return (f.fast ? "steer towards " : "turn towards ") + g.name;
    if (f.cruise && f.fast && g.metres > kWorthTheDrive) return "hold J: full drive";
    if (g.in_the_way) return "a world stands in the way, fly past its edge";
    if (f.fast) return g.signal ? "mouse to the middle, the drive holds the course and brakes by itself" : "";
    if (f.clear_in > 0) return std::format("get clear of {} first: {:.0f} m to go   Shift: boost", f.beside, std::ceil(f.clear_in / 10) * 10);
    return g.metres < kWorthTheDrive ? "tap J: cruise" : "hold J: full drive";
}

namespace {

std::string capital_first(std::string words) { if (!words.empty() && words[0] >= 'a' && words[0] <= 'z') words[0] = static_cast<char>(words[0] - 32); return words; }
std::string small_letters(std::string words) { std::ranges::transform(words, words.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }); return words; }

// ---------------------------------------------------------------- what cannot wait

// The one thing to do now: a plate of its own, and never two.
struct Alert { std::string words, note, key, does; float seconds = 0; };
std::optional<Alert> alert_of(const HudFacts& f)
{
    if (f.missile_comes) {
        Alert a = {"Missile", "on its way to you", "", "", f.missile_in};
        if (f.flares > 0) a.key = "C", a.does = "flare"; else if (f.charges >= 1) a.key = "Ctrl", a.does = "burst"; else a.note = "turn away from it";
        return a;
    }
    if (f.in_line > 1) return Alert{"You are in its line", "fly out of it", "", ""};
    if (f.dock.on && !f.dock.held && f.speed > f.dock.limit * 1.12f) return Alert{std::format("Slower: {:.0f} m/s", f.dock.limit), "this close to a berth", "S", "brake"};
    if (f.outside > 0 && f.end == HudFacts::End::None) return Alert{"Too far away", "turn back", "", "", std::max(f.outside_most - f.outside, 0.5f)};
    if (f.caught == HudFacts::Caught::Hunted) return Alert{std::format("{} {} behind you", f.raiders, small_letters(f.rank)), how_far(static_cast<double>(f.behind)) + " away", "", ""};
    return {};
}
// What he has to know besides, a line each: with his weapons, and with what protects him.
struct Trouble { std::string words; bool bad = true; };
std::vector<Trouble> troubles_of(const HudFacts& f)
{
    std::vector<Trouble> out;
    if (f.loads > 0) out.push_back({f.cruise ? "Cruise   hold J: full drive" : "Full drive", false});
    if (f.overheated) out.push_back({f.turrets >= 0 ? "Guns hot" : "Laser hot"});
    else if (f.dry) out.push_back({"No energy"});
    else if (f.dazzled > 0 && f.armed > 0) out.push_back({"Flare, aim by hand"});
    if (f.enemies > 0 && (f.shield < 0.25f || f.hull < 0.34f)) {
        std::string is = f.shield < 0.25f ? f.open ? "Shield off" : std::format("Shield {:.0f} %", 100 * f.shield) : "";
        if (f.hull < 0.34f) is += (is.empty() ? "" : "   ") + std::format("Hull {:.0f} %", 100 * f.hull);
        out.push_back({is});
    }
    if (f.in_line == 1) out.push_back({"Close to its line"});
    if (f.under_way && f.fuel < 0.2f && !f.purse.empty() && (f.armed > 0 || f.fuel < 0.02f)) out.push_back({f.fuel < 0.02f ? "Tank empty" : std::format("Fuel {:.0f} %", 100 * f.fuel)});
    return out;
}

// book-begin: alert
// m: the middle of its upper edge. Returns where it ends.
float plate(const Alert& a, Pen& pen, vec2 m, float beats)
{
    const DisplayLook& l = look();
    const float u = one(pen);
    const std::string seconds = a.seconds > 0 ? std::format("{:.0f}", std::ceil(a.seconds)) : "";
    if (l.kind == LookKind::Ice) {                                  // words in the open, and the seconds as large as anything
        const Letters large = sized(l.type.name, 38), small = sized(l.type.sentence, 30), huge = sized(l.type.huge, 92);
        const std::string words = a.words == "Missile" ? "Missile coming" : a.words;
        const float left = std::max({pen.wide(words, large), a.key.empty() ? pen.wide(a.note, small) : 0, a.key.empty() ? 0 : pen.wide(a.key + a.does, small) + 60 * u}), right = seconds.empty() ? 0 : 70 * u + pen.wide(seconds, huge) + 40 * u, x = m.x - 0.5f * (left + right);
        pen.air({x - 50 * u, m.y - 30 * u}, {x + left + right + 50 * u, m.y + 126 * u});
        pen.open({x, m.y + 20 * u}, large, faded(l.danger, 0.80f + 0.20f * beats), words);
        if (a.key.empty()) pen.open({x, m.y + 76 * u}, small, l.title, a.note); else pen.sentence({x, m.y + 76 * u}, small, l.title, a.key + ": " + a.does);
        if (!seconds.empty()) pen.open({x + left + 70 * u, m.y + 46 * u}, huge, l.danger, seconds), pen.open({x + left + 82 * u + pen.wide(seconds, huge), m.y + 64 * u}, sized(l.type.figure, 40), l.danger, "s");
        return m.y + 116 * u;
    }
    if (l.kind == LookKind::Ember) {                                // a plate between two lines; the seconds as parts of a ring
        const Letters large = sized(l.type.name, 36), small = sized(l.type.label, 28), key = sized(l.type.button, 34);
        const float ring = seconds.empty() ? 30 * u : 112 * u, cap = a.key.empty() ? 0 : std::max(58 * u, pen.wide(a.key, key) + 28 * u), does = a.key.empty() ? 0 : 44 * u + cap + 16 * u + pen.wide(a.does, key);
        const float w = ring + std::max(pen.wide(a.words, large), pen.wide(a.note, small)) + does + 30 * u, x = m.x - w / 2, h = 104 * u;
        pen.list.AddRectFilled({x, m.y}, {x + w, m.y + h}, IM_COL32(24, 6, 3, 212));
        for (const float y : {m.y, m.y + h - 3 * u}) pen.list.AddRectFilled({x, y}, {x + w, y + 3 * u}, l.danger);
        if (!seconds.empty()) {
            const int parts = std::clamp(static_cast<int>(std::ceil(a.seconds)), 1, 12);
            for (int i = 0; i < parts; ++i) pen.curve({x + 59 * u, m.y + h / 2}, 32 * u, (static_cast<float>(i) + 0.06f) / static_cast<float>(parts), (static_cast<float>(i) + 0.94f) / static_cast<float>(parts), faded(l.danger, 0.6f + 0.4f * beats), 9);
            pen.write({x + 59 * u, m.y + h / 2}, sized(l.type.name, seconds.size() > 1 ? 29.0f : 33.0f), l.title, seconds, 0.5f);
        }
        pen.write({x + ring, m.y + 35 * u}, large, l.title, a.words), pen.write({x + ring, m.y + 75 * u}, small, l.text, a.note);
        if (!a.key.empty()) {
            const float k = x + w - 30 * u - pen.wide(a.does, key) - 16 * u - cap;
            pen.list.AddRect({k, m.y + 23 * u}, {k + cap, m.y + 81 * u}, l.title, 6 * u, 0, 3 * u);
            pen.write({k + cap / 2, m.y + h / 2}, key, l.title, a.key, 0.5f), pen.write({k + cap + 16 * u, m.y + h / 2}, key, l.title, a.does);
        }
        return m.y + h;
    }
    // One plate of the one colour, black words on it; it flashes.
    const Letters large = sized(l.type.name, 32);
    const std::string words = seconds.empty() ? a.key.empty() ? a.words + ", " + a.note : a.words : a.words + " in " + seconds + " s";
    const float cap = a.key.empty() ? 0 : std::max(42 * u, pen.wide(a.key, l.type.key) + 24 * u), w = 22 * u + 50 * u + pen.wide(words, large) + (a.key.empty() ? 0 : 30 * u + cap + 12 * u + pen.wide(a.does, large)) + 20 * u, x = m.x - w / 2, h = 72 * u, y = m.y + 34 * u;
    pen.list.AddRectFilled({x, y}, {x + w, y + h}, faded(l.button, 0.80f + 0.20f * beats));
    pen.emblem({x + 40 * u, y + h / 2}, 38 * u, "danger", l.on_button), pen.write({x + 72 * u, y + h / 2}, large, l.on_button, words);
    if (!a.key.empty()) {
        const float k = x + 72 * u + pen.wide(words, large) + 30 * u;
        pen.list.AddRect({k, y + 15 * u}, {k + cap, y + 57 * u}, l.on_button, 4 * u, 0, 2.5f * u);
        pen.write({k + cap / 2, y + h / 2}, l.type.key, l.on_button, a.key, 0.5f), pen.write({k + cap + 12 * u, y + h / 2}, large, l.on_button, a.does);
    }
    return y + h;
}
// book-end: alert

// Below the sight, where he looks: the plate (in Ice it stands at the top), then the lines. It makes way for the target, as far as there is room.
void troubles(const HudFacts& f, Pen& pen, const std::optional<Alert>& alert, const std::optional<SeenBox>& target, Taken& taken)
{
    const DisplayLook& l = look();
    const std::vector<Trouble> all = troubles_of(f);
    const bool here = alert && l.kind != LookKind::Ice;
    if (!here && all.empty()) return;
    const float u = one(pen), beats = 0.5f + 0.5f * std::sin(9 * f.since_begin), mid = 0.5f * pen.size.x;
    float y = 0.5f * pen.size.y + 92 * u;
    const float high = (here ? 104 * u : 0) + 42 * u * static_cast<float>(std::min<size_t>(all.size(), here ? 2 : 3));
    if (target && target->high.x > mid - 300 * u && target->low.x < mid + 300 * u && target->low.y < y + high && target->high.y > y - 30 * u) {
        // Below the target, if that is close enough to the sight; else above the sight, if the target is not there too.
        if (const float below = target->high.y + 62 * u; below <= y + 96 * u) y = below;
        else if (target->low.y > 0.5f * pen.size.y - 60 * u) y = 0.5f * pen.size.y - 92 * u - high;
        else y += 96 * u;
    }
    const int from = pen.list.VtxBuffer.Size;
    if (here) y = plate(*alert, pen, {mid, y}, beats);
    y += (here ? 30 : 32) * u;
    size_t lines = 0;
    for (const Trouble& t : all) {
        if (++lines > (here ? 2 : 3)) break;
        const Letters type = sized(l.type.button, 32);               // the strong letters of each look: red on a cloud is hard to read
        const float w = pen.wide(t.words, type);
        for (const float share : {1.0f, 0.8f}) pen.air({mid - w / 2 - 70 * u, y - 40 * u}, {mid + w / 2 + 70 * u, y + 40 * u}, share);
        pen.sentence({mid, y}, type, t.bad ? faded(l.danger, 0.82f + 0.18f * beats) : l.title, t.words, 0.5f), y += 42 * u;
    }
    taken.take_drawn(pen, from);
}

// ---------------------------------------------------------------- the top of the picture: what he is about

struct Column {
    const HudFacts& f;
    Pen& pen;
    const DisplayLook& l = look();
    const float u = one(pen);
    const float mid = 0.5f * pen.size.x;
    float y = 54 * u, share = 1;

    void say(const std::string& words, const Letters& type, ImU32 c)
    {
        const float w = pen.wide(words, type), high = pen.unit(type.high);
        pen.air({mid - w / 2 - 70 * u, y - high - 4 * u}, {mid + w / 2 + 70 * u, y + high + 4 * u}, share);
        pen.sentence({mid, y}, type, faded(c, share), words, 0.5f), y += 1.40f * high;
    }
    // With a sign before it: what it is about.
    void about(ThingSign sign, const std::string& words, const Letters& type, ImU32 c)
    {
        const float w = pen.wide(words, type) + 36 * u, high = pen.unit(type.high);
        pen.air({mid - w / 2 - 70 * u, y - high - 4 * u}, {mid + w / 2 + 70 * u, y + high + 4 * u}, share);
        thing_sign(pen, {mid - w / 2 + 12 * u, y}, 11 * u, sign), pen.open({mid - w / 2 + 36 * u, y}, type, faded(c, share), words), y += 1.40f * high;
    }
    // Something has come of something: an angle that points up or down before it.
    void news(const std::string& words, bool good)
    {
        const Letters type = sized(l.type.sentence, 31);
        const float w = pen.wide(words, type) + 36 * u;
        pen.air({mid - w / 2 - 70 * u, y - 34 * u}, {mid + w / 2 + 70 * u, y + 34 * u}, share);
        const vec2 m = {mid - w / 2 + 11 * u, y};
        const float s = good ? 1.0f : -1.0f;
        const ImVec2 shape[] = {pen.at(m + vec2(0, -10 * s) * u), pen.at(m + vec2(11, 9 * s) * u), pen.at(m + vec2(-11, 9 * s) * u)};
        pen.list.AddConvexPolyFilled(shape, 3, good ? l.own : l.danger), pen.open({mid - w / 2 + 36 * u, y}, type, good ? l.title : l.danger, words), y += 44 * u;
    }
};

void column(const HudFacts& f, Pen& pen, const std::optional<Alert>& alert, const std::optional<SeenBox>& target, Taken& taken)
{
    Column c{f, pen};
    const DisplayLook& l = look();
    const float u = c.u;
    const Letters head = sized(l.type.name, 34), sentence = sized(l.type.sentence, 30);
    const int from = pen.list.VtxBuffer.Size;
    // Nothing may cover the target: as long as it flies behind these words they are faint.
    if (target && target->low.y < 150 * u && target->low.x < c.mid + 330 * u && target->high.x > c.mid - 330 * u) c.share = 0.45f;

    const auto goal = std::ranges::find_if(f.goals, &HudFacts::Goal::chosen);
    const bool tasks = !f.tasks.empty() && f.loads <= 0, free_ = f.night.empty() && f.practice.empty(), fights = f.enemies > 0 && f.armed > 0, docks = f.dock.on;
    if (f.air >= 0) { const int left = static_cast<int>(std::ceil(f.air)); c.say(std::format("Life support out, air for {}:{:02}", left / 60, left % 60), head, left <= 30 && std::fmod(f.since_begin, 1.0f) > 0.55f ? l.title : l.danger); }
    if (f.night.size() > 1) c.about(ThingSign::Task, capital_first(f.night), head, l.goal);
    else if (!f.practice.empty()) c.say(capital_first(f.practice), sentence, l.title);
    else if (f.end == HudFacts::End::None && !f.under_way && f.enemies > 0) c.say(std::format("Wave {} of {}, {} {}", f.wave, f.waves, f.enemies, f.enemies == 1 ? "enemy" : "enemies"), sentence, l.title);
    else if (f.end == HudFacts::End::None && !f.under_way && f.wave < f.waves) c.say(std::format("Wave {} of {} in {:.0f}", f.wave + 1, f.waves, std::ceil(f.next_wave)), sentence, l.title);
    if (f.ward.on) {                                                // how she is whom he guards
        const Letters small = sized(l.type.label, 27);
        const bool shield = f.ward.shield > 0;
        const float wide = 290 * u, name = pen.wide("Meridian", small) + 18 * u, x = c.mid - (wide + name) / 2;
        pen.air({x - 60 * u, c.y - 34 * u}, {x + name + wide + 60 * u, c.y + 34 * u});
        pen.open({x, c.y}, small, l.text, "Meridian"), pen.meter({x + name, c.y - 8 * u}, wide, shield ? f.ward.shield : f.ward.hull, shield ? l.own : hull_ink(f.ward.hull)), c.y += 46 * u;
    }
    if (alert && l.kind == LookKind::Ice) c.y = plate(*alert, pen, {c.mid, c.y + (c.y > 60 * u ? 10 : 54) * u}, 0.5f + 0.5f * std::sin(9 * f.since_begin)) + 26 * u;
    if (f.under_way && free_ && !docks) {
        for (const HudFacts::Task& t : f.tasks) if (tasks) c.about(ThingSign::Task, std::format("{}, {}{}", capital_first(t.name), how_far(t.metres), t.note.empty() ? "" : ", " + t.note), sentence, l.goal);
        if (tasks && f.enemies > 0) c.say(std::format("{} {}   {}", f.enemies, f.enemies == 1 ? "raider" : "raiders", f.fast ? "the drive lets go when you are there" : f.drive_out > 0 ? "they are coming for you" : nearest_enemy(f) > 2500 ? "tap J: cruise to them" : "J: flee"), sentence, l.title);
        if (f.carried) {
            const HudFacts::Neighbour* next = nullptr;
            for (const HudFacts::Neighbour& n : f.neighbours) if (!n.patrol && (!next || n.seconds < next->seconds)) next = &n;
            c.say(next ? std::format("Highway, {} in {:.0f} s", next->name, std::ceil(next->seconds)) : "Highway", head, l.title), c.say("steer out, or S: leave", sentence, l.text);
        }
        if (goal != f.goals.end() && !tasks && !f.carried) {
            // Where he goes stands at the right, and beside its mark; here only what to do for it. With his weapons out and somebody before him nobody has to be told that he may fight.
            if (const std::string advice = goal_advice(f, *goal); !advice.empty() && f.caught != HudFacts::Caught::Hunted && !(fights && f.loads <= 0 && !f.hints) && (f.hints || f.fast || f.loads > 0 || f.enemies > 0 || f.dead > 0.02f || f.caught != HudFacts::Caught::No)) c.say(capital_first(advice), sentence, l.title);
            if (f.hints && std::ranges::any_of(f.gates, &HudFacts::Gate::to_goal) && f.enemies == 0 && f.loads <= 0) c.say("or through the rings of the lane, 25 s", sentence, l.own);
        }
        for (const HudFacts::Gate& g : f.gates) if (g.back_in) c.say(g.dark ? std::format("Lane {}, dark until the raiders are gone", how_far(g.metres)) : std::format("Back into the lane, {}", how_far(g.metres)), sentence, g.dark ? l.danger : l.own);
    }
    if (f.says_share > 0 && !f.says.empty() && !docks) c.say(capital_first(f.says), sentence, faded(l.title, 2 * f.says_share));
    for (const auto& [words, good] : f.tidings) c.news(words, good);
    for (const auto& [who, by] : f.news) c.news(std::format("{} {}{}", who, by > 0 ? "+" : "", by), by >= 0);
    taken.take_drawn(pen, from);
}

// ---------------------------------------------------------------- from behind the ship

// The same instruments as in the seat, at the lower edge: at the left his ship, in the middle the radar between how fast he is and what he has left, at the right whom he fights or where he goes.
void from_behind(const HudFacts& f, Pen& pen, Taken& taken)
{
    const DisplayLook& l = look();
    const float u = one(pen), mid = 0.5f * pen.size.x, half = mid / u, low = pen.size.y, top = low - 276 * u, side = mid - std::min(half - 96, 1480.0f) * u;
    const bool talks = !f.choices.empty(), wide_ = half > 1180, ember = l.kind == LookKind::Ember, ice = l.kind == LookKind::Ice;
    const Letters label = sized(l.type.label, 27);
    // Clouds and rings are as bright as the numbers. It gets dark slowly from above, or it would look like a box.
    const ImU32 dark = faded(l.ground | IM_COL32_A_MASK, 0.72f), none = dark & ~IM_COL32_A_MASK;
    pen.list.AddRectFilledMultiColor({0, low - 500 * u}, {pen.size.x, low - 220 * u}, none, none, dark, dark), pen.list.AddRectFilled({0, low - 220 * u}, pen.at(pen.size), dark);
    const int from = pen.list.VtxBuffer.Size;
    const vec2 r = vec2(134, 42) * u;
    // His ship. While he talks the words hang here, and only the numbers stay.
    const bool ring = wide_ && !talks;
    const float numbers = (ice ? 318 : ember ? 236 : kSignalNumbers) * u, x = ring ? side + 2 * r.x + 36 * u : side, y = talks ? low - (ember ? 158 : 130) * u : top;
    if (ring && f.own.outline) hud_body(f.own, pen, {side, top - 6 * u}, {side + 2 * r.x, low - 34 * u});       // something is broken: what, and where
    else if (ring) ship_in_ring(pen, {side + r.x, low - 124 * u}, r, 2.0f * r.x, f, f.own_ship, true);
    const float high = shield_and_hull(pen, {x, y}, numbers, f.shield, ember || ice ? shield_ink(f) : f.open || f.shield < 0.25f ? l.danger : l.own, f.hull, l.kind == LookKind::Signal ? f.hull < 0.34f ? l.danger : l.title : hull_ink(f.hull), f.open);
    if (!talks) {
        float a = x;
        for (const auto& [name, n] : {std::pair<const char*, uint32_t>{missiles_called(f.arms), f.missiles}, {"Flares", f.flares}}) {
            if (!f.racks && name != std::string_view("Flares")) continue;
            pen.write({a, y + high + 30 * u}, label, l.label, name), a = pen.quantity({a + pen.wide(name, label) + 12 * u, y + high + 28 * u}, sized(l.type.number, 34), n ? l.title : l.quiet, std::format("{}", n), "", label, l.label) + 30 * u;
        }
        hurt_rows(f, pen, {x, y + high + 72 * u}, numbers, 2);
    }
    // In the middle.
    const vec2 centre = {mid, low - (ember ? 172 : 140) * u}, disc = ember ? vec2(236, 80) * u : vec2(228, 78) * u;
    radar(f, pen, centre, disc);
    if (ember) {
        speed_dial(f, pen, {mid - 388 * u, low - 138 * u}, 116 * u), energy_dial(f, pen, {mid + 388 * u, low - 138 * u}, 116 * u);
        pen.write({mid - 232 * u, low - 42 * u}, sized(l.type.label, 26), l.text, "Power"), power_cells(f, pen, {mid - 232 * u + 96 * u, low - 62 * u}, 368 * u, false);
    } else {
        speed(f, pen, {mid - 524 * u, top + (ice ? 76 : 86) * u}, 256 * u);
        const float begins = mid + 272 * u, wide = 232 * u;
        if (f.charges_most > 0) pen.write({begins, top + 18 * u}, label, ice ? l.label : l.text, ice ? "Burst" : "burst"), bursts(f, pen, {begins + wide, top + 18 * u}, 0.92f);
        power_cells(f, pen, {begins, top + 62 * u}, wide, true);
    }
    // At the right.
    const float right = pen.size.x - side, words = (ice ? 318 : ember ? 236 : kSignalNumbers) * u, at = wide_ ? right - 2 * r.x - 36 * u - words : right - words;
    const vec2 there = {right - r.x, low - 124 * u};
    if (f.dock.on) dock_words(f, pen, {{right - 430 * u, top}, 430 * u});
    else if (f.theirs.outline) {
        target_words(f, pen, {{at, top}, words});
        if (wide_) ship_in_ring(pen, there, r, 2.0f * r.x, f, f.theirs, false);
        if (f.hints) pen.sentence({right, top - 30 * u}, label, l.text, "N: next part", 1);
    } else {
        course_words(f, pen, {{at, top + 4 * u}, words});
        if (const HoloPicture picture = course_picture(f); picture && wide_) thing_in_ring(pen, there, r, 1.7f * r.x, picture);
    }
    taken.take({0, top - 20 * u}, pen.size), taken.take_drawn(pen, from);
    if (!talks && !f.keys) {
        const int list = pen.list.VtxBuffer.Size;
        const float high = weapons(f, pen, {}, 270 * u, false);            // guns with long names take two lines each
        const vec2 a = {side, top - std::max((ice ? 380 : 270) * u, high + 26 * u)};
        pen.air(a - 50 * u, a + vec2(340 * u, std::max((ice ? 350 : 240) * u, high)), 0.9f), weapons(f, pen, a, 270 * u);
        taken.take_drawn(pen, list);
    }
}

// Two arcs beside the sight: his shield, and the energy for his weapons. Only in Signal, and only while there is something to lose.
void arcs(const HudFacts& f, Pen& pen, Taken& taken)
{
    const DisplayLook& l = look();
    if (l.kind != LookKind::Signal || (f.armed <= 0 && f.enemies == 0 && f.shield > 0.99f)) return;
    const float u = one(pen), r = 300 * u;
    const vec2 m = pen.size * 0.5f;
    const Letters number = sized(l.type.figure, 50), label = sized(l.type.label, 27);
    const auto arc = [&](bool left, float radius, float share, ImU32 c, float thick) {
        const float side = left ? 0.75f : 0.25f, half = 24.0f / 360;
        pen.curve(m, radius, side - half, side + half, faded(c, 0.45f), 3);
        left ? pen.curve(m, radius, side - half, side - half + 2 * half * std::clamp(share, 0.0f, 1.0f), c, thick) : pen.curve(m, radius, side + half - 2 * half * std::clamp(share, 0.0f, 1.0f), side + half, c, thick);
    };
    const bool bare = f.open || f.shield < 0.25f;
    const ImU32 shield = bare ? l.danger : l.own, energy = f.dry || f.store < 0.2f ? l.danger : l.title;
    pen.air(m + vec2(-440, 100) * u, m + vec2(-232, 236) * u);
    if (f.armed > 0) pen.air(m + vec2(232, 100) * u, m + vec2(440, f.heat > 0.02f ? 276 : 236) * u);
    arc(true, r, f.open ? 0 : f.shield, shield, 8);
    pen.open(m + vec2(-274, 156) * u, number, shield, f.open ? "off" : std::format("{:.0f}", 100 * f.shield), 1), pen.open(m + vec2(-274, 196) * u, label, shield, "shield", 1);
    taken.take(m + vec2(-400, 126) * u, m + vec2(-262, 214) * u);
    if (f.armed <= 0) return;
    if (f.turrets < 0) arc(false, r, f.store, energy, 8), pen.open(m + vec2(274, 156) * u, number, energy, std::format("{:.0f}", 100 * f.store)), pen.open(m + vec2(274, 196) * u, label, energy, "energy");
    if (f.heat > 0.02f) {
        const ImU32 hot = f.heat > 0.8f || f.overheated ? l.danger : l.text;
        arc(false, r + 22 * u, f.heat, hot, 5), pen.open(m + vec2(274, 234) * u, label, hot, std::format("heat {:.0f}", 100 * f.heat));
    }
    taken.take(m + vec2(262, 126) * u, m + vec2(400, 250) * u);
}

// What he has, and what he has promised: at the upper right, while nobody shoots. Seated it stands on the screens at his sides.
void purse(const HudFacts& f, Pen& pen, Taken& taken)
{
    if (f.seated || f.enemies > 0 || f.armed > 0 || f.purse.empty() || f.dock.on) return;
    const DisplayLook& l = look();
    const float u = one(pen), x = pen.size.x - 96 * u;
    const Letters name = sized(l.type.sentence, 29), note = sized(l.type.label, 26);
    float wide = std::max(pen.wide(f.purse, sized(l.type.name, 33)), pen.wide("Hold " + f.hold, note));
    const size_t shown = std::min<size_t>(f.jobs.size(), 4);
    for (size_t i = 0; i < shown; ++i) wide = std::max({wide, pen.wide(f.jobs[i].first, name), pen.wide(f.jobs[i].second, note)});
    const int from = pen.list.VtxBuffer.Size;
    pen.air({x - wide - 60 * u, 20 * u}, {pen.size.x, (150 + 84 * static_cast<float>(shown)) * u});
    pen.open({x, 56 * u}, sized(l.type.name, 33), l.value, f.purse, 1), pen.open({x, 96 * u}, note, l.label, "Hold " + f.hold, 1);
    float y = 152 * u;
    for (size_t i = 0; i < shown; ++i, y += 84 * u) {
        const bool done = f.jobs[i].second.starts_with("DONE");
        pen.open({x, y}, name, l.title, f.jobs[i].first, 1);
        pen.open({x, y + 35 * u}, note, done ? l.goal : l.label, done ? "Done, " + f.jobs[i].second.substr(f.jobs[i].second.find_first_not_of(' ', 4)) : f.jobs[i].second, 1);
    }
    if (shown < f.jobs.size()) pen.open({x, y}, note, l.label, std::format("and {} more", f.jobs.size() - shown), 1);
    taken.take_drawn(pen, from);
}

// ---------------------------------------------------------------- torn out of fast flight

// Raiders pull: who wins just now, and where to hold the nose.
void caught(const HudFacts& f, Pen& pen, Taken& taken)
{
    if (f.caught != HudFacts::Caught::Pulls) return;
    const DisplayLook& l = look();
    const float u = one(pen), blinks = 0.55f + 0.45f * std::sin(11 * f.since_begin);
    const vec2 middle = pen.size * 0.5f;
    const vec3 eye = vec3(glm::inverse(f.view)[3]);
    const EdgeMark way = edge_mark(pen.view_proj, eye + 1000.0f * f.way_out, pen.size, 0.12f), nose = edge_mark(pen.view_proj, eye + 1000.0f * f.nose, pen.size, 0.1f);
    const bool holds = f.held > 0.99f;
    const float r = std::tan(glm::radians(9.0f)) * std::abs(pen.view_proj[1][1]) * middle.y;       // whoever is in it holds with all strength
    if (way.inside) {
        pen.curve(way.at, r, 0, 1, l.own, holds ? 9.0f : 4.5f), pen.curve(way.at, r * 0.12f, 0, 1, l.own, 3);
        for (const vec2 d : {vec2(1, 0), vec2(-1, 0), vec2(0, 1), vec2(0, -1)}) pen.stroke(way.at + d * r * 1.05f, way.at + d * r * 1.25f, l.own, 4.5f);
    }
    // From the nose to it: the way in which one has to pull.
    if (const vec2 off = way.at - nose.at; glm::length(off) > r) {
        const vec2 to = off / glm::length(off), side = {-to.y, to.x};
        for (int i = 1; i <= 3; ++i) { const vec2 tip = nose.at + to * (50 + 29 * static_cast<float>(i)) * u; pen.stroke({tip + 20 * u * (side - to), tip, tip - 20 * u * (side + to)}, l.own, 4.5f); }
    }
    pen.curve(nose.at, 17 * u, 0, 1, l.title, 3);
    // Ours from the left, theirs from the right; where they meet it is decided.
    const vec2 jolt = f.jerk * 14 * u * vec2(std::sin(97 * f.since_begin), std::cos(83 * f.since_begin)), wide = vec2(660, 26) * u, from = vec2(middle.x - wide.x / 2, middle.y + 196 * u) + jolt;
    const float meet = from.x + wide.x * std::clamp(f.balance, 0.0f, 1.0f);
    const Letters label = sized(l.type.name, 30);
    pen.air(from - vec2(190, 76) * u, from + wide + vec2(220, 50) * u);
    pen.list.AddRectFilled(pen.at(from), {meet, from.y + wide.y}, l.own);
    for (float x = meet; x < from.x + wide.x; x += 13 * u) pen.list.AddRectFilled({x, from.y}, {std::min(x + 8 * u, from.x + wide.x), from.y + wide.y}, f.balance < 0.3f ? faded(l.danger, blinks) : l.danger);           // theirs is broken into strokes
    pen.list.AddRectFilled({meet - 3 * u, from.y - 14 * u}, {meet + 3 * u, from.y + wide.y + 14 * u}, l.title);
    pen.open({from.x - 22 * u, from.y + wide.y / 2}, label, l.own, "You", 1), pen.open({from.x + wide.x + 22 * u, from.y + wide.y / 2}, label, l.danger, "Raiders");
    if (f.balance < 0.3f) pen.open({middle.x, from.y - 44 * u}, label, faded(l.danger, 0.4f + 0.6f * blinks), "They are tearing you out", 0.5f);
    taken.take(from - vec2(190, 76) * u, from + wide + vec2(220, 50) * u);
}

// ---------------------------------------------------------------- the keys

void keys(const HudFacts& f, Pen& pen, Taken& taken)
{
    const DisplayLook& l = look();
    const float u = one(pen), row = 41 * u, column_ = std::min(520 * u, 0.25f * pen.size.x - 90 * u);
    using Key = std::pair<const char*, std::string>;
    const bool large = f.turrets >= 0;
    std::vector<Key> fly = {{"Mouse", "turn and aim"}, {"W S", "speed"}, {"A D", "sideways"}, {"Q E", "roll"}, {"Shift", "boost"}, {"Ctrl", "burst; A, D, S: that way"}, {"Space", "hold to drift"}};
    if (f.under_way) fly.push_back({"J", "cruise; hold: full drive"}), fly.push_back({"G", "next goal"}), fly.push_back({"H", "hail, ask to dock"});
    for (const Key& k : {Key{"Wheel", "hold: look around"}, {"V P L", "view, pause, sharpness"}, {"M", "another look of the displays"}, {"K", "this list"}}) fly.push_back(k);
    std::vector<Key> fight = {{"Left", large ? "all turrets at your target" : f.guns_first.empty() ? "nothing in this group" : f.guns_first}, {"Right", large ? "long gun" : f.guns_second.empty() ? "nothing in this group" : f.guns_second}, {"U", "next group of guns"}, {"R", "missile, once it is ready"}, {"C", "flare"}, {"F", "weapons out, or in"},
                              {"B", f.ability.empty() ? "nothing in this ship" : f.ability}, {"T", "choose a ship or a station"}, {"N", "next part of a ship"}, {"1 2 3", "power to engines, weapons, shield"}, {"4", "power evenly"}};
    if (!f.racks) std::erase_if(fight, [](const Key& k) { return std::string_view(k.first) == "R"; });
    if (f.under_way) fight.push_back({"X", "hold to scan"});
    const vec2 a = {std::max(60 * u, 0.5f * pen.size.x - 1210 * u), (!f.seated && f.radio.fades > 0 ? 390 : 236) * u}, b = a + vec2(2 * column_, 62 * u + row * static_cast<float>(std::max(fly.size(), fight.size())));
    pen.behind(a - 60 * u, b + 60 * u, 50 * u);
    for (int i = 0; i < 2; ++i) {
        const float x = a.x + static_cast<float>(i) * (column_ + 20 * u), to = x + column_ - 20 * u;
        float y = pen.group({x, a.y + 14 * u}, to, i == 0 ? "Fly" : "Fight") + 28 * u;
        for (const auto& [name, does] : i == 0 ? fly : fight) {
            pen.tap({x, y}, name);
            Letters type = sized(l.type.sentence, 28);
            const float room = to - x - 122 * u;
            if (const float w = pen.wide(does, type); w > room) type.high *= std::max(room / w, 0.80f);
            pen.write({x + 122 * u, y}, type, l.text, does), y += row;
        }
    }
    taken.take(a - 30 * u, b + 30 * u);
}

// The edges of the picture turn red: something has hit him, or a missile comes, and whoever looks at a rock sees it as well.
void edges(const HudFacts& f, Pen& pen)
{
    const bool on = std::fmod(f.since_begin, 0.36f) < 0.24f;
    const float share = std::max(0.40f * f.hurt, f.missile_comes ? on ? 0.24f : 0.08f : 0.0f), deep = (f.hurt > 0 ? 200.0f : 54.0f) * one(pen), x = pen.size.x, y = pen.size.y;
    if (share <= 0) return;
    const ImU32 red = faded(look().danger, share), none = look().danger & ~IM_COL32_A_MASK;
    pen.list.AddRectFilledMultiColor({0, 0}, {deep, y}, red, none, none, red), pen.list.AddRectFilledMultiColor({x - deep, 0}, {x, y}, none, red, red, none);
}

void flight(const HudFacts& f, Pen& pen)
{
    const DisplayLook& l = look();
    const float u = one(pen);
    const vec2 size = pen.size, middle = size * 0.5f;
    Taken taken;
    MarkRoom room = {vec2(40 * u), size - 40 * u};
    if (f.alive) room.high.y = f.seated ? f.looks_around ? size.y - 40 * u : hood_at(f, pen) - 8 * u : size.y - 306 * u;
    const std::optional<SeenBox> target = target_box(f, pen, room);
    const std::optional<Alert> alert = f.alive ? alert_of(f) : std::nullopt;

    pen.above(true);
    if (f.alive) edges(f, pen), f.seated ? hud_cockpit(f, pen, taken) : from_behind(f, pen, taken);
    {
        // Whom he hears and to whom he talks: each screen of its own (hud_screens.cpp), in the seat a pane that floats beside the frame of the canopy, whatever the shape of the picture.
        const int from = pen.list.VtxBuffer.Size;
        if (f.seated) {
            const float side = std::max(0.5f * size.x / size.y - 0.60f, (std::max(middle.x - 1210 * u, 56 * u) + 310 * u) / size.y);          // at the right of the list of weapons
            {
                const Onto pane = hologram(f, pen, {pen.unit(0.045f), size.y - pen.unit(0.125f)}, {side, 0.70f}, 1);
                hud_talk(f, pen);
            }
            const int second = pen.list.VtxBuffer.Size;
            if (second > from) taken.take_drawn(pen, from);
            {
                const Onto pane = hologram(f, pen, {pen.unit(0.045f), pen.unit(0.120f)}, {side + 0.02f, 0.215f}, 1);
                if (!f.keys) hud_radio(f, pen);              // the list of keys hangs there
            }
            taken.take_drawn(pen, second);
        } else {
            hud_talk(f, pen), taken.take_drawn(pen, from);
            const int second = pen.list.VtxBuffer.Size;
            hud_radio(f, pen), taken.take_drawn(pen, second);
        }
    }
    column(f, pen, alert, target, taken);
    if (f.alive) {
        caught(f, pen, taken), arcs(f, pen, taken), purse(f, pen, taken);
        if (f.caught != HudFacts::Caught::Pulls) troubles(f, pen, alert, target, taken);
        if (f.loads > 0) pen.curve(middle, 79 * u, 0, std::min(f.loads, 1.0f), l.title, 5);        // a ring that closes: the drive loads
    }
    if (f.may_skip || f.skips > 0) {
        const vec2 at = {size.x - 330 * u, 62 * u};
        pen.air(at - vec2(50, 50) * u, at + vec2(300, 70) * u), pen.sentence(at, sized(l.type.sentence, 29), l.text, "hold Enter: skip");
        if (f.skips > 0) pen.meter(at + vec2(0, 32 * u), 230 * u, f.skips, l.goal);
        taken.take(at - vec2(30, 30) * u, at + vec2(270, 60) * u);
    }
    if (f.end != HudFacts::End::None) {
        const bool won = f.end == HudFacts::End::Won;
        const Letters heading = sized(l.type.heading, 110);
        pen.air(middle + vec2(-420, -330) * u, middle + vec2(420, -90) * u, 1.2f);
        pen.open(middle - vec2(0, 236 * u), heading, won ? l.title : l.danger, won ? "Won" : "Lost", 0.5f), pen.sentence(middle - vec2(0, 138 * u), sized(l.type.sentence, 34), l.text, "Enter: another round", 0.5f);
        taken.take(middle + vec2(-420, -330) * u, middle + vec2(420, -90) * u);
    } else if (f.keys && f.choices.empty() && !f.dock.on && !f.own.outline) keys(f, pen, taken);
    else if (!f.keys && f.since_begin < 7 && f.choices.empty() && !f.dock.on) {
        const vec2 at = {std::max(60 * u, middle.x - 1210 * u), (f.seated ? 600 : 750) * u};
        pen.sentence(at, sized(l.type.label, 28), faded(l.text, std::min(1.0f, 7 - f.since_begin)), "K: all keys"), taken.take(at - 24 * u, at + vec2(220, 24) * u);
    }
    pen.above(false);
    if (f.caught != HudFacts::Caught::Pulls) hud_marks(f, pen, room, taken);
    if (f.alive) hud_sight(f, pen);
}

}   // namespace

void hud_draw(const HudFacts& f, ImDrawList& list, glm::vec2 size)
{
    if (!(size.x > 0 && size.y > 0)) return;
    Pen pen{list, size, camera_projection(f.fov_y, size.x / size.y) * f.view};
    pen.out_of_focus = f.blurred;
    // With the power gone everything comes back in flickers.
    const bool there = !(f.dead > 0.02f && std::sin(47 * f.since_begin) + std::sin(29 * f.since_begin + 1) < 3.2f * f.dead - 1.2f);
    list.ChannelsSplit(2), pen.above(true);
    if (there) f.shop.on ? hud_workshop(f, pen) : f.desk.on ? hud_desk(f, pen) : flight(f, pen);
    list.ChannelsMerge();
    if (f.black > 0) list.AddRectFilled({0, 0}, {size.x, size.y}, IM_COL32(0, 0, 0, static_cast<int>(255 * std::min(f.black, 1.0f))));
    const DisplayLook& l = look();
    for (size_t i = 0; i < f.epilogue.size(); ++i) pen.write({size.x * 0.5f, size.y * (0.42f + 0.055f * static_cast<float>(i))}, sized(l.type.sentence, i == 0 ? 46.0f : 36.0f), faded(i == 0 ? l.title : l.text, f.epilogue[i].second), f.epilogue[i].first, 0.5f);
}
