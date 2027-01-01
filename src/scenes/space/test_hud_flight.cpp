// Whether one can read what stands before a pilot: in every look, at several sizes of the picture and in every state that hud_samples.cpp knows, no words lie over other words, none leave the picture, none come close to the sight, and
// none are too small or left out. Nothing is rendered: Pen writes down what it writes (PenWords).
//
//   test_hud_flight              all of it
//   test_hud_flight <screen>     one of them, with every line of words that it writes
#include "base/camera.h"
#include "base/ui_on_cpu.h"
#include "scenes/space/hud_samples.h"
#include "scenes/space/cockpit.h"
#include "scenes/space/look.h"
#include "scenes/space/pen.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <format>
#include <string>
#include <vector>

using glm::vec2;

namespace {

int g_wrong = 0;
void wrong(const std::string& what) { if (++g_wrong <= 60) std::printf("FAIL %s\n", what.c_str()); }

// Two boxes that may be turned or seen in perspective: apart, if a line along one of their edges lies between them. by: pixels that they may share.
bool over(const PenWords& a, const PenWords& b, float by)
{
    for (const auto* box : {&a, &b})
        for (int i = 0; i < 4; ++i) {
            const vec2 edge = box->corners[(i + 1) % 4] - box->corners[i], n = glm::normalize(vec2(edge.y, -edge.x) + vec2(1e-6f));
            const auto reach = [&](const PenWords& w) { vec2 is = vec2(1e9f, -1e9f); for (const vec2& c : w.corners) is = vec2(std::min(is.x, glm::dot(c, n)), std::max(is.y, glm::dot(c, n))); return is; };
            const vec2 p = reach(a), q = reach(b);
            if (p.y - by <= q.x || q.y - by <= p.x) return false;
        }
    return true;
}
bool close_to(const PenWords& w, vec2 m, float r)
{
    vec2 low = vec2(1e9f), high = vec2(-1e9f);
    for (const vec2& c : w.corners) low = glm::min(low, c), high = glm::max(high, c);
    return glm::distance(glm::clamp(m, low, high), m) < r;
}
// Whether words lie half behind a round instrument. What is written into it lies within.
bool behind_dial(const PenWords& w, const PenWords& dial, float by)
{
    const vec2 m = 0.5f * (dial.corners[0] + dial.corners[2]);
    const float r = 0.5f * glm::distance(dial.corners[0], dial.corners[1]) - by;
    if (std::ranges::all_of(w.corners, [&](const vec2& c) { return glm::distance(c, m) < 1.15f * r; })) return false;
    for (int i = 0; i < 4; ++i) {
        const vec2 a = w.corners[i], edge = w.corners[(i + 1) % 4] - a;
        if (glm::distance(a + edge * std::clamp(glm::dot(m - a, edge) / std::max(glm::dot(edge, edge), 1e-6f), 0.0f, 1.0f), m) < r) return true;
    }
    return false;
}
// The lamps on the hood are painted on the model in those letters; they repeat what is said elsewhere.
bool is_lamp(const std::string& w) { constexpr std::array kLamps = {"HULL", "SHIELD", "HEAT", "MASTER CAUTION", "MISSILE", "MASS LOCK", "FUEL LOW", "O2 LOW"}; return std::ranges::find(kLamps, w) != kLamps.end(); }
// Radio and talk have tests of their own: here only where they lie is asked, not how large they are.
bool is_spoken(const HudFacts& f, const std::string& w)
{
    const auto says = [&](const std::string& all) { return all.find(w) != std::string::npos; };
    return says(f.radio.words) || says(f.radio.who) || says(f.talk.who) || says(f.talk.note) || std::ranges::any_of(f.choices, says) || (w.size() == 1 && !f.choices.empty()) || (!f.choices.empty() && std::ranges::any_of(kFeelsWords, [&](const char* k) { return w == k; }));
}

// Returns how many faults were found.
int judge(const std::vector<PenWords>& all, vec2 size, const HudFacts& f, const std::string& where, bool tells = true)
{
    int found = 0;
    const float u = size.y / 1440;
    const auto says = [&](const std::string& what) { ++found; if (tells) wrong(where + ": " + what); };
    const EdgeMark aim = edge_mark(camera_projection(f.fov_y, size.x / size.y) * f.view, f.aim, size, 0);
    // While the ship throws him about, its own screens may move out of the picture a little, but nothing that hangs in the air.
    const bool flung = f.seated && f.seat && glm::distance(glm::vec3(glm::inverse(f.view)[3]), glm::vec3(f.seat->eyes)) > 0.02f;
    for (size_t i = 0; i < all.size(); ++i) {
        const PenWords& w = all[i];
        if (w.words == kPenDial) continue;
        if (!f.looks_around && !flung) for (const PenWords& dial : all) if (dial.words == kPenDial && behind_dial(w, dial, 2 * u)) says(std::format("\"{}\" lies behind a dial at {:.0f}, {:.0f}", w.words, w.corners[0].x, w.corners[0].y));
        if (flung && w.corners[0].y > 0.78f * size.y) continue;
        const auto outside = [&](const vec2& c) { return c.x < -0.5f || c.y < -0.5f || c.x > size.x + 0.5f || c.y > size.y + 0.5f; };
        if (f.looks_around && std::ranges::all_of(w.corners, outside)) continue;
        if (!f.looks_around && std::ranges::any_of(w.corners, outside)) says(std::format("\"{}\" leaves the picture at {:.0f}, {:.0f}", w.words, w.corners[0].x, w.corners[0].y));
        const auto letters = std::ranges::count_if(w.words, [](char c) { return c != ' ' && (c & 0xC0) != 0x80; });
        if (w.drawn >= 0 && w.drawn < letters && !f.looks_around) says(std::format("of \"{}\" only {} letters are drawn", w.words, w.drawn));
        if (!is_lamp(w.words) && !is_spoken(f, w.words) && !f.looks_around && w.high < 21.6f * u) says(std::format("\"{}\" is only {:.1f} of 1440 high", w.words, w.high / u));
        if (f.alive && f.epilogue.empty())
            if ((!f.looks_around && close_to(w, 0.5f * size, 80 * u)) || (aim.inside && close_to(w, aim.at, 80 * u))) says(std::format("\"{}\" comes too close to the sight", w.words));
        for (size_t k = 0; k < i; ++k) if (all[k].words != kPenDial && over(w, all[k], 1.5f * u)) says(std::format("\"{}\" lies over \"{}\" at {:.0f}, {:.0f}", w.words, all[k].words, w.corners[0].x, w.corners[0].y));
    }
    return found;
}

std::vector<PenWords> written(const std::string& screen, HudSample how, vec2 size)
{
    std::vector<PenWords> all;
    ImGui::GetIO().DisplaySize = {size.x, size.y};
    ImGui::NewFrame();
    pen_words = &all;
    hud_sample_draw(screen, how, *ImGui::GetBackgroundDrawList(), size, {}, nullptr);
    pen_words = nullptr;
    ImGui::Render();
    return all;
}

// What a test like this is worth, it says itself: each fault once on purpose.
void notices()
{
    const vec2 size = {2560, 1440};
    HudFacts f;
    f.alive = true, f.aim = {0, 0, -100};
    const auto faults = [&](const auto& draws) {
        std::vector<PenWords> all;
        ImGui::NewFrame();
        Pen pen{*ImGui::GetBackgroundDrawList(), size, glm::mat4(1)};
        pen_words = &all, draws(pen), pen_words = nullptr;
        ImGui::Render();
        return judge(all, size, f, "", false);
    };
    const Letters type = look().type.label;
    if (faults([&](Pen& pen) { pen.write({300, 300}, type, IM_COL32_WHITE, "Kestrel"), pen.write({300, 340}, type, IM_COL32_WHITE, "18 km"); }) != 0) wrong("two lines below each other are no fault");
    if (faults([&](Pen& pen) { pen.write({300, 300}, type, IM_COL32_WHITE, "Kestrel"), pen.write({340, 310}, type, IM_COL32_WHITE, "18 km"); }) != 1) wrong("words over words are not noticed");
    if (faults([&](Pen& pen) { pen.open({300, 300}, type, IM_COL32_WHITE, "Kestrel"); }) != 0) wrong("the dark edge around letters is taken for words");
    if (faults([&](Pen& pen) { pen.write({2540, 300}, type, IM_COL32_WHITE, "Kestrel"); }) != 2) wrong("words that leave the picture are not noticed");
    if (faults([&](Pen& pen) { const Onto lower(pen, [&](vec2 p) { return glm::vec3(2 * p.x / size.x - 1, 2 * (p.y + 400) / size.y - 1, 0); }); pen.write({300, -100}, type, IM_COL32_WHITE, "Kestrel"); }) != 0) wrong("what is drawn beside the picture and lands in it is not there");
    if (faults([&](Pen& pen) { pen.write({1300, 760}, type, IM_COL32_WHITE, "Kestrel"); }) != 1) wrong("words before the sight are not noticed");
    const auto dial = [&](Pen& pen) { pen_words->push_back({kPenDial, {{200, 200}, {400, 200}, {400, 400}, {200, 400}}, 200}), pen.write({270, 300}, type, IM_COL32_WHITE, "18"); };
    if (faults(dial) != 0) wrong("what is written into a dial is no fault");
    if (faults([&](Pen& pen) { dial(pen), pen.write({380, 330}, type, IM_COL32_WHITE, "Kestrel"); }) != 1) wrong("words behind a dial are not noticed");
    Letters small = type;
    small.high = px(18);
    if (faults([&](Pen& pen) { pen.write({300, 300}, small, IM_COL32_WHITE, "Kestrel"); }) != 1) wrong("small letters are not noticed");
    // On a surface in the world counts what has become of them.
    if (faults([&](Pen& pen) { const Onto half(pen, [&](vec2 p) { return glm::vec3(p.x / size.x - 0.5f, p.y / size.y - 0.5f, 0); }); pen.write({300, 300}, type, IM_COL32_WHITE, "Kestrel"); }) != 1) wrong("letters that become small on a surface are not noticed");
}

}   // namespace

int main(int many, char** args)
{
    const std::string only = many > 1 ? args[1] : "";
    ui_on_cpu_begin(vec2(2560, 1440), std::filesystem::path(args[0]).parent_path() / "fonts");
    notices();
    int looked_at = 0, most = 0;
    for (const LookKind kind : {LookKind::Ice, LookKind::Ember, LookKind::Signal}) {
        look_use(kind);
        for (const vec2 size : {vec2(2560, 1440), vec2(1280, 720), vec2(3440, 1440), vec2(1920, 1200)})
            for (const std::string& screen : hud_sample_names()) {
                if (only.empty() ? !screen.starts_with("seat") && !screen.starts_with("chase") && screen != "epilogue" : screen != only) continue;
                for (const HudSample how : {HudSample::Plain, HudSample::Long, HudSample::Empty}) {
                    const std::vector<PenWords> all = written(screen, how, size);
                    const HudFacts f = hud_sample(screen, how);
                    const std::string where = std::format("{}, {} {}, {:.0f}x{:.0f}", look().name, screen, how == HudSample::Plain ? "plain" : how == HudSample::Long ? "long" : "empty", size.x, size.y);
                    if (all.empty()) wrong(where + ": nothing is written");
                    judge(all, size, f, where), ++looked_at, most = std::max(most, ImGui::GetBackgroundDrawList()->VtxBuffer.Size);
                    if (!only.empty()) for (const PenWords& w : all) std::printf("  %s: %5.0f %5.0f %4.1f  %s\n", where.c_str(), static_cast<double>(w.corners[0].x), static_cast<double>(w.corners[0].y), static_cast<double>(w.high), w.words.c_str());
                }
            }
    }
    ImGui::DestroyContext();
    if (looked_at == 0) wrong("no such screen");
    if (g_wrong == 0) return std::printf("ok: %d screens, at most %d corners in one\n", looked_at, most), 0;
    return std::printf("%d faults in %d screens, at most %d corners in one\n", g_wrong, looked_at, most), 1;
}
