#include "scenes/space/hud.h"

#include "base/camera.h"
#include "scenes/space/pen.h"
#include "scenes/space/ship_outline.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <iterator>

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
    if (f.caught == HudFacts::Caught::Pulls) return "keep the nose in the blue ring   J: let go on purpose";
    if (f.caught == HudFacts::Caught::Hunted) return "raiders are coming up behind you";
    if (f.dead > 0.02f) return "controls are coming back";
    if (f.enemies > 0 && f.loads <= 0) return std::format("{} {}   {}", f.enemies, f.enemies == 1 ? "raider" : "raiders", f.fast ? "the drive lets go when you are there" : f.drive_out > 0 ? "they are coming for you" : nearest_enemy(f) > 2500 ? "tap J: cruise to them" : "fight, or J: flee");
    for (const HudFacts::Goal& other : f.goals)
        if (other.looked_at && !other.chosen && f.fast) return "the drive brakes for the signal ahead   G: make it the goal";
    for (const HudFacts::Goal& other : f.goals)
        if (other.take) return std::format("fly to the green mark in the middle of the wreck   {:.0f} m", other.metres);
    if (f.rides > 0) return "in the lane   J: leave it";
    if (g.metres < kThere) return {};
    if (f.loads > 0) return "the drive loads: keep it ahead";
    const float ahead = glm::dot(glm::normalize(f.nose), g.towards);
    if (ahead < (f.fast ? 0.996f : 0.985f)) return f.fast ? "steer towards the yellow mark" : "turn towards the yellow mark";
    if (f.cruise && f.fast && g.metres > kWorthTheDrive) return "hold J: full drive";
    if (g.in_the_way) return "a world stands in the way: fly past its edge";
    if (f.fast) return g.signal ? "mouse to the middle: the drive holds the course and brakes by itself" : "";
    if (f.clear_in > 0) return std::format("get clear of {} first: {:.0f} m to go   Shift: boost", f.beside, std::ceil(f.clear_in / 10) * 10);
    return g.metres < kWorthTheDrive ? "tap J: cruise" : "hold J: full drive";
}

namespace {

void others(const HudFacts& f, Pen& pen)
{
    for (const HudFacts::Other& o : f.others) {
        const ImU32 colour = o.ours ? kOurs : !o.name.empty() ? kNobodysInk : kTheirs;
        const EdgeMark mark = edge_mark(pen.view_proj, o.place, pen.size);
        if (!mark.inside) {                                     // an arrow at the edge
            if (o.ours || (o.stands && !o.target)) continue;
            const glm::vec2 side = {-mark.towards.y, mark.towards.x};
            const float r = pen.unit(o.target ? 0.030f : 0.018f), strong = 1 - std::clamp(o.metres / 8000, 0.0f, 0.75f);
            const glm::vec2 tip = mark.at + mark.towards * r;
            pen.list.AddTriangleFilled(pen.at(tip), pen.at(mark.at + side * r * 0.7f - mark.towards * r * 0.3f), pen.at(mark.at - side * r * 0.7f - mark.towards * r * 0.3f), faded(colour, strong));
            if (o.target) pen.text(mark.at - mark.towards * pen.unit(0.040f), 0.024f, colour, std::format("{:.1f} km", o.metres / 1000), 0.5f, UiFace::Bold);
            continue;
        }
        const glm::vec4 clip = pen.view_proj * glm::vec4(o.place, 1);
        const float seen = o.half_long * std::abs(pen.view_proj[1][1]) / std::max(clip.w, 1.0f) * pen.size.y * 0.7f;
        const float r = std::clamp(seen, pen.unit(0.010f), pen.unit(0.12f));
        if (o.ours) {
            pen.ring(mark.at, pen.unit(0.006f), faded(colour, 0.7f));
            continue;
        }
        if (o.stands && !o.target) {                            // a small square, and what it is
            pen.corners(mark.at, std::min(r, pen.unit(0.016f)), faded(colour, 0.5f));
            pen.text(mark.at + glm::vec2(0, std::min(r, pen.unit(0.016f)) + pen.unit(0.012f)), 0.014f, faded(colour, 0.6f), o.stands);
            continue;
        }
        pen.corners(mark.at, o.target ? std::max(r, pen.unit(0.022f)) : r, faded(colour, o.target ? 1.0f : 0.75f), o.target ? (o.name.empty() ? 3.4f : 2.0f) : 1.4f);
        if (!o.target) continue;
        const float half = std::max(r, pen.unit(0.022f)), wide = std::max(2 * half, pen.unit(0.085f));
        if (o.name.empty()) {                                   // somebody to fight with: how far, and what is left of him, readable from the corner of an eye
            const glm::vec2 below = mark.at + glm::vec2(-wide / 2, half + pen.unit(0.012f));
            pen.bar(below, {wide, pen.unit(0.0095f)}, o.shield, kOurs), pen.bar(below + glm::vec2(0, pen.unit(0.0135f)), {wide, pen.unit(0.0095f)}, o.hull, kTheirs);
            const float over = f.lock > 0 ? half * (1.25f + 1.5f * (1 - std::min(f.lock, 1.0f))) : half;       // above the corners that close in
            pen.text(mark.at - glm::vec2(0, over + pen.unit(0.020f)), 0.0265f, colour, (o.stands ? std::string(o.stands) + "  " : "") + how_far(static_cast<double>(o.metres)), 0.5f, UiFace::Bold);
        }
        if (!o.name.empty() && f.choices.empty()) {
            // Who that is, in two lines beside him, on the side where there is room. While one talks to him that is said already.
            const std::string second = (o.feels >= 0 ? std::string(kFeelsWords[o.feels]) + "   " : "") + how_far(static_cast<double>(o.metres)) + (o.armed ? "   weapons out" : "");
            const bool keys = f.may_hail && f.scan <= 0;
            float wide_ = std::max({pen.width(o.name, 0.0235f, UiFace::Bold), pen.width(o.note, 0.0185f, UiFace::Medium), pen.width(second, 0.0185f), pen.unit(0.13f)});
            if (!o.hold.empty()) wide_ = std::max(wide_, pen.width(o.hold, 0.0200f));
            const float x = mark.at.x + half + pen.unit(0.014f) + wide_ > pen.size.x - pen.unit(0.03f) ? mark.at.x - half - pen.unit(0.014f) - wide_ : mark.at.x + half + pen.unit(0.014f);
            float y = std::clamp(mark.at.y - half + pen.unit(0.008f), pen.unit(0.05f), pen.size.y - pen.unit(0.24f));
            pen.shade({x - pen.unit(0.010f), y - pen.unit(0.016f)}, {x + wide_ + pen.unit(0.010f), y + pen.unit(0.058f + (o.hold.empty() ? 0.0f : 0.024f) + (keys || f.scan > 0 ? 0.027f : 0.0f))});
            pen.text({x, y}, 0.0235f, kPlain, o.name, 0, UiFace::Bold), y += pen.unit(0.0235f);
            pen.text({x, y}, 0.0185f, kSoft, o.note, 0, UiFace::Medium), y += pen.unit(0.0215f);
            pen.text({x, y}, 0.0185f, o.armed ? kWarn : o.feels < 0 || o.feels == 2 ? kPale : feels_colour(o.feels), second, 0), y += pen.unit(0.0240f);
            if (!o.hold.empty()) pen.text({x, y}, 0.0200f, o.caught ? kWarn : kGood, o.hold, 0), y += pen.unit(0.0240f);
            if (f.scan > 0) {                                   // a line that sweeps over him, and how long it still takes
                const float at = mark.at.y - half + 2 * half * std::fmod(3 * f.scan, 1.0f);
                pen.line({mark.at.x - half, at}, {mark.at.x + half, at}, faded(kGood, 0.8f), 1.6f);
                pen.bar({x, y - pen.unit(0.004f)}, {wide_, pen.unit(0.008f)}, f.scan, kGood);
            } else if (keys) {
                float to = pen.key({x, y}, "H", 0.0165f) + pen.unit(0.006f);
                pen.text({to, y}, 0.0185f, kSoft, "hail", 0), to += pen.width("hail", 0.0185f) + pen.unit(0.012f);
                if (f.may_scan) to = pen.key({to, y}, "X", 0.0165f) + pen.unit(0.006f), pen.text({to, y}, 0.0185f, kSoft, "hold: scan", 0);
            }
        }
        if (f.lock > 0 && o.name.empty()) {                                       // it closes in
            const bool ready = f.lock >= 1;
            pen.corners(mark.at, half * (1.25f + 1.5f * (1 - std::min(f.lock, 1.0f))), ready ? kWarn : kPlain, ready ? 3.4f : 1.8f);
            if (ready) pen.text(mark.at + glm::vec2(0, half + pen.unit(0.056f)), 0.0260f, kWarn, "MISSILE READY", 0.5f, UiFace::Bold);
        }
    }
    if (f.has_lead && f.armed > 0) {
        const EdgeMark lead = edge_mark(pen.view_proj, f.lead, pen.size, 0);
        if (lead.inside) {
            pen.ring(lead.at, pen.unit(0.0155f), IM_COL32(4, 20, 12, 170), 5), pen.ring(lead.at, pen.unit(0.0155f), kGood, 2.6f);
            pen.list.AddCircleFilled(pen.at(lead.at), pen.unit(0.0034f), kGood);
        }
    }
}

void bars(const HudFacts& f, Pen& pen)
{
    const glm::vec2 middle = pen.size * 0.5f;
    // Shield to the left, hull to the right, and between them how fast one is.
    const glm::vec2 wide = {pen.unit(0.315f), pen.unit(0.0175f)};
    const float low = pen.size.y - pen.unit(0.064f), left = middle.x - pen.unit(0.107f) - wide.x, right = middle.x + pen.unit(0.107f), over = low - pen.unit(0.019f), beats = 0.5f + 0.5f * std::sin(9 * f.since_begin);
    // Low, they blink and say so in large numbers: that is what a fight is about.
    const bool bare = f.shield < 0.25f || f.open, dying = f.hull < 0.34f;
    pen.bar({left, low}, wide, f.shield, f.open ? faded(kOurs, 0.30f) : kOurs), pen.bar({right, low}, wide, f.hull, dying ? kWarn : f.hull < 0.6f ? kAmber : kGood);
    if (bare) pen.list.AddRect(pen.at({left - pen.unit(0.006f), low - pen.unit(0.004f)}), pen.at({left + wide.x + pen.unit(0.006f), low + wide.y + pen.unit(0.004f)}), faded(kWarn, beats), 0, 0, 2.4f * pen.thin());
    if (dying) pen.list.AddRect(pen.at({right - pen.unit(0.006f), low - pen.unit(0.004f)}), pen.at({right + wide.x + pen.unit(0.006f), low + wide.y + pen.unit(0.004f)}), faded(kWarn, beats), 0, 0, 2.4f * pen.thin());
    const auto label = [&](float x, const std::string& words, ImU32 c, float align) { pen.text({x, over}, 0.0205f, c, words, align); };
    const auto much = [&](float x, const char* name, float share, bool bad) {
        const float to = x + pen.unit(0.004f) + pen.width(name, 0.0205f) + pen.unit(0.010f);
        label(x + pen.unit(0.004f), name, IM_COL32(169, 207, 230, 255), 0);
        if (share < 0.995f) pen.text({to, over - pen.unit(bad ? 0.004f : 0.001f)}, bad ? 0.0380f : 0.0270f, bad ? kWarn : kPlain, std::format("{:.0f}", 100 * share), 0, UiFace::Bold);
    };
    if (f.open) label(left + pen.unit(0.004f), "SHIELD OFF", kWarn, 0);
    else much(left, "SHIELD", f.shield, bare);
    much(right, "HULL", f.hull, dying);
    if (f.armed > 0 || f.arming) {
        const char* const how = f.armed >= 1 ? "WEAPONS OUT" : f.arming ? "WEAPONS" : "WEAPONS IN";
        pen.text({middle.x, low + pen.unit(0.040f)}, 0.0200f, f.armed >= 1 ? kAmber : faded(kAmber, 0.55f), how, 0.5f, UiFace::Bold);
    }
    if (f.charges_most > 0) {
        const float high = pen.unit(0.019f), long_ = high * 0.95f * static_cast<float>(f.charges_most);
        pen.charges({left + wide.x - long_, over - high / 2}, high, f.charges, f.charges_most, f.bursting);
        label(left + wide.x - long_ - pen.unit(0.010f), "burst", f.charges >= 1 ? kPlain : kSoft, 1);
    }
    if (!f.ability.empty()) {                                   // what only this ship can do: its key, its name, and when
        const bool ready = f.ability_ready >= 1;
        const float y = over - pen.unit(0.036f), x = pen.key({left + pen.unit(0.004f), y}, "B", 0.0175f) + pen.unit(0.010f);
        pen.text({x, y}, 0.0215f, f.ability_on ? kAmber : ready ? kPlain : kSoft, f.ability, 0, ready || f.ability_on ? UiFace::Bold : UiFace::Medium);
        if (!ready && !f.ability_on) pen.text({x + pen.width(f.ability, 0.0215f) + pen.unit(0.014f), y}, 0.0215f, kSoft, std::format("{} s", f.ability_in), 0, UiFace::Medium);
    }
    pen.powers({left - pen.unit(0.150f), low - pen.unit(0.052f)}, {pen.unit(0.128f), pen.unit(0.066f)}, f.power, 0.0180f, f.power_new, f.power_to);
    label(right + wide.x, (f.turrets >= 0 ? std::format("turrets {}   ", f.turrets) : std::string()) + std::format("{} {}   flares {}", f.arms.missile == Arms::Swarm ? "swarm" : f.arms.missile == Arms::Torpedo ? "torpedoes" : "missiles", f.missiles, f.flares), f.missiles ? kPlain : kSoft, 1);
    const std::string fast = how_fast(f.speed);
    const size_t gap = std::min(fast.find(' '), fast.size());
    pen.text({middle.x, low - pen.unit(0.022f)}, 0.062f, IM_COL32(255, 255, 255, 255), fast.substr(0, gap), 0.5f, UiFace::Bold);
    pen.text({middle.x, low + pen.unit(0.016f)}, 0.0205f, kSoft, capitals(fast.substr(std::min(gap + 1, fast.size()))));
    if (f.ability_on) pen.text({middle.x, low - pen.unit(0.066f)}, 0.0225f, kAmber, capitals(f.ability), 0.5f, UiFace::Bold);
    else if (f.drifting) pen.text({middle.x, low - pen.unit(0.066f)}, 0.0225f, kGood, "DRIFTING", 0.5f, UiFace::Bold);
    else if (f.bursting) pen.text({middle.x, low - pen.unit(0.066f)}, 0.0225f, kAmber, "BURST", 0.5f, UiFace::Bold);
    else if (f.fast && f.cruise) pen.text({middle.x, low - pen.unit(0.066f)}, 0.0225f, kGood, f.limit > 0 ? std::format("CRUISE   limit {:.0f} m/s", std::round(f.limit / 50) * 50) : "CRUISE", 0.5f, UiFace::Bold);
    else if (f.boosting) pen.text({middle.x, low - pen.unit(0.066f)}, 0.0225f, kAmber, "BOOST", 0.5f, UiFace::Bold);
}

void own_ship(const HudFacts& f, Pen& pen)
{
    const glm::vec2 middle = pen.size * 0.5f, pointer = middle + glm::vec2(f.pointer.x, -f.pointer.y) * middle.y;
    // Where the ship will turn to, and where its weapons shoot.
    if (!f.looks_around) pen.line(middle + (pointer - middle) * 0.12f, middle + (pointer - middle) * 0.9f, faded(kDim, 0.45f));
    if (!f.looks_around) pen.ring(pointer, pen.unit(0.007f), kPlain, 1.3f);
    const EdgeMark aim = edge_mark(pen.view_proj, f.aim, pen.size, 0);
    const float r = pen.unit(0.020f);
    const ImU32 cross = f.overheated ? kWarn : f.helped ? kGood : kPlain;
    // The four strokes come from outside while the weapons come out, and are not there without them.
    if (f.armed > 0)
        for (const glm::vec2 d : {glm::vec2(1, 0), glm::vec2(-1, 0), glm::vec2(0, 1), glm::vec2(0, -1)}) pen.line(aim.at + d * r * (0.45f + 2.2f * (1 - f.armed)), aim.at + d * r * (1 + 2.2f * (1 - f.armed)), faded(cross, f.armed), 1.6f);
    pen.list.AddCircleFilled(pen.at(aim.at), pen.unit(0.0026f), cross);
    if (f.overheated) pen.text(aim.at + glm::vec2(0, r + pen.unit(0.026f)), 0.0245f, kWarn, f.turrets >= 0 ? "GUNS HOT" : "LASER HOT", 0.5f, UiFace::Bold);
    else if (f.dry) pen.text(aim.at + glm::vec2(0, r + pen.unit(0.026f)), 0.0245f, kWarn, "NO ENERGY", 0.5f, UiFace::Bold);
    if (f.dazzled > 0 && f.armed > 0) pen.text(aim.at - glm::vec2(0, r + pen.unit(0.026f)), 0.0245f, kWarn, "FLARE: AIM BY HAND", 0.5f, UiFace::Bold);
    if (f.helped) pen.ring(aim.at, r * 1.15f, faded(kGood, 0.8f), 1.3f);
    if (f.fixed && f.armed >= 1) {                              // where guns shoot that look where the nose does: two brackets
        const EdgeMark nose = edge_mark(pen.view_proj, f.nose_at, pen.size, 0);
        const float half = pen.unit(f.snaps ? 0.0115f : 0.0135f), foot = pen.unit(0.006f);
        const ImU32 tone = f.snaps ? kGood : kPlain;             // green: shoot
        const float thick = f.snaps ? 3.2f : 2.0f;
        for (const float s : {-1.0f, 1.0f}) {
            pen.line(nose.at + glm::vec2(s * half, -half), nose.at + glm::vec2(s * half, half), tone, thick);
            for (const float e : {-1.0f, 1.0f}) pen.line(nose.at + glm::vec2(s * half, e * half), nose.at + glm::vec2(s * (half - foot), e * half), tone, thick);
        }
        pen.list.AddCircleFilled(pen.at(nose.at), pen.unit(0.0020f), tone);
    }
    if (f.set_new > 0 && f.alive) {                             // what is on the buttons now
        const float y = middle.y + pen.unit(0.205f), fades = std::min(1.0f, f.set_new * 2);
        const std::string left = f.guns_first.empty() ? "nothing" : f.guns_first, right = f.guns_second.empty() ? "nothing" : f.guns_second;
        pen.text({middle.x, y}, 0.0205f, faded(kSoft, fades), std::format("SET {}", f.set + 1), 0.5f, UiFace::Bold);
        pen.text({middle.x - pen.unit(0.020f), y + pen.unit(0.028f)}, 0.0225f, faded(kPlain, fades), left, 1), pen.text({middle.x + pen.unit(0.020f), y + pen.unit(0.028f)}, 0.0225f, faded(kPlain, fades), right, 0);
        pen.line({middle.x, y + pen.unit(0.016f)}, {middle.x, y + pen.unit(0.040f)}, faded(kDim, fades));
    }
    if (f.hit > 0) {                                            // four short strokes from the corners: it has landed
        const float in = r * (0.75f + 0.5f * f.hit), out = in + r * 0.7f;
        for (const glm::vec2 d : {glm::vec2(1, 1), glm::vec2(-1, 1), glm::vec2(1, -1), glm::vec2(-1, -1)}) pen.line(aim.at + d * in * 0.7071f, aim.at + d * out * 0.7071f, faded(IM_COL32(255, 255, 255, 255), f.hit), 2.2f);
    }
    if (f.lance > 0) {                                          // the lance: a ring that closes, and is full when it goes
        pen.list.PathArcTo(pen.at(aim.at), r * 1.9f, -1.5708f, -1.5708f + 6.2831853f * f.lance, 40);
        pen.list.PathStroke(kAmber, 0, 2.5f * pen.thin());
    }
    if (f.turrets >= 0 && f.armed >= 1) {                       // of a corvette: a mark for each turret below, and at the left a bow that fills while the long gun loads
        for (int k = 0; k < f.turrets_all; ++k) {
            const glm::vec2 at = aim.at + glm::vec2((static_cast<float>(k) - 0.5f * static_cast<float>(f.turrets_all - 1)) * pen.unit(0.012f), r + pen.unit(0.012f));
            pen.list.AddRectFilled(pen.at(at - pen.unit(0.0035f)), pen.at(at + pen.unit(0.0035f)), k < f.turrets ? f.overheated ? kWarn : kGood : faded(kSoft, 0.35f));
        }
        const float begins = 0.74f, ends = begins + 1.66f * std::clamp(f.long_gun, 0.0f, 1.0f);
        pen.list.PathArcTo(pen.at(aim.at), r + pen.unit(0.006f), begins, ends, 24);
        pen.list.PathStroke(f.long_gun >= 1 ? kGood : faded(kPale, 0.8f), 0, 2.5f * pen.thin());
    }
    if (f.store < 0.985f && f.turrets < 0) {                    // energy at the left, from full above to empty below,
        const float from = 2.4f, to = from + 1.5f;
        pen.list.PathArcTo(pen.at(aim.at), r * 1.5f, from, to, 16), pen.list.PathStroke(faded(kSoft, 0.28f), 0, 2.5f * pen.thin());
        pen.list.PathArcTo(pen.at(aim.at), r * 1.5f, from, from + 1.5f * std::max(f.store, 0.02f), 16), pen.list.PathStroke(f.dry || f.store < 0.2f ? kWarn : kPale, 0, 2.5f * pen.thin());
    }
    if (f.heat > 0.02f) {                                       // and heat at the right
        const float to = 0.74f, from = to - 1.5f * f.heat;
        pen.list.PathArcTo(pen.at(aim.at), r * 1.5f, from, to, 16);
        pen.list.PathStroke(f.heat > 0.8f || f.overheated ? kWarn : kTheirs, 0, 2.5f * pen.thin());
    }

    // What may end the fight is said where he looks.
    if (f.enemies > 0 && (f.shield < 0.25f || f.hull < 0.34f)) {
        const float beats = 0.6f + 0.4f * std::sin(9 * f.since_begin), y = middle.y + pen.unit(f.seated ? 0.072f : 0.128f);        // in the cockpit the power hangs below
        const auto say = [&](float x, const char* what, float share, float align) {
            const std::string much = std::format("{:.0f}", 100 * share);
            const float name = pen.width(what, 0.0210f, UiFace::Bold), all = name + pen.unit(0.010f) + pen.width(much, 0.0400f, UiFace::Bold), from = x - all * align;
            pen.shade({from - pen.unit(0.014f), y - pen.unit(0.026f)}, {from + all + pen.unit(0.014f), y + pen.unit(0.026f)});
            pen.text({from, y}, 0.0210f, faded(kWarn, beats), what, 0, UiFace::Bold), pen.text({from + name + pen.unit(0.010f), y}, 0.0400f, kWarn, much, 0, UiFace::Bold);
        };
        const bool both = f.shield < 0.25f && f.hull < 0.34f;
        if (f.shield < 0.25f) say(middle.x - (both ? pen.unit(0.020f) : 0.0f), "SHIELD", f.shield, both ? 1.0f : 0.5f);
        if (f.hull < 0.34f) say(middle.x + (both ? pen.unit(0.020f) : 0.0f), "HULL", f.hull, both ? 0.0f : 0.5f);
    }
    if (f.hurt > 0) {                                           // the edges of the picture turn red
        const ImU32 red = faded(IM_COL32(255, 40, 20, 110), f.hurt), none = IM_COL32(255, 40, 20, 0);
        const float deep = pen.unit(0.16f), x = pen.size.x, y = pen.size.y;
        pen.list.AddRectFilledMultiColor({0, 0}, {deep, y}, red, none, none, red);
        pen.list.AddRectFilledMultiColor({x - deep, 0}, {x, y}, none, red, red, none);
    }
    if (f.missile_comes) {
        const bool on = std::fmod(f.since_begin, 0.36f) < 0.24f;
        pen.banner({middle.x, middle.y + pen.unit(0.185f)}, 0.050f, on ? kWarn : faded(kWarn, 0.45f), "MISSILE", UiFace::Bold);
        pen.text({middle.x, middle.y + pen.unit(0.226f)}, 0.0230f, kPlain, "C: flare   Ctrl: burst");
        const ImU32 red = faded(kWarn, on ? 0.55f : 0.15f);     // whoever looks at a rock sees it as well
        for (const float x : {0.0f, pen.size.x - pen.unit(0.007f)}) pen.list.AddRectFilled({x, 0}, {x + pen.unit(0.007f), pen.size.y}, red);
    }
}

// Raiders behind, and the pull: who wins just now, and where to hold the nose.
void caught(const HudFacts& f, Pen& pen)
{
    const glm::vec2 middle = pen.size * 0.5f;
    if (f.caught == HudFacts::Caught::No) return;
    const float blinks = 0.55f + 0.45f * std::sin(11 * f.since_begin);
    if (f.caught == HudFacts::Caught::Hunted) {
        const glm::vec2 at = {middle.x, pen.unit(0.175f)};
        for (const float low : {0.0f, 0.016f, 0.032f})
            for (const float s : {-1.0f, 1.0f}) pen.line(at + glm::vec2(0, pen.unit(low + 0.024f)), at + glm::vec2(s * pen.unit(0.030f), pen.unit(low)), faded(kWarn, blinks), 3);
        pen.text(at - glm::vec2(0, pen.unit(0.028f)), 0.036f, kWarn, std::format("{} {} BEHIND   {:.1f} km", f.raiders, f.rank, f.behind / 1000));
        return;
    }
    const glm::vec3 eye = glm::vec3(glm::inverse(f.view)[3]);
    const EdgeMark way = edge_mark(pen.view_proj, eye + 1000.0f * f.way_out, pen.size, 0.12f), nose = edge_mark(pen.view_proj, eye + 1000.0f * f.nose, pen.size, 0.1f);
    constexpr ImU32 kWayOut = IM_COL32(90, 190, 255, 255);
    const ImU32 ring = f.held > 0.99f ? kGood : kWayOut;
    const float r = std::tan(glm::radians(9.0f)) * std::abs(pen.view_proj[1][1]) * middle.y;       // whoever is in it holds with all strength
    if (way.inside) {
        pen.ring(way.at, r, ring, 3.2f), pen.ring(way.at, r * 0.12f, ring, 2);
        for (const glm::vec2 d : {glm::vec2(1, 0), glm::vec2(-1, 0), glm::vec2(0, 1), glm::vec2(0, -1)}) pen.line(way.at + d * r * 1.05f, way.at + d * r * 1.25f, ring, 3);
    }
    // From the nose to it: the way in which one has to pull.
    if (const glm::vec2 off = way.at - nose.at; glm::length(off) > r) {
        const glm::vec2 to = off / glm::length(off), side = {-to.y, to.x};
        for (int i = 1; i <= 3; ++i) {
            const glm::vec2 tip = nose.at + to * (pen.unit(0.035f) + pen.unit(0.020f) * static_cast<float>(i));
            for (const float s : {-1.0f, 1.0f}) pen.line(tip, tip + (s * side - to) * pen.unit(0.014f), kWayOut, 3);
        }
    }
    pen.ring(nose.at, pen.unit(0.012f), kPlain, 2);
    // Ours from the left, theirs from the right; where they meet it is decided.
    const glm::vec2 jolt = f.jerk * pen.unit(0.010f) * glm::vec2(std::sin(97 * f.since_begin), std::cos(83 * f.since_begin)), wide = {pen.unit(0.46f), pen.unit(0.020f)}, from = glm::vec2(middle.x - wide.x / 2, pen.size.y - pen.unit(f.seated ? 0.350f : 0.160f)) + jolt;
    const float meet = from.x + wide.x * f.balance;
    pen.list.AddRectFilled(pen.at(from), {meet, from.y + wide.y}, kWayOut);
    pen.list.AddRectFilled({meet, from.y}, pen.at(from + wide), f.balance < 0.3f ? faded(kWarn, blinks) : kTheirs);
    pen.line({meet, from.y - pen.unit(0.010f)}, {meet, from.y + wide.y + pen.unit(0.010f)}, IM_COL32(255, 255, 255, 255), 3);
    pen.text({from.x - pen.unit(0.012f), from.y + wide.y / 2}, 0.022f, kWayOut, "YOU", 1);
    pen.text({from.x + wide.x + pen.unit(0.012f), from.y + wide.y / 2}, 0.022f, kTheirs, "RAIDERS", 0);
    if (f.balance < 0.3f) pen.text({middle.x, from.y - pen.unit(0.030f)}, 0.026f, faded(kWarn, blinks), "THEY ARE TEARING YOU OUT");
}

// book-begin: tasks
// What is to be done here. On the screen: a six-sided mark with its name. Beside it, above or behind: an arrow around the middle, where one looks anyway.
void tasks(const HudFacts& f, Pen& pen)
{
    if (f.tasks.empty()) return;
    const glm::vec2 middle = pen.size * 0.5f;
    std::string line;
    for (const HudFacts::Task& t : f.tasks) line += std::format("{}{} {}{}", line.empty() ? "" : "      ", t.name, how_far(t.metres), t.note.empty() ? "" : ", " + t.note);
    pen.banner({middle.x, pen.unit(0.040f)}, 0.0235f, kTask, line);
    if (f.enemies > 0) pen.banner({middle.x, pen.unit(0.072f)}, 0.0235f, kPlain, std::format("{} {}   {}", f.enemies, f.enemies == 1 ? "raider" : "raiders", f.fast ? "the drive lets go when you are there" : f.drive_out > 0 ? "they are coming for you" : nearest_enemy(f) > 2500 ? "tap J: cruise to them" : "J: flee"));
    for (const HudFacts::Task& t : f.tasks) {
        const EdgeMark mark = edge_mark(pen.view_proj, t.place, pen.size);
        if (mark.inside) {
            const float r = pen.unit(0.013f);
            for (int i = 0; i < 6; ++i) {
                const auto corner = [&](int k) { return mark.at + r * glm::vec2(std::sin(1.0471976f * static_cast<float>(k)), std::cos(1.0471976f * static_cast<float>(k))); };
                pen.line(corner(i), corner(i + 1), kTask, 1.6f);
            }
            pen.text({mark.at.x + r + pen.unit(0.008f), mark.at.y}, 0.017f, kTask, t.name, 0);
            continue;
        }
        const glm::vec2 side = {-mark.towards.y, mark.towards.x}, tip = middle + mark.towards * pen.unit(0.215f);
        for (const float s : {-1.0f, 1.0f}) pen.line(tip, tip + (s * side - mark.towards) * pen.unit(0.012f), kTask, 1.8f);
        pen.text(tip + glm::vec2(mark.towards.x * pen.unit(0.045f), mark.towards.y * pen.unit(0.020f)), 0.016f, kTask, t.name);
    }
}
// book-end: tasks

// How one comes in: a square with the line in its middle, how far it still is, and how fast one may be here.
void dock(const HudFacts& f, Pen& pen)
{
    const HudFacts::Dock& d = f.dock;
    if (!d.on) return;
    if (f.desk.on || f.seated) return;
    if (d.held) return pen.banner({pen.size.x * 0.5f, pen.unit(0.050f)}, 0.0270f, kGood, d.what);
    // Beside the ship, where he looks anyway, and without a window around it.
    const float half = pen.unit(0.050f);
    const glm::vec2 middle = {pen.size.x * 0.5f + pen.unit(0.40f), pen.size.y - pen.unit(0.215f)};
    pen.shade(middle - half * 1.25f, middle + glm::vec2(half * 1.25f + pen.unit(0.190f), half * 1.25f));
    pen.corners(middle, half, faded(kCyan, 0.9f), 1.8f);
    pen.line(middle - glm::vec2(half * 0.5f, 0), middle + glm::vec2(half * 0.5f, 0), faded(kPlain, 0.35f)), pen.line(middle - glm::vec2(0, half * 0.5f), middle + glm::vec2(0, half * 0.5f), faded(kPlain, 0.35f));
    // The mark is the line, seen from the ship: fly towards it.
    const float off = glm::length(d.beside);
    const glm::vec2 to = off > 1e-3f ? glm::vec2(-d.beside.x, d.beside.y) / off * half * 0.92f * std::min(1.0f, std::sqrt(off / 80)) : glm::vec2(0);
    pen.ring(middle + to, pen.unit(0.0085f), off < 14 ? kGood : off < 45 ? kGoal : kWarn, 3);
    const float x = middle.x + half + pen.unit(0.022f);
    pen.text({x, middle.y - pen.unit(0.030f)}, 0.0190f, kSoft, "berth", 0), pen.text({x, middle.y - pen.unit(0.004f)}, 0.0310f, kPlain, how_far(static_cast<double>(d.left)), 0, UiFace::Bold);
    pen.text({x, middle.y + pen.unit(0.030f)}, 0.0220f, kGood, std::format("up to {:.0f} m/s", d.limit), 0);
    if (f.speed > d.limit * 1.12f) pen.banner({pen.size.x * 0.5f, pen.size.y * 0.5f + pen.unit(0.17f)}, 0.0400f, kWarn, std::format("SLOWER   {:.0f} m/s", d.limit), UiFace::Bold);
}

// The station that hears him: corners around it as wide as it is, its name, and the key. Beside the picture an arrow, close to the middle, where he looks.
void station(const HudFacts& f, Pen& pen)
{
    const HudFacts::Station& s = f.station;
    if (!s.on || f.enemies > 0) return;
    const EdgeMark mark = edge_mark(pen.view_proj, s.place, pen.size);
    const ImU32 colour = s.chosen ? kLane : faded(kLane, 0.8f);
    if (!mark.inside) {
        const glm::vec2 side = {-mark.towards.y, mark.towards.x}, tip = pen.size * 0.5f + mark.towards * pen.unit(0.20f);
        for (const float d : {-1.0f, 1.0f}) pen.line(tip, tip + (d * side - mark.towards) * pen.unit(0.014f), colour, 2);
        pen.text(tip + mark.towards * pen.unit(0.012f) + glm::vec2(mark.towards.x * pen.unit(0.055f), mark.towards.y * pen.unit(0.022f)), 0.017f, colour, s.name);
        return;
    }
    const float wide = std::clamp(static_cast<float>(150 / std::max(s.metres, 1.0)) * std::abs(pen.view_proj[1][1]) * pen.size.y * 0.5f, pen.unit(0.016f), pen.unit(0.17f));
    pen.corners(mark.at, wide, colour, s.chosen ? 2.6f : 1.8f);
    // Two lines beside it, where there is room: one wants to see the station and not a window before it.
    const std::string note = std::format("{}{}", how_far(s.metres), s.feels >= 0 && s.feels != 2 ? std::string("   ") + kFeelsWords[s.feels] : "");
    const float room = std::max(pen.width(s.name, 0.0270f, UiFace::Bold), pen.width(note, 0.0200f) + pen.unit(0.100f));
    float x = mark.at.x + wide + pen.unit(0.014f);
    if (x + room > pen.size.x - pen.unit(0.03f)) x = mark.at.x - wide - pen.unit(0.014f) - room;
    const float y = std::clamp(mark.at.y - wide + pen.unit(0.010f), pen.unit(0.10f), pen.size.y - pen.unit(0.22f));
    pen.shade({x - pen.unit(0.010f), y - pen.unit(0.018f)}, {x + room + pen.unit(0.010f), y + pen.unit(0.044f)});
    pen.text({x, y}, 0.0270f, kPlain, s.name, 0, UiFace::Bold), pen.text({x, y + pen.unit(0.027f)}, 0.0200f, kSoft, note, 0);
    const float key = pen.key({x + pen.width(note, 0.0200f) + pen.unit(0.014f), y + pen.unit(0.027f)}, "H", 0.0165f);
    pen.text({key + pen.unit(0.006f), y + pen.unit(0.027f)}, 0.0200f, kPlain, "dock", 0);
}

void neighbours(const HudFacts& f, Pen& pen)
{
    const glm::vec2 middle = pen.size * 0.5f;
    const HudFacts::Neighbour* next = nullptr;
    if (f.dock.on) return;                                      // through the walls of a hall they would only be in the way
    for (const HudFacts::Neighbour& n : f.neighbours) {
        if (f.carried && !n.patrol && (!next || n.seconds < next->seconds)) next = &n;
        const EdgeMark mark = edge_mark(pen.view_proj, n.place, pen.size);
        if (!mark.inside && n.wanted && f.enemies == 0) {       // he has promised to go there, so he has to find it: outside of the goal's own arrow
            const glm::vec2 side = {-mark.towards.y, mark.towards.x}, tip = middle + mark.towards * pen.unit(0.262f);
            for (const float s : {-1.0f, 1.0f}) pen.line(tip, tip + (s * side - mark.towards) * pen.unit(0.015f), kPale, 2.4f);
            pen.text(tip + mark.towards * pen.unit(0.012f) + glm::vec2(mark.towards.x * pen.unit(0.060f), mark.towards.y * pen.unit(0.024f)), 0.0215f, kPale, n.name + ", " + how_far(n.metres));
        }
        if (!mark.inside) continue;
        const float r = pen.unit(0.006f);
        if (n.patrol) {                                         // a small chevron over them
            const glm::vec2 top = mark.at - glm::vec2(0, pen.unit(0.022f));
            for (const float s : {-1.0f, 1.0f}) pen.line(top + glm::vec2(0, r), top + glm::vec2(s * 1.4f * r, 0), faded(kOurs, 0.9f), 1.6f);
            pen.text(top - glm::vec2(0, pen.unit(0.010f)), 0.015f, faded(kOurs, 0.85f), n.name);
            continue;
        }
        pen.corners(mark.at, r, faded(n.wanted ? kGoal : kPlain, n.wanted ? 1.0f : 0.7f), n.wanted ? 2.0f : 1.0f);
        pen.text({mark.at.x + r + pen.unit(0.008f), mark.at.y - pen.unit(0.008f)}, 0.017f, n.wanted ? kGoal : faded(kPlain, 0.8f), n.name, 0);
        pen.text({mark.at.x + r + pen.unit(0.008f), mark.at.y + pen.unit(0.009f)}, 0.014f, faded(kPlain, 0.6f), how_far(n.metres), 0);
    }
    if (f.carried) {
        pen.banner({middle.x, pen.size.y - pen.unit(f.seated ? 0.375f : 0.185f)}, 0.0255f, kLane, next ? std::format("HIGHWAY   {} in {:.0f} s", next->name, std::ceil(next->seconds)) : "HIGHWAY");
        pen.banner({middle.x, pen.size.y - pen.unit(f.seated ? 0.342f : 0.152f)}, 0.0205f, kSoft, "steer out, or S, to leave");
    } else if (f.highway) {
        const EdgeMark mark = edge_mark(pen.view_proj, f.highway_at, pen.size);
        if (!mark.inside) return;
        pen.ring(mark.at, pen.unit(0.009f), faded(kLane, 0.8f), 1.4f);
        pen.text({mark.at.x + pen.unit(0.016f), mark.at.y}, 0.016f, faded(kLane, 0.8f), "highway  " + how_far(f.highway_metres), 0);
    }
}

void said(const HudFacts& f, Pen& pen)
{
    if (f.says_share > 0 && !f.says.empty()) pen.banner({pen.size.x * 0.5f, pen.size.y * 0.5f - pen.unit(0.20f)}, 0.0290f, faded(kPlain, f.says_share * 2), f.says);
}

// The first night: one task, what it is about, and how she is.
void night(const HudFacts& f, Pen& pen)
{
    const glm::vec2 middle = pen.size * 0.5f;
    if (f.night.size() > 1) pen.banner({middle.x, pen.unit(0.034f)}, 0.0270f, kAmber, f.night);
    if (f.ward.on) {
        const float wide = pen.unit(0.20f), y = pen.unit(0.078f);
        pen.text({middle.x - wide / 2 - pen.unit(0.012f), y}, 0.0190f, kPale, "MERIDIAN", 1);
        if (f.ward.shield > 0) pen.bar({middle.x - wide / 2, y - pen.unit(0.0065f)}, {wide, pen.unit(0.013f)}, f.ward.shield, kOurs);
        else pen.bar({middle.x - wide / 2, y - pen.unit(0.0065f)}, {wide, pen.unit(0.013f)}, f.ward.hull, f.ward.hull < 0.35f ? kWarn : kGood);
    }
    std::vector<glm::vec2> named;                               // from afar two of them stand so close that one name has to do
    for (const HudFacts::Break& b : f.breaks) {
        const EdgeMark mark = edge_mark(pen.view_proj, b.place, pen.size);
        const float r = pen.unit(mark.inside ? 0.024f : 0.016f);
        for (const glm::vec2 s : {glm::vec2(-1, -1), glm::vec2(1, -1), glm::vec2(1, 1), glm::vec2(-1, 1)})      // four corners around it
            pen.list.AddLine(pen.at(mark.at + s * r), pen.at(mark.at + s * glm::vec2(0.45f * r, r)), kAmber, 2.4f * pen.thin()), pen.list.AddLine(pen.at(mark.at + s * r), pen.at(mark.at + s * glm::vec2(r, 0.45f * r)), kAmber, 2.4f * pen.thin());
        if (std::ranges::none_of(named, [&](const glm::vec2& o) { return std::abs(o.x - mark.at.x) < pen.unit(0.20f) && std::abs(o.y - mark.at.y) < pen.unit(0.03f); }))
            pen.text({mark.at.x, mark.at.y - r - pen.unit(0.016f)}, 0.0200f, kAmber, std::format("{}   {}", b.name, how_far(b.metres))), named.push_back(mark.at);
        if (mark.inside) pen.bar({mark.at.x - r, mark.at.y + r + pen.unit(0.008f)}, {2 * r, pen.unit(0.008f)}, b.hull, kTheirs);
    }
    if (f.may_skip || f.skips > 0) {
        const glm::vec2 at = {pen.size.x - pen.unit(0.250f), pen.unit(0.055f)};
        const float after = pen.key(at, "Enter", 0.0190f);
        pen.text({after + pen.unit(0.008f), at.y}, 0.0190f, kSoft, "hold: skip", 0);
        if (f.skips > 0) pen.bar({at.x, at.y + pen.unit(0.020f)}, {pen.unit(0.16f), pen.unit(0.006f)}, f.skips, kAmber);
    }
    if (f.in_line > 0) pen.banner({middle.x, middle.y + pen.unit(0.17f)}, 0.0330f, f.in_line > 1 ? kWarn : kAmber, f.in_line > 1 ? "YOU ARE IN ITS LINE" : "close to its line");
}

void ways(const HudFacts& f, Pen& pen)
{
    const glm::vec2 middle = pen.size * 0.5f;
    if (!f.night.empty()) return night(f, pen), said(f, pen);
    if (!f.practice.empty()) return pen.banner({middle.x, pen.unit(0.032f)}, 0.0235f, kPlain, f.practice), said(f, pen);      // nothing else is there
    neighbours(f, pen), station(f, pen), dock(f, pen);
    if (f.dock.on) return;                                      // where one goes afterwards can wait
    const glm::vec3 eye = glm::vec3(glm::inverse(f.view)[3]);
    for (const HudFacts::Goal& g : f.goals) {
        if (f.station.on && f.station.name == g.name && !g.chosen) continue;     // it has a mark already
        if (!f.tasks.empty() && f.loads <= 0) break;            // here is enough to do: where one goes afterwards can wait
        const EdgeMark mark = edge_mark(pen.view_proj, eye + 1000.0f * g.towards, pen.size);
        const ImU32 colour = g.take ? kGood : g.chosen ? kGoal : g.signal ? faded(kPlain, 0.8f) : kDim;
        const float r = pen.unit(g.chosen || g.take ? 0.020f : g.signal ? 0.012f : 0.008f);
        if (!mark.inside) {
            if (!g.chosen) continue;
            // Around the middle, where one looks anyway. An arrow at the edge of a large screen was not seen in eight minutes.
            const glm::vec2 side = {-mark.towards.y, mark.towards.x}, on = middle + mark.towards * pen.unit(0.20f);
            for (const float back : {0.0f, 0.016f}) {
                const glm::vec2 tip = on + mark.towards * (pen.unit(0.022f) - pen.unit(back));
                for (const float s : {-1.0f, 1.0f}) pen.line(tip, tip + (s * side - mark.towards) * pen.unit(0.020f), colour, 3);
            }
            pen.text(on + mark.towards * pen.unit(0.022f) + glm::vec2(mark.towards.x * pen.unit(0.060f), mark.towards.y * pen.unit(0.030f)), 0.022f, colour, g.name);
            continue;
        }
        // A square that stands on its corner: neither friend nor enemy.
        const glm::vec2 c[4] = {{0, -r}, {r, 0}, {0, r}, {-r, 0}};
        for (int i = 0; i < 4; ++i) pen.line(mark.at + c[i], mark.at + c[(i + 1) % 4], colour, g.chosen ? 2.6f : 1.2f);
        if (g.looked_at && !g.chosen) pen.ring(mark.at, pen.unit(0.026f), kGoal, 1.8f), pen.text({mark.at.x, mark.at.y + pen.unit(0.040f)}, 0.020f, kGoal, "G");
        const float x = mark.at.x + r + pen.unit(0.010f);
        pen.text({x, mark.at.y - pen.unit(0.010f)}, g.chosen ? 0.024f : 0.020f, colour, g.name, 0);
        pen.text({x, mark.at.y + pen.unit(0.011f)}, 0.016f, colour, how_far(g.metres) + (g.seconds > 0 ? std::format("   {:.0f} s", g.seconds) : ""), 0);
    }
    for (const HudFacts::Gate& g : f.gates) {                    // three quarters of a ring
        const EdgeMark mark = edge_mark(pen.view_proj, eye + 1000.0f * g.towards, pen.size);
        const ImU32 back_in = g.dark ? faded(kWarn, 0.8f) : kLane;
        if (g.back_in) {
            pen.banner({middle.x, pen.unit(0.148f)}, 0.0245f, back_in, g.dark ? std::format("lane {}   dark until the raiders are gone", how_far(g.metres)) : std::format("back into the lane {}", how_far(g.metres)));
            if (!mark.inside) {
                const glm::vec2 side = {-mark.towards.y, mark.towards.x}, on = middle + mark.towards * pen.unit(0.235f);
                for (const float back : {0.0f, 0.014f}) {
                    const glm::vec2 tip = on - mark.towards * pen.unit(back);
                    for (const float s : {-1.0f, 1.0f}) pen.line(tip, tip + (s * side - mark.towards) * pen.unit(0.016f), back_in, 2.6f);
                }
                pen.text(on + mark.towards * pen.unit(0.012f) + glm::vec2(mark.towards.x * pen.unit(0.040f), mark.towards.y * pen.unit(0.022f)), 0.020f, back_in, "lane");
            }
        }
        if (!mark.inside) continue;
        const float r = std::max(pen.unit(0.014f), static_cast<float>(75 / g.metres) * std::abs(pen.view_proj[1][1]) * middle.y);
        if (r < pen.unit(0.3f)) pen.list.PathArcTo(pen.at(mark.at), r, 0.6f, 5.7f, 48), pen.list.PathStroke(g.to_goal ? kLane : kDim, 0, (g.to_goal ? 2.4f : 1.2f) * pen.thin());
        pen.text({mark.at.x, mark.at.y - r - pen.unit(0.030f)}, g.to_goal ? 0.022f : 0.017f, g.to_goal ? kLane : kDim, g.name);
        pen.text({mark.at.x, mark.at.y - r - pen.unit(0.011f)}, 0.016f, g.to_goal ? kLane : kDim, how_far(g.metres));
    }
    for (const HudFacts::Goal& g : f.goals) {                    // where to, and what to do for it
        if (!g.chosen || (!f.tasks.empty() && f.loads <= 0)) continue;
        pen.banner({middle.x, pen.unit(0.032f)}, 0.0235f, faded(kGoal, 0.9f), std::format("{}   {}{}{}", g.name, how_far(g.metres), f.rides > 0 ? std::format("   {:.0f} s", f.rides) : g.seconds > 0 ? std::format("   {:.0f} s", g.seconds) : "", g.danger > 0 ? std::format("   danger {}", g.danger_word) : ""));
        if (f.hints && std::ranges::any_of(f.gates, &HudFacts::Gate::to_goal) && f.enemies == 0 && f.loads <= 0) pen.banner({middle.x, pen.unit(0.087f)}, 0.0195f, kLane, "or through the rings of the lane: 25 s");
        if (const std::string advice = goal_advice(f, g); !advice.empty() && (f.hints || f.fast || f.loads > 0 || f.enemies > 0 || f.dead > 0.02f)) pen.banner({middle.x, pen.unit(0.060f)}, 0.0215f, kPlain, advice);
    }
    if (f.loads > 0) {                                          // a ring that closes
        const float from = -1.5707963f, r = pen.unit(0.055f);
        pen.list.PathArcTo(pen.at(middle), r, from, from + 6.2831853f * f.loads, 64);
        pen.list.PathStroke(kGood, 0, 3 * pen.thin());
        pen.text({middle.x, middle.y + pen.unit(0.085f)}, 0.022f, kGood, f.cruise ? "CRUISE   hold J: full drive" : "FULL DRIVE");
    }
    if (f.drive_out > 0 && !f.seated) pen.text({middle.x, pen.size.y - pen.unit(0.158f)}, 0.022f, kWarn, std::format("DRIVE OUT  {:.0f} s", std::ceil(f.drive_out)));
    if (f.charged > 0) pen.text({middle.x, pen.size.y - pen.unit(f.seated ? 0.345f : 0.145f)}, 0.022f, kGood, std::format("CHARGED  {:.0f}", std::ceil(f.charged)));
    said(f, pen);
}

}   // namespace

namespace {
// In flight: what he has, what he has promised, and what has come of it.
void purse(const HudFacts& f, Pen& pen)
{
    const float x = pen.size.x - pen.unit(0.055f);
    const bool fights = f.enemies > 0 || f.armed > 0;           // then nobody counts his money
    if (!f.purse.empty() && !f.seated && !fights) pen.text({x, pen.size.y - pen.unit(0.077f)}, 0.0215f, faded(kPale, 0.8f), f.purse, 1), pen.text({x, pen.size.y - pen.unit(0.050f)}, 0.0190f, faded(kSoft, 0.8f), "hold " + f.hold, 1);
    if (!f.purse.empty() && f.under_way && !f.seated && (!fights || f.fuel < 0.2f)) {                      // the tank, beside it
        const float wide = pen.unit(0.115f), left = x - pen.unit(0.225f) - wide, y = pen.size.y - pen.unit(0.050f);
        const ImU32 c = f.fuel < 0.02f ? kWarn : f.fuel < 0.2f ? kAmber : kPale;
        pen.text({left, y - pen.unit(0.020f)}, 0.0205f, f.fuel < 0.2f ? c : kSoft, f.fuel < 0.02f ? "TANK EMPTY" : "FUEL", 0);
        pen.bar({left, y}, {wide, pen.unit(0.0075f)}, f.fuel, c);
    }
    if (!f.jobs.empty() && !f.dock.on && !f.seated && !fights) {
        float wide = pen.unit(0.10f);
        for (const auto& [name, note] : f.jobs) wide = std::max({wide, pen.width(name, 0.0215f), pen.width(note, 0.0185f, UiFace::Medium)});
        wide += pen.unit(0.024f);
        const glm::vec2 a = {x - wide, pen.unit(0.040f)};
        pen.shade(a, a + glm::vec2(wide, pen.unit(0.010f + 0.046f * static_cast<float>(f.jobs.size()))));
        float y = a.y + pen.unit(0.018f);
        for (const auto& [name, note] : f.jobs) pen.text({x - pen.unit(0.012f), y}, 0.0215f, kPlain, name, 1), pen.text({x - pen.unit(0.012f), y + pen.unit(0.0215f)}, 0.0185f, note.starts_with("DONE") ? kGood : kSoft, note, 1, UiFace::Medium), y += pen.unit(0.046f);
    }
    float y = pen.unit(0.205f);
    for (const auto& [words, good] : f.tidings) pen.banner({pen.size.x * 0.5f, y}, 0.0265f, good ? kGood : kWarn, words), y += pen.unit(0.036f);
    for (const auto& [who, by] : f.news) pen.banner({pen.size.x * 0.5f, y}, 0.0245f, by < 0 ? kWarn : kGood, std::format("{}  {}{}", who, by > 0 ? "+" : "", by)), y += pen.unit(0.034f);
}
}   // namespace

namespace {

ImU32 part_colour(float whole) { return whole <= 0 ? kWarn : whole < 0.5f ? kAmber : whole < 0.98f ? kPale : kOurs; }

}   // namespace

// book-begin: body
// A ship from above: its outline, and each of its parts as a ring that is as full as it is whole. from, to: the glass on which it lies.
void hud_body(const HudFacts::Body& b, Pen& pen, glm::vec2 from, glm::vec2 to, HudFacts::BodyStyle style)
{
    using enum HudFacts::BodyStyle;
    const bool large = style == Large;
    if (style == Large || style == Small) pen.panel(from, to, 1, 0.022f);
    float pad = pen.unit(0.016f), head = large ? pen.unit(0.062f) : pen.unit(0.012f), foot = large ? pen.unit(0.070f) : pen.unit(0.054f);
    const glm::vec2 whole_to = to;
    if (style == Bare) pad = head = pen.unit(0.05f), foot = pen.unit(0.12f);
    if (style == Wide) pad = head = pen.unit(0.05f), foot = pad, to.x = from.x + 0.52f * (to.x - from.x);
    if (large) {
        pen.text({from.x + pad, from.y + pen.unit(0.024f)}, 0.0250f, kPlain, b.title, 0, UiFace::Bold);
        pen.text({from.x + pad, from.y + pen.unit(0.047f)}, 0.0200f, kSoft, b.note, 0, UiFace::Medium);
    }
    const glm::vec2 low = from + glm::vec2(pad, head), room = to - glm::vec2(pad, foot) - low, size = b.outline->high - b.outline->low;
    const float scale = std::min(room.x / size.x, room.y / size.y);
    const glm::vec2 middle = low + room * 0.5f, centre = (b.outline->low + b.outline->high) * 0.5f;
    const auto at = [&](glm::vec2 p) { return middle + (p - centre) * scale; };
    const ImU32 edge = b.shield > 0 ? faded(kOurs, 0.35f + 0.65f * b.shield) : faded(kPlain, 0.55f);
    for (const glm::vec4& l : b.outline->lines) pen.line(at({l.x, l.y}), at({l.z, l.w}), edge, 1.1f);
    for (size_t i = 0; i < b.parts.size(); ++i) {
        const HudFacts::Body::Part& p = b.parts[i];
        const float r = std::max(p.radius * scale, pen.unit(style == Bare || style == Wide ? 0.024f : 0.0058f));
        const ImU32 c = part_colour(p.whole);
        const glm::vec2 m = at(p.at);
        if (p.whole <= 0) {                                     // out: crossed
            for (const float s : {-1.0f, 1.0f}) pen.line(m + r * glm::vec2(-0.75f, -0.75f * s), m + r * glm::vec2(0.75f, 0.75f * s), c, 1.8f);
        } else {
            pen.list.AddCircleFilled(pen.at(m), r * std::sqrt(p.whole), faded(c, 0.38f));
        }
        pen.ring(m, r, c, 1.2f);
        if (b.chosen == static_cast<int>(i)) pen.corners(m, r * 1.7f, kPlain, 1.8f);
    }
    // What is chosen, or what is worst.
    const float y = to.y - foot + pen.unit(0.016f);
    size_t worst = 0;
    for (size_t i = 1; i < b.parts.size(); ++i) if (b.parts[i].whole < b.parts[worst].whole) worst = i;
    if (style == Bare) {
        if (b.parts[worst].whole < 0.98f) pen.text({from.x + pad, to.y - pen.unit(0.075f)}, 0.075f, part_colour(b.parts[worst].whole), b.mending >= 0 ? std::format("repair: {:.0f} s", std::ceil(b.mended_in)) : b.parts[worst].name + (b.parts[worst].whole <= 0 ? " out" : " hit"), 0);
        return;
    }
    if (style == Wide) {
        const bool one = b.chosen >= 0 && static_cast<size_t>(b.chosen) < b.parts.size();
        const float x = to.x + pen.unit(0.02f), wide = whole_to.x - x - pen.unit(0.06f);
        const auto line = [&](float at, const std::string& words, float whole, ImU32 c) { pen.text({x, pen.unit(at)}, 0.076f, kSoft, words, 0), pen.bar({x, pen.unit(at + 0.06f)}, {wide, pen.unit(0.032f)}, whole, c); };
        pen.text({x, pen.unit(0.12f)}, 0.115f, kPlain, b.title, 0, UiFace::Bold), pen.text({x, pen.unit(0.23f)}, 0.072f, kSoft, b.note, 0, UiFace::Medium);
        line(0.38f, "shield", b.shield, kOurs), line(0.56f, "hull", b.hull, kTheirs);
        if (one) line(0.76f, b.parts[static_cast<size_t>(b.chosen)].name, b.parts[static_cast<size_t>(b.chosen)].whole, part_colour(b.parts[static_cast<size_t>(b.chosen)].whole));
        return;
    }
    if (large) {
        const bool one = b.chosen >= 0 && static_cast<size_t>(b.chosen) < b.parts.size();
        const float whole = one ? b.parts[static_cast<size_t>(b.chosen)].whole : b.hull;
        pen.text({from.x + pad, y}, 0.0225f, one ? kPlain : kSoft, one ? b.parts[static_cast<size_t>(b.chosen)].name : "whole ship", 0);
        pen.bar({from.x + pad, y + pen.unit(0.014f)}, {to.x - from.x - 2 * pad, pen.unit(0.0065f)}, whole, one ? part_colour(whole) : kTheirs);
        const float x = pen.key({from.x + pad, y + pen.unit(0.034f)}, "N", 0.0180f);
        pen.text({x + pen.unit(0.008f), y + pen.unit(0.034f)}, 0.0195f, kSoft, "next part", 0, UiFace::Medium);
    } else {
        if (b.parts[worst].whole < 0.5f) pen.text({from.x + pad, y}, 0.0205f, part_colour(b.parts[worst].whole), b.parts[worst].name + (b.parts[worst].whole <= 0 ? " out" : " damaged"), 0);
        if (b.mending >= 0) pen.text({from.x + pad, y + pen.unit(0.018f)}, 0.0185f, kSoft, std::format("repair: {:.0f} s", std::ceil(b.mended_in)), 0, UiFace::Medium);
    }
}
// book-end: body

namespace {

void bodies(const HudFacts& f, Pen& pen)
{
    if (f.theirs.outline && !f.seated) {
        const glm::vec2 to = {pen.size.x - pen.unit(0.055f), pen.size.y - pen.unit(0.125f)};
        hud_body(f.theirs, pen, to - glm::vec2(pen.unit(0.205f), pen.unit(0.310f)), to, HudFacts::BodyStyle::Large);
    }
    if (f.own.outline && f.choices.empty() && !f.seated) {
        const glm::vec2 from = {pen.unit(0.040f), pen.size.y - pen.unit(0.245f)};
        hud_body(f.own, pen, from, from + glm::vec2(pen.unit(0.170f), pen.unit(0.205f)), HudFacts::BodyStyle::Small);
    }
    if (f.part_seen) {                                          // the part itself, on the ship
        const EdgeMark m = edge_mark(pen.view_proj, f.part_at, pen.size, 0);
        const float r = pen.unit(0.0065f);
        if (m.inside) for (const glm::vec2 d : {glm::vec2(1, 0), glm::vec2(0, 1), glm::vec2(-1, 0), glm::vec2(0, -1)}) pen.line(m.at + d * r, m.at + glm::vec2(-d.y, d.x) * r, kPlain, 1.5f);
    }
    if (f.air >= 0) {
        const int left = static_cast<int>(std::ceil(f.air));
        const bool soon = left <= 30 && std::fmod(f.since_begin, 1.0f) > 0.55f;
        pen.banner({pen.size.x * 0.5f, pen.size.y * 0.5f - pen.unit(0.335f)}, 0.034f, soon ? kPlain : kWarn, std::format("LIFE SUPPORT OUT   air for {}:{:02}", left / 60, left % 60), UiFace::Bold);
    }
}

}   // namespace

static void draw(const HudFacts& f, ImDrawList& list, glm::vec2 size)
{
    Pen pen{list, size, camera_projection(f.fov_y, size.x / size.y) * f.view};
    pen.out_of_focus = f.blurred;
    const glm::vec2 middle = size * 0.5f;
    // With the power gone the lines come back in flickers.
    if (f.dead > 0.02f && std::sin(47 * f.since_begin) + std::sin(29 * f.since_begin + 1) < 3.2f * f.dead - 1.2f) return;
    if (f.alive && !f.desk.on && f.seated) hud_cockpit(f, pen);
    if (f.alive && !f.desk.on && !f.seated) list.AddRectFilledMultiColor({0, size.y - pen.unit(0.14f)}, {size.x, size.y}, IM_COL32(3, 8, 14, 0), IM_COL32(3, 8, 14, 0), IM_COL32(3, 8, 14, 150), IM_COL32(3, 8, 14, 150));      // clouds and rings are as bright as the numbers
    if (f.shop.on) return pen.above(true), hud_workshop(f, pen);
    others(f, pen);
    if (f.under_way) ways(f, pen), caught(f, pen);
    if (f.loads <= 0) tasks(f, pen);
    pen.above(true);
    if (f.alive && !f.desk.on) own_ship(f, pen), purse(f, pen), bodies(f, pen);
    if (f.alive && !f.desk.on && !f.seated) bars(f, pen);
    if (f.desk.on) hud_desk(f, pen);
    else if (f.seated) {
        const float side = 0.5f * size.x / size.y - 0.60f;      // beside the frame of the canopy, whatever the shape of the picture
        {
            const Onto pane = hologram(f, pen, {pen.unit(0.045f), size.y - pen.unit(0.125f)}, {side, 0.70f}, 1);
            hud_talk(f, pen);
        }
        const Onto pane = hologram(f, pen, {pen.unit(0.045f), pen.unit(0.120f)}, {side + 0.02f, 0.215f}, 1);
        if (!f.keys) hud_radio(f, pen);              // the list of keys hangs there
    }
    else hud_talk(f, pen), hud_radio(f, pen);

    const std::string wave = f.end != HudFacts::End::None || f.under_way ? "" : f.enemies > 0 ? std::format("wave {} of {}    {} {}", f.wave, f.waves, f.enemies, f.enemies == 1 ? "enemy" : "enemies")
                             : f.wave < f.waves ? std::format("wave {} of {} in {:.0f}", f.wave + 1, f.waves, std::ceil(f.next_wave)) : "";
    if (!wave.empty()) pen.banner({middle.x, pen.unit(0.040f)}, 0.0270f, kPlain, wave);
    if (f.outside > 0 && f.end == HudFacts::End::None) pen.text({middle.x, middle.y - pen.unit(0.20f)}, 0.034f, kWarn, std::format("TOO FAR AWAY   turn back: {:.0f}", std::max(f.outside_most - f.outside, 0.0f)));
    if (f.end != HudFacts::End::None) {
        const bool won = f.end == HudFacts::End::Won;
        pen.text({middle.x, middle.y - pen.unit(0.16f)}, 0.075f, won ? kGood : kWarn, won ? "WON" : "LOST");
        pen.text({middle.x, middle.y - pen.unit(0.095f)}, 0.028f, kPlain, "Enter: another round");
    } else if (!f.keys && f.since_begin < 7 && f.choices.empty() && !f.desk.on && !f.dock.on) {
        pen.text({pen.key({pen.unit(0.040f), size.y - pen.unit(f.seated ? 0.400f : 0.155f)}, "K", 0.0175f) + pen.unit(0.008f), size.y - pen.unit(f.seated ? 0.400f : 0.155f)}, 0.0200f, faded(kSoft, std::min(1.0f, 7 - f.since_begin)), "all keys", 0);
    } else if (f.keys && f.choices.empty() && !f.dock.on && !f.own.outline) {
        const float share = 1;
        const bool f_large = f.turrets >= 0;
        const std::pair<const char*, std::string> kKeys[] = {{"Mouse", "turn and aim"}, {"Left", f_large ? "all turrets at your target" : f.guns_first.empty() ? "nothing in this set" : f.guns_first}, {"Right", f_large ? "long gun" : f.guns_second.empty() ? "nothing in this set" : f.guns_second}, {"U", "next set of guns"}, {"R", "missile, once it is ready"}, {"C", "flare"}, {"F", "weapons out, or in"}, {"W S", "speed"}, {"A D", "sideways"}, {"Q E", "roll"},
                                                                 {"Shift", "boost"}, {"Ctrl", "burst; A, D, S: that way"}, {"B", f.ability.empty() ? "nothing in this ship" : f.ability}, {"Space", "hold to drift"}, {"1 2 3", "power: engines, weapons, shield"}, {"4", "power evenly"}, {"T", "choose a ship or a station"}, {"N", "next part of a ship"}, {"Wheel", "hold: look around"}, {"V P L", "view, pause, sharpness"}, {"K", "this list"}, {"J", "cruise; hold: full drive"}, {"G", "next goal"}, {"H", "hail, ask to dock"}, {"X", "hold to scan"}};
        if (share < 1) return;                                  // all at once: half a panel cannot be read anyway
        const size_t many = std::size(kKeys) - (f.under_way ? 0 : 4);
        const glm::vec2 a = {pen.unit(0.045f), pen.unit(0.24f)};
        std::optional<Onto> pane;
        if (f.seated) pane.emplace(pen, hologram(f, pen, a, {0.5f * size.x / size.y - 0.60f, 0.20f}, 1).place);
        pen.panel(a, a + glm::vec2(pen.unit(0.415f), pen.unit(0.028f + 0.0315f * static_cast<float>(many))), 1, 0.022f);
        for (size_t i = 0; i < many; ++i) {
            const float y = a.y + pen.unit(0.030f + 0.0315f * static_cast<float>(i));
            pen.key({a.x + pen.unit(0.018f), y}, kKeys[i].first, 0.0185f), pen.text({a.x + pen.unit(0.110f), y}, 0.0220f, kPlain, kKeys[i].second, 0, UiFace::Medium);
        }
    }
}

void hud_draw(const HudFacts& f, ImDrawList& list, glm::vec2 size)
{
    if (!(size.x > 0 && size.y > 0)) return;
    list.ChannelsSplit(2);
    draw(f, list, size);
    list.ChannelsMerge();
    if (f.black > 0) list.AddRectFilled({0, 0}, {size.x, size.y}, IM_COL32(0, 0, 0, static_cast<int>(255 * std::min(f.black, 1.0f))));
    if (!f.epilogue.empty()) {
        Pen pen{list, size, glm::mat4(1)};
        for (size_t i = 0; i < f.epilogue.size(); ++i) pen.text({size.x * 0.5f, size.y * (0.42f + 0.055f * static_cast<float>(i))}, i == 0 ? 0.034f : 0.026f, faded(i == 0 ? kPlain : kPale, f.epilogue[i].second), f.epilogue[i].first, 0.5f);
    }
}
