#include "scenes/space/hud.h"

#include "base/camera.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <format>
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

namespace {

constexpr ImU32 kPlain = IM_COL32(190, 225, 255, 220), kDim = IM_COL32(150, 190, 225, 110), kBack = IM_COL32(20, 34, 48, 130);
constexpr ImU32 kOurs = IM_COL32(90, 190, 255, 220), kTheirs = IM_COL32(255, 120, 60, 235), kWarn = IM_COL32(255, 70, 50, 255), kGood = IM_COL32(120, 255, 170, 235);
constexpr ImU32 kLane = IM_COL32(110, 215, 255, 245);
constexpr ImU32 kGoal = IM_COL32(255, 205, 70, 245);           // nothing else has this colour: neither friend nor enemy, and it is found before a planet and before rocks
ImU32 faded(ImU32 colour, float share)
{
    const auto alpha = static_cast<ImU32>(static_cast<float>(colour >> IM_COL32_A_SHIFT) * std::clamp(share, 0.0f, 1.0f));
    return (colour & ~IM_COL32_A_MASK) | alpha << IM_COL32_A_SHIFT;
}

// Everything in shares of the picture's height, so it reads alike at 1080 and at 1440 lines.
struct Pen {
    ImDrawList& list;
    glm::vec2 size;
    glm::mat4 view_proj;
    float unit(float share) const { return share * size.y; }
    ImVec2 at(glm::vec2 p) const { return {p.x, p.y}; }
    float thin() const { return std::max(1.0f, unit(0.0014f)); }

    void line(glm::vec2 a, glm::vec2 b, ImU32 c, float thick = 1) { list.AddLine(at(a), at(b), c, thick * thin()); }
    void ring(glm::vec2 m, float r, ImU32 c, float thick = 1) { list.AddCircle(at(m), r, c, 0, thick * thin()); }
    void text(glm::vec2 m, float high, ImU32 c, const std::string& words, float align = 0.5f)
    {
        ImFont* font = ImGui::GetFont();
        const float pixels = unit(high);
        const ImVec2 wide = font->CalcTextSizeA(pixels, 1e9f, 0, words.c_str());
        const ImVec2 to = {m.x - wide.x * align, m.y - wide.y * 0.5f};
        list.AddText(font, pixels, {to.x + thin(), to.y + thin()}, faded(IM_COL32(0, 0, 0, 200), static_cast<float>(c >> IM_COL32_A_SHIFT) / 255), words.c_str());
        list.AddText(font, pixels, to, c, words.c_str());
    }
    void bar(glm::vec2 from, glm::vec2 wide, float share, ImU32 c)
    {
        list.AddRectFilled(at(from), at(from + wide), kBack);
        list.AddRectFilled(at(from), at(from + glm::vec2(wide.x * std::clamp(share, 0.0f, 1.0f), wide.y)), c);
        list.AddRect(at(from), at(from + wide), faded(c, 0.5f), 0, 0, thin());
    }
    void corners(glm::vec2 m, float r, ImU32 c, float thick = 1)
    {
        const float l = r * 0.45f;
        for (const glm::vec2 s : {glm::vec2(-1, -1), glm::vec2(1, -1), glm::vec2(1, 1), glm::vec2(-1, 1)}) {
            line(m + s * r, m + s * r - glm::vec2(s.x * l, 0), c, thick);
            line(m + s * r, m + s * r - glm::vec2(0, s.y * l), c, thick);
        }
    }
};

std::string how_far(double metres)
{
    if (metres < 1e4) return std::format("{:.0f} m", metres);
    if (metres < 1e6) return std::format("{:.0f} km", metres / 1e3);
    if (metres < 1e9) return std::format("{:.0f} thousand km", metres / 1e6);
    return std::format("{:.1f} million km", metres / 1e9);
}
std::string how_fast(double speed)
{
    constexpr double kLight = 299792458;
    if (speed < 1e4) return std::format("{:.0f} m/s", speed);
    if (speed < 0.1 * kLight) return std::format("{:.0f} km/s", speed / 1e3);
    return std::format("{:.1f} times light", speed / kLight);
}

}   // namespace

std::string goal_advice(const HudFacts& f, const HudFacts::Goal& g)
{
    constexpr double kThere = 6000, kWorthTheDrive = 1e5;
    if (f.caught == HudFacts::Caught::Pulls) return "keep the nose in the blue ring   J: let go on purpose";
    if (f.caught == HudFacts::Caught::Hunted) return "raiders are coming up behind you";
    if (f.dead > 0.02f) return "controls are coming back";
    if (f.enemies > 0 && f.loads <= 0) return std::format("{} {}   fight, or J: flee", f.enemies, f.enemies == 1 ? "raider" : "raiders");
    for (const HudFacts::Goal& other : f.goals)
        if (other.looked_at && !other.chosen && f.fast) return "the drive brakes for the signal ahead   G: make it the goal";
    for (const HudFacts::Goal& other : f.goals)
        if (other.take) return std::format("fly to the green mark in the middle of the wreck   {:.0f} m", other.metres);
    if (f.rides > 0) return "in the lane   J: leave it";
    if (g.metres < kThere) return {};
    if (f.loads > 0) return "the drive loads: keep it ahead";
    const float ahead = glm::dot(glm::normalize(f.nose), g.towards);
    if (ahead < (f.fast ? 0.996f : 0.985f)) return f.fast ? "steer towards the yellow mark" : "turn towards the yellow mark";
    if (g.in_the_way) return "a world stands in the way: fly past its edge";
    if (f.fast) return g.signal ? "mouse to the middle: the drive holds the course and brakes by itself" : "";
    if (g.metres < kWorthTheDrive) return "Shift: boost";
    if (f.clear_in > 0) return std::format("get clear of {} first: {:.0f} m to go   Shift: boost", f.beside, std::ceil(f.clear_in / 10) * 10);
    return "press J: fast drive";
}

namespace {

void others(const HudFacts& f, Pen& pen)
{
    for (const HudFacts::Other& o : f.others) {
        const ImU32 colour = o.ours ? kOurs : kTheirs;
        const EdgeMark mark = edge_mark(pen.view_proj, o.place, pen.size);
        if (!mark.inside) {                                     // an arrow at the edge
            if (o.ours) continue;
            const glm::vec2 side = {-mark.towards.y, mark.towards.x};
            const float r = pen.unit(o.target ? 0.020f : 0.014f), strong = 1 - std::clamp(o.metres / 8000, 0.0f, 0.75f);
            const glm::vec2 tip = mark.at + mark.towards * r;
            pen.list.AddTriangleFilled(pen.at(tip), pen.at(mark.at + side * r * 0.7f - mark.towards * r * 0.3f), pen.at(mark.at - side * r * 0.7f - mark.towards * r * 0.3f), faded(colour, strong));
            if (o.target) pen.text(mark.at - mark.towards * pen.unit(0.032f), 0.017f, colour, std::format("{:.1f} km", o.metres / 1000));
            continue;
        }
        const glm::vec4 clip = pen.view_proj * glm::vec4(o.place, 1);
        const float seen = o.half_long * std::abs(pen.view_proj[1][1]) / std::max(clip.w, 1.0f) * pen.size.y * 0.7f;
        const float r = std::clamp(seen, pen.unit(0.010f), pen.unit(0.12f));
        if (o.ours) {
            pen.ring(mark.at, pen.unit(0.006f), faded(colour, 0.7f));
            continue;
        }
        pen.corners(mark.at, r, faded(colour, o.target ? 1.0f : 0.55f), o.target ? 2.0f : 1.0f);
        if (!o.target) continue;
        const float wide = std::max(2 * r, pen.unit(0.06f));
        const glm::vec2 below = mark.at + glm::vec2(-wide / 2, r + pen.unit(0.008f));
        pen.bar(below, {wide, pen.unit(0.005f)}, o.shield, kOurs);
        pen.bar(below + glm::vec2(0, pen.unit(0.008f)), {wide, pen.unit(0.005f)}, o.hull, kTheirs);
        pen.text(mark.at - glm::vec2(0, r + pen.unit(0.015f)), 0.018f, colour, o.metres < 1000 ? std::format("{}{:.0f} m", o.heavy ? "heavy  " : "", o.metres) : std::format("{}{:.1f} km", o.heavy ? "heavy  " : "", o.metres / 1000));
        if (f.lock > 0) {                                       // it closes in
            const bool ready = f.lock >= 1;
            pen.corners(mark.at, r * (1.25f + 1.5f * (1 - std::min(f.lock, 1.0f))), ready ? kWarn : kPlain, ready ? 2.5f : 1.5f);
            if (ready) pen.text(mark.at + glm::vec2(0, r + pen.unit(0.038f)), 0.018f, kWarn, "MISSILE READY");
        }
    }
    if (f.has_lead) {
        const EdgeMark lead = edge_mark(pen.view_proj, f.lead, pen.size, 0);
        if (lead.inside) {
            pen.ring(lead.at, pen.unit(0.011f), kGood, 1.6f);
            pen.list.AddCircleFilled(pen.at(lead.at), pen.unit(0.0022f), kGood);
        }
    }
}

void own_ship(const HudFacts& f, Pen& pen)
{
    const glm::vec2 middle = pen.size * 0.5f, pointer = middle + glm::vec2(f.pointer.x, -f.pointer.y) * middle.y;
    // Where the ship will turn to, and where its weapons shoot.
    pen.line(middle + (pointer - middle) * 0.12f, middle + (pointer - middle) * 0.9f, faded(kDim, 0.45f));
    pen.ring(pointer, pen.unit(0.007f), kPlain, 1.3f);
    const EdgeMark aim = edge_mark(pen.view_proj, f.aim, pen.size, 0);
    const float r = pen.unit(0.016f);
    const ImU32 cross = f.overheated ? kWarn : f.helped ? kGood : kPlain;
    for (const glm::vec2 d : {glm::vec2(1, 0), glm::vec2(-1, 0), glm::vec2(0, 1), glm::vec2(0, -1)}) pen.line(aim.at + d * r * 0.45f, aim.at + d * r, cross, 1.6f);
    pen.list.AddCircleFilled(pen.at(aim.at), pen.unit(0.0016f), cross);
    if (f.helped) pen.ring(aim.at, r * 1.15f, faded(kGood, 0.8f), 1.3f);
    if (f.hit > 0) {                                            // four short strokes from the corners: it has landed
        const float in = r * (0.75f + 0.5f * f.hit), out = in + r * 0.7f;
        for (const glm::vec2 d : {glm::vec2(1, 1), glm::vec2(-1, 1), glm::vec2(1, -1), glm::vec2(-1, -1)}) pen.line(aim.at + d * in * 0.7071f, aim.at + d * out * 0.7071f, faded(IM_COL32(255, 255, 255, 255), f.hit), 2.2f);
    }
    if (f.heat > 0.02f) {                                       // a bow beside it
        const float from = 2.4f, to = from + 1.5f * f.heat;
        pen.list.PathArcTo(pen.at(aim.at), r * 1.5f, from, to, 16);
        pen.list.PathStroke(f.heat > 0.8f || f.overheated ? kWarn : kTheirs, 0, 2.5f * pen.thin());
    }

    const float wide = pen.unit(0.24f), high = pen.unit(0.011f), left = middle.x - wide / 2, low = pen.size.y - pen.unit(0.075f);
    pen.bar({left, low}, {wide, high}, f.shield, kOurs);
    pen.bar({left, low + pen.unit(0.018f)}, {wide, high}, f.hull, f.hull < 0.34f ? kWarn : kGood);
    pen.text({left - pen.unit(0.008f), low + high / 2}, 0.016f, kPlain, "shield", 1);
    pen.text({left - pen.unit(0.008f), low + pen.unit(0.018f) + high / 2}, 0.016f, kPlain, "hull", 1);
    pen.text({middle.x, low - pen.unit(0.020f)}, 0.024f, kPlain, how_fast(f.speed));
    if (f.drifting) pen.text({middle.x, low - pen.unit(0.046f)}, 0.018f, kGood, "DRIFTING");
    else if (f.boosting) pen.text({middle.x, low - pen.unit(0.046f)}, 0.018f, kTheirs, "BOOST");
    pen.text({left + wide + pen.unit(0.012f), low + high / 2}, 0.017f, f.missiles ? kPlain : kDim, std::format("missiles {}", f.missiles), 0);
    pen.text({left + wide + pen.unit(0.012f), low + pen.unit(0.018f) + high / 2}, 0.017f, f.flares ? kPlain : kDim, std::format("flares {}", f.flares), 0);

    if (f.hurt > 0) {                                           // the edges of the picture turn red
        const ImU32 red = faded(IM_COL32(255, 40, 20, 110), f.hurt), none = IM_COL32(255, 40, 20, 0);
        const float deep = pen.unit(0.16f), x = pen.size.x, y = pen.size.y;
        pen.list.AddRectFilledMultiColor({0, 0}, {deep, y}, red, none, none, red);
        pen.list.AddRectFilledMultiColor({x - deep, 0}, {x, y}, none, red, red, none);
    }
    if (f.missile_comes) pen.text({middle.x, middle.y + pen.unit(0.16f)}, 0.030f, kWarn, "MISSILE!  C: flare, or turn hard with boost");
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
    const glm::vec2 jolt = f.jerk * pen.unit(0.010f) * glm::vec2(std::sin(97 * f.since_begin), std::cos(83 * f.since_begin)), wide = {pen.unit(0.46f), pen.unit(0.020f)}, from = glm::vec2(middle.x - wide.x / 2, pen.size.y - pen.unit(0.160f)) + jolt;
    const float meet = from.x + wide.x * f.balance;
    pen.list.AddRectFilled(pen.at(from), {meet, from.y + wide.y}, kWayOut);
    pen.list.AddRectFilled({meet, from.y}, pen.at(from + wide), f.balance < 0.3f ? faded(kWarn, blinks) : kTheirs);
    pen.line({meet, from.y - pen.unit(0.010f)}, {meet, from.y + wide.y + pen.unit(0.010f)}, IM_COL32(255, 255, 255, 255), 3);
    pen.text({from.x - pen.unit(0.012f), from.y + wide.y / 2}, 0.022f, kWayOut, "YOU", 1);
    pen.text({from.x + wide.x + pen.unit(0.012f), from.y + wide.y / 2}, 0.022f, kTheirs, "RAIDERS", 0);
    if (f.balance < 0.3f) pen.text({middle.x, from.y - pen.unit(0.030f)}, 0.026f, faded(kWarn, blinks), "THEY ARE TEARING YOU OUT");
}

void ways(const HudFacts& f, Pen& pen)
{
    const glm::vec2 middle = pen.size * 0.5f;
    const glm::vec3 eye = glm::vec3(glm::inverse(f.view)[3]);
    for (const HudFacts::Goal& g : f.goals) {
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
        if (!mark.inside) continue;
        const float r = std::max(pen.unit(0.014f), static_cast<float>(75 / g.metres) * std::abs(pen.view_proj[1][1]) * middle.y);
        if (r < pen.unit(0.3f)) pen.list.PathArcTo(pen.at(mark.at), r, 0.6f, 5.7f, 48), pen.list.PathStroke(g.to_goal ? kLane : kDim, 0, (g.to_goal ? 2.4f : 1.2f) * pen.thin());
        pen.text({mark.at.x, mark.at.y - r - pen.unit(0.030f)}, g.to_goal ? 0.022f : 0.017f, g.to_goal ? kLane : kDim, g.name);
        pen.text({mark.at.x, mark.at.y - r - pen.unit(0.011f)}, 0.016f, g.to_goal ? kLane : kDim, how_far(g.metres));
    }
    for (const HudFacts::Goal& g : f.goals) {                    // where to, and what to do for it
        if (!g.chosen) continue;
        pen.text({middle.x, pen.unit(0.040f)}, 0.026f, kGoal, std::format("{}   {}   {}{}", g.name, g.what, how_far(g.metres), f.rides > 0 ? std::format("   {:.0f} s", f.rides) : g.seconds > 0 ? std::format("   {:.0f} s", g.seconds) : ""));
        if (std::ranges::any_of(f.gates, &HudFacts::Gate::to_goal) && f.enemies == 0 && f.loads <= 0) pen.text({middle.x, pen.unit(0.108f)}, 0.020f, kLane, "or fly through the blue ring: the lane takes 25 s");
        if (const std::string advice = goal_advice(f, g); !advice.empty()) pen.text({middle.x, pen.unit(0.076f)}, 0.024f, kPlain, advice);
    }
    if (f.loads > 0) {                                          // a ring that closes
        const float from = -1.5707963f, r = pen.unit(0.055f);
        pen.list.PathArcTo(pen.at(middle), r, from, from + 6.2831853f * f.loads, 64);
        pen.list.PathStroke(kGood, 0, 3 * pen.thin());
        pen.text({middle.x, middle.y + pen.unit(0.085f)}, 0.022f, kGood, "DRIVE LOADS");
    }
    if (f.charged > 0) pen.text({middle.x, pen.size.y - pen.unit(0.145f)}, 0.022f, kGood, std::format("CHARGED  {:.0f}", std::ceil(f.charged)));
    if (f.says_share > 0 && !f.says.empty()) pen.text({middle.x, middle.y - pen.unit(0.20f)}, 0.028f, faded(kPlain, f.says_share * 2), f.says);
}

}   // namespace

void hud_draw(const HudFacts& f, ImDrawList& list, glm::vec2 size)
{
    if (!(size.x > 0 && size.y > 0)) return;
    Pen pen{list, size, camera_projection(f.fov_y, size.x / size.y) * f.view};
    const glm::vec2 middle = size * 0.5f;
    // With the power gone the lines come back in flickers.
    if (f.dead > 0.02f && std::sin(47 * f.since_begin) + std::sin(29 * f.since_begin + 1) < 3.2f * f.dead - 1.2f) return;
    others(f, pen);
    if (f.under_way) ways(f, pen), caught(f, pen);
    if (f.alive) own_ship(f, pen);

    const std::string wave = f.end != HudFacts::End::None || f.under_way ? "" : f.enemies > 0 ? std::format("wave {} of {}    {} {}", f.wave, f.waves, f.enemies, f.enemies == 1 ? "enemy" : "enemies")
                             : f.wave < f.waves ? std::format("wave {} of {} in {:.0f}", f.wave + 1, f.waves, std::ceil(f.next_wave)) : "";
    if (!wave.empty()) pen.text({middle.x, pen.unit(0.035f)}, 0.024f, kPlain, wave);
    if (f.outside > 0 && f.end == HudFacts::End::None) pen.text({middle.x, middle.y - pen.unit(0.20f)}, 0.034f, kWarn, std::format("TOO FAR AWAY   turn back: {:.0f}", std::max(f.outside_most - f.outside, 0.0f)));
    if (f.end != HudFacts::End::None) {
        const bool won = f.end == HudFacts::End::Won;
        pen.text({middle.x, middle.y - pen.unit(0.16f)}, 0.075f, won ? kGood : kWarn, won ? "WON" : "LOST");
        pen.text({middle.x, middle.y - pen.unit(0.095f)}, 0.028f, kPlain, "Enter: another round");
    } else if (f.since_begin < 20) {
        const float share = std::min(1.0f, 20 - f.since_begin);
        const char* const keys[] = {"mouse          turn and aim", "left button    laser, against shields", "right button   gun, against hulls", "R              missile, once it is ready", "C              flare", "W S            speed", "A D            sideways", "Q E            roll",
                                    "Shift          boost", "Space, held    drift and turn freely", "T              next target", "V  P  F1       view, pause, panel", "J              fast drive, on and off", "G              next goal"};
        for (size_t i = 0; i < std::size(keys) - (f.under_way ? 0 : 2); ++i) pen.text({pen.unit(0.04f), pen.unit(0.52f + 0.032f * static_cast<float>(i))}, 0.020f, faded(kPlain, share), keys[i], 0);
    }
}
