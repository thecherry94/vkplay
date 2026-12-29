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
constexpr ImU32 kNobodys = IM_COL32(225, 232, 215, 235);       // somebody who only has his own business
constexpr ImU32 kLane = IM_COL32(110, 215, 255, 245);
constexpr ImU32 kGoal = IM_COL32(255, 205, 70, 245);           // nothing else has this colour: neither friend nor enemy, and it is found before a planet and before rocks
constexpr ImU32 kTask = IM_COL32(255, 135, 235, 205);          // nor has this one: what is to be broken in a raiders' nest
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

// ---- The screen of a station: where everything lies, in shares of the picture's height ------------------------------
struct DeskPlaces {
    float unit;
    glm::vec2 from = {0.045f, 0.120f}, wide = {1.02f, 0.78f};
    static constexpr float kTab = 0.150f, kTabs = 0.082f, kRows = 0.170f, kRow = 0.076f, kButton = 0.125f;
    glm::vec2 at(float x, float y) const { return (from + glm::vec2(x, y)) * unit; }
    glm::vec2 row(size_t i) const { return {0.02f, kRows + kRow * static_cast<float>(i)}; }
    float less() const { return wide.x - 2 * kButton - 0.03f; }
    float more() const { return wide.x - kButton - 0.02f; }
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

// As in life/standing.h.
constexpr const char* kFeelsWords[] = {"hostile", "unfriendly", "neutral", "friendly", "trusted"};
ImU32 feels_colour(int feels) { constexpr ImU32 k[] = {kWarn, kTheirs, kDim, kGood, kGood}; return k[std::clamp(feels, 0, 4)]; }

void others(const HudFacts& f, Pen& pen)
{
    for (const HudFacts::Other& o : f.others) {
        const ImU32 colour = o.ours ? kOurs : !o.name.empty() ? kNobodys : kTheirs;
        const EdgeMark mark = edge_mark(pen.view_proj, o.place, pen.size);
        if (!mark.inside) {                                     // an arrow at the edge
            if (o.ours || (o.stands && !o.target)) continue;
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
        if (o.stands && !o.target) {                            // a small square, and what it is
            pen.corners(mark.at, std::min(r, pen.unit(0.016f)), faded(colour, 0.5f));
            pen.text(mark.at + glm::vec2(0, std::min(r, pen.unit(0.016f)) + pen.unit(0.012f)), 0.014f, faded(colour, 0.6f), o.stands);
            continue;
        }
        pen.corners(mark.at, r, faded(colour, o.target ? 1.0f : 0.55f), o.target ? 2.0f : 1.0f);
        if (!o.target) continue;
        const float wide = std::max(2 * r, pen.unit(0.06f));
        const glm::vec2 below = mark.at + glm::vec2(-wide / 2, r + pen.unit(0.008f));
        pen.bar(below, {wide, pen.unit(0.005f)}, o.shield, kOurs);
        pen.bar(below + glm::vec2(0, pen.unit(0.008f)), {wide, pen.unit(0.005f)}, o.hull, kTheirs);
        pen.text(mark.at - glm::vec2(0, r + pen.unit(0.015f)), 0.018f, colour, (o.stands ? std::string(o.stands) + "  " : o.heavy ? "heavy  " : "") + (o.metres < 1000 ? std::format("{:.0f} m", o.metres) : std::format("{:.1f} km", o.metres / 1000)));
        if (!o.name.empty()) {
            glm::vec2 at = below + glm::vec2(0, pen.unit(0.026f));
            pen.text(at, 0.019f, colour, o.name, 0), at.y += pen.unit(0.020f);
            pen.text(at, 0.016f, faded(colour, 0.8f), o.note, 0), at.y += pen.unit(0.018f);
            if (o.feels >= 0) pen.text(at, 0.016f, feels_colour(o.feels), kFeelsWords[o.feels], 0), at.y += pen.unit(0.018f);
            if (!o.hold.empty()) pen.text(at, 0.016f, o.caught ? kWarn : kGood, o.hold, 0), at.y += pen.unit(0.018f);
            if (f.scan > 0) {                                   // a line that sweeps over it, and how long it still takes
                const float y = mark.at.y - r + 2 * r * std::fmod(3 * f.scan, 1.0f);
                pen.line({mark.at.x - r, y}, {mark.at.x + r, y}, faded(kGood, 0.8f), 1.6f);
                pen.bar(below + glm::vec2(0, pen.unit(0.016f)), {wide, pen.unit(0.004f)}, f.scan, kGood);
            } else if (f.may_hail) pen.text(at, 0.015f, faded(kDim, 0.9f), f.may_scan ? "H hail   X, held: scan" : "H hail", 0);
        }
        if (f.lock > 0 && o.name.empty()) {                                       // it closes in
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

// book-begin: radio
// Somebody talks: a small screen with whoever it is, his name, his words as they come, and how loud he is. No picture of him is sent, only what a cheap camera makes of a helmet.
void radio(const HudFacts& f, Pen& pen)
{
    const HudFacts::Radio& r = f.radio;
    if (r.fades <= 0) return;
    const ImU32 whose = r.civil ? kLane : kTheirs;
    const float a = r.fades, line = pen.unit(0.0245f), face = pen.unit(0.078f), pad = pen.unit(0.010f), wide = pen.unit(0.50f);
    const glm::vec2 at = {pen.unit(0.040f), pen.unit(0.150f)};
    // The words in lines, all of them from the start, so that nothing jumps while they come.
    ImFont* font = ImGui::GetFont();
    const float letters = pen.unit(0.022f), room = wide - face - 3 * pad;
    std::vector<std::string> lines(1);
    for (size_t i = 0; i < r.words.size();) {
        const size_t end = std::min(r.words.find(' ', i), r.words.size());
        const std::string word = r.words.substr(i, end - i), next = lines.back().empty() ? word : lines.back() + " " + word;
        if (!lines.back().empty() && font->CalcTextSizeA(letters, 1e9f, 0, next.c_str()).x > room) lines.push_back(word);
        else lines.back() = next;
        i = end + 1;
    }
    const float high = std::max(face + 2 * pad, pen.unit(0.040f) + line * static_cast<float>(lines.size()) + pad), cut = pen.unit(0.018f);
    const ImU32 edge = faded(whose, a), back = faded(IM_COL32(10, 14, 20, 185), a);
    // A box with one corner off, and a thick edge on the side from which it comes.
    const ImVec2 box[] = {pen.at(at), {at.x + wide - cut, at.y}, {at.x + wide, at.y + cut}, {at.x + wide, at.y + high}, {at.x, at.y + high}};
    pen.list.AddConvexPolyFilled(box, 5, back);
    pen.list.AddPolyline(box, 5, faded(edge, 0.55f), ImDrawFlags_Closed, pen.thin());
    pen.list.AddRectFilled({at.x - pen.unit(0.004f), at.y}, {at.x, at.y + high}, edge);

    // The face: a helmet, drawn from a number, so everybody has his own. His visor flickers with his voice.
    const glm::vec2 m = at + glm::vec2(pad + face / 2, pad + face / 2);
    const float now = r.loud.empty() ? 0 : r.loud.back(), h = face / 2, shake = r.cut && r.typed >= 1 ? pen.unit(0.003f) * std::sin(90 * f.since_begin) : 0;
    pen.list.AddRectFilled(pen.at(m - h), pen.at(m + h), faded(r.civil ? IM_COL32(12, 28, 42, 220) : IM_COL32(40, 22, 14, 220), a));
    const uint32_t own = r.voice ^ (r.voice >> 13);
    const auto part = [&](int shift, float low, float most) { return low + (most - low) * static_cast<float>(own >> shift & 15) / 15; };
    const glm::vec2 c = m + glm::vec2(shake, h * 0.06f);
    const float round = h * part(0, 0.50f, 0.66f), tall = part(4, 0.95f, 1.25f), eye = h * part(8, 0.12f, 0.26f), slit = round * part(12, 0.62f, 0.90f);
    const ImU32 light = faded(whose, a * (0.55f + 0.45f * now));
    pen.list.PathClear();
    for (int i = 0; i <= 24; ++i) {
        const float t = 3.14159265f * (1 + static_cast<float>(i) / 24);
        pen.list.PathLineTo({c.x + round * std::cos(t), c.y + round * tall * std::sin(t)});
    }
    pen.list.PathLineTo({c.x + round * 0.86f, c.y + round * 0.75f}), pen.list.PathLineTo({c.x - round * 0.86f, c.y + round * 0.75f});
    pen.list.PathStroke(light, ImDrawFlags_Closed, 1.8f * pen.thin());
    if (own >> 16 & 1) pen.list.AddRectFilled({c.x - slit, c.y - eye}, {c.x + slit, c.y + eye * 0.4f}, light, eye * 0.4f);
    else for (const float s : {-1.0f, 1.0f}) pen.list.AddCircleFilled({c.x + s * slit * 0.55f, c.y - eye * 0.3f}, eye * 0.8f, light);
    if (own >> 17 & 1) pen.line(c + glm::vec2(round * 0.5f, -round * tall * 0.8f), c + glm::vec2(round * 0.9f, -h * 1.0f), light, 1.5f);         // an aerial
    if (own >> 18 & 1) pen.line(c + glm::vec2(-round * 0.7f, -round * 0.5f), c + glm::vec2(-round * 0.2f, round * 0.3f), light, 1.5f);          // a scratch
    for (int i = 0; i < 5; ++i) {                              // a grille that moves as he talks
        const float x = (static_cast<float>(i) - 2) * round * 0.22f, open = round * (0.06f + 0.20f * now * (1 - 0.25f * std::abs(static_cast<float>(i) - 2)));
        pen.line(c + glm::vec2(x, round * 0.45f - open), c + glm::vec2(x, round * 0.45f + open), light, 1.6f);
    }
    for (float y = -h; y < h; y += pen.unit(0.0045f)) pen.line({m.x - h, m.y + y}, {m.x + h, m.y + y}, faded(IM_COL32(0, 0, 0, 90), a));          // lines of a cheap screen
    if (const float roll = std::fmod(f.since_begin * 0.7f, 1.0f); true) pen.list.AddRectFilled({m.x - h, m.y - h + 2 * h * roll}, {m.x + h, std::min(m.y + h, m.y - h + 2 * h * roll + pen.unit(0.006f))}, faded(whose, 0.14f * a));

    const float x = at.x + face + 2 * pad;
    std::string who = r.who;
    std::ranges::transform(who, who.begin(), [](char ch) { return ch >= 'a' && ch <= 'z' ? static_cast<char>(ch - 32) : ch; });
    pen.text({x, at.y + pad + pen.unit(0.008f)}, 0.017f, edge, who, 0);
    for (size_t i = 0; i < r.loud.size(); ++i) {               // his voice, running to the left
        const float right = at.x + wide - pad - cut - static_cast<float>(r.loud.size() - i) * pen.unit(0.0036f), up = pen.unit(0.001f + 0.009f * r.loud[i]);
        pen.line({right, at.y + pad + pen.unit(0.008f) - up}, {right, at.y + pad + pen.unit(0.008f) + up}, faded(edge, 0.75f), 1.2f);
    }
    auto left = static_cast<size_t>(std::ceil(r.typed * static_cast<float>(r.words.size())));
    for (size_t i = 0; i < lines.size() && left > 0; ++i) {
        pen.text({x, at.y + pen.unit(0.040f) + line * (static_cast<float>(i) + 0.3f)}, 0.022f, faded(IM_COL32(255, 232, 205, 245), a), lines[i].substr(0, left), 0);
        left -= std::min(left, lines[i].size() + 1);
    }
}
// book-end: radio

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

// book-begin: tasks
// What is to be done here. On the screen: a six-sided mark with its name. Beside it, above or behind: an arrow around the middle, where one looks anyway.
void tasks(const HudFacts& f, Pen& pen)
{
    if (f.tasks.empty()) return;
    const glm::vec2 middle = pen.size * 0.5f;
    std::string line;
    for (const HudFacts::Task& t : f.tasks) line += std::format("{}{} {}{}", line.empty() ? "" : "      ", t.name, how_far(t.metres), t.note.empty() ? "" : ", " + t.note);
    // Before sunlit rock one could not read it.
    const float half = pen.unit(0.36f), top = pen.unit(0.022f), high = pen.unit(f.enemies > 0 ? 0.060f : 0.034f);
    constexpr ImU32 kDark = IM_COL32(8, 10, 16, 120), kNone = IM_COL32(8, 10, 16, 0);
    pen.list.AddRectFilledMultiColor({middle.x - half, top}, {middle.x, top + high}, kNone, kDark, kDark, kNone);
    pen.list.AddRectFilledMultiColor({middle.x, top}, {middle.x + half, top + high}, kDark, kNone, kNone, kDark);
    pen.text({middle.x, pen.unit(0.040f)}, 0.021f, kTask, line);
    if (f.enemies > 0) pen.text({middle.x, pen.unit(0.068f)}, 0.021f, kPlain, std::format("{} {}   J: flee", f.enemies, f.enemies == 1 ? "raider" : "raiders"));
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

// What one can say, below what one hears; and what the others think of it.
void talk(const HudFacts& f, Pen& pen)
{
    float y = pen.unit(0.316f);
    const float x = pen.unit(0.040f);
    for (size_t i = 0; i < f.choices.size(); ++i, y += pen.unit(0.027f)) {
        pen.text({x + pen.unit(0.010f), y}, 0.021f, kLane, std::format("{}", i + 1), 0);
        pen.text({x + pen.unit(0.034f), y}, 0.021f, kPlain, f.choices[i], 0);
    }
    if (!f.choices.empty()) {
        y += pen.unit(0.010f);
        for (const auto& [who, feels] : f.standing) pen.text({x + pen.unit(0.010f), y}, 0.017f, faded(kPlain, 0.75f), who, 0), pen.text({x + pen.unit(0.135f), y}, 0.017f, feels == 2 ? faded(kPlain, 0.75f) : feels_colour(feels), kFeelsWords[feels], 0), y += pen.unit(0.020f);
        y += pen.unit(0.012f);
    }
    for (const auto& [who, by] : f.news) pen.text({x + pen.unit(0.010f), y}, 0.020f, by < 0 ? kWarn : kGood, std::format("{}  {}{}", who, by > 0 ? "+" : "", by), 0), y += pen.unit(0.024f);
}

// How one comes in: a square with the line in its middle, how far it still is, and how fast one may be here.
void dock(const HudFacts& f, Pen& pen)
{
    const HudFacts::Dock& d = f.dock;
    if (!d.on) return;
    const glm::vec2 middle = {pen.size.x - pen.unit(0.16f), pen.unit(0.115f)};
    if (d.held) return pen.text({pen.size.x * 0.5f, pen.unit(0.050f)}, 0.024f, kGood, d.what);
    const float half = pen.unit(0.055f);
    pen.corners(middle, half, faded(kPlain, 0.8f), 1.4f);
    pen.line(middle - glm::vec2(half * 0.5f, 0), middle + glm::vec2(half * 0.5f, 0), faded(kPlain, 0.35f)), pen.line(middle - glm::vec2(0, half * 0.5f), middle + glm::vec2(0, half * 0.5f), faded(kPlain, 0.35f));
    // The mark is the line, seen from the ship: fly towards it.
    const float off = glm::length(d.beside);
    const glm::vec2 to = off > 1e-3f ? glm::vec2(-d.beside.x, d.beside.y) / off * half * 0.92f * std::min(1.0f, std::sqrt(off / 80)) : glm::vec2(0);
    pen.ring(middle + to, pen.unit(0.008f), off < 14 ? kGood : off < 45 ? kGoal : kWarn, 2.4f);
    const bool fast = f.speed > d.limit * 1.12f;
    pen.text({middle.x, middle.y + half + pen.unit(0.018f)}, 0.022f, kPlain, "berth  " + how_far(static_cast<double>(d.left)));
    pen.text({middle.x, middle.y + half + pen.unit(0.042f)}, 0.020f, fast ? kWarn : kGood, fast ? std::format("slower: {:.0f} m/s", d.limit) : std::format("up to {:.0f} m/s", d.limit));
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
    // Below it; close by that would be on one's own ship, so then above it.
    const glm::vec2 at = mark.at + glm::vec2(-wide, mark.at.y + wide < 0.62f * pen.size.y ? wide + pen.unit(0.018f) : -wide - pen.unit(0.040f));
    pen.text(at, 0.021f, colour, std::format("{}   {}", s.name, how_far(s.metres)), 0);
    pen.text(at + glm::vec2(0, pen.unit(0.022f)), 0.018f, kPlain, "H   hail, dock", 0);
}

void neighbours(const HudFacts& f, Pen& pen)
{
    const glm::vec2 middle = pen.size * 0.5f;
    const HudFacts::Neighbour* next = nullptr;
    if (f.dock.on) return;                                      // through the walls of a hall they would only be in the way
    for (const HudFacts::Neighbour& n : f.neighbours) {
        if (f.carried && !n.patrol && (!next || n.seconds < next->seconds)) next = &n;
        const EdgeMark mark = edge_mark(pen.view_proj, n.place, pen.size);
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
        pen.text({middle.x, pen.size.y - pen.unit(0.175f)}, 0.022f, kLane, next ? std::format("HIGHWAY   {} in {:.0f} s", next->name, std::ceil(next->seconds)) : "HIGHWAY");
        pen.text({middle.x, pen.size.y - pen.unit(0.150f)}, 0.016f, faded(kLane, 0.7f), "steer out, or S, to leave");
    } else if (f.highway) {
        const EdgeMark mark = edge_mark(pen.view_proj, f.highway_at, pen.size);
        if (!mark.inside) return;
        pen.ring(mark.at, pen.unit(0.009f), faded(kLane, 0.8f), 1.4f);
        pen.text({mark.at.x + pen.unit(0.016f), mark.at.y}, 0.016f, faded(kLane, 0.8f), "highway  " + how_far(f.highway_metres), 0);
    }
}

void ways(const HudFacts& f, Pen& pen)
{
    const glm::vec2 middle = pen.size * 0.5f;
    neighbours(f, pen), station(f, pen), talk(f, pen), dock(f, pen);
    if (f.dock.on) return;                                      // where one goes afterwards can wait
    const glm::vec3 eye = glm::vec3(glm::inverse(f.view)[3]);
    for (const HudFacts::Goal& g : f.goals) {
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
            pen.text({middle.x, pen.unit(0.140f)}, 0.022f, back_in, g.dark ? std::format("lane {}   dark until the raiders are gone", how_far(g.metres)) : std::format("back into the lane {}", how_far(g.metres)));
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
        pen.text({middle.x, pen.unit(0.040f)}, 0.026f, kGoal, std::format("{}   {}   {}{}", g.name, g.what, how_far(g.metres), f.rides > 0 ? std::format("   {:.0f} s", f.rides) : g.seconds > 0 ? std::format("   {:.0f} s", g.seconds) : ""));
        if (std::ranges::any_of(f.gates, &HudFacts::Gate::to_goal) && f.enemies == 0 && f.loads <= 0) pen.text({middle.x, pen.unit(0.108f)}, 0.020f, kLane, "or through the rings of the lane: 25 s");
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

DeskAt desk_at(const HudFacts::Desk& d, glm::vec2 size, glm::vec2 pointer)
{
    DeskAt out;
    if (!d.on || !(size.y > 0)) return out;
    const DeskPlaces p{.unit = size.y};
    const glm::vec2 at = pointer / size.y - p.from;
    if (at.x < 0 || at.y < 0 || at.x > p.wide.x || at.y > p.wide.y) return out;
    if (std::abs(at.y - p.kTabs) < 0.022f)
        if (const int tab = static_cast<int>((at.x - 0.02f) / p.kTab); at.x >= 0.02f && tab < static_cast<int>(d.pages.size())) out.page = tab;
    for (size_t i = 0; i < d.rows.size(); ++i) {
        const float y = p.row(i).y;
        if (at.y < y - 0.5f * p.kRow || at.y >= y + 0.5f * p.kRow) continue;
        out.row = static_cast<int>(i);
        if (!d.rows[i].less.empty() && at.x >= p.less() && at.x < p.less() + p.kButton) out.button = -1;
        if (!d.rows[i].more.empty() && at.x >= p.more() && at.x < p.more() + p.kButton) out.button = 1;
    }
    return out;
}

namespace {
void desk(const HudFacts& f, Pen& pen)
{
    const HudFacts::Desk& d = f.desk;
    if (!d.on) return;
    const DeskPlaces p{.unit = pen.size.y};
    const glm::vec2 a = p.at(0, 0), b = p.at(p.wide.x, p.wide.y);
    const DeskAt under = desk_at(d, pen.size, pen.size * 0.5f + glm::vec2(f.pointer.x, -f.pointer.y) * pen.size.y * 0.5f);
    pen.list.AddRectFilled(pen.at(a), pen.at(b), IM_COL32(8, 13, 20, 214), pen.unit(0.008f)), pen.list.AddRect(pen.at(a), pen.at(b), faded(kLane, 0.5f), pen.unit(0.008f), 0, pen.thin());
    pen.text(p.at(0.02f, 0.036f), 0.034f, kPlain, d.title, 0);
    pen.text(p.at(p.wide.x - 0.02f, 0.028f), 0.022f, kGoal, f.purse, 1), pen.text(p.at(p.wide.x - 0.02f, 0.052f), 0.017f, faded(kPlain, 0.8f), "hold  " + f.hold, 1);
    for (size_t i = 0; i < d.pages.size(); ++i) {
        const glm::vec2 at = p.at(0.02f + p.kTab * static_cast<float>(i), p.kTabs);
        const bool chosen = static_cast<int>(i) == d.page, lit = under.page == static_cast<int>(i);
        pen.text(at, 0.021f, chosen ? kLane : faded(kPlain, lit ? 1.0f : 0.6f), std::format("{}  {}", i + 1, d.pages[i]), 0);
        if (chosen) pen.line(at + glm::vec2(0, pen.unit(0.019f)), at + glm::vec2(pen.unit(p.kTab - 0.03f), pen.unit(0.019f)), kLane, 2);
    }
    // Numbers stand under each other, whatever their names are.
    // Where no row has a left button they move into its place.
    const bool lefts = std::ranges::any_of(d.rows, [](const HudFacts::Desk::Row& row) { return !row.less.empty(); });
    const auto column = [&](size_t i, size_t many) { return i == 0 ? 0.02f : (lefts ? p.less() : p.more()) - 0.02f - 0.105f * static_cast<float>(many - 1 - i); };
    for (size_t i = 1; i < d.heads.size(); ++i) pen.text(p.at(column(i, d.heads.size()), 0.126f), 0.015f, faded(kPlain, 0.5f), d.heads[i], 1);
    for (size_t i = 0; i < d.rows.size(); ++i) {
        const HudFacts::Desk::Row& row = d.rows[i];
        const float y = p.row(i).y;
        const bool chosen = static_cast<int>(i) == d.row;
        if (chosen) pen.list.AddRectFilled(pen.at(p.at(0.008f, y - 0.47f * p.kRow)), pen.at(p.at(p.wide.x - 0.008f, y + 0.47f * p.kRow)), IM_COL32(60, 120, 170, 60), pen.unit(0.004f));
        // What is said about it, in two lines at most, as wide as there is room beside its buttons.
        std::vector<std::string> lines(1);
        const float room = pen.unit((row.cells.size() > 1 ? column(1, row.cells.size()) - 0.09f : lefts ? p.less() : p.more()) - 0.04f);
        for (size_t at = 0; at < row.below.size();) {
            const size_t end = std::min(row.below.find(' ', at), row.below.size());
            const std::string word = row.below.substr(at, end - at), next = lines.back().empty() ? word : lines.back() + " " + word;
            if (!lines.back().empty() && ImGui::GetFont()->CalcTextSizeA(pen.unit(0.016f), 1e9f, 0, next.c_str()).x > room) lines.push_back(word);
            else lines.back() = next;
            at = end + 1;
        }
        const float up = row.below.empty() ? 0 : lines.size() > 1 ? 0.021f : 0.011f;
        for (size_t k = 0; k < row.cells.size(); ++k) pen.text(p.at(column(k, row.cells.size()), y - up), 0.021f, chosen ? kPlain : faded(kPlain, 0.85f), row.cells[k], k == 0 ? 0.0f : 1.0f);
        for (size_t k = 0; k < std::min<size_t>(lines.size(), 3); ++k) if (!lines[k].empty()) pen.text(p.at(0.02f, y - up + 0.024f + 0.018f * static_cast<float>(k)), 0.016f, faded(kPlain, 0.6f), lines[k], 0);
        for (const auto& [words, x, which] : {std::tuple{&row.less, p.less(), -1}, {&row.more, p.more(), 1}}) {
            if (words->empty()) continue;
            const glm::vec2 from = p.at(x, y - 0.021f), to = p.at(x + p.kButton, y + 0.021f);
            const bool lit = under.row == static_cast<int>(i) && under.button == which;
            pen.list.AddRectFilled(pen.at(from), pen.at(to), lit ? IM_COL32(70, 150, 200, 190) : IM_COL32(40, 70, 95, 150), pen.unit(0.004f));
            pen.text((from + to) * 0.5f, 0.018f, kPlain, *words);
        }
    }
    if (!d.says.empty()) pen.text(p.at(0.02f, p.wide.y - 0.066f), 0.020f, d.good ? kGood : kWarn, d.says, 0);
    pen.text(p.at(0.02f, p.wide.y - 0.026f), 0.015f, faded(kPlain, 0.5f), "mouse, or W S and A D   Shift: as much as goes   1 to 5: pages", 0);
    pen.ring(pen.size * 0.5f + glm::vec2(f.pointer.x, -f.pointer.y) * pen.size.y * 0.5f, pen.unit(0.006f), kPlain, 2);
}

// In flight: what he has, and what he has promised.
void purse(const HudFacts& f, Pen& pen)
{
    float y = pen.size.y - pen.unit(0.055f);
    const float x = pen.size.x - pen.unit(0.035f);
    if (!f.purse.empty()) pen.text({x, y}, 0.017f, faded(kGoal, 0.9f), f.purse + "    " + f.hold, 1);
    for (const std::string& job : f.jobs) y -= pen.unit(0.022f), pen.text({x, y}, 0.015f, faded(kPlain, 0.7f), job, 1);
    y = pen.unit(0.205f);
    for (const auto& [words, good] : f.tidings) pen.text({pen.size.x * 0.5f, y}, 0.022f, good ? kGood : kWarn, words), y += pen.unit(0.026f);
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
    if (f.loads <= 0) tasks(f, pen);
    if (f.alive && !f.desk.on) own_ship(f, pen), purse(f, pen);
    desk(f, pen);
    if (!f.desk.on) radio(f, pen);

    const std::string wave = f.end != HudFacts::End::None || f.under_way ? "" : f.enemies > 0 ? std::format("wave {} of {}    {} {}", f.wave, f.waves, f.enemies, f.enemies == 1 ? "enemy" : "enemies")
                             : f.wave < f.waves ? std::format("wave {} of {} in {:.0f}", f.wave + 1, f.waves, std::ceil(f.next_wave)) : "";
    if (!wave.empty()) pen.text({middle.x, pen.unit(0.035f)}, 0.024f, kPlain, wave);
    if (f.outside > 0 && f.end == HudFacts::End::None) pen.text({middle.x, middle.y - pen.unit(0.20f)}, 0.034f, kWarn, std::format("TOO FAR AWAY   turn back: {:.0f}", std::max(f.outside_most - f.outside, 0.0f)));
    if (f.end != HudFacts::End::None) {
        const bool won = f.end == HudFacts::End::Won;
        pen.text({middle.x, middle.y - pen.unit(0.16f)}, 0.075f, won ? kGood : kWarn, won ? "WON" : "LOST");
        pen.text({middle.x, middle.y - pen.unit(0.095f)}, 0.028f, kPlain, "Enter: another round");
    } else if (f.since_begin < 20 && f.choices.empty() && !f.dock.on) {
        const float share = std::min(1.0f, 20 - f.since_begin);
        const char* const keys[] = {"mouse          turn and aim", "left button    laser, against shields", "right button   gun, against hulls", "R              missile, once it is ready", "C              flare", "W S            speed", "A D            sideways", "Q E            roll",
                                    "Shift          boost", "Space, held    drift and turn freely", "T              choose a ship or a station", "V  P  F1       view, pause, panel", "J              fast drive, on and off", "G              next goal", "H              hail it, ask to dock", "X, held        look into a hold"};
        for (size_t i = 0; i < std::size(keys) - (f.under_way ? 0 : 4); ++i) pen.text({pen.unit(0.04f), pen.unit(0.50f + 0.030f * static_cast<float>(i))}, 0.020f, faded(kPlain, share), keys[i], 0);
    }
}
